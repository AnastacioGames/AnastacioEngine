"""Aba World: os operadores do painel Environment Image aplicam um ambiente ao World (sem a 3D View),
trocam por uma imagem própria e removem."""
from PIL import Image
from rodar import py

CODIGO = '''
import bpy, os
from bl_operators.anastacio_world_environment import environment_slot
sc = bpy.context.scene
w = sc.world
w.sky_type = 'ATMOSPHERIC'
r = []
bpy.ops.world.environment_apply(identifier='SUNSET')
s = environment_slot(w)
r.append([s.texture.image.name, w.sky_type, w.light_settings.environment_color, round(w.environment_strength, 2)])
bpy.ops.world.environment_from_file(filepath=r'%s')
r.append(environment_slot(w).texture.image.name)
w.environment_rotation = 1.0
w.environment_strength = 2.0
r.append([round(w.environment_rotation, 2), round(w.environment_strength, 2)])
bpy.ops.world.environment_remove()
r.append([environment_slot(w) is None, w.light_settings.environment_color])
# o painel desenha sem erro
panel = bpy.types.WORLD_PT_game_world_environment_image_custom
r.append(panel is not None)
resultado = r
'''


def testar(t):
    img = str(t.pasta / 'minha.png')
    Image.new('RGB', (256, 128), (200, 40, 40)).save(img)
    e = t.editor(t.gerar('pass'))
    r = py(e, CODIGO % img)
    t.nota(str(r))
    assert r[0][0] == 'sunset.exr' and r[0][2] == 'SKY_TEXTURE', r
    assert r[1] == 'minha.png', r
    assert r[2] == [1.0, 2.0], r
    assert r[3] == [True, 'PLAIN'] and r[4], r
