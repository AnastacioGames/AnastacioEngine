"""World com imagem equiretangular no jogo: o fundo e o reflexo saem da imagem (os shaders do World
ganharam rotação e força; zero = como antes)."""
from PIL import Image, ImageStat

CENA = '''
import os
sc = bpy.context.scene
ima = bpy.data.images.load(os.path.join(bpy.utils.resource_path('LOCAL'), 'datafiles', 'studiolights', 'forest.exr'))
ima.pack()
tex = bpy.data.textures.new('ceu', 'IMAGE')
tex.image = ima
wo = sc.world
wo.use_sky_real = True
s = wo.texture_slots.add()
s.texture, s.texture_coords = tex, 'EQUIRECT'
s.use_map_horizon, s.use_map_blend = True, False
wo.light_settings.use_environment_light = True
wo.light_settings.environment_color = 'SKY_TEXTURE'
'''


def testar(t):
    j = t.jogo(t.gerar(CENA), largura=640, altura=360)
    j.esperar(frames=30)
    png = str(t.pasta / 'jogo.png')
    j.tela(arquivo=png)
    desvio = ImageStat.Stat(Image.open(png).convert('L')).stddev[0]
    t.nota('jogo: %s, desvio %.1f' % (png, desvio))
    assert desvio > 20, 'o fundo não apareceu'
