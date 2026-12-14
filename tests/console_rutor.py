# SPDX-License-Identifier: GPL-3.0-or-later
"""Run on the LAN host with the unmodified RuTor plugin pointed at port 48645."""
import hashlib
from pathlib import Path
import socket
import sys

from console_magnet import announce, seed


def release_pages(descriptor):
    # Minimal category and release markup consumed by RuTor.org 0.3.3.5.
    row = ('<tr class="gai"><td>Today</td><a href="/download/0">File</a>'
           '<a href="#">Info</a><a href="/release/0">Demo</a><td align="right">3 MB</td>'
           '<span>&nbsp;2</span><span>&nbsp;1</span></tr>')
    top = '<div id="index"><h2>Fixture</h2>' + row * 20 + '</table><!-- bottom banner -->'
    details = ('<title>Site ::Demo</title><div>mail</div><a href="/download/0">File</a>'
               '<table id="details"><img src=""><td class="header">Категория</td>'
               '<td>Описание: тест</td><td class="header">Оценка</td>'
               '<td class="header">Размер</td><td>3 MB</td></table>')
    # Both start and the Top category fetch this page.
    yield b'/top', top.encode()
    yield b'/top', top.encode()
    yield b'/release/0', details.encode()
    if sys.argv[1:] == ['--redirect']:
        yield b'/download/0', None
        yield b'/clip.torrent', descriptor
    else:
        yield b'/download/0', descriptor


def fixture():
    root = Path(__file__).resolve().parents[1]
    info = (root / 'build/movian-shared-test.request').read_bytes().split(b'4:info', 1)[1][:-1]
    digest = hashlib.sha1(info).digest()
    assert digest.hex() == '2c78cbda5d3ed7020a73de701b549d792a45db6a'
    wire = b'A' * 37 + (root / 'app/assets/hevc-test.mp4').read_bytes() + b'Z' * 19
    assert b''.join(hashlib.sha1(wire[i:i+262144]).digest() for i in range(0, len(wire), 262144)) in info
    url = b'http://192.168.10.115:48646/announce'
    return b'd8:announce%d:' % len(url) + url + b'4:info' + info + b'e', digest, wire


if __name__ == '__main__':
    descriptor, digest, wire = fixture()
    if sys.argv[1:] == ['--prepare']:
        Path('movian-picker-test.request').write_bytes(descriptor)
        sys.exit(0)
    host = '192.168.10.115'
    with socket.create_server((host, 48645)) as site, socket.create_server((host, 48646)) as tracker, \
            socket.create_server((host, 48648)) as peer:
        site.settimeout(180)
        tracker.settimeout(120)
        peer.settimeout(20)
        for path, body in release_pages(descriptor):
            conn, remote = site.accept()
            with conn:
                assert remote[0] == '192.168.10.238'
                conn.settimeout(5)
                with conn.makefile('rb') as request:
                    assert request.readline(4096).split()[:2] == [b'GET', path]
                    while request.readline(4096).strip():
                        pass
                if body is None:
                    conn.sendall(b'HTTP/1.1 302 Found\r\nConnection: close\r\n'
                                 b'Location: /clip.torrent\r\nContent-Length: 0\r\n\r\n')
                    print(path, 302, flush=True)
                    continue
                mime = b'application/x-bittorrent' if body == descriptor else b'text/html; charset=utf-8'
                conn.sendall(b'HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Type: %s\r\n'
                             b'Content-Length: %d\r\n\r\n' % (mime, len(body)) + body)
                print(path, len(body), flush=True)
        announce(tracker, digest, len(wire), (48648,))
        conn, remote = peer.accept()
        with conn:
            assert remote[0] == '192.168.10.238'
            seed(conn, digest, wire)
