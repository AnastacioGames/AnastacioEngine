"""Builds the scenes of criar_cena_duas_saidas.py, captures game and editor (invisible) and
compares "both"/"both_rev" against "single". Images go to artifacts/testes/duas_saidas."""
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools/testes_engine"))
import controle
from PIL import Image, ImageChops

OUT = ROOT / "artifacts/testes/duas_saidas"
OUT.mkdir(parents=True, exist_ok=True)
VIEW = """
for area in bpy.context.window.screen.areas:
    if area.type == 'VIEW_3D':
        space = area.spaces.active
        space.viewport_shade = 'MATERIAL'
        space.show_only_render = True
        space.region_3d.view_perspective = 'CAMERA'
"""


def diff(a, b):
    d = ImageChops.difference(Image.open(a).convert("RGB"), Image.open(b).convert("RGB"))
    return sum(1 for p in d.getdata() if max(p) > 8)


for mode in ("classic", "pbr"):
    for variant in ("single", "both", "both_rev"):
        name = "%s_%s" % (mode, variant)
        scene = OUT / (name + ".range")
        subprocess.run([str(controle.EDITOR), "-b", "--factory-startup", "--python-exit-code", "1", "--python",
                        str(Path(__file__).with_name("criar_cena_duas_saidas.py")), "--", str(scene), mode, variant],
                       check=True, stdout=subprocess.DEVNULL)
        game = controle.abrir_jogo(scene)
        game.esperar(frames=60)
        game.tela(arquivo=str(OUT / (name + "_game.png")))
        game.fechar()
        controle.abrir(str(scene))
        editor = controle.Editor()
        print(editor.pedir("py", codigo=VIEW))
        time.sleep(3)
        print(editor.pedir("tela", arquivo=str(OUT / (name + "_editor.png")), editor="VIEW_3D"))
        try:
            editor.pedir("fechar")
        except (ConnectionError, OSError):
            pass
        time.sleep(2)
    for where in ("game", "editor"):
        for variant in ("both", "both_rev"):
            n = diff(OUT / ("%s_single_%s.png" % (mode, where)), OUT / ("%s_%s_%s.png" % (mode, variant, where)))
            print("DIFF", mode, variant, where, n)
