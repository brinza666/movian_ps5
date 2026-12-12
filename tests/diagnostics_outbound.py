"""Accept the seeded PS5 diagnostics connection and check live GETs and disable."""
import http.client
import socket
import sys
import time


def check(bind_ip, console):
    with socket.create_server((bind_ip, 42001)) as listener:
        listener.settimeout(90)
        print("Ready", flush=True)
        client, address = listener.accept()
    with client:
        if address[0] != console:
            raise RuntimeError("Unexpected peer")
        start = time.monotonic()
        client.settimeout(15)
        for delay in (0.25, 2.0):
            time.sleep(delay)
            client.sendall(b"GET /api/logfile/0 HTTP/1.1\r\nHost: movian\r\n\r\n")
            with http.client.HTTPResponse(client) as response:
                response.begin()
                body = response.read().decode()
                print(response.status, time.monotonic() - start, body, flush=True)
                if response.status != 200 or response.will_close:
                    raise RuntimeError("Expected persistent HTTP 200")
            if delay == 0.25:
                first = body
        for event in ("[cache] ram bytes=", "[peer] verified pieces=11",
                      "input seek complete", "torrent picture after seek"):
            if event not in body:
                raise RuntimeError("Missing " + event)
        if first == body or client.recv(1):
            raise RuntimeError("Expected changing log and EOF")
        elapsed = time.monotonic() - start
        if not 10 < elapsed < 14:
            raise RuntimeError(f"Unexpected shutdown time {elapsed}")
        print("PASS live diagnostics and EOF", elapsed)


if __name__ == "__main__":
    check(*sys.argv[1:])
