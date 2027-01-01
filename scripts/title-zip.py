#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Package the signed test folder with console permissions in one pass."""
from datetime import datetime
import os
from pathlib import Path
import sys
import zipfile


def package(folder: Path, build_time=None) -> None:
    if folder.name != "PPSA99456" or not (folder / "eboot.bin").is_file():
        raise SystemExit("Expected signed PPSA99456 folder")
    # The starter reassembles seven entries on each invocation. Their transient
    # filesystem mtimes must not change the hash of an otherwise identical build.
    stamp = datetime.strptime(build_time, "%Y-%m-%d %H:%M").timetuple()[:6] if build_time else None
    target = folder.with_suffix(".zip")
    temporary = target.with_suffix(".zip.tmp")
    try:
        with zipfile.ZipFile(temporary, "w") as archive:
            for path in (folder, *sorted(folder.rglob("*"))):
                if path.is_symlink() or path.name.lower().endswith(("auth.json", ".request")):
                    raise SystemExit(f"Unexpected title entry: {path.name}")
                info = zipfile.ZipInfo.from_file(path, path.relative_to(folder.parent))
                if stamp:
                    info.date_time = stamp
                info.create_system = 3
                info.external_attr = (0o40777 << 16 | 0x10) if info.is_dir() else 0o100777 << 16
                if info.is_dir():
                    archive.writestr(info, b"")
                else:
                    # The HEVC fixture gains <0.2% from a second compression.
                    if path.suffix.lower() == ".mp4":
                        archive.writestr(info, path.read_bytes(), compress_type=zipfile.ZIP_STORED)
                    else:
                        archive.writestr(info, path.read_bytes(), compress_type=zipfile.ZIP_DEFLATED,
                                         compresslevel=3)
        with zipfile.ZipFile(temporary) as check:
            entries = check.infolist()
            if check.testzip() or any((i.external_attr >> 16) & 0o777 != 0o777 for i in entries):
                raise SystemExit("Title archive failed CRC or permission validation")
        temporary.replace(target)
        print(f"{target}: {len(entries)} entries verified, mode 0777")
    finally:
        temporary.unlink(missing_ok=True)


if __name__ == "__main__":
    package(Path(sys.argv[1]), os.environ.get("MOVIAN_ZIP_TIME"))
