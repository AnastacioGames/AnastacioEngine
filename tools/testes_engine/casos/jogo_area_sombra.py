"""Area Lamp com Use Shadow: escurece o chão sob o cubo, no material comum e no Principled; desligada, não."""
from PIL import Image, ImageChops, ImageStat

CENA = '''
import os

def montar(pbr, sombra):
    sc = bpy.context.scene
    for o in list(sc.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    sc.render.engine = 'BLENDER_GAME'
    mat = bpy.data.materials.new('m')
    if pbr:
        sc.game_settings.use_shading_nodes = True
        mat.use_nodes = True
        n = mat.node_tree.nodes
        for x in list(n):
            n.remove(x)
        b = n.new('ShaderNodeBsdfPrincipled')
        mat.node_tree.links.new(b.outputs[0], n.new('ShaderNodeOutputMaterial').inputs[0])
    bpy.ops.mesh.primitive_plane_add(radius=10, location=(0, 0, 0))
    bpy.context.object.data.materials.append(mat)
    bpy.ops.mesh.primitive_cube_add(radius=0.7, location=(0, 0, 2))
    bpy.context.object.data.materials.append(mat)
    bpy.ops.object.lamp_add(type='AREA', location=(0, 0, 6))
    la = bpy.context.object.data
    assert not la.use_shadow, 'sombra da Area deveria nascer desligada'
    la.size = 1
    la.energy = 0.5
    la.distance = 15
    la.shadow_buffer_clip_start = 0.5
    la.shadow_buffer_clip_end = 30
    la.shadow_buffer_slope_bias = 1.0
    la.use_shadow = sombra
    assert la.use_shadow == sombra
    bpy.ops.object.camera_add(location=(0, -12, 6), rotation=(1.12, 0, 0))
    sc.camera = bpy.context.object


for pbr in (False, True):
    for sombra in (False, True):
        bpy.ops.wm.read_factory_settings()
        montar(pbr, sombra)
        bpy.ops.wm.save_as_mainfile(filepath=os.path.join(os.path.dirname(saida), 'pbr%d_sombra%d.range' % (pbr, sombra)))
'''


def testar(t):
    t.gerar(CENA)
    for pbr in (False, True):
        fotos = []
        for sombra in (False, True):
            nome = 'pbr%d_sombra%d' % (pbr, sombra)
            j = t.jogo(t.pasta / (nome + '.range'), largura=640, altura=360)
            j.esperar(frames=30)
            arq = str(t.pasta / (nome + '.png'))
            j.tela(arquivo=arq)
            j.fechar()
            fotos.append(Image.open(arq).convert('L'))
        dif = ImageChops.subtract(fotos[0], fotos[1])
        escuros = sum(dif.histogram()[20:]) / (dif.size[0] * dif.size[1])
        t.nota('pbr=%s: %.1f%% da tela escureceu, máx %d' % (pbr, escuros * 100, dif.getextrema()[1]))
        assert 0.002 < escuros < 0.4, 'sombra da Area ausente ou cobrindo tudo (%.3f)' % escuros
