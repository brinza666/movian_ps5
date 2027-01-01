#!/usr/bin/env python3
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import zipfile

build = runpy.run_path(str(Path(__file__).resolve().parents[1] / "scripts/private-plugin-build.py"))["build"]
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    base = root / "clean/PPSA99456"
    (base / "assets/plugins").mkdir(parents=True)
    (base / "eboot.bin").write_bytes(b"synthetic")
    archive = root / "fixture.zip"
    with zipfile.ZipFile(archive, "w") as z:
        z.writestr("plugin.json", json.dumps({"id":"fixture", "title":"Fixture", "apiversion":2, "file":"main.js"}))
        z.writestr("main.js", "'use strict';")
    entry = {"id":"fixture", "path": str(archive), "sha256": hashlib.sha256(archive.read_bytes()).hexdigest()}
    manifest = root / "seeds.json"
    manifest.write_text(json.dumps([entry]))
    dst = root / "personal/PPSA99456"
    build(base, dst, manifest)
    assert (dst / "assets/plugins/preinstalled/fixture.zip").read_bytes() == archive.read_bytes()
    assert not (base / "assets/plugins/preinstalled").exists()
    def rejected(entries):
        manifest.write_text(json.dumps(entries))
        dest = root / "rejected/PPSA99456"
        try:
            build(base, dest, manifest)
        except (ValueError, KeyError):
            assert not dest.exists()
        else:
            raise AssertionError("Invalid input accepted")
    rejected([entry, entry])
    rejected([{**entry, "sha256":"0"*64}])
    rejected([{**entry, "id":"../fixture"}])
    with zipfile.ZipFile(archive, "a") as z:
        z.writestr("../escape", "bad")
    rejected([{**entry, "sha256":hashlib.sha256(archive.read_bytes()).hexdigest()}])
print("Private plugin packaging tests passed")
