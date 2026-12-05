"""Coordenada "Interior" no editor: opcao no painel Mapping e o comodo falso na 3D View."""
from rodar import py
import sys, pathlib
sys.path.insert(0, str(pathlib.Path(__file__).parent))
from jogo_interior_coordenada import CENA

AJUSTAR = """
import bpy
ob = bpy.data.objects['Plane']
bpy.context.scene.objects.active = ob
ob.select = True
telas = bpy.context.window.screen.areas
v = max((a for a in telas if a.type == 'VIEW_3D'), key=lambda a: a.width).spaces.active
v.viewport_shade = 'TEXTURED'
v.region_3d.view_perspective = 'CAMERA'
p = [a for a in telas if a.type == 'PROPERTIES'][0].spaces.active
p.context = 'TEXTURE'
resultado = [s.identifier for s in ob.active_material.texture_slots[0].bl_rna.properties['texture_coords'].enum_items]
"""


def testar(t):
    arq = t.gerar(CENA % {'grade': 2, 'giro': (0.0, 0.0, 0.0), 'escala': 1.0, 'camera': (0.31, 0.17, 2.0), 'extra': ''})
    e = t.editor(arq)
    py(e, AJUSTAR)
    assert e.pedir('tela', arquivo=str(t.pasta / 'editor.png'))['ok']
