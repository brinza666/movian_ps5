# SPDX-License-Identifier: GPL-3.0-or-later
"""Offline tests of the exact folder/ZIP and deploy decision, no MCP calls."""
import json
import os
from pathlib import Path
import runpy
import tempfile
import unittest
import zipfile
import warnings

scripts = Path(__file__).resolve().parents[1] / "scripts"
package = runpy.run_path(str(scripts / "title-zip.py"))["package"]
check = runpy.run_path(str(scripts / "check-deploy.py"))


class Deployment(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name) / "PPSA99456"
        (self.folder / "sce_sys").mkdir(parents=True)
        self.metadata = json.loads((scripts.parent / "app/sce_sys/param.json").read_text())
        (self.folder / "sce_sys/param.json").write_text(json.dumps(self.metadata))
        (self.folder / "eboot.bin").write_bytes(b"old")
        package(self.folder)

    def test_decisions(self):
        files = check["manifest"](self.folder)
        remote = dict(files)
        self.assertEqual(check["compare"](files, remote.get), ("match", []))
        remote["eboot.bin"] = (3, 0)
        self.assertEqual(check["compare"](files, remote.get), ("upload_file", ["eboot.bin"]))
        remote["sce_sys/param.json"] = (0, 0)
        self.assertEqual(check["compare"](files, remote.get)[0], "upload_dir")
        remote["eboot.bin"] = files["eboot.bin"]
        self.assertEqual(check["compare"](files, remote.get)[0], "upload_dir")
        self.assertEqual(check["compare"]({"assets/icon.png": (4, 1)}, {}.get)[0], "upload_dir")
        many = {f"f{i}.bin": (i, i) for i in range(5)}
        self.assertEqual(check["compare"](many, {}.get)[0], "upload_dir")

    def test_build_clock_ignores_staging_times(self):
        stamp = "2026-12-31 13:15"
        package(self.folder, stamp)
        archive = self.folder.with_suffix(".zip")
        first = archive.read_bytes()
        os.utime(self.folder / "eboot.bin", (1700000000, 1700000000))
        os.utime(self.folder, (1700000002, 1700000002))
        package(self.folder, stamp)
        self.assertEqual(archive.read_bytes(), first)
        with zipfile.ZipFile(archive) as z:
            self.assertEqual({i.date_time for i in z.infolist()}, {(2026, 12, 31, 13, 15, 0)})
        package(self.folder, "2026-12-31 13:16")
        self.assertNotEqual(archive.read_bytes(), first)

    def test_archive_modes_and_compression(self):
        (self.folder / "movie.mp4").write_bytes(b"fixture")
        package(self.folder)
        archive = self.folder.with_suffix(".zip")
        with zipfile.ZipFile(archive) as z:
            self.assertEqual(z.getinfo("PPSA99456/movie.mp4").compress_type, zipfile.ZIP_STORED)
            self.assertEqual(z.getinfo("PPSA99456/eboot.bin").compress_type, zipfile.ZIP_DEFLATED)
            self.assertTrue(all((i.external_attr >> 16) & 0o777 == 0o777 for i in z.infolist()))
        self.assertIn("movie.mp4", check["manifest"](self.folder))
        with zipfile.ZipFile(archive, "a") as z, warnings.catch_warnings():
            warnings.simplefilter("ignore", UserWarning)
            duplicate = zipfile.ZipInfo("PPSA99456/eboot.bin")
            duplicate.external_attr = 0o100777 << 16
            z.writestr(duplicate, b"old")
        with self.assertRaisesRegex(ValueError, "duplicate"):
            check["manifest"](self.folder)
        package(self.folder)
        with zipfile.ZipFile(archive, "a") as z:
            z.writestr("PPSA99456/unexpected/", b"")
        with self.assertRaisesRegex(ValueError, "permissions"):
            check["manifest"](self.folder)

    def test_identity(self):
        for key, value in [("titleId", "other"), ("contentId", "wrong"),
                           ("applicationCategoryType", 65536), ("contentBadgeType", 0),
                           ("applicationCategoryType", False), ("contentBadgeType", True),
                           ("gameIntent", {}), ("gameIntent", None), ("contentId", None),
                           ("contentVersion", None), ("contentVersion", "invalid")]:
            with self.subTest(key=key), self.assertRaises(ValueError):
                check["validate"]({**self.metadata, key: value})

    def test_missing_lease(self):
        with self.assertRaisesRegex(ValueError, "PS5 lease"):
            check["require_lease"](self.folder / "missing")

    def test_stale_zip(self):
        (self.folder / "eboot.bin").write_bytes(b"new")
        with self.assertRaises(ValueError):
            check["manifest"](self.folder)

    def test_request_excluded(self):
        (self.folder / "example.request").touch()
        with self.assertRaises(SystemExit):
            package(self.folder)
        with self.assertRaises(ValueError):
            check["manifest"](self.folder)


if __name__ == "__main__":
    unittest.main()
