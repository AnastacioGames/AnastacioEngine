"""Controle de toque personalizado: formato, pacote, presets e o servidor do editor visual. Sem bpy."""

import importlib.util
import json
import re
import sys
import tempfile
import unittest
import urllib.error
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
PACKAGER = ROOT / "tools" / "web" / "package-web.py"
sys.path.insert(0, str(ROOT / "source" / "release" / "scripts" / "modules"))
sys.path.insert(0, str(Path(__file__).parent))

from range_web import local_server, touch  # noqa: E402
from test_package_web import PackageWebTests  # noqa: E402

spec = importlib.util.spec_from_file_location("package_web", PACKAGER)
pw = importlib.util.module_from_spec(spec)
spec.loader.exec_module(pw)

BUTTON = {"type": "button", "anchor": "br", "pos": [2, 2], "bit": 0}


def layout(*controls):
    return {"version": 1, "controls": list(controls)}


class FormatTest(unittest.TestCase):
    def test_presets_are_valid_and_reach_like_the_ready_layouts(self):
        for name in touch.LAYOUTS[1:]:
            controls = pw.validate_touch_layout(layout(*touch.preset_controls(name)))["controls"]
            self.assertEqual(touch.reach(controls), touch.reach(name), name)

    def test_key_table_matches_the_page(self):
        names = re.search(r"var KEY_NAMES = \((.*?)\)\.split", pw.INDEX_TEMPLATE, re.S).group(1)
        names = "".join(re.findall(r'"(.*?)"', names)).split()
        self.assertEqual(list(pw.TOUCH_KEYS), [n + "KEY" for n in names])
        self.assertEqual([touch._CODES[k] for k in pw.TOUCH_KEYS], list(range(7, 7 + len(names))))

    def test_unknown_fields_dropped_and_sticks_first(self):
        stick = {"type": "stick", "side": "left", "pos": [2, 2], "axes": [0, 1], "junk": 1}
        out = pw.validate_touch_layout(layout(dict(BUTTON, onclick="x"), stick))["controls"]
        self.assertEqual([c["type"] for c in out], ["stick", "button"])
        self.assertNotIn("junk", out[0])
        self.assertNotIn("onclick", out[1])

    def test_rejects_bad_files(self):
        stick = {"type": "stick", "side": "left", "pos": [2, 2], "axes": [0, 1]}
        bad = [
            [], {"version": True, "controls": [BUTTON]}, {"version": 2, "controls": [BUTTON]}, layout(),
            layout(*[BUTTON] * 25), layout("x"), layout(dict(BUTTON, type="switch")),
            layout(dict(BUTTON, pos=[float("nan"), 1])), layout(dict(BUTTON, pos=[1, 99])),
            layout(dict(BUTTON, anchor="middle")), layout(dict(BUTTON, bit=15)), layout(dict(BUTTON, bit=True)),
            layout(dict(BUTTON, key="SPACEKEY")), layout(dict(BUTTON, label="abcde")), layout(dict(BUTTON, size="x")),
            layout(stick, stick), layout(dict(stick, axes=[1, 0])), layout(dict(stick, look=1)),
            layout({"type": "dpad", "anchor": "bl", "pos": [1, 1], "keys": ["WKEY"]}),
        ]
        for data in bad:
            with self.assertRaises(ValueError, msg=repr(data)):
                pw.validate_touch_layout(data)
        for raw in (b"{", b"\xff\xfe", b"[" * 200000, b" " * (pw.TOUCH_FILE_LIMIT + 1)):
            with self.assertRaises(ValueError):
                pw.parse_touch_layout(raw)

    def test_check_touch_uses_the_custom_list(self):
        sensors = [("S", "o", "up", "KEYBOARD", {"key": "W"})]
        found = touch.check_touch([BUTTON], sensors, {})
        self.assertEqual([f.rule_id for f in found], ["WEB-INPUT-001"])
        self.assertEqual(touch.check_touch([dict(BUTTON, bit=0, key="WKEY")], sensors, {}), [])


class PackageTest(unittest.TestCase):
    setUp = PackageWebTests.setUp
    tearDown = PackageWebTests.tearDown
    run_packager = PackageWebTests.run_packager
    page = PackageWebTests.page

    def test_custom_file_goes_into_page_and_manifest(self):
        path = self.dir / "touch_layout.json"
        path.write_text(json.dumps(layout(dict(BUTTON, label="</sc"))), encoding="utf-8")
        result = self.run_packager("--touch-file", str(path))
        self.assertEqual(result.returncode, 0, result.stderr)
        page = self.page()
        line = next(x for x in page.splitlines() if x.strip().startswith("var TOUCH = "))
        self.assertNotIn("</", line)
        value = json.loads(line.strip()[len("var TOUCH = "):-1])
        self.assertEqual(value["layout"][0]["label"], "</sc")
        manifest = json.loads((self.dir / "out" / "pkg" / "manifest.json").read_text(encoding="utf-8"))
        self.assertEqual(manifest["touch_controls"]["layout"], "custom")
        self.assertEqual(manifest["touch_controls"]["controls"], value["layout"])
        self.assertNotIn("__touch", page)  # o editor nao vai para o jogo

    def test_missing_or_invalid_file_stops(self):
        path = self.dir / "touch_layout.json"
        self.assertNotEqual(self.run_packager("--touch-file", str(path)).returncode, 0)
        path.write_text("{}", encoding="utf-8")
        result = self.run_packager("--touch-file", str(path))
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("version", result.stderr)
        self.assertFalse((self.dir / "out" / "pkg").exists())


class EditorServerTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.saved = []

        def save(raw):
            pw.parse_touch_layout(raw)
            self.saved.append(raw)

        url = local_server.start_editor(self.tmp.name, lambda token: token.encode(), save, "k")
        self.base, self.token = url.split("/__touch_editor?t=")
        self.base = self.base.replace("127.0.0.1", "localhost")

    def tearDown(self):
        local_server.stop_editor()
        local_server.stop()
        self.tmp.cleanup()

    def request(self, path, data=None, **headers):
        try:
            req = urllib.request.Request(self.base + path, data=data, headers=headers)
            with urllib.request.urlopen(req, timeout=5) as r:
                return r.status, r.read()
        except urllib.error.HTTPError as exc:
            return exc.code, b""

    def post(self, body=None, drop=None, **override):
        headers = {"Origin": self.base, "X-Touch-Token": self.token, "Content-Type": "application/json"}
        headers.update(override)
        headers.pop(drop, None)
        return self.request("/__touch_layout", body or json.dumps(layout(BUTTON)).encode(), **headers)[0]

    def test_page_needs_token_and_local_host(self):
        self.assertEqual(self.request("/__touch_editor?t=" + self.token), (200, self.token.encode()))
        self.assertEqual(self.request("/__touch_editor")[0], 403)
        self.assertEqual(self.request("/__touch_editor?t=x")[0], 403)
        self.assertEqual(self.request("/__touch_editor?t=" + self.token, Host="evil.example")[0], 403)

    def test_preview_origin_cannot_use_the_editor(self):
        self.base = self.base.replace("localhost", "127.0.0.1")
        self.assertEqual(self.request("/__touch_editor?t=" + self.token)[0], 403)
        self.assertEqual(self.post(), 403)
        self.assertEqual(self.saved, [])

    def test_save_is_guarded(self):
        self.assertEqual(self.post(), 200)
        self.assertEqual(len(self.saved), 1)
        self.assertEqual(self.post(Origin="http://evil.example"), 403)
        self.assertEqual(self.post(drop="Origin"), 403)
        self.assertEqual(self.post(Host="evil.example", Origin="http://evil.example"), 403)
        self.assertEqual(self.post(**{"X-Touch-Token": "x"}), 403)
        self.assertEqual(self.post(**{"Content-Type": "text/plain"}), 403)
        self.assertEqual(self.post(b"{}"), 400)
        self.assertEqual(self.post(b" " * (local_server.SAVE_LIMIT + 1)), 413)
        self.assertEqual(len(self.saved), 1)

    def test_game_and_lan_servers_cannot_save(self):
        for lan in (False, True):
            url = local_server.start(self.tmp.name, lan=lan).replace("localhost", "127.0.0.1")
            self.base = url.rstrip("/")
            self.assertEqual(self.post(), 501)
            self.assertEqual(self.request("/__touch_editor?t=" + self.token)[0], 404)
        self.assertEqual(self.saved, [])


if __name__ == "__main__":
    unittest.main()
