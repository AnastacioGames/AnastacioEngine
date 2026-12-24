"""Export to Web: a janela passo a passo do export Web (mesmo visual do Export to Desktop).

    1 Jogo -> 2 Controles -> 3 Opções -> 4 Exportar -> 5 Testar

É só outro desenho do painel Web (bl_ui/properties_web.py): as mesmas propriedades de scene.range_web e
os mesmos operadores scene.range_web_*.  O que cada um mostra está em range_web/export_catalog.py.
Os textos seguem o idioma do editor (nomes das propriedades + range_web/translations_recent.py).

Cada área clicável é (retângulo, ação, valor); nas ações "prop" e "op" o valor começa com o nome da
propriedade ou do operador, e é por isso que o teste do catálogo sabe o que foi desenhado.
"""
import math
import os

import bgl
import bpy
from bpy.app.translations import pgettext_iface as _pgettext
from bpy.props import StringProperty
from bpy.types import Operator

import range_export_desktop as rd
import range_tutorials as rt
import range_tutorials_janela as rj
from range_web import export_catalog as catalog

VERMELHO = (0.85, 0.33, 0.30)
_CODIGOS = {"pt": "pt_BR", "es": "es", "ru": "ru_RU"}  # idioma da janela -> catálogo de range_web/translations.py
PASSOS = {"game": "Game", "controls": "Controls", "options": "Options", "export": "Export", "test": "Test"}
CORES = ((232 / 255, 134 / 255, 42 / 255), (0.86, 0.24, 0.22), (0.80, 0.25, 0.55), (0.48, 0.34, 0.80),
         (0.18, 0.46, 0.86), (0.10, 0.60, 0.62), (0.22, 0.62, 0.30), (0.35, 0.38, 0.44))
TEXTOS_LIVRES = ("page_title", "runtime_id")  # editados na própria janela
ACHADOS_POR_PAGINA = 2

estado = {}  # vazio = fechada


def _(texto):
    """Texto no idioma escolhido nos botões PT/EN/ES da janela (o mesmo da janela do Export to Desktop).

    Sem escolha vale o idioma do editor.  O inglês é o próprio texto do código; os outros vêm do catálogo
    do range_web; o que ele não tem cai no catálogo do editor, se o editor estiver nesse idioma.
    """
    if not texto:
        return texto
    escolhido = rt._idioma()
    if escolhido == "en":
        return texto
    try:
        from range_web import translations
        achado = translations.translations_dict.get(_CODIGOS.get(escolhido, ""), {}).get(("*", texto))
    except Exception:
        achado = None
    if achado:
        return achado
    traduzido = _pgettext(texto)
    sistema = bpy.context.user_preferences.system.language
    return traduzido if sistema[:2].lower() == escolhido[:2] or sistema in ("DEFAULT", "") and escolhido == "en" else texto


def _botoes_idioma(tela, fechar, cy):
    """PT / EN / ES à esquerda do X, como no Export to Desktop."""
    e = tela.e
    x = fechar[0] - 16 * e
    atual = rt._idioma()
    for codigo in reversed(rt.IDIOMAS):
        r = (x - 40 * e, cy - 14 * e, x, cy + 14 * e)
        escolhido = codigo == atual
        rj._ret(*r, cor=rj.DOURADO if escolhido else (rj.BORDA if tela.sobre(r) else rj.LATERAL), raio=6 * e)
        rj._txt((r[0] + r[2] - rj._largura(codigo.upper(), 12)) / 2, cy - 4 * e, codigo.upper(),
                rj.ESCURO if escolhido else rj.TEXTO_2, 12)
        tela.alvos.append((r, "idioma", codigo))
        x -= 46 * e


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


# ---------------------------------------------------------------- desenho de formas
# Todo OpenGL cru passa por _gl_poligono e _gl_linhas (o teste do catálogo troca os dois por funções vazias).

_fundo = [None]  # None = rj.PAINEL (o tema muda as cores depois do import)  # cor sobre a qual se desenha: a transparência é misturada na mão, sem depender do blend do GL


def _mix(cor, alfa):
    base = _fundo[0] or rj.PAINEL
    return tuple(base[i] + (cor[i] - base[i]) * alfa for i in range(3))


def _gl_poligono(pontos, cor, alfa=1.0):
    cor = _mix(cor, alfa)
    bgl.glColor4f(cor[0], cor[1], cor[2], 1.0)
    bgl.glBegin(bgl.GL_POLYGON)
    for p in pontos:
        bgl.glVertex2f(*p)
    bgl.glEnd()


def _gl_linhas(pontos, cor, espessura, fechar=False, alfa=1.0):
    cor = _mix(cor, alfa)
    bgl.glColor4f(cor[0], cor[1], cor[2], 1.0)
    bgl.glLineWidth(max(1.0, espessura))
    bgl.glBegin(bgl.GL_LINE_LOOP if fechar else bgl.GL_LINE_STRIP)
    for p in pontos:
        bgl.glVertex2f(*p)
    bgl.glEnd()
    bgl.glLineWidth(1.0)


def _arco(cx, cy, r, a0, a1, n=20, rx=None):
    rx = r if rx is None else rx
    return [(cx + rx * math.cos(math.radians(a0 + (a1 - a0) * i / n)),
             cy + r * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]


def _disco(cx, cy, r, cor, alfa=1.0):
    _gl_poligono(_arco(cx, cy, r, 0, 360, 24)[:-1], cor, alfa)


def _anel(cx, cy, r, cor, espessura, alfa=1.0):
    _gl_linhas(_arco(cx, cy, r, 0, 360, 24)[:-1], cor, espessura, True, alfa)


def _ic_microfone(cx, cy, r, cor, e):
    rj._ret(cx - 0.3 * r, cy - 0.1 * r, cx + 0.3 * r, cy + 0.95 * r, cor, raio=0.3 * r)
    _gl_linhas(_arco(cx, cy + 0.12 * r, 0.62 * r, 185, 355, 12), cor, 2 * e)
    _gl_linhas([(cx, cy - 0.5 * r), (cx, cy - 0.85 * r)], cor, 2 * e)
    _gl_linhas([(cx - 0.35 * r, cy - 0.85 * r), (cx + 0.35 * r, cy - 0.85 * r)], cor, 2 * e)


def _ic_celular(cx, cy, r, cor, e):
    rj._ret(cx - 0.9 * r, cy - 0.5 * r, cx + 0.9 * r, cy + 0.5 * r, cor, raio=0.18 * r)
    rj._ret(cx - 0.78 * r, cy - 0.38 * r, cx + 0.64 * r, cy + 0.38 * r, rj.PAINEL, raio=0.08 * r)
    _disco(cx + 0.77 * r, cy, 0.05 * r, rj.PAINEL)


def _ic_globo(cx, cy, r, cor, e):
    _anel(cx, cy, 0.85 * r, cor, 2 * e)
    _gl_linhas(_arco(cx, cy, 0.85 * r, 0, 360, 20, rx=0.38 * r)[:-1], cor, 1.5 * e, True)
    _gl_linhas([(cx - 0.85 * r, cy), (cx + 0.85 * r, cy)], cor, 1.5 * e)


def _ic_pasta(cx, cy, r, cor, e):
    rj._ret(cx - r, cy - 0.6 * r, cx + r, cy + 0.5 * r, cor, raio=0.12 * r)
    rj._ret(cx - r, cy + 0.35 * r, cx - 0.1 * r, cy + 0.72 * r, cor, raio=0.1 * r)


def _ic_imagem(cx, cy, r, cor, e):
    rj._moldura(cx - r, cy - 0.75 * r, cx + r, cy + 0.75 * r, cor, 0.12 * r, 2 * e)
    _disco(cx + 0.42 * r, cy + 0.25 * r, 0.16 * r, cor)
    _gl_poligono([(cx - 0.75 * r, cy - 0.55 * r), (cx - 0.2 * r, cy + 0.1 * r), (cx + 0.1 * r, cy - 0.25 * r),
                  (cx + 0.35 * r, cy - 0.05 * r), (cx + 0.75 * r, cy - 0.55 * r)], cor)


def _ic_check(cx, cy, r, cor, e):
    _gl_linhas([(cx - 0.6 * r, cy), (cx - 0.15 * r, cy - 0.5 * r), (cx + 0.65 * r, cy + 0.5 * r)], cor, 3 * e)


def _ic_wifi(cx, cy, r, cor, e):
    for raio in (0.5, 0.95, 1.4):
        _gl_linhas(_arco(cx, cy - 0.7 * r, raio * r, 50, 130, 8), cor, 2 * e)
    _disco(cx, cy - 0.7 * r, 0.12 * r, cor)


def _ic_ajustes(cx, cy, r, cor, e):
    for dy, px in ((0.55, -0.3), (0.0, 0.35), (-0.55, -0.05)):
        _gl_linhas([(cx - r, cy + dy * r), (cx + r, cy + dy * r)], cor, 2 * e)
        _disco(cx + px * r, cy + dy * r, 0.2 * r, cor)


def _ic_controle(cx, cy, r, cor, e):
    rj._ret(cx - r, cy - 0.55 * r, cx + r, cy + 0.55 * r, cor, raio=0.4 * r)
    _gl_linhas([(cx - 0.6 * r, cy), (cx - 0.2 * r, cy)], rj.PAINEL, 2.5 * e)
    _gl_linhas([(cx - 0.4 * r, cy - 0.2 * r), (cx - 0.4 * r, cy + 0.2 * r)], rj.PAINEL, 2.5 * e)
    _disco(cx + 0.35 * r, cy + 0.1 * r, 0.12 * r, rj.PAINEL)
    _disco(cx + 0.65 * r, cy - 0.1 * r, 0.12 * r, rj.PAINEL)


def _ic_cubo(cx, cy, r, cor, e):
    rj._icone_cubo(cx, cy, r * 0.9, cor)


ICONES = {"microfone": _ic_microfone, "celular": _ic_celular, "globo": _ic_globo, "pasta": _ic_pasta,
          "imagem": _ic_imagem, "check": _ic_check, "wifi": _ic_wifi, "ajustes": _ic_ajustes,
          "controle": _ic_controle, "cubo": _ic_cubo}


def _selo(tela, cx, cy, icone, raio, cor=None, ativo=True):
    """Ícone dentro de um disco suave."""
    cor = cor or rj.DOURADO
    _disco(cx, cy, raio, cor if ativo else rj.TEXTO_3, 0.16)
    ICONES[icone](cx, cy, raio * 0.55, cor if ativo else rj.TEXTO_3, tela.e)


def _cartao(tela, r, titulo=None, icone=None):
    """Caixa arredondada com título e ícone; devolve (x0, topo, x1) da parte de dentro."""
    e = tela.e
    rj._ret(*r, cor=rj.BORDA, raio=9 * e)
    rj._ret(r[0] + e, r[1] + e, r[2] - e, r[3] - e, cor=rj.PAINEL, raio=8 * e)
    topo = r[3] - 8 * e
    if titulo:
        _selo(tela, r[0] + 26 * e, r[3] - 22 * e, icone, 14 * e)
        rj._txt(r[0] + 48 * e, r[3] - 27 * e, rj._cortar(titulo, r[2] - r[0] - 64 * e, 14), rj.TEXTO, 14)
        topo = r[3] - 40 * e
    return r[0] + 16 * e, topo, r[2] - 16 * e


# ---------------------------------------------------------------- peças

def _titulo(tela, x, y, texto):
    rj._txt(x, y - 16 * tela.e, texto, rj.TEXTO, 18)


def _rotulo(x, y, texto):
    rj._txt(x, y, texto, rj.TEXTO, 14)


def _nota(tela, x, y, texto, largura, cor=None, linhas=2):
    """Texto pequeno quebrado em linhas; devolve o y abaixo dele."""
    for linha in rd._linhas(texto, largura, 12, linhas) if texto else []:
        rj._txt(x, y, linha, cor or rj.TEXTO_3, 12)
        y -= 17 * tela.e
    return y


def _escolhas(tela, x0, y, x1, prop, itens, colunas, ativo=True, tam=13):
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
        texto = rj._cortar(rotulo, largura - 12 * e, tam)
        rj._txt((r[0] + r[2] - rj._largura(texto, tam)) / 2, r[1] + 11 * e, texto, cor, tam)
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
    rj._ret(r[0], r[1], r[2] - botoes - 8 * e, r[3], rj.LATERAL, raio=6 * e)
    rj._txt(r[0] + 10 * e, r[1] + 10 * e, rj._cortar(valor or vazio, r[2] - botoes - r[0] - 28 * e, 13),
            rj.TEXTO if valor else rj.TEXTO_3, 13)
    tela.botao((r[2] - botoes, r[1], r[2] - botoes + 104 * e, r[3]), _("Choose..."), "escolher", prop)
    if tirar and valor:
        tela.botao((r[2] - 78 * e, r[1], r[2], r[3]), _("Remove"), "prop", (prop, ""))
    return r[1] - 16 * e


def _op(tela, r, nome, rotulo, primario=False, ativo=True):
    tela.botao(r, rotulo, "op", (nome,), primario=primario, ativo=ativo)


def _linha_info(tela, x0, y, x1, rotulo, valor, cor=None):
    """Linha 'rótulo ..... valor' dos resumos; devolve o y abaixo."""
    e = tela.e
    rj._txt(x0, y - 12 * e, rotulo, rj.TEXTO_3, 12)
    largura = x1 - x0 - 96 * e
    rj._txt(x0 + 96 * e, y - 12 * e, rj._cortar(valor, largura, 13), cor or rj.TEXTO, 13)
    return y - 20 * e


# ---------------------------------------------------------------- prévia dos controles de toque

def _pre_stick(cx, cy, r, fixo=True):
    _disco(cx, cy, r, rj.TEXTO, 0.14)
    _anel(cx, cy, r, rj.TEXTO, 1.0, 0.5)
    _disco(cx + (0 if fixo else 0.25 * r), cy + (0 if fixo else 0.2 * r), r * 0.42, rj.DOURADO, 0.9)


def _pre_botao(cx, cy, r, letra, e):
    _disco(cx, cy, r, rj.DOURADO, 0.85)
    if letra:
        rj._txt(cx - rj._largura(letra, 10) / 2, cy - 4 * e, letra, rj.ESCURO, 10)


def _pre_pilula(r, texto, e):
    rj._ret(*r, cor=_mix(rj.DOURADO, 0.85), raio=(r[3] - r[1]) / 2)
    rj._txt((r[0] + r[2] - rj._largura(texto, 9)) / 2, (r[1] + r[3]) / 2 - 3.5 * e, texto, rj.ESCURO, 9)


def _pre_cruz(cx, cy, r, e):
    for dx, dy in ((0, 1), (0, -1), (-1, 0), (1, 0)):
        _disco(cx + dx * r * 0.62, cy + dy * r * 0.62, r * 0.36, rj.TEXTO, 0.3)
    _disco(cx, cy, r * 0.3, rj.TEXTO, 0.18)


def _previa_toque(tela, r, layout, dinamico):
    """Celular deitado com os controles do layout escolhido (esquema, não é o desenho exato do jogo)."""
    e = tela.e
    cx, cy = (r[0] + r[2]) / 2, (r[1] + r[3]) / 2
    h = r[3] - r[1]
    w = min(r[2] - r[0], h * 2.0)
    corpo = (cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2)
    rj._ret(*corpo, cor=rj.TEXTO_3, raio=11 * e)
    tela_r = (corpo[0] + 5 * e, corpo[1] + 5 * e, corpo[2] - 5 * e, corpo[3] - 5 * e)
    rj._ret(*tela_r, cor=rj.FUNDO, raio=8 * e)
    sx0, sy0, sx1, sy1 = tela_r
    _fundo[0] = rj.FUNDO
    try:
        _desenhar_controles(tela, tela_r, cx, cy, layout, dinamico)
    finally:
        _fundo[0] = None


def _desenhar_controles(tela, tela_r, cx, cy, layout, dinamico):
    e = tela.e
    sx0, sy0, sx1, sy1 = tela_r
    sh = sy1 - sy0
    esq, dire = sx0 + sh * 0.5, sx1 - sh * 0.5  # centros das duas metades de controles
    baixo, meio_y = sy0 + sh * 0.32, sy0 + sh * 0.5
    r1 = sh * 0.2
    if layout == 'NONE':
        txt = _("No on-screen controls")
        rj._txt(cx - rj._largura(txt, 11) / 2, cy - 4 * e, txt, rj.TEXTO_3, 11)
        return
    fixo = not dinamico or layout not in catalog.STICK_LAYOUTS
    if not fixo:  # metade esquerda da tela onde o dedo cria o stick
        rj._ret(sx0 + 3 * e, sy0 + 3 * e, (sx0 + sx1) / 2 - 2 * e, sy1 - 3 * e, _mix(rj.TEXTO, 0.07), raio=6 * e)
    sx = esq if fixo else (sx0 + (sx0 + sx1) / 2) / 2
    sy = baixo if fixo else meio_y
    if layout == 'STICK':
        _pre_stick(sx, sy, r1, fixo)
        _pre_botao(dire + r1 * 0.9, baixo - r1 * 0.1, r1 * 0.55, "A", e)
        _pre_botao(dire - r1 * 0.2, baixo + r1 * 0.9, r1 * 0.55, "B", e)
    elif layout == 'DPAD':
        _pre_cruz(esq, baixo, r1 * 1.1, e)
        for dx, dy, t in ((0, -1, "A"), (1, 0, "B"), (-1, 0, "X"), (0, 1, "Y")):
            _pre_botao(dire + dx * r1 * 0.85, baixo + dy * r1 * 0.85, r1 * 0.45, t, e)
    elif layout == 'TWIN':
        _pre_stick(sx, sy, r1, fixo)
        _pre_stick(dire, baixo, r1)
    elif layout == 'WASD':
        _pre_stick(sx, sy, r1, fixo)
        _pre_pilula((dire - r1 * 1.3, baixo - r1 * 0.3, dire + r1 * 1.3, baixo + r1 * 0.3), "Space", e)
    elif layout == 'ARROWS':
        _pre_cruz(esq, baixo, r1 * 1.1, e)
        _pre_pilula((dire - r1 * 1.3, baixo + r1 * 0.5, dire + r1 * 1.3, baixo + r1 * 1.1), "Space", e)
        _pre_pilula((dire - r1 * 1.3, baixo - r1 * 0.4, dire + r1 * 1.3, baixo + r1 * 0.2), "Enter", e)
    elif layout == 'FPS':
        _pre_stick(sx, sy, r1, fixo)
        _pre_stick(dire, baixo, r1)
        rj._txt(dire - rj._largura(_("Look"), 9) / 2, baixo - r1 - 12 * e, _("Look"), rj.TEXTO_3, 9)
        _pre_botao(dire + r1 * 1.1, baixo + r1 * 1.3, r1 * 0.4, "", e)
        _pre_botao(dire - r1 * 0.5, baixo + r1 * 1.5, r1 * 0.4, "", e)
    elif layout == 'RACE':
        _pre_stick(sx, sy, r1, fixo)
        for k, t in ((-1, "B"), (1, "G")):
            rj._ret(dire + k * r1 * 0.9 - r1 * 0.35, baixo - r1 * 0.9, dire + k * r1 * 0.9 + r1 * 0.35,
                    baixo + r1 * 1.2, _mix(rj.DOURADO, 0.85), raio=r1 * 0.3)
    else:  # CUSTOM
        for px, py, pr in ((esq, baixo, r1), (dire + r1 * 0.6, baixo, r1 * 0.55), (dire - r1 * 0.5, baixo + r1 * 1.2, r1 * 0.55)):
            _anel(px, py, pr, rj.DOURADO, 1.5, 0.9)
        txt = _("Your own layout")
        rj._txt(cx - rj._largura(txt, 10) / 2, sy1 - 14 * e, txt, rj.TEXTO_3, 10)


# ---------------------------------------------------------------- passos

def _previa_carregamento(tela, r):
    """A tela de carregamento do jogo: fundo (ou imagem), título e o botão na cor escolhida."""
    e = tela.e
    web = _web()
    rj._ret(*r, cor=(0.10, 0.11, 0.14), raio=8 * e)
    try:
        imagem = bpy.path.abspath(web.splash_image) if web.splash_image else ""
        usar = bool(imagem) and os.path.isfile(imagem)
    except (ValueError, OSError):
        usar = False
    if usar:
        caixa = bgl.Buffer(bgl.GL_INT, 4)
        bgl.glGetIntegerv(bgl.GL_SCISSOR_BOX, caixa)
        ligado = bgl.glIsEnabled(bgl.GL_SCISSOR_TEST)
        try:
            rj._recortar(*r)
            rj._imagem(*r, caminho=imagem, cobrir=True)
        finally:
            bgl.glScissor(*list(caixa))
            (bgl.glEnable if ligado else bgl.glDisable)(bgl.GL_SCISSOR_TEST)
    cx = (r[0] + r[2]) / 2
    nome = web.page_title or os.path.splitext(os.path.basename(bpy.data.filepath))[0] or _("Your game")
    nome = rj._cortar(nome, r[2] - r[0] - 24 * e, 15)
    ln = rj._largura(nome, 15)
    rj._ret(cx - ln / 2 - 8 * e, (r[1] + r[3]) / 2 + 2 * e, cx + ln / 2 + 8 * e, (r[1] + r[3]) / 2 + 26 * e,
            (0.09, 0.10, 0.12), raio=6 * e)
    rj._txt(cx - ln / 2, (r[1] + r[3]) / 2 + 8 * e, nome, (0.95, 0.95, 0.95), 15)
    botao = (cx - 34 * e, r[1] + 16 * e, cx + 34 * e, r[1] + 40 * e)
    rj._ret(*botao, cor=tuple(web.button_color), raio=12 * e)
    rj._icone_play(cx, (botao[1] + botao[3]) / 2, 8 * e, (0.08, 0.08, 0.08))


def _passo_game(tela, x0, y0, x1, y1):
    e = tela.e
    web = _web()
    _titulo(tela, x0, y1, _("What the player sees first"))
    topo = y1 - 32 * e
    divisoria = x0 + (x1 - x0) * 0.56
    # Esquerda: tela de carregamento.
    r = (x0, y0, divisoria - 6 * e, topo)
    ix0, y, ix1 = _cartao(tela, r, _("Loading screen"), "imagem")
    y = _campo(tela, ix0, y, ix1, "page_title", os.path.splitext(os.path.basename(bpy.data.filepath))[0])
    y = _caminho(tela, ix0, y, ix1, "splash_image", _("Plain background"), tirar=True)
    _rotulo(ix0, y - 12 * e, _nome("button_color"))
    atual = tuple(web.button_color)
    cores = list(CORES)
    if not any(max(abs(a - b) for a, b in zip(atual, cor)) < 0.01 for cor in cores):
        cores[-1] = atual  # cor escolhida no painel continua visível
    for i, cor in enumerate(cores):
        cx = ix0 + i * 36 * e
        rc = (cx, y - 48 * e, cx + 28 * e, y - 20 * e)
        if max(abs(a - b) for a, b in zip(atual, cor)) < 0.01:
            rj._ret(rc[0] - 3 * e, rc[1] - 3 * e, rc[2] + 3 * e, rc[3] + 3 * e, rj.TEXTO, raio=9 * e)
        rj._ret(*rc, cor=cor, raio=7 * e)
        tela.alvos.append((rc, "prop", ("button_color", cor)))

    # Direita: prévia da tela, e onde o pacote sai.
    d0 = divisoria + 6 * e
    previa = (d0, topo - 124 * e, x1, topo)
    rj._ret(*previa, cor=rj.BORDA, raio=9 * e)
    _previa_carregamento(tela, (previa[0] + e, previa[1] + e, previa[2] - e, previa[3] - e))
    r = (d0, y0, x1, previa[1] - 10 * e)
    ix0, y, ix1 = _cartao(tela, r, _("Package"), "pasta")
    y = _caminho(tela, ix0, y, ix1, "output_directory", "//web/")
    _rotulo(ix0, y - 12 * e, _nome("entry_scene"))
    cenas = [""] + [cena.name for cena in bpy.data.scenes]
    indice = cenas.index(web.entry_scene) if web.entry_scene in cenas else 0
    rc = (ix0, y - 50 * e, ix1, y - 20 * e)
    rj._ret(*rc, cor=rj.LATERAL, raio=6 * e)
    texto = rj._cortar(web.entry_scene or _("Current scene"), rc[2] - rc[0] - 100 * e, 13)
    rj._txt((rc[0] + rc[2] - rj._largura(texto, 13)) / 2, rc[1] + 10 * e, texto, rj.TEXTO, 13)
    tela.botao((rc[0], rc[1], rc[0] + 36 * e, rc[3]), "<", "prop", ("entry_scene", cenas[(indice - 1) % len(cenas)]))
    tela.botao((rc[2] - 36 * e, rc[1], rc[2], rc[3]), ">", "prop", ("entry_scene", cenas[(indice + 1) % len(cenas)]))


def _passo_controls(tela, x0, y0, x1, y1):
    e = tela.e
    web = _web()
    pw = _pw()
    _titulo(tela, x0, y1, _("How is it played on a phone?"))
    topo = y1 - 32 * e
    divisoria = x0 + (x1 - x0) * 0.50
    # Esquerda: o layout, a descrição e o editor.
    itens = _itens("touch_layout")
    y = _escolhas(tela, x0, topo, divisoria - 8 * e, "touch_layout", itens, 2, tam=12)
    dica = next((d for v, _r, d in itens if v == web.touch_layout), "")
    y = _nota(tela, x0, y - 10 * e, dica, divisoria - 8 * e - x0, linhas=3)
    caminho = pw.custom_touch_path()
    if web.touch_layout == 'CUSTOM' and (caminho is None or not os.path.isfile(caminho)):
        y = _nota(tela, x0, y - 2 * e, _("No custom controls yet: save the .range and click Edit touch controls."),
                  divisoria - 8 * e - x0, cor=VERMELHO, linhas=2)
    _op(tela, (x0, y0, divisoria - 8 * e, y0 + 34 * e), "range_web_touch_editor", _("Edit touch controls"))

    # Direita: prévia (com o modo do stick) e microfone.
    d0 = divisoria + 8 * e
    r = (d0, topo - 176 * e, x1, topo)
    ix0, y, ix1 = _cartao(tela, r, _("Preview"), "controle")
    _previa_toque(tela, (ix0, r[1] + 52 * e, ix1, y), web.touch_layout, web.touch_stick == 'DYNAMIC')
    _escolhas(tela, ix0, r[1] + 44 * e, ix1, "touch_stick", _itens("touch_stick"), 2,
              ativo=web.touch_layout in catalog.STICK_LAYOUTS, tam=12)

    rm = (d0, y0, x1, r[1] - 10 * e)
    ix0, y, ix1 = _cartao(tela, rm)
    usado = None
    if web.microphone == 'AUTO':
        usado = pw.scene_uses_microphone()
    ligado = web.microphone == 'ON' or bool(usado)
    cy = (rm[1] + rm[3]) / 2
    _selo(tela, ix0 + 26 * e, cy + 6 * e, "microfone", 28 * e, ativo=ligado)
    if not ligado:
        _gl_linhas([(ix0 + 8 * e, cy + 26 * e), (ix0 + 44 * e, cy - 14 * e)], rj.TEXTO_3, 2.5 * e)
    mx = ix0 + 66 * e
    rj._txt(mx, rm[3] - 24 * e, _nome("microphone"), rj.TEXTO, 14)
    if usado is not None:
        ox = mx + rj._largura(_nome("microphone"), 14) + 14 * e
        rj._txt(ox, rm[3] - 23 * e, rj._cortar(_("Used by this game: on") if usado else _("Not used by this game: off"),
                                               ix1 - ox, 12), rj.TEXTO_3, 12)
    _escolhas(tela, mx, rm[3] - 34 * e, ix1, "microphone", _itens("microphone"), 3, tam=12)


def _passo_options(tela, x0, y0, x1, y1):
    e = tela.e
    meio = x0 + (x1 - x0) * 0.5
    _titulo(tela, x0, y1, _("Package options"))
    topo = y1 - 32 * e
    alto = 172 * e
    r = (x0, topo - alto, meio - 6 * e, topo)
    ix0, y, ix1 = _cartao(tela, r, _("Package"), "pasta")
    for prop in ("create_zip", "auto_preflight", "open_after_export", "keep_debug_overlays"):
        _marcar(tela, ix0, y - 22 * e, prop)
        y -= 32 * e
    r = (meio + 6 * e, topo - alto, x1, topo)
    ix0, y, ix1 = _cartao(tela, r, _nome("texture_format"), "imagem")
    itens = _itens("texture_format")
    y = _escolhas(tela, ix0, y - 4 * e, ix1, "texture_format", itens, 2, tam=12)
    _nota(tela, ix0, y - 4 * e, next((d for v, _r, d in itens if v == _web().texture_format), ""), ix1 - ix0)

    r = (x0, y0 + 8 * e, x1, topo - alto - 10 * e)
    ix0, y, ix1 = _cartao(tela, r, _("Advanced"), "ajustes")
    mid = ix0 + (ix1 - ix0) * 0.55
    _campo(tela, ix0, y - 4 * e, mid, "runtime_id")
    _marcar(tela, mid + 24 * e, y - 40 * e, "check_compatibility")


def _bloqueio_export():
    if not bpy.data.filepath:
        return _("Save the file before exporting: the package uses the saved .range.")
    return None


def _passo_export(tela, x0, y0, x1, y1):
    e = tela.e
    pw = _pw()
    web = _web()
    _titulo(tela, x0, y1, _("Check and export"))
    why = _bloqueio_export()
    topo = y1 - 32 * e
    meio = x0 + (x1 - x0) * 0.52
    # Resumo do que vai sair.
    r = (x0, topo - 164 * e, meio - 6 * e, topo)
    ix0, y, ix1 = _cartao(tela, r, _("Summary"), "cubo")
    camadas = dict((v, n) for v, n, _d in _itens("touch_layout"))
    microfone = {"ON": _("On"), "OFF": _("Off")}.get(web.microphone, _("Auto"))
    for rotulo, valor in ((_("File"), os.path.basename(bpy.data.filepath) or _("Not saved")),
                          (_("Scene"), web.entry_scene or _("Current scene")),
                          (_("Destination"), web.output_directory),
                          (_("Controls"), camadas.get(web.touch_layout, "")),
                          (_nome("microphone"), microfone),
                          ("ZIP", _("Yes") if web.create_zip else _("No"))):
        y = _linha_info(tela, ix0, y, ix1, rotulo, valor)
    # Ações.
    d0 = meio + 6 * e
    _op(tela, (d0, topo - 38 * e, x1, topo), "range_web_validate", _("Validate Web"), ativo=not why)
    _op(tela, (d0, topo - 84 * e, x1, topo - 46 * e), "range_web_export", _("Save and export"), primario=True,
        ativo=not why)
    ya = topo - 98 * e
    if why:
        _nota(tela, d0, ya, why, x1 - d0, cor=VERMELHO, linhas=3)
        tela.botao((d0, topo - 152 * e, d0 + 170 * e, topo - 120 * e), _("Save the file..."), "salvar_como")
        return
    if estado.get("mensagem"):
        _nota(tela, d0, ya, estado["mensagem"], x1 - d0, cor=VERMELHO if estado.get("falhou") else rj.VERDE, linhas=3)

    y = topo - 176 * e
    report = pw._last_report
    if report is None:
        _nota(tela, x0, y - 4 * e, _("Validates again before exporting; errors block the export"), x1 - x0)
        return
    from range_web.i18n import tr
    rj._txt(x0, y - 6 * e, rj._cortar(report.summary(), x1 - x0 - 120 * e, 14),
            VERMELHO if report.errors else rj.VERDE, 14)
    total = len(report.findings)
    paginas = max(1, (total + ACHADOS_POR_PAGINA - 1) // ACHADOS_POR_PAGINA)
    pagina = min(estado.get("achados", 0), paginas - 1)
    if paginas > 1:
        rj._txt(x1 - 120 * e, y - 6 * e, "%d / %d" % (pagina + 1, paginas), rj.TEXTO_2, 13)
        tela.botao((x1 - 78 * e, y - 12 * e, x1 - 40 * e, y + 8 * e), "<", "achados", (pagina - 1) % paginas)
        tela.botao((x1 - 34 * e, y - 12 * e, x1, y + 8 * e), ">", "achados", (pagina + 1) % paginas)
    y -= 18 * e
    for indice in range(pagina * ACHADOS_POR_PAGINA, min(total, (pagina + 1) * ACHADOS_POR_PAGINA)):
        achado = report.findings[indice]
        r = (x0, y - 46 * e, x1, y)
        rj._ret(*r, cor=rj.PAINEL, raio=6 * e)
        cor = VERMELHO if achado.severity == 'ERROR' else (rj.DOURADO if achado.severity == 'WARNING' else rj.TEXTO_2)
        rj._ret(r[0], r[1], r[0] + 4 * e, r[3], cor)
        local = achado.location
        com_botao = bool(local.get("object") or local.get("scene"))
        largura = x1 - x0 - (140 if com_botao else 24) * e
        texto = " ".join(("%s  %s" % (achado.rule_id, tr(achado.message))).split())
        rj._txt(x0 + 14 * e, r[3] - 19 * e, rj._cortar(texto, largura, 13), rj.TEXTO, 13)
        dica = " ".join((tr(achado.fix) if achado.fix else local.get("chain") or "").split())
        rj._txt(x0 + 14 * e, r[1] + 9 * e, rj._cortar(dica, largura, 12), rj.TEXTO_3, 12)
        if com_botao:
            _locate = (r[2] - 116 * e, r[1] + 8 * e, r[2] - 10 * e, r[3] - 8 * e)
            tela.botao(_locate, _("Locate"), "op", ("range_web_locate", indice))
        y -= 50 * e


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
    topo = y1 - 32 * e
    for i, (nome, rotulo, icone, texto, ativo) in enumerate((
            ("range_web_serve", _("Open in browser"), "globo", _("On this computer, like a player would"),
             why is None),
            ("range_web_serve_lan", _("Test on phone (Wi-Fi)"), "wifi", _("On your phone, on the same Wi-Fi"),
             why is None),
            ("range_web_preflight", _("Test package in browser"), "check", _("Checks the exported files"),
             why_pre is None))):
        x = x0 + i * (larg + vao)
        r = (x, topo - 128 * e, x + larg, topo)
        ix0, y, ix1 = _cartao(tela, r, None)
        _selo(tela, ix0 + 18 * e, topo - 30 * e, icone, 20 * e, ativo=ativo)
        _nota(tela, ix0 + 46 * e, topo - 24 * e, texto, ix1 - ix0 - 46 * e)
        _op(tela, (ix0, r[1] + 12 * e, ix1, r[1] + 48 * e), nome, rotulo, primario=i == 0, ativo=ativo)
    y = topo - 140 * e
    for motivo in sorted({why, why_pre} - {None}):
        y = _nota(tela, x0, y, motivo, x1 - x0, cor=VERMELHO)
    if estado.get("mensagem"):
        y = _nota(tela, x0, y, estado["mensagem"], x1 - x0, cor=VERMELHO if estado.get("falhou") else rj.VERDE,
                  linhas=2)

    servindo = local_server.url()
    meio = x0 + (x1 - x0) * 0.5
    if servindo and local_server.is_lan():
        rj._txt(x0, y - 8 * e, _("On the phone, same Wi-Fi, type:"), rj.TEXTO, 14)
        ya = y - 32 * e
        for endereco in local_server.lan_urls()[:2]:
            rj._txt(x0, ya, endereco, rj.DOURADO, 18)
            ya -= 26 * e
        rj._txt(x0, ya, _("Devices that opened the page: %d") % local_server.lan_client_count(), rj.TEXTO_2, 13)
        yb = _nota(tela, meio + 20 * e, y - 8 * e, _("Does not open? Allow the editor in the Windows firewall"),
                   x1 - meio - 20 * e)
        _nota(tela, meio + 20 * e, yb, _("Anyone on this network can download the game"), x1 - meio - 20 * e,
              cor=VERMELHO)
    elif servindo:
        rj._txt(x0, y - 8 * e, rj._cortar(_("Serving at %s") % servindo, x1 - x0, 14), rj.TEXTO, 14)

    base = y0 + 4 * e
    achados = _achados_previo()
    if achados:
        tela.botao((x0, base + 42 * e, x0 + 240 * e, base + 76 * e),
                   _("See the problems (%d)") % len(achados), "problemas")
    if servindo or local_server.editor_running():
        _op(tela, (x0, base, x0 + 170 * e, base + 34 * e), "range_web_stop_server", _("Stop server"))
    tela.botao((x1 - 170 * e, base, x1, base + 34 * e), _("Open folder"), "pasta",
               ativo=os.path.isdir(pw._package_dir(context)))
    _op(tela, (x1 - 400 * e, base, x1 - 182 * e, base + 34 * e), "range_web_import_preflight",
        _("Import Web preflight"))


def _rodape(tela, x0, y0, x1, y1, esquerda=(), principal=None):
    """Botões do rodapé das telas do resultado: `esquerda` = [(rótulo, ação, valor)], `principal` = (rótulo, ação, valor)."""
    e = tela.e
    cy = (y0 + y1) / 2
    x = x0 + 32 * e
    for rotulo, acao, valor in esquerda:
        largura = max(120 * e, rj._largura(rotulo, 14) + 40 * e)
        tela.botao((x, cy - 20 * e, x + largura, cy + 20 * e), rotulo, acao, valor)
        x += largura + 12 * e
    if principal:
        rotulo, acao, valor = principal
        largura = max(160 * e, rj._largura(rotulo, 14) + 48 * e)
        tela.botao((x1 - 32 * e - largura, cy - 22 * e, x1 - 32 * e, cy + 22 * e), rotulo, acao, valor,
                   primario=True)


def _tela_erro(tela, x0, y0, x1, y1, fx0, fy0, fx1, fy1):
    e = tela.e
    rj._ret(x0, y1 - 28 * e, x0 + 28 * e, y1, VERMELHO, raio=14 * e)
    rj._icone_x(x0 + 14 * e, y1 - 14 * e, 7 * e, (1, 1, 1))
    rj._txt(x0 + 40 * e, y1 - 20 * e, _("The export stopped"), rj.TEXTO, 20)
    y = y1 - 64 * e
    cabem = max(1, int((y - y0) // (20 * e)))
    for linha in rd._linhas(estado.get("mensagem", ""), x1 - x0, 14, cabem):
        rj._txt(x0, y, linha, VERMELHO, 14)
        y -= 22 * e
    y -= 6 * e
    report = estado.get("relatorio")
    if report is not None and report.errors:
        rj._txt(x0, y, rj._cortar(report.summary(), x1 - x0, 13), rj.TEXTO_2, 13)
        y -= 22 * e
        rj._txt(x0, y, _("The details are in the Export step."), rj.TEXTO_3, 12)
        y -= 22 * e
    if estado.get("copiado"):
        rj._txt(x0, y - 4 * e, _("Log copied."), rj.TEXTO_3, 12)
    _rodape(tela, fx0, fy0, fx1, fy1, [(_("Previous"), "tela", "export"), (_("Copy log"), "copiar_log", None)],
            (_("Try again"), "exportar", None))


def _tela_pronto(tela, x0, y0, x1, y1, fx0, fy0, fx1, fy1):
    e = tela.e
    pw = _pw()
    rj._ret(x0, y1 - 28 * e, x0 + 28 * e, y1, rj.VERDE, raio=14 * e)
    rd._visto(x0 + 14 * e, y1 - 14 * e, 7 * e, rj.ESCURO)
    rj._txt(x0 + 40 * e, y1 - 20 * e, _("Your game is ready!"), rj.TEXTO, 20)
    y = y1 - 64 * e
    for linha in rj._quebrar(_("It plays in the browser and on phones. The package is in:"), x1 - x0, 14):
        rj._txt(x0, y, linha, rj.TEXTO_2, 14)
        y -= 22 * e
    y -= 6 * e
    pasta = pw._package_dir(bpy.context)
    rj._ret(x0, y - 18 * e, x1, y + 14 * e, rj.PAINEL, raio=6 * e)
    rj._txt(x0 + 12 * e, y - 7 * e, rj._cortar(os.path.normpath(pasta), x1 - x0 - 24 * e, 14), rj.TEXTO, 14)
    y -= 48 * e
    if estado.get("mensagem"):
        y = _nota(tela, x0, y, estado["mensagem"], x1 - x0, cor=rj.DOURADO if estado.get("falhou") else rj.VERDE,
                  linhas=3) - 10 * e
    y -= 8 * e
    tela.botao((x0, y - 40 * e, x0 + 180 * e, y), _("Open folder"), "pasta", ativo=os.path.isdir(pasta))
    tela.botao((x0 + 192 * e, y - 40 * e, x0 + 412 * e, y), _("Test the game"), "tela", "test", primario=True)
    _rodape(tela, fx0, fy0, fx1, fy1, [(_("Export again"), "tela", "export")], (_("Close"), "fechar", None))


def _achados_previo():
    """Resultados do pré-voo (rodado ou importado) no relatório atual."""
    report = _pw()._last_report
    return [a for a in report.findings if a.location.get("origin") == "preflight"] if report else []


def _texto_previo():
    """Os problemas do pré-voo com o log inteiro, para o botão Copiar log."""
    from range_web.i18n import forcar_idioma, tr
    linhas = []
    with forcar_idioma(_):
        for a in _achados_previo():
            linhas.append("%s  %s" % (a.rule_id, tr(a.message)))
            if a.fix:
                linhas.append(tr(a.fix))
            linhas.append("")
    return "\n".join(linhas)


def _tela_previo(tela, x0, y0, x1, y1, fx0, fy0, fx1, fy1):
    """Erros do pré-voo, um por página, com a mensagem e o log do compilador ou o traceback."""
    from range_web.i18n import tr
    e = tela.e
    achados = _achados_previo()
    rj._ret(x0, y1 - 28 * e, x0 + 28 * e, y1, VERMELHO, raio=14 * e)
    rj._icone_x(x0 + 14 * e, y1 - 14 * e, 7 * e, (1, 1, 1))
    rj._txt(x0 + 40 * e, y1 - 20 * e, _("The browser found problems"), rj.TEXTO, 20)
    total = len(achados)
    pagina = max(0, min(estado.get("achados", 0), total - 1))
    if total > 1:
        rj._txt(x1 - 150 * e, y1 - 19 * e, "%d / %d" % (pagina + 1, total), rj.TEXTO_2, 13)
        tela.botao((x1 - 78 * e, y1 - 25 * e, x1 - 40 * e, y1 - 3 * e), "<", "achados", (pagina - 1) % total)
        tela.botao((x1 - 34 * e, y1 - 25 * e, x1, y1 - 3 * e), ">", "achados", (pagina + 1) % total)
    y = y1 - 56 * e
    if total:
        achado = achados[pagina]
        for linha in rd._linhas("%s  %s" % (achado.rule_id, tr(achado.message)), x1 - x0, 14, 4):
            rj._txt(x0, y, linha, VERMELHO, 14)
            y -= 20 * e
        detalhe = tr(achado.fix).splitlines() if achado.fix else []
        cabem = int((y - y0 - 30 * e) // (17 * e))
        if detalhe and cabem > 0:
            quebradas = []
            for linha in detalhe:
                if linha.strip() and len(quebradas) <= cabem:
                    quebradas += rd._linhas(linha, x1 - x0 - 24 * e, 12, cabem)
            cortado = len(quebradas) > cabem
            if cortado:
                quebradas = quebradas[:cabem - 1] + [_("Use Copy log to get the full text.")]
            rj._ret(x0, y - 17 * e * len(quebradas), x1, y + 10 * e, rj.PAINEL, raio=6 * e)
            y -= 6 * e
            for linha in quebradas:
                rj._txt(x0 + 12 * e, y, linha, rj.TEXTO_2, 12)
                y -= 17 * e
    else:
        rj._txt(x0, y, _("Preflight found no problems."), rj.VERDE, 14)
    if estado.get("copiado"):
        rj._txt(x0, y0, _("Log copied."), rj.TEXTO_3, 12)
    _rodape(tela, fx0, fy0, fx1, fy1, [(_("Previous"), "tela", "test"), (_("Copy log"), "copiar_previo", None)],
            (_("Test again"), "op", ("range_web_preflight",)))


TELAS = {"erro": _tela_erro, "pronto": _tela_pronto, "preflight": _tela_previo}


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
        bgl.glBlendFunc(bgl.GL_SRC_ALPHA, bgl.GL_ONE_MINUS_SRC_ALPHA)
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
    from range_web.i18n import forcar_idioma
    with forcar_idioma(_):
        _desenhar_tudo_interno()


def _desenhar_tudo_interno():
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
    rj._txt(x0 + 96 * e, cy + 4 * e, _("Export to Web"), rj.TEXTO, 24)
    rj._txt(x0 + 96 * e, cy - 20 * e,
            rj._cortar(_("Turn your file into a game that plays in the browser and on phones."),
                       larg - 340 * e, 13), rj.TEXTO_2, 13)
    ocupado = estado.get("ocupado")
    fechar = (x1 - 64 * e, cy - 20 * e, x1 - 24 * e, cy + 20 * e)
    if tela.sobre(fechar):
        rj._ret(*fechar, cor=rj.BORDA, raio=8 * e)
    rj._icone_x((fechar[0] + fechar[2]) / 2, cy, 7 * e, rj.TEXTO if tela.sobre(fechar) else rj.TEXTO_2)
    tela.alvos.append((fechar, "fechar", None))
    _botoes_idioma(tela, fechar, cy)

    # Passos: clicáveis, em qualquer ordem; os anteriores ao atual ficam verdes com o visto, como no Desktop.
    fase = estado.get("fase")
    atual = estado["passo"]
    indice = catalog.STEPS.index("test" if fase in ("pronto", "preflight") else atual)  # o próximo é testar
    faixa = 56 * e
    s1 = m1 - faixa
    largura_passo = (larg - 64 * e) / len(catalog.STEPS)
    for i, passo in enumerate(catalog.STEPS):
        r = (x0 + 32 * e + i * largura_passo, s1 + 10 * e, x0 + 32 * e + (i + 1) * largura_passo, m1 - 10 * e)
        feito = i < indice
        sendo = i == indice
        if not sendo and tela.sobre(r):
            rj._ret(*r, cor=rj.LATERAL, raio=8 * e)
        cx, ccy = r[0] + 20 * e, (r[1] + r[3]) / 2
        rj._ret(cx - 13 * e, ccy - 13 * e, cx + 13 * e, ccy + 13 * e,
                rj.VERDE if feito else (rj.DOURADO if sendo else rj.BORDA), raio=13 * e)
        if feito:
            rd._visto(cx, ccy, 6 * e, rj.ESCURO)
        else:
            numero = str(i + 1)
            rj._txt(cx - rj._largura(numero, 13) / 2, ccy - 5 * e, numero, rj.ESCURO if sendo else rj.TEXTO_2, 13)
        rj._txt(cx + 21 * e, ccy - 5 * e, rj._cortar(_(PASSOS[passo]), largura_passo - 46 * e, 13),
                rj.TEXTO if sendo else rj.TEXTO_2, 13)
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
    if fase:
        TELAS[fase](tela, x0 + 48 * e, f1 + 16 * e, x1 - 48 * e, s1 - 32 * e, x0, y0, x1, f1)
        estado["alvos"] = tela.alvos
        return
    DESENHOS[atual](tela, x0 + 40 * e, f1 + 10 * e, x1 - 40 * e, s1 - 20 * e)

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
    """Roda scene.<nome> e guarda a mensagem que ele deu, para mostrar na janela (no idioma dela)."""
    from range_web.i18n import forcar_idioma
    with forcar_idioma(_):
        return _chamar_interno(nome, indice)


def _chamar_interno(nome, indice=None):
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
    problems: bpy.props.BoolProperty(options={'HIDDEN', 'SKIP_SAVE'})  # abre nos erros do pré-voo

    @classmethod
    def poll(cls, context):
        return not bpy.app.background and hasattr(context.scene, "range_web")

    def invoke(self, context, event):
        _fechar()
        rj._aplicar_tema()
        self.chave = object()
        estado.update(chave=self.chave, janela=context.window.as_pointer(),
                      passo=self.step if self.step in catalog.STEPS else "game", alvos=[], foco=None,
                      fase="preflight" if self.problems and _achados_previo() else None,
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
                estado["ocupado"] = None
                estado["achados"] = 0
                antes = _pw()._last_report
                try:
                    ok = _chamar(ocupado["op"])
                except Exception as erro:  # erro inesperado do exportador: sem isto a janela ficaria presa
                    estado.update(mensagem=str(erro), falhou=True)
                    ok = False
                depois = _pw()._last_report
                estado["relatorio"] = depois if depois is not antes else None  # só o desta exportação
                if ocupado["op"] == "range_web_export":
                    # FINISHED com aviso (ZIP, validação) gerou o pacote: vai para Pronto, com o aviso em destaque.
                    estado["fase"] = "pronto" if ok else "erro"
                # O pré-voo (do botão ou depois do export) achou problemas: mostra quais, em vez de só a contagem.
                # Um teste que não rodou não deixa achados, e um export que parou mantém a tela de erro.
                if ok and _achados_previo():
                    estado["fase"] = "preflight"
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
        elif acao == "idioma":
            rt._escolher_idioma(valor)
        elif acao in ("passo", "tela"):
            estado.update(passo=valor, mensagem="", falhou=False, fase=None, copiado=False)
        elif acao == "exportar":
            estado.update(fase=None, copiado=False, ocupado={"op": "range_web_export", "espera": 2})
        elif acao == "copiar_log":
            report = estado.get("relatorio")
            linhas = [estado.get("mensagem", "")]
            if report is not None:
                linhas.append(report.summary())
                linhas += ["%s  %s" % (a.rule_id, a.message) for a in report.findings]
            context.window_manager.clipboard = "\n".join(linhas)
            estado["copiado"] = True
        elif acao == "problemas":
            estado.update(fase="preflight", achados=0, copiado=False)
        elif acao == "copiar_previo":
            context.window_manager.clipboard = _texto_previo()
            estado["copiado"] = True
        elif acao == "prop":
            setattr(context.scene.range_web, valor[0], valor[1])
        elif acao == "achados":
            estado["achados"] = valor
        elif acao == "pasta":
            rd._abrir(_pw()._package_dir(context))
        elif acao == "op":
            nome = valor[0]
            if nome in ("range_web_export", "range_web_preflight"):
                estado.update(fase=None, copiado=False, ocupado={"op": nome, "espera": 2})
            elif nome == "range_web_locate":
                if _chamar(nome, valor[1]):
                    _fechar()  # para ver o objeto selecionado
                    return {'FINISHED'}
            elif nome == "range_web_import_preflight":
                _fechar()  # o seletor de arquivos não abre por cima da janela
                bpy.ops.scene.range_web_import_preflight('INVOKE_DEFAULT', reopen_window=True)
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
