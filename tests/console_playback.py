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


def descriptor(clip, span):
    pieces = b"".join(hashlib.sha1(clip[i:i + span]).digest()
                      for i in range(0, len(clip), span))
    info = (b"d6:lengthi%de4:name10:seeded.mp412:piece lengthi%de6:pieces%d:"
            % (len(clip), span, len(pieces))) + pieces + b"7:privatei1ee"
    return (b"d8:announce31:http://127.0.0.1:48641/announce4:info" + info + b"e",
            hashlib.sha1(info).digest())


def check_peer(clip, span, digest, corrupt=False):
    peer_id = b"-MV0029-000000000123"

    def encode(data):
        return "".join("%%%02X" % byte for byte in data)

    conn = http.client.HTTPConnection("127.0.0.1", 48641, timeout=3)
    for attempt in range(50):
        try:
            conn.connect()
            break
        except ConnectionRefusedError:
            if attempt == 49:
                raise
            time.sleep(0.02)
    conn.request("GET", f"/announce?info_hash={encode(digest)}&peer_id={encode(peer_id)}"
                 f"&port=6881&uploaded=0&downloaded=0&left={len(clip)}&compact=1&numwant=24&event=started")
    response = conn.getresponse()
    assert response.status == 200
    ip, port = struct.unpack("!4sH", response.read()[-7:-1])
    conn.close()
    assert socket.inet_ntoa(ip) == "127.0.0.1" and port == 48642
    with socket.create_connection(("127.0.0.1", port), timeout=3) as sock, sock.makefile("rb") as reader:
        sock.sendall(b"\x13BitTorrent protocol" + bytes(8) + digest + peer_id)
        assert reader.read(68)[28:48] == digest
        sock.sendall(struct.pack("!IB", 1, 2))
        assert reader.read(12) == struct.pack("!IBHIB", 3, 5, 0xffe0, 1, 1)
        for pos in range(0, len(clip), 16384):
            block = clip[pos:pos + 16384]
            index, offset = divmod(pos, span)
            sock.sendall(struct.pack("!IBIII", 13, 6, index, offset, len(block)))
            assert reader.read(13) == struct.pack("!IBII", 9 + len(block), 7, index, offset)
            if corrupt and pos + len(block) == span:
                assert reader.read(len(block)) == block[:-1] + bytes([block[-1] ^ 1])
                return
            assert reader.read(len(block)) == block


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--corrupt", action="store_true",
                        help="check tracker-corrupt-host built with -DMOVIAN_CORRUPT_FIRST_PIECE")
    args = parser.parse_args()
    media = Path("app/assets/hevc-test.mp4").read_bytes()
    request, info_hash = descriptor(media, 262144)
    binary = "build/tracker-corrupt-host" if args.corrupt else "build/tracker-host"
    with subprocess.Popen([binary]) as server:
        try:
            check_peer(media, 262144, info_hash, args.corrupt)
            assert server.wait(timeout=3) == (13 if args.corrupt else 0)
        finally:
            if server.poll() is None:
                server.terminate()
    Path("build/movian-playback-test.request").write_bytes(request)
    print("Verified single-bit corruption at offset 262143" if args.corrupt else
          f"Verified {len(media)} bytes", "info hash", info_hash.hex())
