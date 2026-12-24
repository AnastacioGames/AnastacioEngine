"""Roda dentro do editor (-b --python): confere que o painel Web e a janela Export to Web desenham tudo o
que está em range_web/export_catalog.py.  Chamado por test_export_catalog.py.

Imprime "EXPORT_UI OK" ou uma linha "EXPORT_UI ..." por problema.
"""
import traceback
import types

import bpy

PASTA_PRINTS = None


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
    import range_export_web as janela
    import range_tutorials_janela as rj
    from bl_ui import properties_web as pw
    from range_web import export_catalog as catalog
    from range_web import local_server, results

    problems = []
    rna = {p.identifier for p in bpy.context.scene.range_web.bl_rna.properties} - {"rna_type", "name"}
    listed = set(catalog.PROPERTIES) | set(catalog.HIDDEN_PROPERTIES)
    if rna != listed:
        problems.append("properties missing from catalog %s / unknown %s" % (sorted(rna - listed),
                                                                            sorted(listed - rna)))
    registered = {n for n in dir(bpy.ops.scene) if n.startswith("range_web_")}
    if registered != set(catalog.ACTIONS):
        problems.append("operators and catalog differ: %s" % sorted(registered ^ set(catalog.ACTIONS)))

    # Estado em que os botões condicionais (Locate, Stop server) aparecem.
    report = results.Report()
    report.findings = [types.SimpleNamespace(severity='ERROR', rule_id="X", message="m", fix="",
                                             location={"scene": bpy.context.scene.name})]
    report.summary = lambda: "summary"
    pw._last_report = report
    local_server.url = lambda: "http://127.0.0.1:1/"
    local_server.is_lan = lambda: True
    local_server.lan_urls = lambda: ["http://10.0.0.1:1/"]
    local_server.lan_client_count = lambda: 0
    pw._serve_blocked_reason = pw._preflight_blocked_reason = lambda context: None
    janela._bloqueio_export = lambda: None

    # Painel
    props, ops = set(), set()
    for name, label, icon in pw.SCENE_PT_range_web.SECTIONS:
        getattr(pw.SCENE_PT_range_web, "_sec_" + name)(Layout(props, ops), bpy.context, bpy.context.scene.range_web)
    for name in sorted(set(catalog.PROPERTIES) - props):
        problems.append("panel does not draw property " + name)
    for name in sorted(n for n in catalog.ACTIONS if "scene." + n not in ops):
        problems.append("panel does not draw operator " + name)
    pw.SCENE_PT_range_web_main.draw(types.SimpleNamespace(layout=Layout(props, ops)), bpy.context)
    if "wm.export_to_web" not in ops:
        problems.append("panel does not open the window")

    # Janela: mesmas funções de desenho, sem OpenGL.
    for name in ("_ret", "_moldura", "_txt", "_icone_x", "_imagem", "_icone_cubo", "_icone_play", "_recortar"):
        setattr(rj, name, lambda *a, **kw: None)
    janela._gl_poligono = janela._gl_linhas = lambda *a, **kw: None
    rj._largura = lambda text, size: len(text) * size * 0.55
    rj._cortar = lambda text, width, size: text
    janela.rd._visto = lambda *a: None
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
        for name, where in sorted(catalog.PROPERTIES.items()):
            if where == step and name not in drawn.get("prop", ()):
                problems.append("window step %s does not draw property %s" % (step, name))
        for name, where in sorted(catalog.ACTIONS.items()):
            if where == step and name not in drawn.get("op", ()):
                problems.append("window step %s does not draw operator %s" % (step, name))
    # Tela dos erros do pré-voo: mostra o problema com o log e leva de volta ao teste.
    drawn_text = []
    rj._txt = lambda x, y, text, *a, **kw: drawn_text.append(text)
    finding = results.Finding("WEB-GFX-002", 'ERROR', 'CONFIRMED', "broken", fix="line one\n" + "log " * 2000,
                              location={"origin": "preflight"})
    report = results.Report()
    report.findings = [finding, results.Finding("WEB-PY-009", 'ERROR', 'CONFIRMED', "boom",
                                                location={"origin": "preflight"})]
    pw._last_report = report
    janela.estado.clear()
    janela.estado.update(passo="test", achados=0)
    tela = janela.rd._Tela()
    tela.e = 1.0  # em -b a escala da interface pode ser 0
    janela.TELAS["preflight"](tela, 48.0, 90.0, 812.0, 400.0, 0.0, 0.0, 860.0, 68.0)
    actions = {action for rect, action, value in tela.alvos}
    if not {"achados", "copiar_previo", "op", "tela"} <= actions:
        problems.append("preflight screen misses actions: %s" % sorted(actions))
    if "WEB-GFX-002 broken" not in drawn_text or "line one" not in drawn_text or len(drawn_text) > 40:
        problems.append("preflight screen text: %r" % drawn_text[:12])
    if "line one" not in janela._texto_previo() or "WEB-PY-009  boom" not in janela._texto_previo():
        problems.append("preflight log copy is incomplete")

    for name in sorted(set(catalog.PROPERTIES.values()) | set(catalog.ACTIONS.values())):
        if name not in catalog.STEPS:
            problems.append("unknown step " + name)

    for line in problems or ["OK"]:
        print("EXPORT_UI " + line)


try:
    main()
except Exception:
    print("EXPORT_UI exception\n" + traceback.format_exc())
