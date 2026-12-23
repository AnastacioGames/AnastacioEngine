"""Cenas iniciais dos tutoriais de edicao de video (inicio.range).

    AnastacioEngine --factory-startup --python tools/tutoriais/criar_inicio_video.py -- video_comecar

Uma cena por execucao (video_comecar ou video_cortar).
Precisa de janela (em Linux sem tela: xvfb-run -a ...).  Monta a tela Video Editing com File Browser,
previa, Video Properties e linha do tempo.  A cena e salva ao lado de uma copia de video_midia, para os
strips guardarem caminhos "//video_midia/...": o tutorial repete essa disposicao ao abrir a copia.
"""
import os
import shutil
import sys
import tempfile
import traceback

import bpy

RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
PASTA = os.path.join(RAIZ, "source", "release", "scripts", "tutoriais")
CLIPES = ("clip_1_sea.mp4", "clip_2_city.mp4", "clip_3_balloon.mp4")


def _ctx(area):
    janela = bpy.context.window_manager.windows[0]
    return {"window": janela, "screen": janela.screen, "area": area,
            "region": next(r for r in area.regions if r.type == 'WINDOW')}


def _dividir(area, direcao, fator):
    """Divide a area e devolve (esquerda ou baixo, direita ou cima)."""
    tela = bpy.context.window_manager.windows[0].screen
    antes = {a.as_pointer() for a in tela.areas}
    bpy.ops.screen.area_split(_ctx(area), direction=direcao, factor=fator)
    nova = next(a for a in tela.areas if a.as_pointer() not in antes)
    return sorted((area, nova), key=(lambda a: a.x) if direcao == 'VERTICAL' else (lambda a: a.y))


def _juntar(fica, sai):
    """A area `fica` engole a vizinha `sai`."""
    bpy.ops.screen.area_join(_ctx(fica), min_x=fica.x + fica.width // 2, min_y=fica.y + fica.height // 2,
                             max_x=sai.x + sai.width // 2, max_y=sai.y + sai.height // 2)


def montar():
    """Parte da tela Game Dev (logica embaixo, 3D e Outliner em cima, Properties e Timeline a direita)."""
    tela = bpy.context.window_manager.windows[0].screen
    tela.name = "Video Editing"
    area = {a.type: a for a in tela.areas}
    _juntar(area['VIEW_3D'], area['OUTLINER'])
    area = {a.type: a for a in tela.areas}
    _juntar(area['PROPERTIES'], area['TIMELINE'])
    area = {a.type: a for a in tela.areas}
    arquivos, previa = _dividir(area['VIEW_3D'], 'VERTICAL', 0.36)
    arquivos.type = 'FILE_BROWSER'
    previa.type = 'SEQUENCE_EDITOR'
    previa.spaces.active.view_type = 'PREVIEW'
    linha = area['LOGIC_EDITOR']
    linha.type = 'SEQUENCE_EDITOR'
    linha.spaces.active.view_type = 'SEQUENCER'
    return tela


def preparar(nome):
    cena = bpy.context.scene
    for objeto in list(cena.objects):
        bpy.data.objects.remove(objeto, do_unlink=True)
    cena.render.resolution_x, cena.render.resolution_y = 1280, 720
    cena.render.resolution_percentage = 100
    cena.render.fps, cena.render.fps_base = 30, 1.0
    cena.frame_start, cena.frame_end, cena.frame_current = 1, 360, 1

    pasta = tempfile.mkdtemp()
    shutil.copytree(os.path.join(PASTA, "video_midia"), os.path.join(pasta, "video_midia"))
    saida = os.path.join(pasta, "inicio.range")
    bpy.ops.wm.save_as_mainfile(filepath=saida)

    ed = cena.sequence_editor_create()
    if nome != "video_comecar":
        cena.render.resolution_x, cena.render.resolution_y = 1920, 1080
        quadro = 1
        for clipe in CLIPES:
            # new_movie nao abre "//": cria com o caminho inteiro e depois deixa relativo
            strip = ed.sequences.new_movie(clipe, os.path.join(pasta, "video_midia", clipe), 2, quadro)
            strip.filepath = "//video_midia/" + clipe
            strip.blend_type = 'ALPHA_OVER'
            strip.select = False
            quadro = strip.frame_final_end
        ed.active_strip = None
    return saida


def vistas(tela):
    for area in tela.areas:
        espaco = area.spaces.active
        if area.type == 'PROPERTIES':
            espaco.use_video_editor = True
        elif area.type == 'FILE_BROWSER' and espaco.params:
            bpy.ops.sequencer.media_filter(_ctx(area), kind='ALL')
        elif area.type == 'SEQUENCE_EDITOR' and espaco.view_type == 'SEQUENCER':
            bpy.ops.sequencer.view_all(_ctx(area))


def principal(nomes):
    for nome in nomes:
        tela = montar()
        saida = preparar(nome)
        bpy.ops.wm.redraw_timer(type='DRAW_WIN_SWAP', iterations=2)
        vistas(tela)
        bpy.ops.wm.redraw_timer(type='DRAW_WIN_SWAP', iterations=2)
        bpy.ops.wm.save_as_mainfile(filepath=saida)
        shutil.copyfile(saida, os.path.join(PASTA, nome, "inicio.range"))
        print("ok:", nome, [(a.type, a.x, a.y, a.width, a.height) for a in tela.areas])


try:
    principal(sys.argv[sys.argv.index("--") + 1:] or ["video_comecar"])
except Exception:
    traceback.print_exc()
    os._exit(1)
os._exit(0)
