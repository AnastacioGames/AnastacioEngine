"""Cartão de aviso de arquivo antigo (Scene Doctor), no estilo da janela de Tutoriais.

Desenhado pela engine por cima do editor, centralizado, com as cores do tema dos tutoriais
(range_tutorials_janela).  O operador modal segura os eventos: Enter ou o botão dourado
atualizam; Esc ou o outro botão mantêm o arquivo como está.

Uso (anastacio_scene_doctor): abrir(dados, ao_atualizar), com
dados = {"origem": str, "mais_novo": bool, "itens": [(titulo, detalhe)], "notas": int}.
"""
import bgl
import bpy
from bpy.app.translations import pgettext_tip as tip_
from bpy.types import Operator

import range_tutorials as rt
import range_tutorials_janela as J

janela = {}  # vazio = fechado
_pendente = {}


def _fechar():
    if not janela:
        return
    bpy.types.WindowManager.draw_handler_remove(janela["handle"])
    janela.clear()
    rt._redesenhar()


def _desenhar():
    if not janela or bpy.context.window.as_pointer() != janela["janela"]:
        return
    caixa = bgl.Buffer(bgl.GL_INT, 4)
    bgl.glGetIntegerv(bgl.GL_SCISSOR_BOX, caixa)
    ligado = bgl.glIsEnabled(bgl.GL_SCISSOR_TEST)
    try:
        bgl.glEnable(bgl.GL_BLEND)
        _desenhar_tudo()
    finally:
        bgl.glScissor(*list(caixa))
        (bgl.glEnable if ligado else bgl.glDisable)(bgl.GL_SCISSOR_TEST)
        bgl.glDisable(bgl.GL_BLEND)
        bgl.glLineWidth(1.0)


def _desenhar_tudo():
    win = bpy.context.window
    e = rt._escala()
    d = janela["dados"]
    mx, my = janela.get("mouse", (-1, -1))
    alvos = []

    def sobre(r):
        return J._dentro(r, mx, my)

    larg = min(620 * e, win.width - 40 * e)
    pad = 26 * e
    texto_larg = larg - 2 * pad

    # Mede o conteúdo antes de desenhar: a altura segue o número de itens.
    itens = []
    for titulo, detalhe in d["itens"]:
        linhas = J._quebrar(detalhe, texto_larg - 44 * e, 12)[:3]
        itens.append((titulo, linhas, 52 * e + len(linhas) * 17 * e))
    aviso = J._quebrar(tip_("Saving here may drop settings this version does not know."), texto_larg - 52 * e, 13) \
        if d["mais_novo"] else []
    h_aviso = (58 * e + len(aviso) * 17 * e) if d["mais_novo"] else 0
    h_topo = 92 * e
    h_itens = sum(h + 10 * e for _, _, h in itens)
    h_notas = 28 * e if d["notas"] else 0
    h_rodape = 96 * e
    alt = h_topo + 14 * e + h_itens + h_aviso + h_notas + h_rodape
    alt = min(alt, win.height - 40 * e)

    x0, y0 = int((win.width - larg) / 2), int((win.height - alt) / 2)
    x1, y1 = x0 + larg, y0 + alt
    janela["caixa"] = (x0, y0, x1, y1)
    J._ret(x0 - 1, y0 - 1, x1 + 1, y1 + 1, J.BORDA, raio=11 * e)
    J._ret(x0, y0, x1, y1, J.FUNDO, raio=10 * e)

    # ---- topo: cubo, título e quem salvou o arquivo
    m1 = y1 - h_topo
    J._ret(x0, m1, x1, y1, J.PAINEL, raio=10 * e)
    J._ret(x0, m1, x1, m1 + 12 * e, J.PAINEL)
    J._ret(x0, m1, x1, m1 + 1, J.BORDA)
    cy = (m1 + y1) / 2
    if not J._imagem(x0 + pad, cy - 26 * e, x0 + pad + 52 * e, cy + 26 * e):
        J._icone_cubo(x0 + pad + 26 * e, cy, 22 * e, J.DOURADO)
    tx = x0 + pad + 70 * e
    J._txt(tx, cy + 4 * e, tip_("This file has settings from an older version"), J.TEXTO, 17)
    if d["origem"]:
        J._txt(tx, cy - 20 * e, tip_("Saved by: %s") % d["origem"], J.TEXTO_2, 13)

    # ---- itens (de cima para baixo)
    y = m1 - 14 * e
    for titulo, linhas, h in itens:
        r = (x0 + pad, y - h, x1 - pad, y)
        J._ret(*r, cor=J.LATERAL, raio=8 * e)
        J._ret(r[0], r[1] + 8 * e, r[0] + 4 * e, r[3] - 8 * e, J.DOURADO)
        J._txt(r[0] + 20 * e, y - 28 * e, J._cortar(titulo, r[2] - r[0] - 40 * e, 14), J.TEXTO, 14)
        ly = y - 50 * e
        for linha in linhas:
            J._txt(r[0] + 20 * e, ly, linha, J.TEXTO_3, 12)
            ly -= 17 * e
        y -= h + 10 * e

    # ---- aviso de arquivo de versão mais nova
    if d["mais_novo"]:
        r = (x0 + pad, y - h_aviso, x1 - pad, y)
        J._moldura(*r, cor=J.DOURADO, raio=8 * e, espessura=2 * e)
        J._txt(r[0] + 20 * e, y - 28 * e, tip_("Saved by a newer engine version"), J.DOURADO, 14)
        ly = y - 50 * e
        for linha in aviso:
            J._txt(r[0] + 20 * e, ly, linha, J.TEXTO_2, 13)
            ly -= 17 * e
        y -= h_aviso

    if d["notas"]:
        J._txt(x0 + pad, y - 20 * e, tip_("%d more note(s) in Scene Doctor (not changed).") % d["notas"],
               J.TEXTO_3, 12)

    # ---- rodapé: dica e botões
    J._txt(x0 + pad, y0 + 74 * e, tip_("Each change can be reverted in Scene Doctor."), J.TEXTO_3, 12)
    bh = 42 * e
    if d["itens"]:
        r_ok = (x1 - pad - 170 * e, y0 + 18 * e, x1 - pad, y0 + 18 * e + bh)
        J._ret(*r_ok, cor=J.DOURADO, alfa=0.85 if sobre(r_ok) else 1.0, raio=8 * e)
        rot = tip_("Update now")
        J._txt((r_ok[0] + r_ok[2] - J._largura(rot, 15)) / 2, r_ok[1] + 14 * e, rot, J.ESCURO, 15)
        alvos.append((r_ok, "ok"))
        r_no = (r_ok[0] - 12 * e - 190 * e, r_ok[1], r_ok[0] - 12 * e, r_ok[3])
        rot_no = tip_("Keep the file as it is")
    else:
        r_no = (x1 - pad - 150 * e, y0 + 18 * e, x1 - pad, y0 + 18 * e + bh)
        rot_no = tip_("Close")
    J._ret(*r_no, cor=J.BORDA if sobre(r_no) else J.LATERAL, raio=8 * e)
    J._txt((r_no[0] + r_no[2] - J._largura(rot_no, 14)) / 2, r_no[1] + 14 * e, rot_no, J.TEXTO_2, 14)
    alvos.append((r_no, "manter"))
    janela["alvos"] = alvos


class ANASTACIO_OT_card_legado(Operator):
    """Notice about an old file"""
    bl_idname = "wm.anastacio_card_legado"
    bl_label = "Old File Notice"

    def invoke(self, context, event):
        _fechar()
        if rt.estado:
            rt._parar()
        J._aplicar_tema()
        self.chave = object()
        janela.update(chave=self.chave, janela=context.window.as_pointer(), dados=_pendente["dados"],
                      ok=_pendente.get("ok"), alvos=[], mouse=(event.mouse_x, event.mouse_y),
                      handle=bpy.types.WindowManager.draw_handler_add(_desenhar, ()))
        context.window_manager.modal_handler_add(self)
        rt._redesenhar()
        return {'RUNNING_MODAL'}

    def modal(self, context, event):
        if janela.get("chave") is not self.chave:
            return {'CANCELLED'}
        if event.type == 'TIMER':
            return {'PASS_THROUGH'}
        janela["mouse"] = (event.mouse_x, event.mouse_y)
        if event.type == 'ESC' and event.value == 'PRESS':
            return self._acao(context, "manter")
        if event.type in {'RET', 'NUMPAD_ENTER'} and event.value == 'PRESS' and janela["dados"]["itens"]:
            return self._acao(context, "ok")
        if event.type == 'LEFTMOUSE' and event.value == 'PRESS':
            for r, acao in janela["alvos"]:
                if J._dentro(r, event.mouse_x, event.mouse_y):
                    return self._acao(context, acao)
        rt._redesenhar()
        return {'RUNNING_MODAL'}  # modal: o editor por baixo não recebe nada

    def _acao(self, context, acao):
        ok = janela.get("ok")
        _fechar()
        if acao == "ok" and ok:
            ok()
        return {'FINISHED'}


def abrir(dados, ao_atualizar):
    """Abre o cartão; levanta se algo faltar (o chamador usa o diálogo comum)."""
    _pendente.update(dados=dados, ok=ao_atualizar)
    bpy.ops.wm.anastacio_card_legado('INVOKE_DEFAULT')


def register():
    bpy.utils.register_class(ANASTACIO_OT_card_legado)


def unregister():
    if janela:
        bpy.types.WindowManager.draw_handler_remove(janela["handle"])
        janela.clear()
    bpy.utils.unregister_class(ANASTACIO_OT_card_legado)
