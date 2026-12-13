# SPDX-License-Identifier: GPL-3.0-or-later
"""Serve single- and multi-piece BEP 9 replies to the opt-in PPSA99456 magnet test."""
import hashlib
import zipfile
from pathlib import Path
import socket
import sys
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
    plugin = len(sys.argv) == 3
    if plugin:
        with zipfile.ZipFile(sys.argv[2], "w") as archive:
            archive.writestr("plugin.json", '{"id":"movian-magnet-test","type":"javascript","apiversion":2,'
                             '"file":"plugin.js","title":"Magnet test","version":"1.0.0"}')
            archive.writestr("plugin.js", """
require('movian/service').create('Magnet test', 'movian-magnet-test:open', 'video', true);
var page = require('movian/page');
new page.Route('movian-magnet-test:open', function (page) {
    page.appendItem('magnet:?xt=urn:btih:a5563dc336978e0e2195a4ee313a7e6259b4df75&tr=http%3A%2F%2F192.168.10.115%3A48646%2Fannounce', 'directory', {title:'Shared'});
});
""")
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
        conn, remote = tracker.accept()
        with conn:
            assert remote[0] == "192.168.10.238"
            conn.settimeout(5)
            request = conn.makefile("rb").readline(4096)
            assert request.startswith(b"GET /announce?")
            query = dict(pair.split(b"=", 1) for pair in request.split(b"?")[1].split()[0].split(b"&"))
            assert unquote_to_bytes(query[b"info_hash"]) == multi
            assert query[b"left"] == b"16384" and query[b"compact"] == b"1" and query[b"event"] == b"started"
            peers = b"".join(socket.inet_aton(host) + port.to_bytes(2, "big") for port in (48647, 48648))
            body = b"d8:intervali600e5:peers12:" + peers + b"e"
            conn.sendall(b"HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: %d\r\n\r\n" % len(body) + body)
            print("verified tracker announce, returned two peers", flush=True)
        for server, payload in ((bad, damaged), (good, large)):
            server.settimeout(20)
            conn, remote = server.accept()
            with conn:
                assert remote[0] == "192.168.10.238"
                serve(conn, multi, payload)
                print(server.getsockname()[1], len(payload), hashlib.sha1(payload).hexdigest(), flush=True)