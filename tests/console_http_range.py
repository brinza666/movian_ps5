# SPDX-License-Identifier: GPL-3.0-or-later
"""Serve the packaged HEVC clip to the PPSA99456 range probe only."""
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
import re
import ssl
import sys
import time


class Fixture(BaseHTTPRequestHandler):
    def do_GET(self):
        match = re.fullmatch(r"bytes=(\d+)-(\d+)", self.headers.get("Range", ""))
        if self.path != "/hevc-test.mp4" or not match:
            return self.send_error(400)
        start, end = map(int, match.groups())
        if not (0 <= start <= end < len(clip) and end - start < 262144):
            return self.send_error(416)
        self.send_response(206)
        self.send_header("Content-Range", f"bytes {start}-{end}/{len(clip)}")
        self.send_header("Content-Length", str(end - start + 1))
        self.end_headers()
        self.wfile.write(clip[start:end + 1])
        print(self.client_address[0], 206, start, end, flush=True)
        self.server.served += 1


class Server(HTTPServer):
    served = 0

    def verify_request(self, request, address):
        request.settimeout(5)
        return address[0] == "192.168.10.238"


if __name__ == "__main__":
    clip = Path(sys.argv[1]).read_bytes()
    with Server(("192.168.10.115", 48645), Fixture) as server:
        if len(sys.argv) == 4:
            context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
            context.load_cert_chain(sys.argv[2], sys.argv[3])
            server.socket = context.wrap_socket(server.socket, server_side=True, do_handshake_on_connect=False)
        elif len(sys.argv) != 2:
            sys.exit("usage: console_http_range.py clip [cert.pem key]")
        server.timeout = 1
        deadline = time.monotonic() + 180
        while time.monotonic() < deadline:
            server.handle_request()
        sys.exit(int(server.served < 3))
