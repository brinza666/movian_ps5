# SPDX-License-Identifier: GPL-3.0-or-later
"""Serve two BEP 9 replies to the opt-in PPSA99456 magnet test."""
import hashlib
from pathlib import Path
import socket
import sys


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
    exchange(sock, b"\x14\x07d8:msg_typei0e5:piecei0ee",
             b"\x14\x01d8:msg_typei1e5:piecei0e10:total_sizei" + size + b"ee" + payload)
    assert sock.recv(1) == b""


if __name__ == "__main__":
    info = Path(sys.argv[1]).read_bytes().split(b"4:info", 1)[1][:-1]
    digest = hashlib.sha1(info).digest()
    assert digest.hex() == "2c78cbda5d3ed7020a73de701b549d792a45db6a"
    altered = info.replace(b"seeded.mp4", b"edited.mp4")
    assert altered != info
    with socket.create_server(("192.168.10.115", 48645)) as server:
        server.settimeout(120)
        for payload in (altered, info):
            conn, remote = server.accept()
            with conn:
                assert remote[0] == "192.168.10.238"
                serve(conn, digest, payload)
                print(remote, len(payload), hashlib.sha1(payload).hexdigest(), flush=True)