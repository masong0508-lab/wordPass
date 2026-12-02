#!/usr/bin/env python3
"""Exercise the ROM build's native-script staging without a DS compiler."""

import os
from pathlib import Path
import shlex
import shutil
import subprocess
import struct
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
FLAVORS = (("WP_CJK_MAIN", 3), ("WP_20_MAIN", 7), ("WP_21_MAIN", 8))


class CjkStagingTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="wp-cjk-staging-")
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        shutil.copyfile(ROOT / "Makefile", self.root / "Makefile")

        # The real outer Makefile stages assets. Stop the recursive build at
        # its ARM toolchain boundary and skip the unrelated Cyrillic importer.
        (self.root / "devkitARM").mkdir()
        (self.root / "devkitARM/ds_rules").write_text(
            "ifeq ($(notdir $(CURDIR)),build)\n"
            ".DEFAULT_GOAL := fixture-arm-build\n"
            ".PHONY: fixture-arm-build\n"
            "fixture-arm-build:\n\t@:\n"
            "endif\n",
            encoding="utf-8",
        )
        (self.root / "data/lang").mkdir(parents=True)
        (self.root / 'data/dict.bin').write_bytes(b'WPD3'+struct.pack('<18I',1,*([0]*17))+bytes(4))
        (self.root / "tools/lang").mkdir(parents=True)
        shutil.copyfile(ROOT / "tools/lang/sanitize_retail.py",
                        self.root / "tools/lang/sanitize_retail.py")
        shutil.copyfile(ROOT / 'tools/lang/compact_latin.py',self.root / 'tools/lang/compact_latin.py')
        (self.root / "tools/lang/install_cyr_preview.py").touch()

        self.source = self.root / "generated"
        self.source.mkdir()
        self.packs = {f"{i}.bin": f"new pack {i}".encode() for i in range(8)}
        for name, payload in self.packs.items():
            (self.source / name).write_bytes(payload)
        (self.source / "9.bin").write_bytes(b"unrelated pack")
        self.staged = self.root / "nitrofiles/cjk"
        self.staged.mkdir(parents=True)
        self.previous = {name: b"previous " + data for name, data in self.packs.items()}
        for name, payload in self.previous.items():
            (self.staged / name).write_bytes(payload)

    def build(self, flavor, path=None):
        env = os.environ.copy()
        for name in ("MAKEFLAGS", "MFLAGS", "MAKEOVERRIDES"):
            env.pop(name, None)
        if path is not None:
            env["PATH"] = os.pathsep.join((str(path), env["PATH"]))
        flags = [f"{name}={int(name == flavor)}" for name, _ in FLAVORS]
        return subprocess.run(
            ["make", "--no-print-directory", "build", *flags,
             f"DEVKITARM={self.root / 'devkitARM'}", "CJK_ASSETS_DIR=generated",
             "CYR_EXTERNAL_DIR=fixture"],
            cwd=self.root, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            env=env, check=False,
        )

    def staged_packs(self):
        return {item.name: item.read_bytes() for item in self.staged.iterdir()}

    def test_each_flavor_stages_its_exact_pack_set(self):
        for flavor, count in FLAVORS:
            with self.subTest(flavor=flavor):
                result = self.build(flavor)
                self.assertEqual(result.returncode, 0, result.stdout)
                expected = {f"{i}.bin": self.packs[f"{i}.bin"] for i in range(count)}
                self.assertEqual(self.staged_packs(), expected)

    def test_missing_required_pack_preserves_previous_stage(self):
        for flavor, count in FLAVORS:
            name = f"{count - 1}.bin"
            path = self.source / name
            path.unlink()
            with self.subTest(flavor=flavor):
                result = self.build(flavor)
                self.assertNotEqual(result.returncode, 0, f"{flavor} accepted a missing {name}")
                self.assertIn(name, result.stdout)
                self.assertEqual(self.staged_packs(), self.previous)
            path.write_bytes(self.packs[name])

    def test_failed_copy_preserves_previous_stage(self):
        real_cp = shutil.which("cp")
        scripts = self.root / "scripts"
        scripts.mkdir()
        copy = scripts / "cp"
        copy.write_text(
            "#!/bin/sh\n"
            "for arg do\n"
            "    if [ \"$arg\" = generated/7.bin ]; then\n"
            "        printf 'test copy failure: %s\\n' \"$arg\" >&2\n"
            "        exit 1\n"
            "    fi\n"
            "done\n"
            f"exec {shlex.quote(real_cp)} \"$@\"\n",
            encoding="utf-8",
        )
        copy.chmod(0o755)
        result = self.build("WP_21_MAIN", path=scripts)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("test copy failure", result.stdout)
        self.assertEqual(self.staged_packs(), self.previous)


if __name__ == "__main__":
    unittest.main()
