# SPDX-License-Identifier: GPL-3.0-or-later
"""Run from the repo root after compiling console_http_tracker.c to build/tracker-host."""
import argparse
import hashlib
import http.client
from pathlib import Path
import socket
import struct
import subprocess
import time


def descriptor(clip, span, name=b"seeded.mp4", public=False):
    pieces = b"".join(hashlib.sha1(clip[i:i + span]).digest()
                      for i in range(0, len(clip), span))
    info = (b"d6:lengthi%de4:name%d:%s12:piece lengthi%de6:pieces%d:"
            % (len(clip), len(name), name, span, len(pieces))) + pieces + (b"e" if public else b"7:privatei1ee")
    return (b"d8:announce31:http://127.0.0.1:48641/announce4:info" + info + b"e",
            hashlib.sha1(info).digest())


def announce(digest, peer_id, left, port=48641):
    conn = http.client.HTTPConnection("127.0.0.1", port, timeout=3)
    for attempt in range(50):
        try:
            conn.connect()
            break
        except ConnectionRefusedError:
            if attempt == 49:
                raise
            time.sleep(0.02)
    conn.request("GET", f"/announce?info_hash={encode(digest)}&peer_id={encode(peer_id)}"
                 f"&port=6881&uploaded=0&downloaded=0&left={left}&compact=1&numwant=24&event=started")
    response = conn.getresponse()
    assert response.status == 200
    body = response.read()
    conn.close()
    return body


def encode(data):
    return "".join("%%%02X" % byte for byte in data)


def udp_peer(digest, peer_id, left):
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.settimeout(0.1)
        target = ("127.0.0.1", 48641)
        for _ in range(30):
            sock.sendto(struct.pack("!QII", 0x41727101980, 0, 123), target)
            try:
                reply, src = sock.recvfrom(128)
                break
            except socket.timeout:
                continue
        else:
            raise TimeoutError("UDP connect")
        assert src == target and reply == struct.pack("!II8s", 0, 123, b"MVTEST01")
        sock.settimeout(3)
        sock.sendto(struct.pack("!8sII20s20sQQQIIIIH", reply[8:], 1, 456, digest, peer_id,
                                0, left, 0, 2, 0, 789, 24, 6881), target)
        reply, src = sock.recvfrom(128)
        assert src == target and reply[:20] == struct.pack("!5I", 1, 456, 60, 0, 1)
        return reply[20:]


def check_peer(clip, span, digest, corrupt=False, seek=False, stall_piece=None, udp=False, port=48641, window=0, overfill=False, close_after=None):
    peer_id = b"-MV0029-000000000123"
    endpoint = udp_peer(digest, peer_id, len(clip)) if udp else announce(digest, peer_id, len(clip), port)[-7:-1]
    ip, port = struct.unpack("!4sH", endpoint)
    assert socket.inet_ntoa(ip) == "127.0.0.1" and port == 48642
    with socket.create_connection(("127.0.0.1", port), timeout=3) as sock, sock.makefile("rb") as reader:
        sock.sendall(b"\x13BitTorrent protocol" + bytes(8) + digest + peer_id)
        assert reader.read(68)[28:48] == digest
        sock.sendall(struct.pack("!IB", 1, 2))
        assert reader.read(12) == struct.pack("!IBHIB", 3, 5, 0xffe0, 1, 1)
        positions = range(0, len(clip), 16384)
        if seek:
            positions = [i * span + off for i in (0, 1, 8, 0) for off in range(0, span, 16384)]
        if window:
            positions = range(0, span, 16384)
            sock.sendall(b"".join(struct.pack("!IBIII", 13, 6, 0, i * 16384, 16384) for i in range(window)))
            if close_after is not None:
                time.sleep(close_after)
                return
            if window == 9:
                try:
                    assert reader.read(1) == b""
                except ConnectionResetError:
                    pass  # The peer closes with the ninth request unread.
                return
        for pos in positions:
            block = clip[pos:pos + 16384]
            index, offset = divmod(pos, span)
            if not window:
                sock.sendall(struct.pack("!IBIII", 13, 6, index, offset, len(block)))
            if index == stall_piece and offset == 0:
                sock.settimeout(0.3)
                try:
                    sock.recv(1)
                except socket.timeout:
                    return
                raise AssertionError("expected an open, stalled peer")
            assert reader.read(13) == struct.pack("!IBII", 9 + len(block), 7, index, offset)
            if corrupt and pos + len(block) == span:
                assert reader.read(len(block)) == block[:-1] + bytes([block[-1] ^ 1])
                return
            assert reader.read(len(block)) == block
            refill = pos + window * 16384
            if window and refill < span:
                sock.sendall(b"".join(struct.pack("!IBIII", 13, 6, 0, refill + i * 16384, 16384)
                                      for i in range(2 if overfill else 1)))
                if overfill:
                    try:
                        assert reader.read(1) == b""
                    except ConnectionResetError:
                        pass
                    return


def check_upload(clip, span, digest, corrupt=False):
    peer_id = b"-MV0029-000000000123"
    endpoint = announce(digest, peer_id, len(clip))[-7:-1]
    ip, port = struct.unpack("!4sH", endpoint)
    assert socket.inet_ntoa(ip) == "127.0.0.1" and port == 48642
    with socket.create_connection(("127.0.0.1", port), timeout=20) as sock, sock.makefile("rb") as reader:
        sock.sendall(b"\x13BitTorrent protocol" + bytes(8) + digest + peer_id)
        assert reader.read(68)[28:48] == digest
        sock.sendall(struct.pack("!IB", 1, 2))
        assert reader.read(12) == struct.pack("!IBHIB", 3, 5, 0xffe0, 1, 1)
        for pos in range(0, span, 16384):
            block = clip[pos:pos + 16384]
            sock.sendall(struct.pack("!IBIII", 13, 6, 0, pos, len(block)))
            assert reader.read(13) == struct.pack("!IBII", 9 + len(block), 7, 0, pos)
            assert reader.read(len(block)) == block
        sock.sendall(bytes([0, 0, 0, 3, 5, 0x80, 0, 0, 0, 0, 1, 1]))
        assert reader.read(5) == struct.pack("!IB", 1, 2)
        for i in range(4):
            begin = i * 16384
            assert reader.read(17) == struct.pack("!IBIII", 13, 6, 0, begin, 16384)
            payload = bytearray(clip[begin:begin + 16384])
            if corrupt and i == 0:
                payload[-1] ^= 1
            sock.sendall(struct.pack("!IBII", 9 + len(payload), 7, 0, begin) + payload)
            if corrupt:
                return


def peer_records(body):
    marker = b"d8:completei7e10:incompletei3e5:peers12:"
    assert body.startswith(marker) and body.endswith(b"e") and len(body) == len(marker) + 12 + 1
    compact = body[len(marker):-1]
    return [struct.unpack("!4sH", compact[i:i + 6]) for i in (0, 6)]


def finish_peer(sock, digest, peer_id, bitfield):
    sock.sendall(b"\x13BitTorrent protocol" + bytes(8) + digest + peer_id)
    reader = sock.makefile("rb")
    hello = reader.read(68)
    assert hello[28:48] == digest
    assert hello[48:] == (b"-TEST00-000000000001" if bitfield[5] == 0xaa else b"-TEST00-000000000002")
    sock.sendall(struct.pack("!IB", 1, 2))
    assert reader.read(12) == bitfield
    return reader


def check_peers(clip, span, digest):
    peer_id = b"-MV0029-000000000123"
    body = announce(digest, peer_id, len(clip))
    records = peer_records(body)
    assert [(socket.inet_ntoa(ip), port) for ip, port in records] == [
        ("127.0.0.1", 48642), ("127.0.0.1", 48643)]
    even_bits = bytes([0, 0, 0, 3, 5, 0xaa, 0xa0, 0, 0, 0, 1, 1])
    odd_bits = bytes([0, 0, 0, 3, 5, 0x55, 0x40, 0, 0, 0, 1, 1])
    # The server accepts both sockets before it handshakes either one.
    even = socket.create_connection(("127.0.0.1", 48642), timeout=5)
    odd = socket.create_connection(("127.0.0.1", 48643), timeout=5)
    even_reader = finish_peer(even, digest, peer_id, even_bits)
    odd_reader = finish_peer(odd, digest, peer_id, odd_bits)
    try:
        for sock, reader, index in ((even, even_reader, 0), (odd, odd_reader, 1)):
            for offset in range(0, span, 16384):
                block = clip[index * span + offset:index * span + offset + 16384]
                sock.sendall(struct.pack("!IBIII", 13, 6, index, offset, len(block)))
                assert reader.read(13) == struct.pack("!IBII", 9 + len(block), 7, index, offset)
                assert reader.read(len(block)) == block
    finally:
        even_reader.close()
        odd_reader.close()
        even.close()
        odd.close()


def check_peers_reject(digest, left):
    peer_id = b"-MV0029-000000000123"
    peer_records(announce(digest, peer_id, left))
    even_bits = bytes([0, 0, 0, 3, 5, 0xaa, 0xa0, 0, 0, 0, 1, 1])
    odd_bits = bytes([0, 0, 0, 3, 5, 0x55, 0x40, 0, 0, 0, 1, 1])
    even = socket.create_connection(("127.0.0.1", 48642), timeout=5)
    odd = socket.create_connection(("127.0.0.1", 48643), timeout=5)
    even_reader = finish_peer(even, digest, peer_id, even_bits)
    odd_reader = finish_peer(odd, digest, peer_id, odd_bits)
    try:
        even.sendall(struct.pack("!IBIII", 13, 6, 1, 0, 16384))
        even.settimeout(3)
        try:
            payload = even_reader.read(1)
        except (ConnectionError, socket.timeout, OSError):
            payload = b""
        assert payload == b""
    finally:
        even_reader.close()
        odd_reader.close()
        even.close()
        odd.close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--block-timeout", action="store_true", help="check tracker-timeout-host built with -DMOVIAN_BLOCK_TIMEOUT")
    mode.add_argument("--upload", action="store_true", help="check tracker-upload-host built with -DMOVIAN_UPLOAD")
    mode.add_argument("--window", action="store_true", help="check tracker-window-host built with -DMOVIAN_WINDOW")
    mode.add_argument("--seek", action="store_true", help="check tracker-seek-host built with -DMOVIAN_CACHE_SEEK")
    mode.add_argument("--corrupt", action="store_true",
                        help="check tracker-corrupt-host built with -DMOVIAN_CORRUPT_FIRST_PIECE")
    mode.add_argument("--peers", action="store_true", help="check tracker-peers-host built with -DMOVIAN_CACHE_PEERS")
    mode.add_argument("--stall", action="store_true", help="check tracker-stall-host built with -DMOVIAN_CACHE_STALL")
    mode.add_argument("--rebuffer", action="store_true",
                      help="check tracker-rebuffer-host built with -DMOVIAN_CACHE_STALL=4")
    mode.add_argument("--mkv", action="store_true", help="stall build/seeded.mkv at piece 4")
    mode.add_argument("--mkv-eof", action="store_true", help="serve all MKV pieces with -DMOVIAN_MKV -DMOVIAN_MKV_EOF")
    mode.add_argument("--prepare-mkv", action="store_true", help="generate build/seeded.h before compiling with -DMOVIAN_MKV")
    mode.add_argument("--udp", action="store_true", help="check tracker-udp-host built with -DMOVIAN_UDP")
    mode.add_argument("--dual", choices=("tcp", "udp", "both"),
                      help="generate the same HTTP-first two-tracker fixture for each protocol mode")
    mode.add_argument("--retracker", choices=("public", "private"),
                      help="test HTTP addition with the original on 48641 and the retracker on 48643")
    args = parser.parse_args()
    public = args.retracker == "public"
    stall_piece = 4 if args.rebuffer else 1 if args.stall else None
    mkv = args.mkv or args.mkv_eof or args.prepare_mkv
    media = Path("build/seeded.mkv" if mkv else "app/assets/hevc-test.mp4").read_bytes()
    request, info_hash = descriptor(media, 262144, b"seeded.mkv" if mkv else b"seeded.mp4", public)
    if mkv:
        # The peer advertises eleven pieces. Remux the packaged clip with ffmpeg -c copy -live 1.
        assert media.startswith(b"\x1a\x45\xdf\xa3") and 10 * 262144 < len(media) <= 11 * 262144
        if args.prepare_mkv:
            Path("build/seeded.h").write_text(
                f'#define CLIP_SIZE {len(media)}\n#define CLIP_HASH "{encode(info_hash)}"\n')
            raise SystemExit(0)
        stall_piece = 4 if args.mkv else None
    binary = "build/tracker-corrupt-host" if args.corrupt else "build/tracker-host"
    if args.retracker:
        Path("build/movian-retrackers.txt").write_text("http://127.0.0.1:48643/announce\n")
        if public:
            binary = "build/tracker-public-host"
    if args.dual:
        request = request.replace(b"4:info", b"13:announce-listll31:http://127.0.0.1:48641/announcee"
                                  b"l30:udp://127.0.0.1:48641/announceee4:info", 1)
        if args.dual == "udp":
            binary = "build/tracker-udp-host"
    if args.udp:
        binary = "build/tracker-udp-host"
        request = request.replace(b"announce31:http:", b"announce30:udp:", 1)
    if args.mkv_eof:
        binary = "build/tracker-mkv-eof-host"
    if args.mkv:
        binary = "build/tracker-mkv-host"
    if args.rebuffer:
        binary = "build/tracker-rebuffer-host"
    if args.stall:
        binary = "build/tracker-stall-host"
    if args.seek:
        binary = "build/tracker-seek-host"
    if args.upload:
        with subprocess.Popen(["build/tracker-upload-host"]) as server:
            try:
                check_upload(media, 262144, info_hash)
                assert server.wait(timeout=20) == 0
            finally:
                if server.poll() is None:
                    server.terminate()
        with subprocess.Popen(["build/tracker-upload-host"]) as server:
            try:
                check_upload(media, 262144, info_hash, corrupt=True)
                assert server.wait(timeout=15) == 30
            finally:
                if server.poll() is None:
                    server.terminate()
        Path("build/movian-upload-test.request").write_bytes(request)
        print("Accepted 65536 matching upload bytes and rejected a flipped byte", info_hash.hex())
        raise SystemExit(0)
    if args.block_timeout:
        for delay, expected in ((0, 22), (11, 23), (9, 0)):
            with subprocess.Popen(["build/tracker-timeout-host"]) as server:
                try:
                    check_peer(media, 262144, info_hash, window=8, close_after=delay)
                    assert server.wait(timeout=3) == expected
                finally:
                    if server.poll() is None:
                        server.terminate()
        Path("build/movian-cache-piece-test.request").write_bytes(request)
        print("Rejected early and late close, accepted nine-second EOF", info_hash.hex())
        raise SystemExit(0)
    if args.window:
        for count, overfill, expected in ((9, False, 19), (8, True, 21), (8, False, 0)):
            with subprocess.Popen(["build/tracker-window-host"]) as server:
                try:
                    check_peer(media, 262144, info_hash, window=count, overfill=overfill)
                    assert server.wait(timeout=3) == expected
                finally:
                    if server.poll() is None:
                        server.terminate()
        Path("build/movian-cache-piece-test.request").write_bytes(request)
        print("Rejected initial and refill overflow, verified 262144 bytes with sliding window of eight", info_hash.hex())
        raise SystemExit(0)
    if args.peers:
        binary = "build/tracker-peers-host"
        with subprocess.Popen([binary]) as server:
            try:
                check_peers(media, 262144, info_hash)
                assert server.wait(timeout=5) == 0
            finally:
                if server.poll() is None:
                    server.terminate()
        with subprocess.Popen([binary]) as server:
            try:
                check_peers_reject(info_hash, len(media))
                assert server.wait(timeout=5) == 13
            finally:
                if server.poll() is None:
                    server.terminate()
        Path("build/movian-playback-test.request").write_bytes(request)
        print("Verified complementary pieces 0 and 1", "info hash", info_hash.hex())
        raise SystemExit(0)
    with subprocess.Popen([binary]) as server:
        try:
            check_peer(media, 262144, info_hash, args.corrupt, args.seek, stall_piece,
                       args.udp or args.dual == "udp", 48643 if public else 48641)
            assert server.wait(timeout=3) == (13 if args.corrupt else 0)
        finally:
            if server.poll() is None:
                server.terminate()
    Path("build/movian-playback-test.request").write_bytes(request)
    print(f"Verified stall at piece {stall_piece} and peer EOF" if stall_piece is not None else
          "Verified single-bit corruption at offset 262143" if args.corrupt else
          "Verified pieces 0,1,8,0" if args.seek else f"Verified {len(media)} bytes", "info hash", info_hash.hex())
