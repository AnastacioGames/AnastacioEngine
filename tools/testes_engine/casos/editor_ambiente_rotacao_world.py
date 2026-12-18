"""Girar Rotation/Strength do World (aba World) com a 3D View previewando outro HDRI devolve a view para
"Scene World" (também o Blur): senao a viewport segue a rotação da view e a do World não aparece (relato do musikai)."""
from rodar import py

CODIGO = '''
import bpy
sp = [a.spaces.active for a in bpy.context.screen.areas if a.type == 'VIEW_3D'][0]
sp.viewport_shade = 'MATERIAL'
bpy.ops.world.environment_apply(identifier='SUNSET')
w = bpy.context.scene.world
r = []
sp.environment_preview = 'VOLCANO'
w.environment_rotation = 1.0
r.append(sp.environment_preview)
sp.environment_preview = 'VOLCANO'
w.environment_strength = 2.0
r.append(sp.environment_preview)
sp.environment_preview = 'VOLCANO'
bpy.ops.world.environment_apply(identifier='CITY')
r.append(sp.environment_preview)
sp.environment_preview = 'VOLCANO'
w.texture_slots[0].lod_bias = 2.0
r.append(sp.environment_preview)
resultado = r
'''


def testar(t):
    e = t.editor(t.gerar('pass'))
    r = py(e, CODIGO)
    t.nota(str(r))
    assert r == ['SCENE', 'SCENE', 'SCENE', 'SCENE'], r
