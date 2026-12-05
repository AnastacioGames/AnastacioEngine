"""Bake Interior Room: um comodo 3D de cores chapadas (4 x 2 x 3, nao quadrado), com um movel e uma
cortina planos. O jogo com o comodo de verdade e o jogo so com a janela assada tem de dar quase a
mesma imagem, com a camera fora do eixo."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from jogo_interior_coordenada import abrir, nome_cor

CENA = '''
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
cena = bpy.context.scene
cena.render.engine = 'BLENDER_GAME'

def quad(nome, cor, pontos, camada='ROOM'):
    me = bpy.data.meshes.new(nome)
    me.from_pydata(pontos, [], [(0, 1, 2, 3)])
    me.update()
    m = bpy.data.materials.new(nome)
    m.diffuse_color = cor
    m.diffuse_intensity = 1.0
    m.use_shadeless = True
    m.game_settings.use_backface_culling = False
    me.materials.append(m)
    ob = bpy.data.objects.new(nome, me)
    cena.objects.link(ob)
    ob.interior_bake_layer = camada
    return ob

def de_frente(y, x0, x1, z0, z1):
    return [(x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)]

# comodo: x -2..2, z -1..1, y 0..3 (a abertura em y = 0)
comodo = [
    quad("fundo", (0, 0, 1), de_frente(3, -2, 2, -1, 1)),
    quad("esquerda", (1, 0, 0), [(-2, 0, -1), (-2, 3, -1), (-2, 3, 1), (-2, 0, 1)]),
    quad("direita", (0, 1, 0), [(2, 0, -1), (2, 3, -1), (2, 3, 1), (2, 0, 1)]),
    quad("piso", (1, 1, 0), [(-2, 0, -1), (2, 0, -1), (2, 3, -1), (-2, 3, -1)]),
    quad("teto", (1, 0, 1), [(-2, 0, 1), (2, 0, 1), (2, 3, 1), (-2, 3, 1)]),
    quad("movel", (1, 1, 1), de_frente(1.8, -1.2, 0.4, -1, 0), 'MIDDLE'),
    quad("cortina", (0, 0, 0), de_frente(0.3, 1.2, 2, -1, 1), 'FRONT'),
]
janela = quad("janela", (1, 1, 1), de_frente(0, -2, 2, -1, 1))
janela.data.materials.clear()
janela.data.uv_textures.new("UVMap")
for k, li in enumerate(janela.data.polygons[0].loop_indices):
    janela.data.uv_layers[0].data[li].uv = ((0, 0), (1, 0), (1, 1), (0, 1))[k]

if %(assar)s:
    cena.interior_bake_material = %(material)r
    bpy.ops.object.select_all(action='DESELECT')
    for ob in comodo + [janela]:
        ob.select = True
    # o botao cria a janela: so o comodo selecionado
    cena.objects.unlink(janela)
    cena.objects.active = comodo[0]
    cena.update()
    # uma textura do usuario com o mesmo nome nao pode ser tocada
    minha = bpy.data.textures.new("janela_room", 'CLOUDS')
    antes = (cena.render.engine, cena.render.resolution_x, cena.camera)
    assert bpy.ops.object.bake_interior_room('EXEC_DEFAULT', resolution='512') == {'FINISHED'}
    assert (cena.render.engine, cena.render.resolution_x, cena.camera) == antes
    assert not any(ob.hide_render for ob in cena.objects)
    janela = cena.objects.active
    assert 'interior_window' in janela and janela.location.x > 2
    janela.location = (0, 0, 0)  # no lugar da abertura, para comparar
    for ob in comodo:
        ob.select = True
    # assar de novo atualiza a mesma janela, sem duplicar imagens
    total = len(cena.objects)
    if cena.interior_bake_material == 'PBR':  # um no do usuario sobrevive ao novo bake
        janela.active_material.node_tree.nodes.new('ShaderNodeValue').name = 'meu'
    assert bpy.ops.object.bake_interior_room('EXEC_DEFAULT', resolution='512') == {'FINISHED'}
    assert len(cena.objects) == total
    assert len([i for i in bpy.data.images if 'interior_bake' in i]) == 3
    assert minha.type == 'CLOUDS' and 'interior_bake' not in minha
    mat = janela.active_material
    if cena.interior_bake_material == 'PBR':
        no = next(n for n in mat.node_tree.nodes if n.bl_idname == 'ShaderNodeGLSLScript')
        assert 'meu' in mat.node_tree.nodes
        assert cena.game_settings.use_shading_nodes and no['img_room'] and no['img_layer1'] and no['img_layer2']
        assert abs(no.inputs['Depth'].default_value - 1.5) < 0.01 \\
            and abs(no.inputs['Layer1 Depth'].default_value - 0.6) < 0.01 \\
            and abs(no.inputs['Layer2 Depth'].default_value - 0.1) < 0.01
    else:
        slots = [s for s in mat.texture_slots if s]
        assert [s.texture['interior_bake'] for s in slots] == ['ROOM', 'MIDDLE', 'FRONT'], slots
        assert abs(slots[0].interior_depth - 1.5) < 0.01 and abs(slots[1].interior_layer - 0.6) < 0.01 \\
            and abs(slots[2].interior_layer - 0.1) < 0.01
    for ob in comodo:
        cena.objects.unlink(ob)
else:
    cena.objects.unlink(janela)

dados = bpy.data.cameras.new("c")
dados.lens = 16.0
cam = bpy.data.objects.new("c", dados)
cena.objects.link(cam)
cena.camera = cam
cam.location = (0.7, -2.5, 0.3)
cam.rotation_euler = (1.5707963, 0, 0)
'''


def foto(t, assar, nome, material='CLASSIC'):
    j = t.jogo(t.gerar(CENA % {'assar': assar, 'material': material}, nome=nome))
    j.esperar(frames=5)
    arq = str(t.pasta / (nome + '.png'))
    j.tela(arquivo=arq)
    im = abrir(arq)
    j.fechar()
    return im


def testar(t):
    real = foto(t, False, 'real')
    w, h = real.size
    # abertura na tela: lente 16, a metade da largura vale a distancia (2.5)
    px = w / 2 / 2.5
    x0, x1 = int(w / 2 + (-2 - 0.7) * px), int(w / 2 + (2 - 0.7) * px)
    y0, y1 = int(h / 2 - (1 - 0.3) * px), int(h / 2 - (-1 - 0.3) * px)
    for nome, material in (('classico', 'CLASSIC'), ('pbr', 'PBR')):
        assado = foto(t, True, nome, material)
        total = fora = 0
        cores = set()
        for y in range(max(y0, 0) + 3, min(y1, h) - 3, 2):
            for x in range(max(x0, 0) + 3, min(x1, w) - 3, 2):
                viz = {nome_cor(real.getpixel((x + a, y + b))) for a in (-3, 0, 3) for b in (-3, 0, 3)}
                if len(viz) == 1:  # longe das bordas: um texel de 512 px pode cair de qualquer lado
                    total += 1
                    cor = viz.pop()
                    cores.add(cor)
                    fora += nome_cor(assado.getpixel((x, y))) != cor
        t.nota('%s: %d de %d pixels fora; cores %s' % (nome, fora, total, sorted(cores)))
        assert len(cores) >= 6, cores
        assert total > 10000 and fora < total / 500, (nome, fora, total)
