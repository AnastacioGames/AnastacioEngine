"""Prévia de ambiente (HDRI) no shading Material: cada ambiente embutido pinta o fundo e ilumina os
materiais sem alterar o World da cena; rotação, força, opacidade e luzes da cena mudam a imagem."""
from PIL import Image, ImageChops, ImageStat
from rodar import py

CENA = '''
sc = bpy.context.scene
sc.render.resolution_x, sc.render.resolution_y, sc.render.resolution_percentage = 960, 540, 100
def mat(nome, cor, mirror):
    m = bpy.data.materials.new(nome)
    m.diffuse_color = cor
    return m
bpy.ops.mesh.primitive_uv_sphere_add(location=(-1.5, 0, 0), segments=48, ring_count=24)
bpy.ops.object.shade_smooth()
bpy.context.object.data.materials.append(mat('fosco', (0.6, 0.6, 0.6), False))
bpy.ops.mesh.primitive_uv_sphere_add(location=(1.5, 0, 0), segments=48, ring_count=24)
bpy.ops.object.shade_smooth()
m = mat('cromo', (0.8, 0.8, 0.8), True)
m.use_nodes = True
nt = m.node_tree
nt.nodes.clear()
g = nt.nodes.new('ShaderNodeBsdfGlossy')
g.inputs['Roughness'].default_value = 0.0
o = nt.nodes.new('ShaderNodeOutputMaterial')
nt.links.new(g.outputs[0], o.inputs[0])
bpy.context.object.data.materials.append(m)
'''

RENDER = '''
import bpy
for a in bpy.context.screen.areas:
    if a.type == 'VIEW_3D':
        sp = a.spaces.active
        sp.region_3d.view_perspective = 'CAMERA'
        sp.viewport_shade = 'MATERIAL'
        sp.show_only_render = True
        sp.environment_preview = %r
        sp.environment_rotation = %f
        sp.environment_strength = %f
        sp.environment_opacity = %f
        sp.environment_scene_lights = %r
        sp.environment_blur = 0.2
        ov = dict(bpy.context.copy(), area=a, region=[r for r in a.regions if r.type == 'WINDOW'][0])
bpy.ops.render.opengl(ov, view_context=True)
bpy.data.images['Render Result'].save_render(r'%s')
resultado = [bpy.context.scene.world.name if bpy.context.scene.world else None, len(bpy.data.worlds), len(bpy.data.images)]
'''


def media(png):
    return ImageStat.Stat(Image.open(png).convert('L')).mean[0]


def diferenca(a, b):
    return ImageStat.Stat(ImageChops.difference(Image.open(a).convert('L'), Image.open(b).convert('L'))).mean[0]


def testar(t):
    e = t.editor(t.gerar(CENA))

    def foto(nome, env='SCENE', rot=0.0, forca=1.0, opac=1.0, luzes=False):
        png = str(t.pasta / (nome + '.png'))
        info = py(e, RENDER % (env, rot, forca, opac, luzes, png))
        return png, info

    cena, antes = foto('cena')
    ambientes = ['FOREST', 'CITY', 'COURTYARD', 'INTERIOR', 'NIGHT', 'STUDIO', 'SUNRISE', 'SUNSET',
                 'DESERT', 'SNOW', 'SPACE', 'UNDERWATER', 'VOLCANO', 'NEON', 'FANTASY', 'TOON', 'CITY_NIGHT',
                 'MOUNTAIN_CITY']
    fotos = {n: foto(n.lower(), n)[0] for n in ambientes}
    floresta = fotos['FOREST']
    t.nota('médias: cena %.1f, ' % media(cena) + ', '.join('%s %.1f' % (n, media(p)) for n, p in fotos.items()))
    assert diferenca(cena, floresta) > 10, 'o ambiente não apareceu'
    assert diferenca(floresta, foto('girado', 'FOREST', rot=3.14159)[0]) > 5, 'rotação sem efeito'
    assert media(foto('forte', 'FOREST', forca=2.0)[0]) > media(floresta) + 10, 'força sem efeito'
    assert diferenca(floresta, foto('opaco0', 'FOREST', opac=0.0)[0]) > 5, 'opacidade sem efeito'
    foto('comluz', 'FOREST', luzes=True)
    volta, depois = foto('volta')
    assert diferenca(cena, volta) < 2, 'a cena não voltou ao normal'
    t.nota('World/contagens antes %s depois %s' % (antes, depois))
    assert antes == depois, 'a prévia alterou os dados do arquivo'
