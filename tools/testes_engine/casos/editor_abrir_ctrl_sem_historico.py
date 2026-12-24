"""Open Recent com Ctrl não registra no histórico; sem Ctrl o arquivo vai para o topo.

Python (bpy.ops) não serve aqui: chamadas por script desligam o histórico. O teste clica no menu de verdade."""
import time

from rodar import py

LER = '''
import os
p = os.path.join(bpy.utils.user_resource('CONFIG'), 'recent-files.txt')
resultado = [os.path.basename(l.strip()) for l in open(p, encoding='utf-8') if l.strip()]
'''
# Posições com o Windows em 100%; testar() multiplica pela escala da tela.
ARQUIVO = (24, 14)       # File
RECENTE = (90, 98)       # Open Recent Project
ITEM_2 = (277, 117)      # segundo da lista


def clicar(e, xy, **mods):
    # fora do Windows nao ha windll; a tela virtual do Linux abre em 100%
    escala = py(e, 'import ctypes\nw = getattr(ctypes, "windll", None)\n'
                   'resultado = w.user32.GetDpiForSystem() / 96 if w else 1.0')
    xy = (round(xy[0] * escala), round(xy[1] * escala))
    e.pedir('evento', tipo='MOUSEMOVE', valor='NOTHING', x=xy[0], y=xy[1])
    time.sleep(0.4)
    for valor in ('PRESS', 'RELEASE'):
        e.pedir('evento', tipo='LEFTMOUSE', valor=valor, x=xy[0], y=xy[1], **mods)
    time.sleep(1.0)


def abrir_segundo(e, **mods):
    clicar(e, ARQUIVO)
    clicar(e, RECENTE)
    clicar(e, ITEM_2, **mods)
    time.sleep(3)


def testar(t):
    b = t.gerar('pass', 'b')
    c = t.gerar('pass', 'c')
    e = t.editor(recentes=[b, c])
    time.sleep(1)
    assert py(e, LER) == ['b.range', 'c.range']
    abrir_segundo(e, ctrl=True)
    assert py(e, "import os\nresultado = os.path.basename(bpy.data.filepath)") == 'c.range'
    assert py(e, LER) == ['b.range', 'c.range'], 'Ctrl registrou no historico'
    abrir_segundo(e)
    assert py(e, LER) == ['c.range', 'b.range'], 'sem Ctrl nao registrou'
