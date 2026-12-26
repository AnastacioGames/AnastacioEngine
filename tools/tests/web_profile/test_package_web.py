"""ZIP para itch.io e tela de carregamento do tools/web/package-web.py. Sem bpy, com runtime falso."""

import hashlib
import json
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
PACKAGER = ROOT / "tools" / "web" / "package-web.py"
sys.path.insert(0, str(ROOT / "source" / "release" / "scripts" / "modules"))

from range_web import android  # noqa: E402


class PackageWebTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.dir = Path(self.tmp.name)
        runtime = self.dir / "runtime"
        runtime.mkdir()
        (runtime / "RangeRuntime.js").write_bytes(b"//")
        (runtime / "RangeRuntime.wasm").write_bytes(b"\0asm")
        (runtime / "RangeRuntime.data").write_bytes(b"data")
        (self.dir / "game.range").write_bytes(b"BLENDER-v279")
        (self.dir / "Capa Final.PNG").write_bytes(b"\x89PNG\r\n\x1a\n")

    def tearDown(self):
        self.tmp.cleanup()

    def run_packager(self, *extra):
        cmd = [sys.executable, str(PACKAGER), "--game", str(self.dir / "game.range"), "--name", "pkg",
               "--runtime-dir", str(self.dir / "runtime"), "--out-dir", str(self.dir / "out")]
        return subprocess.run(cmd + list(extra), capture_output=True, text=True)

    def page(self):
        return (self.dir / "out" / "pkg" / "index.html").read_text(encoding="utf-8")

    def test_zip_has_root_index_and_matching_hashes(self):
        archive = self.dir / "up" / "game-web.zip"
        result = self.run_packager("--zip-out", str(archive), "--splash", str(self.dir / "Capa Final.PNG"))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertNotIn("ITCH", result.stdout)
        with zipfile.ZipFile(archive) as z:
            names = set(z.namelist())
            self.assertLessEqual({"index.html", "splash.png", "game/game.range", "manifest.json"}, names)
            self.assertFalse(names & {"serve.py", "HOSTING.md"})
            listed = json.loads(z.read("manifest.json"))["files"]
            self.assertEqual(set(listed) | {"manifest.json", "SHA256SUMS.txt"}, names)
            for line in z.read("SHA256SUMS.txt").decode().splitlines():
                digest, rel = line.split("  ", 1)
                self.assertEqual(hashlib.sha256(z.read(rel)).hexdigest(), digest, rel)
        # A pasta continua completa e valida para o export Android.
        pkg = self.dir / "out" / "pkg"
        self.assertTrue((pkg / "serve.py").is_file())
        self.assertIn("splash.png", android.verify_web_package(str(pkg))["files"])

    def test_loading_screen(self):
        result = self.run_packager("--title=-A <b> & __GAME__", "--accent", "#000000",
                                   "--splash", str(self.dir / "Capa Final.PNG"), "--version", "7")
        self.assertEqual(result.returncode, 0, result.stderr)
        page = self.page()
        self.assertIn("<title>-A &lt;b&gt; &amp; __GAME__</title>", page)
        self.assertIn("background: #000000; color: #fff", page)
        self.assertIn('url("splash.png?v=7")', page)
        for left in ("__ACCENT__", "__ACCENT_TEXT__", "__SPLASH_CSS__", "__TITLE__"):
            self.assertNotIn(left, page)

    def test_defaults_keep_the_page(self):
        self.assertEqual(self.run_packager().returncode, 0)
        page = self.page()
        self.assertIn("background: #e8862a; color: #111", page)
        self.assertNotIn("splash", page)

    def test_game_files_are_writable(self):
        # Recordes e saves que vieram no pacote sao regravados pelo jogo (open(..., "w")).
        self.assertEqual(self.run_packager().returncode, 0)
        self.assertRegex(self.page(), r"FS_createDataFile\(.*, true, true\);")

    def test_light_color_uses_dark_text(self):
        self.assertEqual(self.run_packager("--accent", "#ffffff").returncode, 0)
        self.assertIn("background: #ffffff; color: #111", self.page())

    def test_bad_input_is_refused(self):
        for extra in (["--accent", "red"], ["--splash", str(self.dir / "nada.png")],
                      ["--splash", str(self.dir / "game.range")]):
            self.assertNotEqual(self.run_packager(*extra).returncode, 0, extra)
            self.assertFalse((self.dir / "out" / "pkg").exists())


if __name__ == "__main__":
    unittest.main()
