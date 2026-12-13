# SPDX-License-Identifier: GPL-3.0-or-later
"""Serve one controlled descriptor to the fetch plugin on PPSA99456."""
from http.server import BaseHTTPRequestHandler
from pathlib import Path
import sys

from console_http_range import Server


class Metainfo(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path != "/shared.torrent":
            return self.send_error(404)
        self.send_response(200)
        self.send_header("Content-Type", "application/x-bittorrent")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)
        print(self.client_address[0], 200, len(data), flush=True)
        self.server.served += 1


if __name__ == "__main__":
    data = Path(sys.argv[1]).read_bytes()
    with Server(("192.168.10.115", 48645), Metainfo) as server:
        server.timeout = 180
        server.handle_request()
        sys.exit(int(server.served != 1))
