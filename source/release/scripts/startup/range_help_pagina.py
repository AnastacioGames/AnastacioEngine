"""Aba Ajuda da janela de Tutoriais: explicações longas, com índice de tópicos à esquerda.

Abre pelo "i" do Outliner (External Files e Game Library) quando o Help está ligado, ou pela aba no
topo da janela.  Os textos ficam em scripts/ajuda/topicos.json:
{"id": {"grupo": {...}, "titulo": {...}, "blocos": [...]}}, e cada bloco é {"h": texto} (subtítulo),
{"p": texto} (parágrafo), {"li": texto, "icone": "x.png"} (item; sem "icone" é um ponto),
{"img": "x.png", "legenda": texto} (imagem), {"code": "..."} ou {"ver": "id"} (botão para outro tópico).
As imagens ficam em scripts/ajuda/img (recortes do próprio editor).  Tópico novo é só entrar no arquivo.
"""
import json
import os
import struct

import bgl

import range_tutorials as rt
import range_tutorials_janela as rj

ARQUIVO = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "ajuda", "topicos.json")

T = {
    "indice": {"pt": "ÍNDICE", "en": "INDEX", "es": "ÍNDICE"},
    "ver": {"pt": "Ver também: %s", "en": "See also: %s", "es": "Ver también: %s"},
    "tutorial": {"pt": "Fazer o tutorial: %s", "en": "Do the tutorial: %s", "es": "Hacer el tutorial: %s"},
}


_tamanhos = {}


def _tamanho(caminho):
    """(largura, altura) lidas do cabeçalho do PNG; None sem o arquivo."""
    if caminho not in _tamanhos:
        try:
            with open(caminho, "rb") as f:
                _tamanhos[caminho] = struct.unpack(">II", f.read(24)[16:])
        except (OSError, struct.error):
            _tamanhos[caminho] = None
    return _tamanhos[caminho]


def _desenhar_imagem(nome, x, y, largura_max):
    """Imagem com o canto de cima em (x, y), em tamanho real ou reduzida até caber; devolve (largura, altura)."""
    caminho = os.path.join(os.path.dirname(ARQUIVO), "img", nome)
    tamanho = _tamanho(caminho)
    if tamanho is None:
        return 0, 0
    f = min(1.0, largura_max / tamanho[0])
    w, h = int(tamanho[0] * f), int(tamanho[1] * f)
    rj._imagem(int(x), int(y) - h, int(x) + w, int(y), caminho)
    return w, h


def _t(chave):
    return rt._txt(T[chave])


def _topicos():
    try:
        with open(ARQUIVO, encoding="utf-8") as f:
            return json.load(f)
    except (OSError, ValueError) as erro:
        print("Help window: %s" % erro)
        return {}


def desenhar(janela, x0, m0, x1, m1, nav, alvos, sobre):
    """Índice e texto no meio da janela (entre o topo e o rodapé)."""
    e = rt._escala()
    topicos = janela["topicos"]

    # ---- índice
    rj._ret(x0, m0, x0 + nav, m1, rj.LATERAL)
    rj._ret(x0 + nav - 1, m0, x0 + nav, m1, rj.BORDA)
    rj._txt(x0 + 24 * e, m1 - 30 * e, _t("indice"), rj.TEXTO_3, 11)
    lista_y1 = m1 - 44 * e
    janela["regioes"]["indice"] = (x0, m0, x0 + nav, lista_y1)
    rj._recortar(x0, m0, x0 + nav, lista_y1)
    inicio = y = lista_y1 + janela["rolagem"]["indice"]
    grupo = None
    for chave, topico in topicos.items():
        nome_grupo = rt._txt(topico.get("grupo"))
        if nome_grupo != grupo:
            grupo = nome_grupo
            rj._txt(x0 + 24 * e, y - 22 * e, rj._cortar(grupo, nav - 40 * e, 12), rj.DOURADO, 12)
            y -= 34 * e
        r = (x0 + 12 * e, y - 36 * e, x0 + nav - 12 * e, y)
        y -= 40 * e
        ativo = chave == janela["topico"]
        if ativo or sobre(r):
            rj._ret(*r, cor=rj.BORDA, alfa=1.0 if ativo else 0.6, raio=8 * e)
        if ativo:
            rj._ret(r[0], r[1] + 8 * e, r[0] + 3 * e, r[3] - 8 * e, rj.DOURADO)
        rj._txt(r[0] + 14 * e, r[1] + 13 * e, rj._cortar(rt._txt(topico.get("titulo")), nav - 50 * e, 14),
                rj.TEXTO if ativo else rj.TEXTO_2, 14)
        if sobre(janela["regioes"]["indice"]):
            alvos.append((r, "topico", chave))
    janela["rolagem_max"]["indice"] = max(0.0, inicio - y - (lista_y1 - m0 - 8 * e))

    # ---- conteúdo
    c0, c1 = x0 + nav + 32 * e, x1 - 32 * e
    area = (x0 + nav, m0, x1, m1 - 8 * e)
    janela["regioes"]["texto"] = area
    rj._recortar(*area)
    inicio = y = m1 - 24 * e + janela["rolagem"]["texto"]
    topico = topicos.get(janela["topico"])
    if topico:
        rj._txt(c0, y - 20 * e, rt._txt(topico.get("titulo")), rj.TEXTO, 22)
        y -= 48 * e
        titulos = {pasta: titulo for pasta, titulo, _, _ in rt.tutoriais()}
        for bloco in topico.get("blocos", []):
            if "h" in bloco:
                y -= 12 * e
                rj._txt(c0, y - 15 * e, rt._txt(bloco["h"]), rj.DOURADO, 15)
                y -= 28 * e
            elif "p" in bloco or "li" in bloco:
                item = "li" in bloco
                icone = bloco.get("icone")
                recuo = (36 if icone else 18) * e if item else 0
                if icone:
                    _desenhar_imagem(icone, c0, y + 3 * e, 26 * e)
                elif item:
                    rj._ret(c0 + 3 * e, y - 12 * e, c0 + 9 * e, y - 6 * e, rj.TEXTO_3, raio=3 * e)
                for linha in rj._quebrar(rt._txt(bloco["li" if item else "p"]), c1 - c0 - recuo, 14):
                    rj._txt(c0 + recuo, y - 14 * e, linha, rj.TEXTO, 14)
                    y -= 21 * e
                y -= 8 * e
            elif "img" in bloco:
                w, h = _desenhar_imagem(bloco["img"], c0 + 1, y - 1, c1 - c0 - 2)
                if h:
                    y -= h + 2
                    rj._txt(c0, y - 18 * e, rj._cortar(rt._txt(bloco.get("legenda")), c1 - c0, 12), rj.TEXTO_3, 12)
                    y -= 34 * e
            elif "code" in bloco:
                linhas = bloco["code"].split("\n")
                h = len(linhas) * 20 * e + 16 * e
                rj._ret(c0, y - h, c1, y, rj.PAINEL, raio=6 * e)
                for i, linha in enumerate(linhas):
                    rj._txt(c0 + 12 * e, y - 22 * e - i * 20 * e, rj._cortar(linha, c1 - c0 - 24 * e, 13),
                            rj.TEXTO, 13)
                y -= h + 12 * e
            elif "tutorial" in bloco and bloco["tutorial"] in titulos:
                rotulo = _t("tutorial") % titulos[bloco["tutorial"]]
                y -= 4 * e
                rotulo = rj._cortar(rotulo, c1 - c0 - 32 * e, 13)
                r = (c0, y - 34 * e, c0 + rj._largura(rotulo, 13) + 32 * e, y)
                rj._ret(*r, cor=rj.DOURADO, alfa=1.0 if sobre(r) else 0.85, raio=8 * e)
                rj._txt(r[0] + 16 * e, r[1] + 12 * e, rotulo, rj.ESCURO, 13)
                if sobre(area):
                    alvos.append((r, "comecar", (bloco["tutorial"], -1)))
                y -= 42 * e
            elif "ver" in bloco and bloco["ver"] in topicos:
                rotulo = _t("ver") % rt._txt(topicos[bloco["ver"]].get("titulo"))
                y -= 12 * e
                r = (c0, y - 34 * e, c0 + rj._largura(rotulo, 13) + 32 * e, y)
                rj._ret(*r, cor=rj.BORDA if sobre(r) else rj.LATERAL, raio=8 * e)
                rj._txt(r[0] + 16 * e, r[1] + 12 * e, rotulo, rj.TEXTO, 13)
                if sobre(area):
                    alvos.append((r, "topico", bloco["ver"]))
                y -= 46 * e
    visivel = m1 - m0 - 40 * e
    maximo = janela["rolagem_max"]["texto"] = max(0.0, inicio - y - visivel)
    bgl.glDisable(bgl.GL_SCISSOR_TEST)
    if maximo > 0:  # barra de rolagem fina
        altura = area[3] - area[1]
        h = max(30 * e, altura * visivel / (visivel + maximo))
        topo_b = area[3] - (altura - h) * min(janela["rolagem"]["texto"], maximo) / maximo
        rj._ret(x1 - 10 * e, topo_b - h, x1 - 6 * e, topo_b, rj.BORDA, raio=2 * e)



def register():
    pass  # módulo só de apoio da janela de Tutoriais


def unregister():
    pass
