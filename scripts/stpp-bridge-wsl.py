#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""WSL half of the STPP bridge fallback (see docs/VISIBILITY.md).

PS5 app --dials--> Windows relay (stpp-bridge-relay.ps1) --> this script --> WSL Movian viewer.
Raw TCP only; no STPP bytes are generated here. The first non-loopback connection is the relay
(PS5 side); this script then asks the viewer to open stpp://127.0.0.1:PORT, and the loopback
connection that arrives is the viewer. Bytes are piped both ways until either side closes, then it
waits for the PS5's next dial (the app redials about every 5 s).

usage: scripts/stpp-bridge-wsl.py [PORT=48644] [VIEWER_HTTP_PORT=42000 (stock WSL Movian HTTP, not the PS5 port)] [SECONDS=0 (0 = forever)]
"""
import socket, sys, threading, time, urllib.request

port = int(sys.argv[1]) if len(sys.argv) > 1 else 48644
viewer = int(sys.argv[2]) if len(sys.argv) > 2 else 42000
limit = float(sys.argv[3]) if len(sys.argv) > 3 else 0
end = time.time() + limit if limit else None

def pipe(a, b):
    try:
        while True:
            data = a.recv(65536)
            if not data:
                break
            b.sendall(data)
    except OSError:
        pass
    finally:
        for s in (a, b):
            try: s.shutdown(socket.SHUT_RDWR)
            except OSError: pass

srv = socket.socket(); srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
srv.bind(("0.0.0.0", port)); srv.listen(4)
print(f"bridge-wsl listening :{port}", flush=True)
relay = None
while end is None or time.time() < end:
    srv.settimeout(1)
    try:
        conn, addr = srv.accept()
    except socket.timeout:
        continue
    if addr[0] != "127.0.0.1":
        if relay: relay.close()
        relay = conn
        print(f"relay connected from {addr[0]}", flush=True)
        try:
            urllib.request.urlopen(f"http://127.0.0.1:{viewer}/api/open?url=stpp://127.0.0.1:{port}", timeout=5).read()
        except Exception as e:
            print("viewer open:", e, flush=True)
    elif relay:
        print("viewer connected; piping", flush=True)
        t1 = threading.Thread(target=pipe, args=(relay, conn), daemon=True); t2 = threading.Thread(target=pipe, args=(conn, relay), daemon=True)
        t1.start(); t2.start(); relay = None
    else:
        conn.close()
