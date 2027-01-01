"""Aviso de arquivo pesado: recomenda desligar o Undo global e o Auto Save.

No Blender 2.79 quase toda ação grava o arquivo inteiro para o undo, e o auto save grava o
arquivo no disco a cada poucos minutos; em arquivos grandes o editor trava. Usa o mesmo
cartão do aviso de arquivo antigo. O que for desligado volta ao abrir outro arquivo.
"""
import os

import bpy
from bpy.app.handlers import persistent
from bpy.app.translations import pgettext_tip as tip_

LIMITE_BYTES = 300 * 1024 * 1024
LIMITE_OBJETOS = 10000

_originais = {}  # (grupo, atributo) -> valor de antes


def _preferencias():
    p = bpy.context.user_preferences
    return {"edit": p.edit, "filepaths": p.filepaths}


def _restaurar():
    prefs = _preferencias()
    for (grupo, attr), valor in _originais.items():
        setattr(prefs[grupo], attr, valor)
    _originais.clear()


def _desligar(opcoes):
    prefs = _preferencias()
    for grupo, attr in opcoes:
        _originais[(grupo, attr)] = getattr(prefs[grupo], attr)
        setattr(prefs[grupo], attr, False)


def _tamanho():
    try:
        return os.path.getsize(bpy.data.filepath)
    except OSError:
        return 0


def _mostrar():
    prefs = _preferencias()
    itens, opcoes = [], []
    if prefs["edit"].use_global_undo:
        itens.append((tip_("Turn off Global Undo"),
                      tip_("Almost every action copies the whole file. Edit Mode undo keeps working.")))
        opcoes.append(("edit", "use_global_undo"))
    if prefs["filepaths"].use_auto_save_temporary_files:
        itens.append((tip_("Turn off Auto Save"),
                      tip_("It writes the whole file to disk every %d minute(s).")
                      % prefs["filepaths"].auto_save_time))
        opcoes.append(("filepaths", "use_auto_save_temporary_files"))
    if not opcoes:
        return
    import anastacio_card_legado
    anastacio_card_legado.abrir(
        {"titulo": "This file is heavy",
         "subtitulo": tip_("%d MB, %d objects") % (_tamanho() // (1024 * 1024), len(bpy.data.objects)),
         "rodape": "Save often. These return with another file, unless you Save User Settings.",
         "botao_ok": "Turn off now", "botao_manter": "Keep as it is",
         "origem": "", "mais_novo": False, "compat": [], "itens": itens, "notas": 0},
        lambda: _desligar(opcoes))


def _outro_cartao_pendente():
    import anastacio_card_legado
    if anastacio_card_legado.janela:
        return True
    return any(h.__name__ == "_notify_legacy" for h in bpy.app.handlers.scene_update_post)


@persistent
def _avisar(*args):
    """scene_update_post: espera haver janela e o aviso de arquivo antigo ser fechado."""
    if not bpy.context.window_manager.windows or bpy.context.window is None or _outro_cartao_pendente():
        return
    bpy.app.handlers.scene_update_post.remove(_avisar)
    try:
        _mostrar()
    except Exception as ex:
        print("Aviso de arquivo pesado:", ex)


@persistent
def _load_post(*args):
    if _avisar in bpy.app.handlers.scene_update_post:
        bpy.app.handlers.scene_update_post.remove(_avisar)
    if bpy.app.background:
        return
    _restaurar()
    import anastacio_card_legado
    anastacio_card_legado._fechar()  # um cartão deixado aberto pelo arquivo anterior travaria o aviso
    if _tamanho() >= LIMITE_BYTES or len(bpy.data.objects) >= LIMITE_OBJETOS:
        bpy.app.handlers.scene_update_post.append(_avisar)


def register():
    if _load_post not in bpy.app.handlers.load_post:
        bpy.app.handlers.load_post.append(_load_post)


def unregister():
    for lista, fn in ((bpy.app.handlers.load_post, _load_post),
                      (bpy.app.handlers.scene_update_post, _avisar)):
        if fn in lista:
            lista.remove(fn)
    _restaurar()
