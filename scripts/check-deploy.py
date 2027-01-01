#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Read-only comparison of the built test folder with PS5Upload MCP."""
import argparse
import json
import os
from pathlib import Path
import sys
import time
import zipfile
import zlib

TOOLS = Path(os.environ.get("MOVIAN_TOOLS_DIR", Path.home() / "ps5-tools"))
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
from title_metadata import validate
TITLE = "PPSA99456"


def manifest(folder):
    """Ensure upload_dir and the checked ZIP describe the same files."""
    result = {}
    for item in sorted(folder.rglob("*")):
        if item.is_symlink() or item.name.lower().endswith(("auth.json", ".request")):
            raise ValueError("invalid local title entry")
        if item.is_file():
            data = item.read_bytes()
            result[item.relative_to(folder).as_posix()] = len(data), zlib.crc32(data)
    if "eboot.bin" not in result or "sce_sys/param.json" not in result:
        raise ValueError("missing eboot or metadata")
    meta = json.loads((folder / "sce_sys/param.json").read_text())
    validate(meta)
    with zipfile.ZipFile(folder.with_suffix(".zip")) as z:
        entries = z.infolist()
        if (len({i.filename for i in entries}) != len(entries)
                or any((i.external_attr >> 16) & 0o777 != 0o777 for i in entries)):
            raise ValueError("archive has duplicate names or wrong permissions")
        if z.testzip() or {i.filename: (i.file_size, i.CRC) for i in z.infolist() if not i.is_dir()} != {
            f"{TITLE}/{name}": pair for name, pair in result.items()
        }:
            raise ValueError("folder and archive disagree")
    return result


def compare(files, read_crc):
    changed = [name for name, pair in files.items() if read_crc(name) != pair]
    action = "match" if not changed else "upload_file" if changed == ["eboot.bin"] else "upload_dir"
    return action, changed


def require_lease(path):
    if not path.is_file():
        raise ValueError("PS5 lease required for remote file checks")
    lease = json.loads(path.read_text())
    pid = int(lease.get("pid", 0))
    if (lease.get("lock") != "ps5" or float(lease.get("expires_at") or 0) <= time.time()
            or pid <= 0 or not Path(f"/proc/{pid}").is_dir()):
        raise ValueError("PS5 lease expired or inactive")


def check():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--verify", action="store_true", help="exit 1 for any difference")
    parser.add_argument("--require-lease", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()
    files = manifest(ROOT / "build/app" / TITLE)
    # Remote checksums require the PS5 lease even though they never upload.
    require_lease(TOOLS / "locks/ps5.lock")
    sys.path.insert(0, str(TOOLS))
    from ps5upload_mcp import CONSOLE, ENDPOINT, TITLE as target, PS5Upload
    # Public checkout deliberately has no real console address. Require an
    # explicit owner-selected address matching the configured loopback MCP client.
    expected = os.environ.get("MOVIAN_PS5_CONSOLE", "").strip()
    if not expected or (CONSOLE, ENDPOINT, target) != (expected, "http://127.0.0.1:19113/mcp", TITLE):
        raise ValueError("set MOVIAN_PS5_CONSOLE to your configured test console; target mismatch")
    client = PS5Upload()
    engine = client.overview()
    ok, detail = client.helper()
    print(f"PS5Upload MCP {engine['engine']['version']} {CONSOLE} {detail}")
    if not ok:
        return 2
    print(client.title_status())
    action, changed = compare(files, client.title_crc)
    print(f"{len(files) - len(changed)}/{len(files)} size and CRC32 matches, {action}")
    for name in changed:
        print(f"  changed: {name}")
    return int(args.verify and bool(changed))


if __name__ == "__main__":
    try:
        sys.exit(check())
    except (ImportError, OSError, KeyError, AttributeError, TypeError, ValueError, RuntimeError, zipfile.BadZipFile) as exc:
        print(f"Deployment check incomplete: {exc}", file=sys.stderr)
        sys.exit(2)
