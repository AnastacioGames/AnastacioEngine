"""Export to Web: a janela passo a passo do export Web (mesmo visual do Export to Desktop).

    1 Jogo -> 2 Controles -> 3 Opções -> 4 Exportar -> 5 Testar

É só outro desenho do painel Web (bl_ui/properties_web.py): as mesmas propriedades de scene.range_web e
os mesmos operadores scene.range_web_*.  O que cada um mostra está em range_web/export_catalog.py.
Os textos seguem o idioma do editor (nomes das propriedades + range_web/translations_recent.py).

Cada área clicável é (retângulo, ação, valor); nas ações "prop" e "op" o valor começa com o nome da
propriedade ou do operador, e é por isso que o teste do catálogo sabe o que foi desenhado.
"""
import os

import bgl
import bpy
from bpy.app.translations import pgettext_iface as _
from bpy.props import StringProperty
from bpy.types import Operator

import range_export_desktop as rd
import range_tutorials as rt
import range_tutorials_janela as rj
from range_web import export_catalog as catalog

VERMELHO = (0.85, 0.33, 0.30)
PASSOS = {"game": "Game", "controls": "Controls", "options": "Options", "export": "Export", "test": "Test"}
CORES = ((232 / 255, 134 / 255, 42 / 255), (0.86, 0.24, 0.22), (0.80, 0.25, 0.55), (0.48, 0.34, 0.80),
         (0.18, 0.46, 0.86), (0.10, 0.60, 0.62), (0.22, 0.62, 0.30), (0.35, 0.38, 0.44))
TEXTOS_LIVRES = ("page_title", "runtime_id")  # editados na própria janela
ACHADOS_POR_PAGINA = 3

estado = {}  # vazio = fechada


def _pw():
    from bl_ui import properties_web
    return properties_web


def _web():
    return bpy.context.scene.range_web


def _nome(prop):
    return _(_web().bl_rna.properties[prop].name)


def _itens(prop):
    return [(item.identifier, _(item.name), _(item.description))
            for item in _web().bl_rna.properties[prop].enum_items]


# ---------------------------------------------------------------- peças

def _titulo(tela, x, y, texto):
    rj._txt(x, y - 18 * tela.e, texto, rj.TEXTO, 20)


def _rotulo(x, y, texto):
    rj._txt(x, y, texto, rj.TEXTO, 14)


def _nota(tela, x, y, texto, largura, cor=None, linhas=2):
    """Texto pequeno quebrado em linhas; devolve o y abaixo dele."""
    for linha in rd._linhas(texto, largura, 12, linhas) if texto else []:
        rj._txt(x, y, linha, cor or rj.TEXTO_3, 12)
        y -= 17 * tela.e
    return y


def _escolhas(tela, x0, y, x1, prop, itens, colunas, ativo=True):
    """Botões lado a lado, um por valor do enum; devolve o y abaixo."""
    e = tela.e
    atual = getattr(_web(), prop)
    vao = 8 * e
    largura = (x1 - x0 - vao * (colunas - 1)) / colunas
    for i, (valor, rotulo, _dica) in enumerate(itens):
        x = x0 + (i % colunas) * (largura + vao)
        topo = y - (i // colunas) * 38 * e
        r = (x, topo - 32 * e, x + largura, topo)
        ligado = valor == atual
        if ligado and ativo:
            rj._ret(*r, cor=rj.DOURADO, raio=7 * e)
            cor = rj.ESCURO
        else:
            rj._ret(*r, cor=rj.BORDA if ativo and tela.sobre(r) else rj.LATERAL, raio=7 * e)
            cor = rj.TEXTO if ativo else rj.TEXTO_3
        texto = rj._cortar(rotulo, largura - 12 * e, 13)
        rj._txt((r[0] + r[2] - rj._largura(texto, 13)) / 2, r[1] + 11 * e, texto, cor, 13)
        if ativo:
            tela.alvos.append((r, "prop", (prop, valor)))
    return y - ((len(itens) + colunas - 1) // colunas) * 38 * e


def _marcar(tela, x, y, prop):
    tela.caixa_marcar(x, y, _nome(prop), getattr(_web(), prop), "prop", (prop, not getattr(_web(), prop)))


def _campo(tela, x0, y, x1, prop, dica=""):
    """Campo de texto; devolve o y abaixo."""
    e = tela.e
    _rotulo(x0, y - 12 * e, _nome(prop))
    r = (x0, y - 50 * e, x1, y - 20 * e)
    foco = estado.get("foco") == prop
    rj._moldura(*r, cor=rj.DOURADO if foco else (rj.TEXTO_3 if tela.sobre(r) else rj.BORDA), raio=6 * e,
                espessura=(2 if foco else 1) * e)
    texto = getattr(_web(), prop)
    visivel = texto
    while visivel and rj._largura(visivel, 14) > x1 - x0 - 24 * e:
        visivel = visivel[1:]
    rj._txt(r[0] + 10 * e, r[1] + 10 * e, visivel or ("" if foco else dica), rj.TEXTO if visivel else rj.TEXTO_3, 14)
    if foco:
        corte = len(visivel) - (len(texto) - min(estado.get("cursor", 0), len(texto)))
        cx = r[0] + 10 * e + rj._largura(visivel[:max(0, corte)], 14)
        rj._ret(cx, r[1] + 7 * e, cx + max(1.0, 1.5 * e), r[3] - 7 * e, rj.TEXTO)
    tela.alvos.append((r, "foco", prop))
    return r[1] - 16 * e


def _caminho(tela, x0, y, x1, prop, vazio, tirar=False):
    """Linha com o caminho atual e os botões de escolher (e tirar)."""
    e = tela.e
    _rotulo(x0, y - 12 * e, _nome(prop))
    r = (x0, y - 50 * e, x1, y - 20 * e)
    valor = getattr(_web(), prop)
    botoes = 104 * e + (86 * e if tirar and valor else 0)
    rj._ret(r[0], r[1], r[2] - botoes - 8 * e, r[3], rj.PAINEL, raio=6 * e)
    rj._txt(r[0] + 10 * e, r[1] + 10 * e, rj._cortar(valor or vazio, r[2] - botoes - r[0] - 28 * e, 13),
            rj.TEXTO if valor else rj.TEXTO_3, 13)
    tela.botao((r[2] - botoes, r[1], r[2] - botoes + 104 * e, r[3]), _("Choose..."), "escolher", prop)
    if tirar and valor:
        tela.botao((r[2] - 78 * e, r[1], r[2], r[3]), _("Remove"), "prop", (prop, ""))
    return r[1] - 16 * e


def _op(tela, r, nome, rotulo, primario=False, ativo=True):
    tela.botao(r, rotulo, "op", (nome,), primario=primario, ativo=ativo)


# ---------------------------------------------------------------- passos

def _passo_game(tela, x0, y0, x1, y1):
    e = tela.e
    web = _web()
    meio = x0 + (x1 - x0) / 2
    _titulo(tela, x0, y1, _("What the player sees first"))
    topo = y1 - 40 * e

    # Esquerda: tela de carregamento.
    y = _campo(tela, x0, topo, meio - 20 * e, "page_title",
               os.path.splitext(os.path.basename(bpy.data.filepath))[0])
    y = _caminho(tela, x0, y, meio - 20 * e, "splash_image", _("Plain background"), tirar=True)
    _rotulo(x0, y - 12 * e, _nome("button_color"))
    atual = tuple(web.button_color)
    cores = list(CORES)
    if not any(max(abs(a - b) for a, b in zip(atual, cor)) < 0.01 for cor in cores):
        cores[-1] = atual  # cor escolhida no painel continua visível
    for i, cor in enumerate(cores):
        cx = x0 + i * 36 * e
        r = (cx, y - 48 * e, cx + 28 * e, y - 20 * e)
        if max(abs(a - b) for a, b in zip(atual, cor)) < 0.01:
            rj._ret(r[0] - 3 * e, r[1] - 3 * e, r[2] + 3 * e, r[3] + 3 * e, rj.TEXTO, raio=9 * e)
        rj._ret(*r, cor=cor, raio=7 * e)
        tela.alvos.append((r, "prop", ("button_color", cor)))

    # Direita: o que entra no pacote e onde sai.
    y = _caminho(tela, meio + 20 * e, topo, x1, "output_directory", "//web/")
    _rotulo(meio + 20 * e, y - 12 * e, _nome("entry_scene"))
    cenas = [""] + [cena.name for cena in bpy.data.scenes]
    indice = cenas.index(web.entry_scene) if web.entry_scene in cenas else 0
    r = (meio + 20 * e, y - 50 * e, x1, y - 20 * e)
    rj._ret(*r, cor=rj.PAINEL, raio=6 * e)
    texto = rj._cortar(web.entry_scene or _("Current scene"), r[2] - r[0] - 100 * e, 13)
    rj._txt((r[0] + r[2] - rj._largura(texto, 13)) / 2, r[1] + 10 * e, texto, rj.TEXTO, 13)
    tela.botao((r[0], r[1], r[0] + 36 * e, r[3]), "<", "prop", ("entry_scene", cenas[(indice - 1) % len(cenas)]))
    tela.botao((r[2] - 36 * e, r[1], r[2], r[3]), ">", "prop", ("entry_scene", cenas[(indice + 1) % len(cenas)]))


def _passo_controls(tela, x0, y0, x1, y1):
    e = tela.e
    web = _web()
    _titulo(tela, x0, y1, _("How is it played on a phone?"))
    itens = _itens("touch_layout")
    y = _escolhas(tela, x0, y1 - 36 * e, x1, "touch_layout", itens, 3)
    dica = next((d for v, _r, d in itens if v == web.touch_layout), "")
    y = _nota(tela, x0, y - 10 * e, dica, x1 - x0)

    meio = x0 + (x1 - x0) / 2
    y -= 6 * e
    _rotulo(x0, y - 12 * e, _nome("touch_stick"))
    _escolhas(tela, x0, y - 22 * e, meio - 20 * e, "touch_stick", _itens("touch_stick"), 2,
              ativo=web.touch_layout in catalog.STICK_LAYOUTS)
    _rotulo(meio + 20 * e, y - 12 * e, _nome("microphone"))
    _escolhas(tela, meio + 20 * e, y - 22 * e, x1, "microphone", _itens("microphone"), 3)
    y -= 70 * e
    _op(tela, (x0, y - 34 * e, meio - 20 * e, y), "range_web_touch_editor", _("Edit touch controls"))
    if web.microphone == 'AUTO':
        usado = _pw().scene_uses_microphone()
        rj._txt(meio + 20 * e, y - 14 * e,
                _("Used by this game: on") if usado else _("Not used by this game: off"), rj.TEXTO_3, 12)
    y -= 52 * e
    pw = _pw()
    caminho = pw.custom_touch_path()
    if web.touch_layout == 'CUSTOM' and (caminho is None or not os.path.isfile(caminho)):
        _nota(tela, x0, y, _("No custom controls yet: save the .range and click Edit touch controls."), x1 - x0,
              cor=VERMELHO)
    else:
        _nota(tela, x0, y, _("Shown only on touch screens; test on a PC with ?touch=1 in the address."), x1 - x0)


def _passo_options(tela, x0, y0, x1, y1):
    e = tela.e
    meio = x0 + (x1 - x0) / 2
    _titulo(tela, x0, y1, _("Package options"))
    y = y1 - 52 * e
    _marcar(tela, x0, y, "create_zip")
    _marcar(tela, meio, y, "auto_preflight")
    y -= 32 * e
    _marcar(tela, x0, y, "open_after_export")
    _marcar(tela, meio, y, "keep_debug_overlays")
    y -= 22 * e
    _rotulo(x0, y - 12 * e, _nome("texture_format"))
    itens = _itens("texture_format")
    y = _escolhas(tela, x0, y - 22 * e, meio, "texture_format", itens, 2)
    y = _nota(tela, x0, y - 10 * e, next((d for v, _r, d in itens if v == _web().texture_format), ""), x1 - x0)

    y -= 8 * e
    rj._txt(x0, y - 12 * e, _("Advanced").upper(), rj.TEXTO_3, 11)
    y -= 26 * e
    _campo(tela, x0, y, meio - 20 * e, "runtime_id")
    _marcar(tela, meio + 20 * e, y - 44 * e, "check_compatibility")


def _bloqueio_export():
    if not bpy.data.filepath:
        return _("Save the file before exporting: the package uses the saved .range.")
    return None


def _passo_export(tela, x0, y0, x1, y1):
    e = tela.e
    pw = _pw()
    _titulo(tela, x0, y1, _("Check and export"))
    why = _bloqueio_export()
    topo = y1 - 40 * e
    _op(tela, (x0, topo - 36 * e, x0 + 180 * e, topo), "range_web_validate", _("Validate Web"),
        ativo=not why)
    _op(tela, (x0 + 192 * e, topo - 36 * e, x0 + 412 * e, topo), "range_web_export", _("Save and export"),
        primario=True, ativo=not why)
    y = topo - 58 * e
    if why:
        _nota(tela, x0, y, why, x1 - x0, cor=VERMELHO)
        tela.botao((x0, y - 70 * e, x0 + 180 * e, y - 36 * e), _("Save the file..."), "salvar_como")
        return
    if estado.get("mensagem"):
        y = _nota(tela, x0, y, estado["mensagem"], x1 - x0, cor=VERMELHO if estado.get("falhou") else rj.VERDE,
                  linhas=3) - 6 * e

    report = pw._last_report
    if report is None:
        _nota(tela, x0, y, _("Validates again before exporting; errors block the export"), x1 - x0)
        return
    from range_web.i18n import tr
    rj._txt(x0, y, rj._cortar(report.summary(), x1 - x0, 14), VERMELHO if report.errors else rj.VERDE, 14)
    y -= 14 * e
    total = len(report.findings)
    paginas = max(1, (total + ACHADOS_POR_PAGINA - 1) // ACHADOS_POR_PAGINA)
    pagina = min(estado.get("achados", 0), paginas - 1)
    for indice in range(pagina * ACHADOS_POR_PAGINA, min(total, (pagina + 1) * ACHADOS_POR_PAGINA)):
        achado = report.findings[indice]
        r = (x0, y - 52 * e, x1, y)
        rj._ret(*r, cor=rj.PAINEL, raio=6 * e)
        cor = VERMELHO if achado.severity == 'ERROR' else (rj.DOURADO if achado.severity == 'WARNING' else rj.TEXTO_2)
        rj._ret(r[0], r[1], r[0] + 4 * e, r[3], cor)
        local = achado.location
        com_botao = bool(local.get("object") or local.get("scene"))
        largura = x1 - x0 - (140 if com_botao else 24) * e
        texto = " ".join(("%s  %s" % (achado.rule_id, tr(achado.message))).split())
        rj._txt(x0 + 14 * e, r[3] - 21 * e, rj._cortar(texto, largura, 13), rj.TEXTO, 13)
        dica = " ".join((tr(achado.fix) if achado.fix else local.get("chain") or "").split())
        rj._txt(x0 + 14 * e, r[1] + 11 * e, rj._cortar(dica, largura, 12), rj.TEXTO_3, 12)
        if com_botao:
            _locate = (r[2] - 116 * e, r[1] + 11 * e, r[2] - 10 * e, r[3] - 11 * e)
            tela.botao(_locate, _("Locate"), "op", ("range_web_locate", indice))
        y -= 58 * e
    if paginas > 1:
        rj._txt(x0 + 90 * e, y - 20 * e, "%d / %d" % (pagina + 1, paginas), rj.TEXTO_2, 13)
        tela.botao((x0, y - 28 * e, x0 + 36 * e, y - 2 * e), "<", "achados", (pagina - 1) % paginas)
        tela.botao((x0 + 44 * e, y - 28 * e, x0 + 80 * e, y - 2 * e), ">", "achados", (pagina + 1) % paginas)


def _passo_test(tela, x0, y0, x1, y1):
    e = tela.e
    pw = _pw()
    from range_web import local_server
    context = bpy.context
    _titulo(tela, x0, y1, _("Play it before publishing"))
    why = pw._serve_blocked_reason(context)
    why_pre = pw._preflight_blocked_reason(context)
    vao = 12 * e
    larg = (x1 - x0 - 2 * vao) / 3
    topo = y1 - 40 * e
    for i, (nome, rotulo, ativo) in enumerate((
            ("range_web_serve", _("Open in browser"), why is None),
            ("range_web_serve_lan", _("Test on phone (Wi-Fi)"), why is None),
            ("range_web_preflight", _("Test package in browser"), why_pre is None))):
        x = x0 + i * (larg + vao)
        _op(tela, (x, topo - 40 * e, x + larg, topo), nome, rotulo, primario=i == 0, ativo=ativo)
    y = topo - 62 * e
    for motivo in sorted({why, why_pre} - {None}):
        y = _nota(tela, x0, y, motivo, x1 - x0, cor=VERMELHO)
    if estado.get("mensagem"):
        y = _nota(tela, x0, y, estado["mensagem"], x1 - x0, cor=VERMELHO if estado.get("falhou") else rj.VERDE,
                  linhas=3)

    servindo = local_server.url()
    if servindo and local_server.is_lan():
        rj._txt(x0, y - 8 * e, _("On the phone, same Wi-Fi, type:"), rj.TEXTO, 14)
        y -= 32 * e
        for endereco in local_server.lan_urls()[:2]:
            rj._txt(x0, y, endereco, rj.DOURADO, 18)
            y -= 26 * e
        rj._txt(x0, y, _("Devices that opened the page: %d") % local_server.lan_client_count(), rj.TEXTO_2, 13)
        y = _nota(tela, x0, y - 22 * e, _("Does not open? Allow the editor in the Windows firewall"), x1 - x0)
        y = _nota(tela, x0, y, _("Anyone on this network can download the game"), x1 - x0, cor=VERMELHO)
    elif servindo:
        rj._txt(x0, y - 8 * e, rj._cortar(_("Serving at %s") % servindo, x1 - x0, 14), rj.TEXTO, 14)

    base = y0 + 8 * e
    if servindo or local_server.editor_running():
        _op(tela, (x0, base, x0 + 170 * e, base + 34 * e), "range_web_stop_server", _("Stop server"))
    tela.botao((x1 - 170 * e, base, x1, base + 34 * e), _("Open folder"), "pasta",
               ativo=os.path.isdir(pw._package_dir(context)))
    _op(tela, (x1 - 400 * e, base, x1 - 182 * e, base + 34 * e), "range_web_import_preflight",
        _("Import Web preflight"))


DESENHOS = {"game": _passo_game, "controls": _passo_controls, "options": _passo_options,
            "export": _passo_export, "test": _passo_test}


# ---------------------------------------------------------------- moldura

def _desenhar():
    if not estado or bpy.context.window.as_pointer() != estado["janela"]:
        return
    caixa = bgl.Buffer(bgl.GL_INT, 4)
    bgl.glGetIntegerv(bgl.GL_SCISSOR_BOX, caixa)
    ligado = bgl.glIsEnabled(bgl.GL_SCISSOR_TEST)
    escala = rt._escala
    try:
        bgl.glEnable(bgl.GL_BLEND)
        # Janela pequena ou DPI alto: encolhe tudo junto (860x600 + margem), senão os botões saem da moldura.
        win = bpy.context.window
        fator = min(escala(), (win.width - 40) / 860, (win.height - 40) / 600)
        rt._escala = lambda: fator
        _desenhar_tudo()
    finally:
        rt._escala = escala
        bgl.glScissor(*list(caixa))
        (bgl.glEnable if ligado else bgl.glDisable)(bgl.GL_SCISSOR_TEST)
        bgl.glDisable(bgl.GL_BLEND)
        bgl.glLineWidth(1.0)


def _desenhar_tudo():
    win = bpy.context.window
    tela = rd._Tela()
    tela.mouse = estado.get("mouse", (-1, -1))
    e = tela.e
    larg, alt = min(860 * e, win.width - 40 * e), min(600 * e, win.height - 40 * e)
    x0, y0 = int((win.width - larg) / 2), int((win.height - alt) / 2)
    x1, y1 = x0 + larg, y0 + alt
    rj._ret(x0 - 1, y0 - 1, x1 + 1, y1 + 1, rj.BORDA, raio=11 * e)
    rj._ret(x0, y0, x1, y1, rj.FUNDO, raio=10 * e)

    topo = 92 * e
    m1 = y1 - topo
    rj._ret(x0, m1, x1, y1, rj.PAINEL, raio=10 * e)
    rj._ret(x0, m1, x1, m1 + 12 * e, rj.PAINEL)
    rj._ret(x0, m1, x1, m1 + 1, rj.BORDA)
    cy = m1 + topo / 2
    if not rj._imagem(x0 + 24 * e, cy - 28 * e, x0 + 80 * e, cy + 28 * e):
        rj._icone_cubo(x0 + 52 * e, cy, 20 * e, rj.DOURADO)
    rj._txt(x0 + 96 * e, cy + 4 * e, "Export to Web", rj.TEXTO, 24)
    rj._txt(x0 + 96 * e, cy - 20 * e,
            rj._cortar(_("Turn your file into a game that plays in the browser and on phones."),
                       larg - 180 * e, 13), rj.TEXTO_2, 13)
    ocupado = estado.get("ocupado")
    fechar = (x1 - 64 * e, cy - 20 * e, x1 - 24 * e, cy + 20 * e)
    if tela.sobre(fechar):
        rj._ret(*fechar, cor=rj.BORDA, raio=8 * e)
    rj._icone_x((fechar[0] + fechar[2]) / 2, cy, 7 * e, rj.TEXTO if tela.sobre(fechar) else rj.TEXTO_2)
    tela.alvos.append((fechar, "fechar", None))

    # Passos: clicáveis, em qualquer ordem.
    atual = estado["passo"]
    faixa = 56 * e
    s1 = m1 - faixa
    largura_passo = (larg - 64 * e) / len(catalog.STEPS)
    for i, passo in enumerate(catalog.STEPS):
        r = (x0 + 32 * e + i * largura_passo, s1 + 10 * e, x0 + 32 * e + (i + 1) * largura_passo, m1 - 10 * e)
        if passo != atual and tela.sobre(r):
            rj._ret(*r, cor=rj.LATERAL, raio=8 * e)
        cx, ccy = r[0] + 20 * e, (r[1] + r[3]) / 2
        rj._ret(cx - 13 * e, ccy - 13 * e, cx + 13 * e, ccy + 13 * e,
                rj.DOURADO if passo == atual else rj.BORDA, raio=13 * e)
        numero = str(i + 1)
        rj._txt(cx - rj._largura(numero, 13) / 2, ccy - 5 * e, numero,
                rj.ESCURO if passo == atual else rj.TEXTO_2, 13)
        rj._txt(cx + 21 * e, ccy - 5 * e, rj._cortar(_(PASSOS[passo]), largura_passo - 46 * e, 13),
                rj.TEXTO if passo == atual else rj.TEXTO_2, 13)
        tela.alvos.append((r, "passo", passo))
    rj._ret(x0, s1, x1, s1 + 1, rj.BORDA)

    rodape = 68 * e
    f1 = y0 + rodape
    rj._ret(x0, y0, x1, f1, rj.LATERAL, raio=10 * e)
    rj._ret(x0, f1 - 12 * e, x1, f1, rj.LATERAL)
    rj._ret(x0, f1 - 1, x1, f1, rj.BORDA)

    if ocupado:
        _titulo(tela, x0 + 48 * e, s1 - 28 * e,
                _("Exporting...") if ocupado["op"] == "range_web_export" else _("Testing in the browser..."))
        _nota(tela, x0 + 48 * e, s1 - 76 * e, _("The editor does not respond until it finishes."), larg - 96 * e)
        estado["alvos"] = []
        return
    DESENHOS[atual](tela, x0 + 40 * e, f1 + 10 * e, x1 - 40 * e, s1 - 20 * e)

    indice = catalog.STEPS.index(atual)
    cy = (y0 + f1) / 2
    if indice:
        tela.botao((x0 + 32 * e, cy - 19 * e, x0 + 152 * e, cy + 19 * e), _("Previous"), "passo",
                   catalog.STEPS[indice - 1])
    direita = (x1 - 192 * e, cy - 20 * e, x1 - 32 * e, cy + 20 * e)
    if indice + 1 < len(catalog.STEPS):
        tela.botao(direita, _("Next"), "passo", catalog.STEPS[indice + 1], primario=atual != "export")
    else:
        tela.botao(direita, _("Close"), "fechar")
    estado["alvos"] = tela.alvos


# ---------------------------------------------------------------- ações

def _focar(prop):
    estado["foco"] = prop
    estado["cursor"] = len(getattr(_web(), prop)) if prop else 0


def _tecla(context, event):
    """Edita o campo com foco; True se a tecla foi usada."""
    prop = estado.get("foco")
    if not prop or event.value != 'PRESS':
        return False
    web = context.scene.range_web
    texto = getattr(web, prop)
    c = min(estado.get("cursor", 0), len(texto))
    tipo = event.type
    if tipo in ('RET', 'NUMPAD_ENTER', 'TAB', 'ESC'):
        _focar(None)
        return True
    novo = texto
    if tipo == 'BACK_SPACE':
        novo, c = texto[:max(0, c - 1)] + texto[c:], max(0, c - 1)
    elif tipo == 'DEL':
        novo = texto[:c] + texto[c + 1:]
    elif tipo == 'LEFT_ARROW':
        c = max(0, c - 1)
    elif tipo == 'RIGHT_ARROW':
        c = min(len(texto), c + 1)
    elif tipo == 'HOME':
        c = 0
    elif tipo == 'END':
        c = len(texto)
    elif tipo == 'V' and (event.ctrl or event.oskey):
        colar = context.window_manager.clipboard.replace("\r", " ").replace("\n", " ")
        novo, c = texto[:c] + colar + texto[c:], c + len(colar)
    elif tipo == 'A' and (event.ctrl or event.oskey):
        novo, c = "", 0
    elif event.unicode and event.unicode.isprintable() and not event.ctrl and not event.alt:
        novo, c = texto[:c] + event.unicode + texto[c:], c + len(event.unicode)
    else:
        return False
    if novo != texto:
        setattr(web, prop, novo)
    estado["cursor"] = c
    return True


def _chamar(nome, indice=None):
    """Roda scene.<nome> e guarda a mensagem que ele deu, para mostrar na janela."""
    pw = _pw()
    pw.last_message.clear()
    try:
        if nome == "range_web_export" and bpy.ops.wm.save_mainfile() != {'FINISHED'}:
            raise RuntimeError("Could not save the file")
        operador = getattr(bpy.ops.scene, nome)
        resultado = operador() if indice is None else operador(index=indice)
    except RuntimeError as erro:
        estado.update(mensagem=str(erro), falhou=True)
        return False
    estado.update(mensagem=pw.last_message.get("text", ""),
                  falhou=resultado != {'FINISHED'} or pw.last_message.get("level") != 'INFO')
    return resultado == {'FINISHED'}


def _fechar():
    if not estado:
        return
    if estado.get("timer") is not None:
        bpy.context.window_manager.event_timer_remove(estado["timer"])
    bpy.types.WindowManager.draw_handler_remove(estado["handle"])
    estado.clear()
    rt._redesenhar()


class WM_OT_export_to_web(Operator):
    """Export the game for the browser and phones, step by step"""
    bl_idname = "wm.export_to_web"
    bl_label = "Export to Web"

    step: StringProperty(default="game", options={'HIDDEN', 'SKIP_SAVE'})

    @classmethod
    def poll(cls, context):
        return not bpy.app.background and hasattr(context.scene, "range_web")

    def invoke(self, context, event):
        _fechar()
        rj._aplicar_tema()
        self.chave = object()
        estado.update(chave=self.chave, janela=context.window.as_pointer(),
                      passo=self.step if self.step in catalog.STEPS else "game", alvos=[], foco=None,
                      mouse=(event.mouse_x, event.mouse_y), ticks=0,
                      timer=context.window_manager.event_timer_add(0.1, context.window),
                      handle=bpy.types.WindowManager.draw_handler_add(_desenhar, ()))
        context.window_manager.modal_handler_add(self)
        rt._redesenhar()
        return {'RUNNING_MODAL'}

    def cancel(self, context):
        _fechar()

    def modal(self, context, event):
        if estado.get("chave") is not self.chave:
            return {'CANCELLED'}
        if event.type == 'TIMER':
            self.tique()
            return {'PASS_THROUGH'}
        estado["mouse"] = (event.mouse_x, event.mouse_y)
        if estado.get("ocupado"):
            return {'RUNNING_MODAL'}
        if _tecla(context, event):
            rt._redesenhar()
            return {'RUNNING_MODAL'}
        if event.type == 'ESC' and event.value == 'PRESS':
            _fechar()
            return {'CANCELLED'}
        if event.type == 'LEFTMOUSE' and event.value == 'PRESS':
            for r, acao, valor in estado.get("alvos", []):
                if rj._dentro(r, event.mouse_x, event.mouse_y):
                    resultado = self.clicar(context, acao, valor)
                    rt._redesenhar()
                    return resultado
            _focar(None)
        rt._redesenhar()
        return {'RUNNING_MODAL'}  # janela modal: o editor por baixo não recebe nada

    def tique(self):
        ocupado = estado.get("ocupado")
        if ocupado:
            # Espera dois redesenhos para o aviso aparecer antes do trabalho que trava o editor.
            ocupado["espera"] -= 1
            if not ocupado["espera"]:
                _chamar(ocupado["op"])
                estado["ocupado"] = None
                estado["achados"] = 0
            rt._redesenhar()
            return
        estado["ticks"] += 1
        if estado["passo"] == "test" and estado["ticks"] % 10 == 0:
            rt._redesenhar()  # conta de aparelhos que abriram a página

    def clicar(self, context, acao, valor):
        if acao != "foco":
            _focar(None)
        if acao == "fechar":
            _fechar()
            return {'CANCELLED'}
        if acao == "foco":
            _focar(valor)
        elif acao == "passo":
            estado.update(passo=valor, mensagem="", falhou=False)
        elif acao == "prop":
            setattr(context.scene.range_web, valor[0], valor[1])
        elif acao == "achados":
            estado["achados"] = valor
        elif acao == "pasta":
            rd._abrir(_pw()._package_dir(context))
        elif acao == "op":
            nome = valor[0]
            if nome in ("range_web_export", "range_web_preflight"):
                estado["ocupado"] = {"op": nome, "espera": 2}
            elif nome == "range_web_locate":
                if _chamar(nome, valor[1]):
                    _fechar()  # para ver o objeto selecionado
                    return {'FINISHED'}
            elif nome == "range_web_import_preflight":
                _fechar()  # o seletor de arquivos não abre por cima da janela
                bpy.ops.scene.range_web_import_preflight('INVOKE_DEFAULT')
                return {'FINISHED'}
            else:
                _chamar(nome)
        elif acao == "escolher":
            _fechar()
            bpy.ops.wm.export_web_choose('INVOKE_DEFAULT', prop=valor)
            return {'FINISHED'}
        elif acao == "salvar_como":
            _fechar()
            bpy.ops.wm.save_as_mainfile('INVOKE_DEFAULT')
            return {'FINISHED'}
        return {'RUNNING_MODAL'}


class WM_OT_export_web_choose(Operator):
    """Choose a file or folder for the Web export"""
    bl_idname = "wm.export_web_choose"
    bl_label = "Choose"
    bl_options = {'INTERNAL'}

    prop: StringProperty(options={'HIDDEN', 'SKIP_SAVE'})
    filepath: StringProperty(subtype='FILE_PATH', options={'SKIP_SAVE'})
    directory: StringProperty(subtype='DIR_PATH', options={'SKIP_SAVE'})
    filter_folder: bpy.props.BoolProperty(default=True, options={'HIDDEN', 'SKIP_SAVE'})
    filter_image: bpy.props.BoolProperty(options={'HIDDEN', 'SKIP_SAVE'})

    def invoke(self, context, event):
        self.filter_image = self.prop == "splash_image"
        context.window_manager.fileselect_add(self)
        return {'RUNNING_MODAL'}

    def execute(self, context):
        caminho = self.directory if self.prop == "output_directory" else self.filepath
        if caminho:
            try:
                caminho = bpy.path.relpath(caminho) if bpy.data.filepath else caminho
            except ValueError:
                pass  # outro disco no Windows: fica absoluto
            setattr(context.scene.range_web, self.prop, caminho)
        bpy.ops.wm.export_to_web('INVOKE_DEFAULT', step="game")
        return {'FINISHED'}

    def cancel(self, context):
        bpy.ops.wm.export_to_web('INVOKE_DEFAULT', step="game")


@bpy.app.handlers.persistent
def _fechar_ao_abrir(*args):
    _fechar()  # o modal morre com o arquivo antigo; o desenho não pode ficar


classes = (WM_OT_export_to_web, WM_OT_export_web_choose)


def register():
    for cls in classes:
        bpy.utils.register_class(cls)
    bpy.app.handlers.load_pre.append(_fechar_ao_abrir)


def unregister():
    _fechar()
    if _fechar_ao_abrir in bpy.app.handlers.load_pre:
        bpy.app.handlers.load_pre.remove(_fechar_ao_abrir)
    for cls in reversed(classes):
        bpy.utils.unregister_class(cls)
