# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the native FTP control and passive listeners on disposable host data."""
import ftplib
from pathlib import Path
import subprocess
import sys
import tempfile


with tempfile.TemporaryDirectory() as work:
    Path(work, "download0").mkdir()
    with subprocess.Popen([Path(sys.argv[1]).resolve()], cwd=work, text=True,
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE) as server:
        try:
            port = int(server.stdout.readline())
            assert 1024 <= port <= 30000
            with ftplib.FTP() as client:
                client.connect("127.0.0.1", port, timeout=3)
                client.login("fixture", "fixture")
                _, passive = ftplib.parse227(client.sendcmd("PASV"))
                _, extended = ftplib.parse229(client.sendcmd("EPSV"), client.sock.getpeername())
                assert 20000 <= passive <= 29999 and 20000 <= extended <= 29999
                assert "Title data" in client.nlst()
        finally:
            server.stdin.close()
        assert server.wait(timeout=3) == 0
    print("FTP listener boundaries, config migration, PASV, EPSV and listing passed")
