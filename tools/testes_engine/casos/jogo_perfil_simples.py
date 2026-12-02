"""Material Profile Simple (Material > Game > use_simple_profile): o shader compila e roda sem PCSS, sol em
cascata, Probe Volume por pixel e SSS legado. Conferido: o jogo abre, desenha, e o SSS (forte, de propósito)
some do material em Simple."""
from PIL import Image, ImageChops

CENA = '''
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
bpy.ops.mesh.primitive_uv_sphere_add(location=(0, 0, 0))
bpy.ops.object.shade_smooth()
esfera = bpy.context.object
mat = bpy.data.materials.new("sss")
mat.diffuse_color = (0.8, 0.2, 0.2)
mat.subsurface_scattering.use = True
mat.subsurface_scattering.scale = 5.0
mat.subsurface_scattering.radius = (4.0, 1.0, 0.5)
esfera.data.materials.append(mat)
bpy.ops.object.lamp_add(type='SUN', location=(3, -3, 6), rotation=(0.6, 0.3, 0.8))
bpy.ops.object.camera_add(location=(0, -5, 0.5), rotation=(1.5707963, 0, 0))
bpy.context.scene.camera = bpy.context.object
'''

SIMPLE = '''
m = bpy.data.materials['sss']
'''


def testar(t):
    cena = t.gerar(CENA)
    j = t.jogo(cena)
    j.esperar(frames=5)
    a = str(t.pasta / 'standard.png')
    j.tela(arquivo=a)
    j.fechar()
    cena2 = t.gerar(CENA + "\nbpy.data.materials['sss'].use_simple_profile = True\n", nome='cena_simple')
    j2 = t.jogo(cena2)
    j2.esperar(frames=5)
    b = str(t.pasta / 'simple.png')
    j2.tela(arquivo=b)
    import time
    time.sleep(1)
    ia, ib = Image.open(a).convert('RGB'), Image.open(b).convert('RGB')
    assert ia.getbbox() and ib.getbbox(), 'tela preta'
    dif = ImageChops.difference(ia, ib).getbbox()
    t.nota('diferenca standard x simple: %s' % (dif,))
    assert dif, 'Simple desenhou igual ao Standard com SSS forte: o perfil não está agindo'
