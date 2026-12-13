#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Check native and modern STPP identity over files or a paired socket relay."""
import argparse
import ftplib
import hashlib
import io
from pathlib import Path
import socket
import sys
import threading
import time
import urllib.request

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from movian_stpp import Client

PREFIX = "movian-stpp-test."
FLAG = PREFIX + "request"
MARKER = b"PPSA99456\n"


def fetch(ftp, path):
    data = io.BytesIO()
    ftp.retrbinary("RETR " + path, data.write)
    return data.getvalue()


def exchange(ftp, step, data):
    path = PREFIX + str(step)
    if not 0 < len(data) <= 1024:
        raise ValueError("Unexpected client message size")
    ftp.storbinary("STOR " + path + ".tmp", io.BytesIO(data))
    ftp.rename(path + ".tmp", path + ".in")
    end = time.monotonic() + 4
    while time.monotonic() < end:
        time.sleep(0.06)
        try:
            reply = fetch(ftp, path + ".out")
        except ftplib.error_perm as error:
            if not str(error).startswith("550"):
                raise
            continue
        if reply:
            print(f"step={step} request={len(data)} reply={len(reply)}")
            return reply
    raise TimeoutError(f"Missing reply for step {step}")


def handshake(listener, transfer, step):
    with listener.accept()[0] as peer:
        peer.settimeout(5)
        with peer.makefile("rb") as stream:
            request = bytearray()
            while not request.endswith(b"\r\n\r\n"):
                line = stream.readline(1025)
                if not line or len(request) + len(line) > 1024:
                    raise ValueError("Missing or oversized HTTP header")
                request.extend(line)
            if not request.startswith(b"GET /api/stpp HTTP/1.1\r\n"):
                raise ValueError("Unexpected endpoint")
            upgrade = transfer(step, request)
            if not upgrade.startswith(b"HTTP/1.1 101 "):
                raise ValueError("Upgrade rejected")
            peer.sendall(upgrade)
            head = stream.read(2)
            expected = b"\x82\x03" if step == 0 else b"\x82\x83"
            if head != expected:
                raise ValueError(f"Unexpected hello header {head.hex()}")
            reply = transfer(step + 1, head + stream.read(7 if head[1] == 131 else 3))
            if len(reply) != 21 or reply[:4] != b"\x82\x13\x00\x03" or reply[-1] != 0:
                raise ValueError("Invalid STPP v3 reply")
            peer.sendall(reply)
            if step == 0:
                # The native viewer should subscribe after accepting the hello.
                hdr = stream.read(2)
                if len(hdr) != 2 or hdr[0] != 130 or not 1 <= (hdr[1] & 127) < 126:
                    raise ValueError("Missing native frame after hello")
                mask = stream.read(4) if hdr[1] & 128 else bytes(4)
                raw = stream.read(hdr[1] & 127)
                payload = bytes(b ^ mask[i % 4] for i, b in enumerate(raw))
                if len(payload) < 11 or payload[0] != 1:
                    raise ValueError("Expected native subscription")
                print(f"native subscription after hello ({len(payload)} bytes, not forwarded)")
                peer.sendall(b"\x88\x02\x03\xe8")  # End the fixture with a normal close.
                peer.shutdown(socket.SHUT_WR)
                peer.settimeout(0.5)
                try:
                    for _ in range(16):
                        if not peer.recv(4096):
                            break
                except (TimeoutError, ConnectionResetError):
                    pass
            return reply[4:20]


def run(transfer, viewer, next_connection=None):
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        listener.settimeout(8)
        port = listener.getsockname()[1]
        url = f"http://127.0.0.1:{viewer}/api/open?url=stpp://127.0.0.1:{port}"
        with urllib.request.urlopen(url, timeout=4):
            pass
        native = handshake(listener, transfer, 0)
        if next_connection:
            next_connection()
        received = []

        def modern_client():
            client = Client(f"ws://127.0.0.1:{port}/api/stpp", timeout=6)
            received.append(client.instance_id)
            client.socket.close()

        thread = threading.Thread(target=modern_client)
        thread.start()
        modern = handshake(listener, transfer, 2)
        thread.join(8)
        if not any(native) or native != modern or received != [native]:
            raise ValueError("Different or missing instance IDs")
        print("PASS STPP v3, matching instance SHA-256", hashlib.sha256(native).hexdigest())


def run_bridge(port, viewer):
    # The Windows relay forwards two successive title connections to WSL.
    with socket.socket() as relay:
        relay.bind(("127.0.0.1", port))
        relay.listen(1)
        relay.settimeout(120)
        print("Waiting for paired relay", flush=True)
        sock = relay.accept()[0]

        def reconnect():
            nonlocal sock
            sock.close()
            relay.settimeout(10)
            sock = relay.accept()[0]

        def transfer(step, data):
            sock.settimeout(4)
            sock.sendall(data)
            reply = bytearray()
            while len(reply) < 1024:
                chunk = sock.recv(1)
                if not chunk:
                    raise EOFError("Title closed during handshake")
                reply.extend(chunk)
                if (len(reply) == 21 if step % 2 else reply.endswith(b"\r\n\r\n")):
                    return bytes(reply)
            raise ValueError("Oversized title reply")

        try:
            run(transfer, viewer, reconnect)
        finally:
            sock.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    target = parser.add_mutually_exclusive_group(required=True)
    target.add_argument("console", nargs="?")
    target.add_argument("--relay-port", type=int, help="listen on loopback for two title connections")
    parser.add_argument("--arm", action="store_true", help="opt in before restarting PPSA99456")
    parser.add_argument("--viewer", type=int, default=42000, help="running local M7 HTTP port")
    args = parser.parse_args()
    if args.relay_port is not None:
        if args.arm:
            parser.error("--arm only applies to the file fixture")
        return run_bridge(args.relay_port, args.viewer)
    with ftplib.FTP(timeout=5) as ftp:
        ftp.connect(args.console, 2121)
        ftp.login()
        ftp.cwd("/mnt/sandbox/PPSA99456_000/download0")
        if any(name.startswith(PREFIX) for name in ftp.nlst()):
            raise RuntimeError("Check existing fixture files or unconsumed request first")
        if args.arm:
            ftp.storbinary("STOR " + FLAG, io.BytesIO(MARKER))
            if fetch(ftp, FLAG) != MARKER:
                raise ValueError("Marker readback failed")
            print("Opt-in verified, restart PPSA99456 before running the clients")
            return
        try:
            run(lambda step, data: exchange(ftp, step, data), args.viewer)
        finally:
            owned = {f"{PREFIX}{i}.{ext}" for i in range(4) for ext in ("tmp", "in", "out")}
            for path in owned.intersection(ftp.nlst()):
                ftp.voidcmd("DELE " + path)
            if owned.intersection(ftp.nlst()):
                raise RuntimeError("Fixture cleanup incomplete")


if __name__ == "__main__":
    main()
