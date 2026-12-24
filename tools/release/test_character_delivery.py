"""Release tests use short, invented byte strings only. No game data in fixtures."""
from hashlib import sha256
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
from zipfile import ZipFile

import character_delivery as delivery


class DeliveryTests(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name).resolve()
        self.source = self.root / "fixture"
        self.source.mkdir()
        self.data = {f"fixture_{i}.bin": f"test-{i}".encode() for i in range(8)}
        for name, data in self.data.items():
            (self.source / name).write_bytes(data)
        self.items = {name: (len(data), sha256(data).hexdigest()) for name, data in self.data.items()}
        self.grants = {h: ("Synthetic test fixture", set(delivery.PREFIX)) for _, h in self.items.values()}
        for change in [patch.object(delivery, "required", return_value=self.items),
                       patch.object(delivery, "REVIEWED", self.grants),
                       patch.dict(os.environ, HDREMIX_REVIEWED_CHARACTER_DIR=str(self.source))]:
            change.start()
            self.addCleanup(change.stop)

    def test_destinations(self):
        (self.source / "unlisted.bin").write_bytes(b"unlisted")
        (self.source / "unknown.stfs").write_bytes(b"not a game")
        for platform, prefix in delivery.PREFIX.items():
            root = self.root / platform
            root.mkdir()
            delivery.stage(root, platform)
            self.assertEqual(set(p.name for p in (root / prefix).iterdir()), set(self.items))
            if platform == "linux":
                (root / prefix / "fixture_0.bin").unlink()
                with self.assertRaises(ValueError):
                    delivery.verify(root, platform)
            else:
                archive = self.root / (platform + ".zip")
                with ZipFile(archive, "w") as package:
                    for n, data in self.data.items():
                        package.writestr(prefix + n, data)
                delivery.verify(archive, platform)
                with ZipFile(archive, "a") as package:
                    package.writestr("assets/characters/EXTRA.bin", b"extra")
                with self.assertRaises(ValueError):
                    delivery.verify(archive, platform)

    def test_unreviewed_optional_file_in_another_folder(self):
        stage = self.root / "android"
        stage.mkdir()
        delivery.stage(stage, "android")
        (stage / "assets/evil_ryu_audio.bin").write_bytes(b"sample")
        with self.assertRaises(ValueError):
            delivery.verify(stage, "android")

    def test_same_size_wrong_digest(self):
        (self.source / "fixture_0.bin").write_bytes(b"TEST-0")
        with self.assertRaises(ValueError):
            delivery.stage(self.root, "windows")
        self.assertFalse((self.root / "assets").exists())

    def test_missing_platform_coverage(self):
        next(iter(self.grants.values()))[1].remove("android")
        with self.assertRaises(ValueError):
            delivery.stage(self.root, "android")
        self.assertFalse((self.root / "assets").exists())

    def test_existing_file_preserved(self):
        dest = self.root / delivery.PREFIX["linux"]
        dest.mkdir(parents=True)
        p = dest / "fixture_1.bin"
        p.write_bytes(b"keep")
        with self.assertRaises(ValueError):
            delivery.stage(self.root, "linux")
        self.assertEqual(p.read_bytes(), b"keep")


if __name__ == "__main__":
    unittest.main()
