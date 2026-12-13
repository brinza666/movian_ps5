# SPDX-License-Identifier: GPL-3.0-or-later
"""Run on the LAN host from a staging directory, then upload both requests."""
import hashlib
from pathlib import Path
import re
import socket
import struct
import zlib

HOST, PORT = "192.168.10.115", 48646
SPAN = 262144


def piece(i):
    return bytes([{0: 0xe2, 1: 0xca, 392: 0x8b}.get(i, i % 256)]) * SPAN


def descriptor(private):
    hashes = b"".join(hashlib.sha1(piece(i)).digest() for i in range(400))
    info = (b"d6:lengthi104857600e4:name11:fixture.mkv12:piece lengthi262144e6:pieces8000:"
            + hashes + (b"7:privatei1ee" if private else b"e"))
    name = "movian-dht-private.request" if private else "movian-dht-test.request"
    data = b"d4:info" + info + b"e"
    Path(name).write_bytes(data)
    digest = hashlib.sha1(info).digest()
    print(name, len(data), zlib.crc32(data), digest.hex(), flush=True)
    return digest


def packet(data):
    return struct.pack("!I", len(data)) + data


def serve(conn, identity):
    conn.settimeout(12)
    with conn.makefile("rb") as src:
        hello = src.read(68)
        assert hello[28:48] == identity
        conn.sendall(hello[:48] + b"-TEST00-000000000001")
        assert src.read(5) == packet(b"\x02")
        conn.sendall(packet(b"\x05" + b"\xff" * 50) + packet(b"\x01"))
        for index in (0, 1, 392, 0):
            data = piece(index)
            for offset in range(0, SPAN, 16384):
                assert src.read(17) == packet(struct.pack("!BIII", 6, index, offset, 16384))
                conn.sendall(packet(struct.pack("!BII", 7, index, offset) + data[offset:offset+16384]))
            print("served", index, flush=True)


with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as node, socket.socket() as peer:
    node.bind((HOST, PORT))
    peer.bind((HOST, PORT))
    peer.listen(1)
    private = descriptor(True)
    public = descriptor(False)
    node.settimeout(300)
    query, client = node.recvfrom(2048)
    print("get_peers", client, flush=True)
    assert client[0] == "192.168.10.238" and b"9:get_peers" in query
    assert private not in query and b"9:info_hash20:" + public in query
    tx = re.search(rb"1:t4:(.{4})", query, re.DOTALL)[1]
    addr = socket.inet_aton(HOST) + struct.pack("!H", PORT)
    node.sendto(b"d1:rd2:id20:012345678901234567895:token1:a6:valuesl6:" +
                addr + b"ee1:t4:" + tx + b"1:y1:re", client)
    peer.settimeout(15)
    conn, source = peer.accept()
    with conn:
        assert source[0] == client[0]
        serve(conn, public)
    node.settimeout(1)
    try:
        node.recvfrom(2048)
    except socket.timeout:
        print("one public lookup, zero private queries")
    else:
        raise AssertionError("unexpected additional DHT query")
