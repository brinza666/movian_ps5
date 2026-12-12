# SPDX-License-Identifier: GPL-3.0-or-later
"""One TLS announce and peer relay to tracker-public-host. Run from repo root."""
import socket
import ssl
import sys
import subprocess
import threading
from pathlib import Path

host = "192.168.10.115"


def relay(source, target):
    while chunk := source.recv(65536):
        target.sendall(chunk)
    target.shutdown(socket.SHUT_WR)


def serve():
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain("build/tracker.pem", "build/tracker.key")
    with socket.create_server((sys.argv[1], 48644)) as listener:
        listener.settimeout(120)
        print("ready", flush=True)
        client, _ = listener.accept()
        client.settimeout(8)
        with context.wrap_socket(client, server_side=True) as tls:
            print(tls.version(), flush=True)
            with socket.create_connection(("127.0.0.1", 48643), 5) as tracker:
                request = b""
                while b"\r\n\r\n" not in request:
                    chunk = tls.recv(4096 - len(request))
                    assert chunk
                    request += chunk
                tracker.sendall(request)
                response = tracker.makefile("rb").read()
                assert response.endswith(b"d5:peers6:\x7f\0\0\1\xbe\x02e")
                tls.sendall(response[:-7] + socket.inet_aton(host) + b"\xbe\x04e")
        # Same forward on 48644, now for the plaintext peer.
        listener.settimeout(10)
        client, _ = listener.accept()
        with client, socket.create_connection(("127.0.0.1", 48642), 8) as peer:
            client.settimeout(10)
            sender = threading.Thread(target=relay, args=(client, peer))
            sender.start()
            relay(peer, client)
            sender.join()


if __name__ == "__main__":
    Path("build/movian-retrackers.txt").write_text(f"https://{host}:48644/announce\n")
    with subprocess.Popen(["build/tracker-public-host"]) as process:
        try:
            serve()
            assert process.wait(timeout=5) == 0
            print("Public tracker and peer passed")
        finally:
            if process.poll() is None:
                process.terminate()
