"""Teste da exportacao de video (8 e 10 bits, com e sem grao de filme), sem depender de nenhum projeto.

Uso (com o motor em modo de lote):
    AnastacioEngine -b -P tools/test_export_video.py -- [pasta_de_saida]
No Linux: tools/test_export_video_linux.sh

Monta uma cena de 30 quadros (tira de cor e tira de texto), exporta pelo operador `sequencer.export_video`
em cada modo e confere o arquivo: existe, tem 30 quadros, o formato de pixel certo (yuv420p ou yuv420p10le),
o arquivo temporario do grao foi apagado e a cena e os sons do projeto ficaram como estavam.
Sai com codigo 1 se algo falhar. `ffprobe` e usado se existir; sem ele, so confere que o arquivo foi criado.
"""

import os
import shutil
import subprocess
import sys
import tempfile

import bpy

FRAMES = 30
WIDTH, HEIGHT = 320, 180

results = []


def check(name, ok, detail=""):
    results.append((name, bool(ok), detail))
    print("[TESTE] %s %s %s" % ("PASSOU" if ok else "FALHOU", name, detail))


def probe(path):
    """Devolve {pix_fmt, frames, codec} do video, ou None sem ffprobe."""
    exe = shutil.which("ffprobe")
    if not exe:
        return None
    out = subprocess.run(
        [exe, "-v", "error", "-select_streams", "v:0", "-count_frames",
         "-show_entries", "stream=codec_name,pix_fmt,nb_read_frames", "-of", "default=nw=1", path],
        stdout=subprocess.PIPE, universal_newlines=True).stdout
    info = dict(line.split("=", 1) for line in out.split() if "=" in line)
    return {"codec": info.get("codec_name"), "pix_fmt": info.get("pix_fmt"), "frames": int(info.get("nb_read_frames", 0))}


def build_scene():
    scene = bpy.context.scene
    scene.render.resolution_x, scene.render.resolution_y = WIDTH, HEIGHT
    scene.render.resolution_percentage = 100
    scene.render.fps = 30
    scene.frame_start, scene.frame_end = 1, FRAMES
    ed = scene.sequence_editor_create()
    color = ed.sequences.new_effect("fundo", 'COLOR', 1, 1, FRAMES + 1)
    color.color = (0.02, 0.03, 0.05)  # cena escura, onde as faixas de 8 bits aparecem
    return scene


def run_case(scene, folder, name, quality, grain):
    path = os.path.join(folder, name + ".mp4")
    temp = os.path.join(folder, name + ".age_tmp.mp4")
    scenes, sounds = len(bpy.data.scenes), len(bpy.data.sounds)
    try:
        bpy.ops.sequencer.export_video(filepath=path, quality=quality, film_grain=grain, percentage=100)
    except Exception as exc:  # o operador falhou: registra e segue para os outros casos
        check(name + ": exportou", False, repr(exc))
        return
    check(name + ": arquivo criado", os.path.isfile(path) and os.path.getsize(path) > 0)
    check(name + ": temporario apagado", not os.path.exists(temp))
    check(name + ": cenas e sons como antes", (len(bpy.data.scenes), len(bpy.data.sounds)) == (scenes, sounds),
          "cenas %d->%d sons %d->%d" % (scenes, len(bpy.data.scenes), sounds, len(bpy.data.sounds)))
    info = probe(path) if os.path.isfile(path) else None
    if info is not None:
        want = "yuv420p10le" if quality == 'HIGH' else "yuv420p"
        check(name + ": codec h264", info["codec"] == "h264", str(info["codec"]))
        check(name + ": formato de pixel " + want, info["pix_fmt"] == want, str(info["pix_fmt"]))
        check(name + ": %d quadros" % FRAMES, info["frames"] == FRAMES, str(info["frames"]))


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    folder = args[0] if args else tempfile.mkdtemp(prefix="age_export_test_")
    os.makedirs(folder, exist_ok=True)
    print("[TESTE] pasta de saida:", folder)
    print("[TESTE] ffmpeg do motor:", getattr(bpy.app, "ffmpeg", None) and bpy.app.ffmpeg.supported)
    if not shutil.which("ffprobe"):
        print("[TESTE] aviso: ffprobe nao encontrado; so confere que os arquivos foram criados")

    scene = build_scene()
    for name, quality, grain in (("8bit", 'STANDARD', False), ("10bit", 'HIGH', False), ("8bit_grao", 'STANDARD', True),
                                 ("10bit_grao", 'HIGH', True)):
        run_case(scene, folder, name, quality, grain)

    failed = [r for r in results if not r[1]]
    print("[TESTE] %d verificacoes, %d falharam" % (len(results), len(failed)))
    for name, _ok, detail in failed:
        print("[TESTE]   FALHOU: %s %s" % (name, detail))
    sys.stdout.flush()
    os._exit(1 if failed else 0)


main()
