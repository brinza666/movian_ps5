# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a three-file torrent and check the loopback peer against every byte."""
from console_playback import check_peer, encode
import hashlib
from pathlib import Path
import subprocess

clip = Path("app/assets/hevc-test.mp4").read_bytes()
assert len(clip) == 2640741
wire = b"A" * 37 + clip + b"Z" * 19
span = 262144
pieces = b"".join(hashlib.sha1(wire[i:i+span]).digest() for i in range(0, len(wire), span))
info = (b"d5:filesld6:lengthi37e4:pathl5:a.txteed6:lengthi2640741e4:pathl10:seeded.mp4ee"
        b"d6:lengthi19e4:pathl5:z.txteee4:name6:shared12:piece lengthi262144e6:pieces220:"
        + pieces + b"7:privatei1ee")
digest = hashlib.sha1(info).digest()
Path("build/shared.h").write_text(f'#define CLIP_SIZE {len(wire)}\n#define CLIP_HASH "{encode(digest)}"\n')
Path("build/movian-shared-test.request").write_bytes(
    b"d8:announce31:http://127.0.0.1:48641/announce4:info" + info + b"e")
subprocess.run(["cc", "-Wall", "-Wextra", "-Werror", "-DMOVIAN_SHARED", "-Ibuild",
                "tests/console_http_tracker.c", "-o", "build/tracker-shared-host"], check=True)
with subprocess.Popen(["build/tracker-shared-host"]) as peer:
    try:
        check_peer(wire, span, digest)
        assert peer.wait(timeout=5) == 0
    finally:
        if peer.poll() is None:
            peer.terminate()
print(digest.hex(), hashlib.sha256(clip).hexdigest())
