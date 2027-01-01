#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Create a separate personal test package from a verified clean title and pinned ZIPs.

No plugin execution, provider access, credential import, or public publishing.
"""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import shutil
import stat
import tempfile
import zipfile

import runpy
package = runpy.run_path(str(Path(__file__).with_name("title-zip.py")))["package"]

VALID = re.compile(r"[A-Za-z0-9._-]{1,63}\Z")
MAX_ARCHIVE = 8 * 1024 * 1024
MAX_ENTRY = 256 * 1024

def checked(path, expected_id, digest):
    if not VALID.fullmatch(expected_id) or expected_id in {".", "..", "movian-ps5-samples"}:
        raise ValueError("Invalid seed identifier")
    if not path.is_file() or path.is_symlink() or not 0 < path.stat().st_size <= MAX_ARCHIVE:
        raise ValueError("Invalid ZIP file")
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError("ZIP digest mismatch")
    with zipfile.ZipFile(path) as z:
        infos = z.infolist()
        if len(infos) > 1024 or len({i.filename for i in infos}) != len(infos):
            raise ValueError("Invalid ZIP entries")
        for i in infos:
            p = PurePosixPath(i.filename)
            if (p.is_absolute() or ".." in p.parts or "\\" in i.filename or
                    stat.S_ISLNK(i.external_attr >> 16) or i.flag_bits & 1):
                raise ValueError("Unsafe ZIP entry")
        if sum(i.file_size for i in infos) > 32 * 1024 * 1024 or z.testzip():
            raise ValueError("Invalid ZIP contents")
        info = z.getinfo("plugin.json")
        if not 0 < info.file_size <= 8192:
            raise ValueError("Invalid manifest size")
        m = json.loads(z.read(info))
        entry = m.get("file", "")
        if (m.get("id") != expected_id or m.get("apiversion") != 2 or
                not isinstance(m.get("title"), str) or not m["title"] or
                not isinstance(entry, str) or not VALID.fullmatch(entry) or
                entry in {".", ".."} or not 0 < z.getinfo(entry).file_size <= MAX_ENTRY):
            raise ValueError("Expected bounded Movian API v2 plugin, not a browser extension")
    return data

def build(source, destination, manifest):
    source, destination, manifest = map(Path, (source, destination, manifest))
    if (source.name != "PPSA99456" or destination.name != source.name or
            not (source / "eboot.bin").is_file() or destination.exists() or
            destination.with_suffix(".zip").exists() or
            source.resolve() in destination.resolve().parents):
        raise ValueError("Use a fresh separate PPSA99456 output folder")
    if any(p.is_symlink() for p in source.rglob("*")):
        raise ValueError("Symlinks not allowed in base title")
    if (source / "assets/plugins/preinstalled").exists():
        raise ValueError("Base title must be free of private seeds")
    entries = json.loads(manifest.read_text())
    if not isinstance(entries, list) or not 0 < len(entries) <= 15:
        raise ValueError("Expected 1–15 pinned seed packages")
    files = {}
    for entry in entries:
        ident = entry["id"]
        if ident in files:
            raise ValueError("Duplicate seed ID")
        p = Path(entry["path"])
        files[ident] = checked(p, ident, entry["sha256"])
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".personal-", dir=destination.parent) as tmp:
        folder = Path(tmp) / destination.name
        shutil.copytree(source, folder)
        seed = folder / "assets/plugins/preinstalled"
        seed.mkdir()
        (seed / "index.txt").write_text("".join(i + "\n" for i in sorted(files)))
        for ident, data in files.items():
            (seed / (ident + ".zip")).write_bytes(data)
        package(folder)
        folder.rename(destination)
        folder.with_suffix(".zip").rename(destination.with_suffix(".zip"))
    print(f"Personal package: {len(files)} pinned ZIPs; base untouched")

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("base", type=Path)
    p.add_argument("destination", type=Path)
    p.add_argument("manifest", type=Path, help="Local private JSON list of id/path/sha256")
    a = p.parse_args()
    build(a.base, a.destination, a.manifest)
