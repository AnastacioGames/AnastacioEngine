"""Testes do servidor local do botao 'Abrir no navegador'. Sem bpy, sem navegador."""

import json
import os
import socket
import sys
import tempfile
import threading
import time
import unittest
import urllib.error
import urllib.request

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "source", "release", "scripts", "modules"))

from range_web import local_server  # noqa: E402


def make_package(tmp):
    for name, data in (("index.html", b"<html>ok</html>"), ("a.wasm", b"\0asm"), ("manifest.json", b"{}")):
        with open(os.path.join(tmp, name), "wb") as f:
            f.write(data)


class LocalServerTest(unittest.TestCase):
    def tearDown(self):
        local_server.stop()

    def test_serves_with_wasm_mime_and_no_cache(self):
        with tempfile.TemporaryDirectory() as tmp:
            make_package(tmp)
            url = local_server.start(tmp)
            self.assertRegex(url, r"^http://localhost:\d+/$")
            with urllib.request.urlopen(url) as r:
                self.assertEqual(r.status, 200)
                self.assertEqual(r.headers["Cache-Control"], "no-store")
            with urllib.request.urlopen(url + "a.wasm") as r:
                self.assertEqual(r.headers["Content-Type"], "application/wasm")

    def test_same_dir_reuses_and_stop_frees(self):
        with tempfile.TemporaryDirectory() as tmp:
            make_package(tmp)
            self.assertEqual(local_server.start(tmp), local_server.start(tmp))
            self.assertTrue(local_server.stop())
            self.assertIsNone(local_server.url())
            self.assertFalse(local_server.stop())

    def _status(self, url, method="GET"):
        try:
            with urllib.request.urlopen(urllib.request.Request(url.replace("localhost", "127.0.0.1"), method=method), timeout=5) as r:
                return r.status
        except urllib.error.HTTPError as exc:
            return exc.code

    def test_lan_serves_only_package_files(self):
        with tempfile.TemporaryDirectory() as tmp:
            make_package(tmp)
            os.mkdir(os.path.join(tmp, "game"))
            os.mkdir(os.path.join(tmp, "reports"))
            for name in ("serve.py", "HOSTING.md", "extra.txt", "game/j.range", "reports/r.txt"):
                with open(os.path.join(tmp, name), "wb") as f:
                    f.write(b"x")
            listed = ["index.html", "a.wasm", "serve.py", "HOSTING.md", "game/j.range", "../fora"]
            with open(os.path.join(tmp, "manifest.json"), "w") as f:
                json.dump({"files": {n: {} for n in listed}}, f)
            url = local_server.start(tmp, lan=True)
            self.assertTrue(local_server.is_lan())
            for name in ("", "?v=1", "a.wasm", "game/j.range?v=1", "manifest.json"):
                self.assertEqual(self._status(url + name), 200, name)
                self.assertEqual(self._status(url + name, "HEAD"), 200, name)
            for name in ("serve.py", "HOSTING.md", "extra.txt", "reports/r.txt", "game", "game/", "../fora",
                         "%2e%2e/fora", "game%5cj.range", "SERVE.PY"):
                self.assertEqual(self._status(url + name), 404, name)
            self.assertEqual(self._status(url, "POST"), 501)
            with urllib.request.urlopen(url + "a.wasm") as r:
                self.assertEqual(r.headers["Content-Type"], "application/wasm")
            # Manifesto ilegivel nega tudo.
            with open(os.path.join(tmp, "manifest.json"), "w") as f:
                f.write("quebrado")
            self.assertEqual(self._status(url), 404)

    def test_lan_reuse_and_busy_port(self):
        with tempfile.TemporaryDirectory() as tmp:
            make_package(tmp)
            busy = socket.socket()
            try:
                try:
                    busy.bind(("0.0.0.0", local_server.LAN_PORT))
                    busy.listen(1)
                except OSError:
                    pass  # ja ocupada por outro programa: serve do mesmo jeito para o teste
                url = local_server.start(tmp, lan=True)
                self.assertNotEqual(url, "http://localhost:%d/" % local_server.LAN_PORT)
                self.assertEqual(local_server.start(tmp), url)  # "Abrir no navegador" nao derruba a LAN
                self.assertTrue(local_server.is_lan())
            finally:
                busy.close()
            local_server.stop()
            local_server.start(tmp)
            self.assertFalse(local_server.is_lan())
            self.assertEqual(local_server.lan_urls(), [])
            local_server.start(tmp, lan=True)
            self.assertTrue(local_server.is_lan())

    def test_download_in_progress_does_not_block_folder_swap(self):
        sending, release = threading.Event(), threading.Event()
        original = local_server._Handler.copyfile

        def slow_copy(handler, source, output):  # envio parado, como um celular em Wi-Fi ruim
            sending.set()
            release.wait(30)
            original(handler, source, output)

        with tempfile.TemporaryDirectory() as tmp:
            pkg = os.path.join(tmp, "web")
            os.mkdir(pkg)
            make_package(pkg)
            url = local_server.start(pkg).replace("localhost", "127.0.0.1")
            local_server._Handler.copyfile = slow_copy
            try:
                download = threading.Thread(target=self._status, args=(url + "a.wasm",))
                download.start()
                self.assertTrue(sending.wait(5))
                with local_server.paused():
                    os.rename(pkg, pkg + ".old")
                    os.rename(pkg + ".old", pkg)
                    self.assertEqual(self._status(url), 503)
            finally:
                release.set()
                local_server._Handler.copyfile = original
                download.join(10)
            self.assertEqual(self._status(url), 200)

    def test_package_problem(self):
        with tempfile.TemporaryDirectory() as tmp:
            self.assertIn("Export Web", local_server.package_problem(tmp))
            make_package(tmp)
            self.assertIsNone(local_server.package_problem(tmp))
            src = os.path.join(tmp, "jogo.range")
            open(src, "w").close()
            future = time.time() + 100
            os.utime(src, (future, future))
            self.assertIn("older than", local_server.package_problem(tmp, src))


if __name__ == "__main__":
    unittest.main()
