"""Painel Web e janela Export to Web mostram a mesma coisa (range_web/export_catalog.py).

Precisa do editor compilado (build/bin) com os scripts sincronizados; sem ele o teste é pulado.
"""
import os
import subprocess
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
EDITOR = os.environ.get("ANASTACIO_EDITOR") or os.path.join(
    ROOT, "build", "bin", "AnastacioEngine.exe" if os.name == "nt" else "AnastacioEngine")


SCRIPTS = ("startup/range_export_web.py", "startup/bl_ui/properties_web.py", "modules/range_web/export_catalog.py")


@unittest.skipUnless(os.path.isfile(EDITOR), "editor not built")
class ExportCatalogTest(unittest.TestCase):
    def test_panel_and_window_show_everything(self):
        scripts = os.path.join(os.path.dirname(EDITOR), "2.79", "scripts")
        for name in SCRIPTS:
            with open(os.path.join(ROOT, "source", "release", "scripts", name), "rb") as source, \
                    open(os.path.join(scripts, name), "rb") as built:
                self.assertEqual(source.read().replace(b"\r", b""), built.read().replace(b"\r", b""),
                                 "copy %s to %s first" % (name, scripts))
        result = subprocess.run([EDITOR, "-b", "--factory-startup", "--python",
                                 os.path.join(HERE, "check_export_ui.py")],
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True,
                                errors="replace", timeout=180)
        lines = [line for line in result.stdout.splitlines() if line.startswith("EXPORT_UI")]
        self.assertEqual(lines, ["EXPORT_UI OK"], result.stdout[-4000:])


if __name__ == "__main__":
    unittest.main()
