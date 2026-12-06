"""Roda dentro do editor (-b --python): confere que o painel Android e a janela Export to Android desenham tudo
o que está em range_web/android_catalog.py.  Chamado por test_android_catalog.py.

Imprime "ANDROID_UI OK" ou uma linha "ANDROID_UI ..." por problema.
"""
import traceback
import types

import bpy


class Layout:
    """UILayout falso: anota o que o draw() pede."""

    def __init__(self, props, ops):
        self.props, self.ops = props, ops

    def prop(self, data, name, **kw):
        self.props.add(name)

    def operator(self, idname, **kw):
        self.ops.add(idname)
        return types.SimpleNamespace()

    def box(self, *a, **kw):
        return self

    row = column = box

    def label(self, *a, **kw):
        pass


def main():
    import range_export_android as janela
    import range_tutorials_janela as rj
    from bl_ui import properties_android as pa
    from range_web import android_catalog as catalog

    problems = []
    settings = bpy.context.scene.range_android
    rna = {p.identifier for p in settings.bl_rna.properties} - {"rna_type", "name"}
    if rna != set(catalog.PROPERTIES):
        problems.append("properties missing from catalog %s / unknown %s" % (
            sorted(rna - set(catalog.PROPERTIES)), sorted(set(catalog.PROPERTIES) - rna)))
    registered = {n for n in dir(bpy.ops.scene) if n.startswith("range_android_")}
    if registered != set(catalog.ACTIONS):
        problems.append("operators and catalog differ: %s" % sorted(registered ^ set(catalog.ACTIONS)))

    # Estado em que os botões condicionais aparecem (release mostra a assinatura; APK gerado libera instalar).
    settings.build_type = 'RELEASE'
    pa._last_build = lambda context: ("x.apk", "com.test.app")
    janela._bloqueio = lambda: None
    everything = set(catalog.PROPERTIES) | set(catalog.EXTERNAL_PROPERTIES)

    # Painel
    props, ops = set(), set()
    for name, label, icon in pa.SCENE_PT_range_android.SECTIONS:
        getattr(pa.SCENE_PT_range_android, "_sec_" + name)(Layout(props, ops), bpy.context, settings)
    for name in sorted(everything - props):
        problems.append("panel does not draw property " + name)
    for name in sorted(n for n in catalog.ACTIONS if "scene." + n not in ops):
        problems.append("panel does not draw operator " + name)
    pa.SCENE_PT_range_android_main.draw(types.SimpleNamespace(layout=Layout(props, ops)), bpy.context)
    if "wm.export_to_android" not in ops:
        problems.append("panel does not open the window")

    # Janela: mesmas funções de desenho, sem OpenGL.
    for name in ("_ret", "_moldura", "_txt", "_icone_x", "_imagem", "_icone_cubo", "_icone_play", "_recortar"):
        setattr(rj, name, lambda *a, **kw: None)
    janela.rw._gl_poligono = janela.rw._gl_linhas = lambda *a, **kw: None
    rj._largura = lambda text, size: len(text) * size * 0.55
    rj._cortar = lambda text, width, size: text
    janela.rd._visto = lambda *a: None
    wanted = {**catalog.PROPERTIES, **catalog.EXTERNAL_PROPERTIES}
    for step in catalog.STEPS:
        janela.estado.clear()
        janela.estado.update(passo=step)
        tela = janela.rd._Tela()
        janela.DESENHOS[step](tela, 40.0, 80.0, 820.0, 420.0)
        drawn = {}
        for rect, action, value in tela.alvos:
            if action in ("prop", "op"):
                drawn.setdefault(action, set()).add(value[0])
            elif action in ("foco", "escolher"):
                drawn.setdefault("prop", set()).add(value)
        for name, where in sorted(wanted.items()):
            if where == step and name not in drawn.get("prop", ()):
                problems.append("window step %s does not draw property %s" % (step, name))
        for name, where in sorted(catalog.ACTIONS.items()):
            if where == step and name not in drawn.get("op", ()):
                problems.append("window step %s does not draw operator %s" % (step, name))
    for name in sorted(set(wanted.values()) | set(catalog.ACTIONS.values())):
        if name not in catalog.STEPS:
            problems.append("unknown step " + name)

    for line in problems or ["OK"]:
        print("ANDROID_UI " + line)


try:
    main()
except Exception:
    print("ANDROID_UI exception\n" + traceback.format_exc())
