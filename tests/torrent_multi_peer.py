"""Serve the two halves of a synthetic torrent on loopback."""
from concurrent.futures import ThreadPoolExecutor
import hashlib
import os
import re
import pathlib
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time

PIECES, SPAN = 400, 256 * 1024
TRACE_PIECE = 398


def piece(index):
    value = bytes([index & 255]) * SPAN
    return b"\x1a\x45\xdf\xa3" + value[4:] if index == 0 else value


def packet(body):
    return struct.pack("!I", len(body)) + body


class FixtureThread(threading.Thread):
    """Propagate peer/tracker assertion failures to the test process."""

    error = None

    def run(self):
        try:
            super().run()
        except Exception as exc:
            self.error = exc

    def check(self):
        self.join(timeout=3)
        if self.is_alive():
            raise AssertionError("Fixture worker did not finish")
        if self.error is not None:
            raise self.error


def greet(conn, src, identity, bitfield):
    conn.settimeout(12)
    hello = src.read(68)
    assert hello[28:48] == identity
    conn.sendall(hello[:48] + b"-TEST00-000000000001")
    assert src.read(5) == packet(b"\x02")
    conn.sendall(packet(b"\x05" + bitfield) + packet(b"\x01"))


def serve_connection(listener, parity, count, identity, served, window, disconnect=False,
                     bitfield=None):
    with listener.accept()[0] as conn, conn.makefile("rb") as src:
        mask = 0xFF if parity is None else 0x55 if parity else 0xAA
        greet(conn, src, identity, bytes([mask]) * (count // 8) if bitfield is None else bitfield)
        try:
            replies = []
            sliding_checked = False
            while header := src.read(4):
                assert struct.unpack("!I", header)[0] == 13
                kind, index, offset, size = struct.unpack("!BIII", src.read(13))
                assert kind == 6 and (parity is None or index % 2 == parity)
                assert 0 < size <= 16384 and offset + size <= SPAN
                if disconnect and index != 0:
                    return
                replies.append(packet(struct.pack("!BII", 7, index, offset) + piece(index)[offset:offset+size]))
                if len(replies) == window and window == 4 and not sliding_checked:
                    conn.sendall(replies.pop())
                    assert src.read(4) == struct.pack("!I", 13)
                    kind, next_index, next_offset, next_size = struct.unpack("!BIII", src.read(13))
                    assert (kind, next_index, next_offset, next_size) == (6, index, offset + size, 16384)
                    replies.append(packet(struct.pack("!BII", 7, index, next_offset) +
                                          piece(index)[next_offset:next_offset+next_size]))
                    sliding_checked = True
                if len(replies) == window or offset + size == SPAN:
                    conn.sendall(b"".join(reversed(replies)))
                    replies.clear()
                if offset + size == SPAN:
                    served.add(index)
        except (BrokenPipeError, ConnectionResetError):
            pass


def serve(listener, parity, count, identity, served):
    with listener:
        if parity == 0:
            serve_connection(listener, parity, count, identity, served, 16, disconnect=True)
            serve_connection(listener, parity, count, identity, served, 4)
        else:
            serve_connection(listener, parity, count, identity, served, 1 if parity is None else 16)


def udp_tracker(tracker, identity, ports, total, announced):
    with tracker:
        tracker.settimeout(5)
        request, source = tracker.recvfrom(2048)
        announced.set()
        magic, action, transaction = struct.unpack("!QII", request)
        assert magic == 0x41727101980 and action == 0
        token = 0x123456789abcdef0
        tracker.sendto(struct.pack("!IIQ", 0, transaction, token), source)
        request, source = tracker.recvfrom(2048)
        assert len(request) == 98
        connection, action, transaction = struct.unpack_from("!QII", request)
        assert connection == token and action == 1 and request[16:36] == identity
        assert struct.unpack_from("!Q", request, 64)[0] == total
        peers = b"".join(socket.inet_aton("127.0.0.1") + struct.pack("!H", int(port)) for port in ports)
        tracker.sendto(struct.pack("!IIIII", 1, transaction ^ 1, 60, 0, 2) + peers, source)
        tracker.sendto(struct.pack("!IIIII", 1, transaction, 60, 0, 2) + peers, source)


def stall_handshake(server, announced):
    with server:
        peer, _ = server.accept()
        with peer:
            # Hold both worker slots until the UDP tracker sees a connect.
            announced.wait(5)


def dht_reply(server, identity, fields, wrong_transaction=False):
    server.settimeout(7)
    packet, client = server.recvfrom(2048)
    assert b"9:get_peers" in packet and b"9:info_hash20:" + identity in packet
    transaction = re.search(rb"1:t4:(.{4})", packet, re.DOTALL)[1]
    prefix = b"d1:rd2:id20:01234567890123456789" + fields + b"e1:t4:"
    if wrong_transaction:
        invalid = bytes([transaction[0] ^ 1]) + transaction[1:]
        empty = b"d1:rd2:id20:01234567890123456789e1:t4:"
        server.sendto(empty + invalid + b"1:y1:re", client)
    server.sendto(prefix + transaction + b"1:y1:re", client)


def dht_bootstrap(server, identity, ports):
    with server, dht_socket() as referred:
        host, port = referred.getsockname()
        node = b"12345678901234567890" + socket.inet_aton(host) + struct.pack("!H", port)
        dht_reply(server, identity, b"5:nodes26:" + node + b"5:token1:a")
        peers = b"".join(b"6:" + socket.inet_aton("127.0.0.1") +
                         struct.pack("!H", int(peer)) for peer in ports)
        dht_reply(referred, identity, b"5:token1:a6:valuesl" + peers + b"e", wrong_transaction=True)


def dht_socket():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as route:
        route.connect(("192.0.2.1", 20000))
        host = route.getsockname()[0]
    bootstrap = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    bootstrap.bind((host, 0))
    return bootstrap


def verify_private_dht(binary):
    url = b"http://tracker.invalid/announce"
    count = PIECES
    hashes = b"".join(hashlib.sha1(piece(i)).digest() for i in range(count))
    info = (b"d6:lengthi%de4:name11:fixture.mkv12:piece lengthi%de6:pieces%d:" %
            (count * SPAN, SPAN, len(hashes))) + hashes + b"7:privatei1ee"
    with tempfile.TemporaryDirectory() as tmp, dht_socket() as bootstrap:
        root = pathlib.Path(tmp)
        (root / "fixture.torrent").write_bytes(b"d8:announce%d:" % len(url) + url + b"4:info" + info + b"e")
        host, port = bootstrap.getsockname()
        env = {**os.environ, "MOVIAN_TEST_DHT_HOST": host, "MOVIAN_TEST_DHT_PORT": str(port)}
        subprocess.run([binary, "0", "0", "private-dht"], cwd=root, timeout=5, check=True, env=env)
        bootstrap.setblocking(False)
        try:
            bootstrap.recvfrom(2048)
        except BlockingIOError:
            print("Private torrent used its tracker without contacting DHT", flush=True)
        else:
            raise AssertionError("Private torrent contacted DHT")


def wait_for_trace(log, pattern):
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        if log.exists() and (match := re.search(pattern, log.read_text())):
            return match[0]
        time.sleep(0.02)
    raise AssertionError(f"Trace did not contain {pattern}")


def serve_traced_seek(listener, identity, served, log):
    bitfield = bytearray(PIECES // 8)
    with listener:
        with listener.accept()[0] as conn, conn.makefile("rb") as src:
            greet(conn, src, identity, bitfield)
            print(wait_for_trace(log, r"cache wait piece=398 workers=1 active=1 have=0 "
                                      r"idle_have=0 unknown=0 choked=0 busy=0 requesting=0 "
                                      r"slot=6 reserved_for=-1"), flush=True)
            conn.sendall(packet(struct.pack("!BI", 4, TRACE_PIECE)))
            assert src.read(4) == struct.pack("!I", 13)
            assert struct.unpack("!BIII", src.read(13)) == (6, TRACE_PIECE, 0, 16384)
            print(wait_for_trace(log, r"cache wait piece=398 workers=1 active=1 have=1 "
                                      r"idle_have=0 unknown=0 choked=0 busy=1 requesting=1 "
                                      r"slot=6 reserved_for=398"), flush=True)
            print(wait_for_trace(log, r"cache request piece=398 window=16 elapsed_ms=\d+ "
                                      r"result=receive_timeout"), flush=True)
        bitfield[TRACE_PIECE // 8] |= 0x80 >> (TRACE_PIECE % 8)
        serve_connection(listener, 0, PIECES, identity, served, 4, bitfield=bitfield)
        print(wait_for_trace(log, r"cache request piece=398 window=4 elapsed_ms=\d+ result=verified"),
              flush=True)


def serve_slow_piece(listener, identity, started, ready, wanted=10):
    with listener, listener.accept()[0] as conn, conn.makefile("rb") as src:
        listener.close()
        bitfield = bytearray(PIECES // 8)
        bitfield[wanted // 8] = 0x80 >> (wanted % 8)
        greet(conn, src, identity, bitfield)
        try:
            for block in range(SPAN // 16384):
                header = src.read(4)
                if not header:
                    return
                assert header == struct.pack("!I", 13)
                kind, index, offset, size = struct.unpack("!BIII", src.read(13))
                assert (kind, index, offset, size) == (6, wanted, block * 16384, 16384)
                if block == 0:
                    started.set()
                time.sleep(0.125 if ready is None else 0.5)
                conn.sendall(packet(struct.pack("!BII", 7, index, offset) + piece(index)[offset:offset+size]))
                if ready is not None and block == 1:
                    ready.touch()
        except (BrokenPipeError, ConnectionResetError):
            pass


def serve_backward_piece(listener, identity, started, served):
    with listener:
        # Wait for the forward read so startup prefetch cannot claim piece 2.
        assert started.wait(5)
        bitfield = b"\x20" + bytes(PIECES // 8 - 1)
        serve_connection(listener, 0, PIECES, identity, served, 16, bitfield=bitfield)


def serve_unreliable(listener, identity, started):
    # Let the productive connection reserve piece 2 before advertising it.
    with listener, listener.accept()[0] as conn, conn.makefile("rb") as src:
        assert started.wait(5)
        greet(conn, src, identity, b"\x20" + bytes(PIECES // 8 - 1))
        src.read(4)  # Disconnect on the first request, without delivering data.


def run(binary, small, use_udp=False, use_dht=False, trace=False, collision=False,
        unreliable=False):
    url = b"http://tracker.invalid/announce"
    count = 8 if small else PIECES
    hashes = b"".join(hashlib.sha1(piece(i)).digest() for i in range(count))
    info = (b"d6:lengthi%de4:name11:fixture.mkv12:piece lengthi%de6:pieces%d:" %
            (count * SPAN, SPAN, len(hashes))) + hashes + b"e"
    identity = hashlib.sha1(info).digest()
    with tempfile.TemporaryDirectory() as tmp:
        root = pathlib.Path(tmp)
        announce = b"" if use_dht else b"8:announce%d:" % len(url) + url
        (root / "fixture.torrent").write_bytes(b"d" + announce + b"4:info" + info + b"e")
        tracker = None
        if not (small or use_dht or trace or collision or unreliable):
            config = root / "data" / "movian" / "trackers.txt"
            config.parent.mkdir(parents=True)
            retracker = "http://retracker.invalid/announce"
            if use_udp:
                tracker = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                tracker.bind(("127.0.0.1", 0))
                retracker = f"udp://127.0.0.1:{tracker.getsockname()[1]}/announce"
            config.write_text(f"http://tracker.invalid/announce\n{retracker}\n")
            bundled = root / "app0" / "assets" / "trackers.txt"
            bundled.parent.mkdir(parents=True)
            bundled.write_bytes((pathlib.Path(__file__).resolve().parents[1] /
                                 "app" / "assets" / "trackers.txt").read_bytes())
        if trace or collision:
            log = root / "download0" / "movian-ps5.log"
            log.parent.mkdir()
            log.touch()
        if collision:
            ready = root / "slow-peer-ready"
        before = set(root.rglob("*"))
        servers = [socket.create_server(("127.0.0.1", 0)) for _ in range(1 if small or trace else 2)]
        ports = [str(server.getsockname()[1]) for server in servers]
        served = [set(), set()]
        if trace:
            workers = [FixtureThread(target=serve_traced_seek, args=(servers[0], identity, served[0], log),
                                     daemon=True)]
        elif unreliable:
            started = threading.Event()
            workers = [
                FixtureThread(target=serve_slow_piece,
                              args=(servers[0], identity, started, None, 2), daemon=True),
                FixtureThread(target=serve_unreliable,
                              args=(servers[1], identity, started), daemon=True),
            ]
        elif collision:
            started = threading.Event()
            workers = [
                FixtureThread(target=serve_slow_piece,
                              args=(servers[0], identity, started, ready), daemon=True),
                FixtureThread(target=serve_backward_piece,
                              args=(servers[1], identity, started, served[1]), daemon=True),
            ]
        else:
            workers = [FixtureThread(target=serve, args=(s, None if small else i, count, identity, served[i]),
                                     daemon=True) for i, s in enumerate(servers)]
        stalled = []
        if tracker:
            announced = threading.Event()
            stalled = [socket.create_server(("127.0.0.1", 0)) for _ in range(2)]
            workers.extend(FixtureThread(target=stall_handshake, args=(server, announced), daemon=True)
                           for server in stalled)
            stalled_ports = [str(server.getsockname()[1]) for server in stalled]
            workers.append(FixtureThread(target=udp_tracker,
                                            args=(tracker, identity, ports, count * SPAN, announced),
                                            daemon=True))
        env = os.environ.copy()
        if use_dht:
            bootstrap = dht_socket()
            host, port = bootstrap.getsockname()
            env["MOVIAN_TEST_DHT_HOST"] = host
            env["MOVIAN_TEST_DHT_PORT"] = str(port)
            workers.append(FixtureThread(target=dht_bootstrap,
                                            args=(bootstrap, identity, ports), daemon=True))
        for worker in workers:
            worker.start()
        command = [binary, ports[0], "0", "small"] if small else [binary, *ports]
        if trace:
            command = [binary, ports[0], "0", "trace"]
        if collision:
            command.append("collision")
        if unreliable:
            command.append("unreliable")
        if use_udp:
            command.extend(stalled_ports)
        if use_dht:
            command.append("dht")
        result = subprocess.run(command, cwd=root, timeout=25, env=env)
        if collision:
            trace_text = log.read_text()
            for line in trace_text.splitlines():
                if "cache wait piece=2 " in line or "cache request piece=" in line:
                    print(line, flush=True)
            ready.unlink(missing_ok=True)
        result.check_returncode()
        for worker in workers:
            worker.check()
        if tracker:
            assert announced.is_set(), "UDP discovery waited for the busy peer slots"
        assert set(root.rglob("*")) == before
        if trace:
            assert served[0] == {TRACE_PIECE}
        elif collision:
            assert served[1] == {2}
            assert re.search(r"cache request piece=10 window=16 elapsed_ms=\d+ "
                             r"result=slot_redirect wanted=2", trace_text)
        elif small:
            assert served[0] == set(range(count))
        elif not unreliable:  # The unreliable fixture checks bytes in C++.
            assert 398 in served[0] and 399 in served[1]


if __name__ == "__main__":
    # Each child has its own profile, tracker, peers, and bound sockets.
    # Standalone invocations keep their serial default for debugging.
    binary = sys.argv[1]
    with ThreadPoolExecutor(max_workers=min(5, int(os.getenv("CHECK_JOBS", "1")))) as pool:
        cases = [
            # Start the timed cases first so smaller fixtures can fill free slots.
            pool.submit(run, binary, False, trace=True),
            pool.submit(run, binary, False, collision=True),
            pool.submit(run, binary, False, unreliable=True),
            pool.submit(run, binary, False),
            pool.submit(run, binary, False, use_udp=True),
            pool.submit(run, binary, False, use_dht=True),
            pool.submit(verify_private_dht, binary),
            pool.submit(run, binary, True),
        ]
        for case in cases:
            case.result()
