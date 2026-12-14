# SPDX-License-Identifier: GPL-3.0-or-later
"""Serve single- and multi-piece BEP 9 replies to the opt-in PPSA99456 magnet test."""
import base64
import hashlib
import zipfile
from pathlib import Path
import socket
import struct
import sys
import time
from urllib.parse import unquote_to_bytes


def read(sock, count):
    data = bytearray()
    while len(data) < count:
        part = sock.recv(count - len(data))
        if not part:
            raise EOFError("short peer message")
        data.extend(part)
    return bytes(data)


def exchange(sock, request, response):
    assert read(sock, 4) == len(request).to_bytes(4, "big")
    assert read(sock, len(request)) == request
    sock.sendall(len(response).to_bytes(4, "big") + response)


def serve(sock, digest, payload):
    sock.settimeout(8)
    hello = read(sock, 68)
    assert hello[:20] == b"\x13BitTorrent protocol" and hello[25] & 16
    assert hello[28:48] == digest
    sock.sendall(hello[:48] + b"-PY0001-000000000002")
    size = str(len(payload)).encode()
    exchange(sock, b"\x14\x00d1:md11:ut_metadatai1eee",
             b"\x14\x00d1:md11:ut_metadatai7ee13:metadata_sizei" + size + b"ee")
    for index, offset in enumerate(range(0, len(payload), 16384)):
        piece = str(index).encode()
        exchange(sock, b"\x14\x07d8:msg_typei0e5:piecei" + piece + b"ee",
                 b"\x14\x01d8:msg_typei1e5:piecei" + piece + b"e10:total_sizei" +
                 size + b"ee" + payload[offset:offset + 16384])
    assert sock.recv(1) == b""


def seed(sock, digest, wire):
    sock.settimeout(15)
    hello = read(sock, 68)
    assert hello[:20] == b"\x13BitTorrent protocol" and hello[28:48] == digest
    sock.sendall(hello[:48] + b"-PY0001-000000000003")
    assert read(sock, 5) == b"\0\0\0\1\2"
    sock.sendall(b"\0\0\0\3\5\xff\xe0\0\0\0\1\1")
    sent = set()
    while len(sent) < (len(wire) + 16383) // 16384:
        size, kind, index, begin, count = struct.unpack(">IBIII", read(sock, 17))
        assert (size, kind) == (13, 6)
        offset = index * 262144 + begin
        assert begin < 262144 and begin % 16384 == 0
        assert 0 < count == min(16384, len(wire) - offset)
        sock.sendall(struct.pack(">IBII", count + 9, 7, index, begin) + wire[offset:offset+count])
        if len(sent) == 31 and offset not in sent:
            # Give the decoder time to start before serving the remaining blocks.
            time.sleep(1)
        sent.add(offset)
        if begin == 0:
            print("piece", index, flush=True)
    print("served all blocks", len(sent), flush=True)


def announce(tracker, digest, left, ports):
    host = tracker.getsockname()[0]
    conn, remote = tracker.accept()
    with conn:
        assert remote[0] == "192.168.10.238"
        conn.settimeout(5)
        request = conn.makefile("rb").readline(4096)
        assert request.startswith(b"GET /announce?")
        query = dict(pair.split(b"=", 1) for pair in request.split(b"?")[1].split()[0].split(b"&"))
        assert unquote_to_bytes(query[b"info_hash"]) == digest
        assert query[b"left"] == str(left).encode() and query[b"compact"] == b"1" and query[b"event"] == b"started"
        peers = b"".join(socket.inet_aton(host) + port.to_bytes(2, "big") for port in ports)
        body = b"d8:intervali600e5:peers%d:" % len(peers) + peers + b"e"
        conn.sendall(b"HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: %d\r\n\r\n" % len(body) + body)
        print("verified tracker announce", left, ports, flush=True)


if __name__ == "__main__":
    info = Path(sys.argv[1]).read_bytes().split(b"4:info", 1)[1][:-1]
    digest = hashlib.sha1(info).digest()
    assert digest.hex() == "2c78cbda5d3ed7020a73de701b549d792a45db6a"
    altered = info.replace(b"seeded.mp4", b"edited.mp4")
    assert altered != info
    # Unknown info key keeps the file list intact across two full pieces and a short tail.
    large = info[:-1] + b"3:zzz32768:" + b"x" * 32768 + b"e"
    multi = hashlib.sha1(large).digest()
    assert multi.hex() == "a5563dc336978e0e2195a4ee313a7e6259b4df75"
    damaged = large[:-2] + b"ye"
    # Optional second argument generates the plugin ZIP instead of testing direct peers.
    # --browse installs a distinct service for manual selection in the Plugins tab.
    encoded = "--base32" in sys.argv
    if encoded:
        sys.argv.remove("--base32")
    btih = base64.b32encode(multi).decode("ascii") if encoded else multi.hex()
    browse = sys.argv[-1] == "--browse"
    if browse:
        sys.argv.pop()
    plugin = len(sys.argv) >= 3
    if plugin:
        plugin_id = "wrapped-magnet-test" if browse else "movian-magnet-test"
        with zipfile.ZipFile(sys.argv[2], "w") as archive:
            archive.writestr("plugin.json", '{"id":"' + plugin_id + '","type":"javascript","apiversion":2,'
                             '"file":"plugin.js","title":"Magnet test","version":"1.0.0"}')
            archive.writestr("plugin.js", """
require('movian/service').create('Magnet test', 'movian-magnet-test:open', 'video', true);
var page = require('movian/page');
new page.Route('movian-magnet-test:open', function (page) {
    page.appendItem('magnet:?xt=urn:btih:HASH&tr=http%3A%2F%2F192.168.10.115%3A48646%2Fannounce', 'directory', {title:'Shared'});
});
""".replace("HASH", btih).replace("movian-magnet-test", plugin_id).replace("'magnet:", "'torrent:browse:magnet:" if browse else "'magnet:"))
    host = "192.168.10.115"
    with socket.create_server((host, 48645)) as server, socket.create_server((host, 48646)) as tracker, \
            socket.create_server((host, 48647)) as bad, socket.create_server((host, 48648)) as good:
        server.settimeout(120)
        for digest, payload in () if plugin else ((digest, altered), (digest, info), (multi, damaged), (multi, large)):
            conn, remote = server.accept()
            with conn:
                assert remote[0] == "192.168.10.238"
                serve(conn, digest, payload)
                print(remote, len(payload), hashlib.sha1(payload).hexdigest(), flush=True)

        tracker.settimeout(120 if plugin else 30)
        announce(tracker, multi, 16384, (48647, 48648))
        for server, payload in ((bad, damaged), (good, large)):
            server.settimeout(20)
            conn, remote = server.accept()
            with conn:
                assert remote[0] == "192.168.10.238"
                serve(conn, multi, payload)
                print(server.getsockname()[1], len(payload), hashlib.sha1(payload).hexdigest(), flush=True)

        # Pass app/assets/hevc-test.mp4 after the plugin ZIP to test picker playback.
        if len(sys.argv) == 4:
            wire = b"A" * 37 + Path(sys.argv[3]).read_bytes() + b"Z" * 19
            hashes = b"".join(hashlib.sha1(wire[i:i+262144]).digest() for i in range(0, len(wire), 262144))
            assert len(wire) == 2640797 and hashes in large
            announce(tracker, multi, len(wire), (48648,))
            conn, remote = good.accept()
            with conn:
                assert remote[0] == "192.168.10.238"
                seed(conn, multi, wire)
