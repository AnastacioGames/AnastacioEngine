"""Impostor de Caixa de um predio com janelas Interior: o card tem de mostrar o mesmo comodo (paralaxe,
sorteio, camadas) que o predio de verdade, visto da mesma camera."""
from pathlib import Path

from PIL import Image, ImageChops

# reaproveita a foto do comodo, as camadas e a leitura da tela do teste da coordenada
BASE = {}
exec(Path(__file__).with_name('jogo_interior_coordenada.py').read_text(encoding='utf-8'), BASE)

CENA = '''
import mathutils
from mathutils import Vector
N = 256
def imagem(nome, funcao):
    img = bpy.data.images.new(nome, N, N, alpha=True)
    px = []
    for j in range(N):
        for i in range(N):
            px += funcao((i + 0.5) / N * 2 - 1, (j + 0.5) / N * 2 - 1)
    img.pixels = px
    img.pack(as_png=True)
    t = bpy.data.textures.new(nome, 'IMAGE')
    t.image = img
    return t
def foto(x, y):
    if max(abs(x), abs(y)) < 0.5: return (0.2, 0.4, 1.0, 1.0)
    if abs(x) > abs(y): return (1.0, 0.0, 0.0, 1.0) if x < 0 else (0.0, 1.0, 0.0, 1.0)
    return (1.0, 1.0, 0.0, 1.0) if y < 0 else (1.0, 0.0, 1.0, 1.0)
def cartao(x0, x1, y0, y1, cor):
    return lambda x, y: cor + (1.0,) if x0 < x < x1 and y0 < y < y1 else (0.0, 0.0, 0.0, 0.0)
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
scene = bpy.context.scene
scene.render.engine = 'BLENDER_GAME'
scene.world.mist_settings.use_mist = False
scene.world.horizon_color = (0.25, 0.25, 0.25)

parede = bpy.data.materials.new('parede')
parede.use_shadeless = True
parede.diffuse_color = (0.5, 0.2, 0.1)
janela = bpy.data.materials.new('janela')
janela.use_shadeless = True
def slot(tex, **kw):
    s = janela.texture_slots.add()
    s.texture = tex
    s.texture_coords = 'INTERIOR'
    for k, v in kw.items():
        setattr(s, k, v)
slot(imagem('foto', foto), scale=(2, 1, 1), interior_random_mirror=1.0, interior_dark_rooms=0.5)
slot(imagem('movel', cartao(-0.6, 0.2, -1.0, 0.0, (0.8, 0.5, 0.2))), interior_layer=0.6)
slot(imagem('cortina', cartao(0.4, 1.0, -1.0, 1.0, (0.0, 0.0, 0.0))), interior_layer=0.15)

# cubo de lado 3; cada face = 3x3 quadrados, janela (2 comodos lado a lado) na faixa do meio
H = 1.5
EIXOS = (((0, -1, 0), (1, 0, 0), (0, 0, 1)), ((0, 1, 0), (-1, 0, 0), (0, 0, 1)),
         ((1, 0, 0), (0, 1, 0), (0, 0, 1)), ((-1, 0, 0), (0, -1, 0), (0, 0, 1)),
         ((0, 0, 1), (1, 0, 0), (0, 1, 0)), ((0, 0, -1), (1, 0, 0), (0, -1, 0)))
verts, faces, uvs, mats = [], [], [], []
for n, u, v in EIXOS:
    n, u, v = Vector(n), Vector(u), Vector(v)
    cu, cv = (-H, -1.2, 1.2, H), (-H, -0.7, 0.7, H)
    for i in range(3):
        for j in range(3):
            cantos = ((cu[i], cv[j]), (cu[i + 1], cv[j]), (cu[i + 1], cv[j + 1]), (cu[i], cv[j + 1]))
            faces.append(tuple(range(len(verts), len(verts) + 4)))
            verts += [tuple(n * H + u * a + v * b) for a, b in cantos]
            uvs.append(((0, 0), (1, 0), (1, 1), (0, 1)))
            mats.append(1 if i == 1 and j == 1 else 0)
me = bpy.data.meshes.new('predio')
me.from_pydata(verts, [], faces)
me.materials.append(parede)
me.materials.append(janela)
me.uv_textures.new('UVMap')
for p, m, uv in zip(me.polygons, mats, uvs):
    p.material_index = m
    for k, li in enumerate(p.loop_indices):
        me.uv_layers[0].data[li].uv = uv[k]
me.update()
ob = bpy.data.objects.new('predio', me)
scene.objects.link(ob)

cam_data = bpy.data.cameras.new('c')
cam_data.lens = 32.0
cam = bpy.data.objects.new('c', cam_data)
scene.objects.link(cam)
scene.camera = cam
cam.location = %(camera)r
cam.rotation_euler = (-Vector(%(camera)r)).to_track_quat('-Z', 'Y').to_euler()
if %(pbr)r:  # os mesmos materiais em nos: parede em Emission e janela com interior_room.glsl
    scene.game_settings.use_shading_nodes = True
    from bl_operators import anastacio_interior_bake as assar_sala, anastacio_box_impostor as caixa
    def emissao(mat, cor):
        mat.use_nodes = True
        mat.node_tree.nodes.clear()
        e = mat.node_tree.nodes.new('ShaderNodeEmission')
        e.inputs['Color'].default_value = cor + (1.0,)
        out = mat.node_tree.nodes.new('ShaderNodeOutputMaterial')
        mat.node_tree.links.new(e.outputs[0], out.inputs['Surface'])
    emissao(parede, (0.21, 0.033, 0.01))
    if %(luz)r:  # parede iluminada: a janela tem de continuar com a luz da foto
        nos = parede.node_tree.nodes
        bsdf = nos.new('ShaderNodeBsdfPrincipled')
        bsdf.inputs['Base Color'].default_value = (0.21, 0.033, 0.01, 1.0)
        no_saida = next(n for n in nos if n.bl_idname == 'ShaderNodeOutputMaterial')
        parede.node_tree.links.new(bsdf.outputs['BSDF'], no_saida.inputs['Surface'])
        sol = bpy.data.lamps.new('sol', 'SUN')
        sol.energy = 3.0
        lampada = bpy.data.objects.new('sol', sol)
        scene.objects.link(lampada)
        lampada.rotation_euler = (0.8, 0.0, 0.6)
    imagens = [s.texture.image for s in janela.texture_slots if s]
    janela.use_nodes = True
    assar_sala._setup_nodes(janela, caixa._impostor_text('interior_room.glsl'),
                            [('ROOM', imagens[0], 0.0), ('MIDDLE', imagens[1], 0.6), ('FRONT', imagens[2], 0.15)],
                            1.0, 0.5)
    tree = janela.node_tree
    no = next(n for n in tree.nodes if n.bl_idname == 'ShaderNodeGLSLScript')
    no.inputs['Random Mirror'].default_value = 1.0
    no.inputs['Dark Rooms'].default_value = 0.5
    coord = next(n for n in tree.nodes if n.bl_idname == 'ShaderNodeTexCoord')
    mapa = tree.nodes.new('ShaderNodeMapping')  # 2 comodos por janela, como o Scale do slot classico
    mapa.vector_type = 'POINT'
    mapa.inputs['Scale'].default_value = (2, 1, 1)
    tree.links.new(coord.outputs['UV'], mapa.inputs['Vector'])
    tree.links.new(mapa.outputs[0], no.inputs['UV'])
    # o impostor so le valores fixos: ligados, a janela fica de fora (sem erro)
    from bl_operators import anastacio_impostor_interior as leitor
    assert leitor.room_slots(janela) and not leitor.unreadable(janela)
    valor = tree.nodes.new('ShaderNodeValue')
    ligacao = tree.links.new(valor.outputs[0], no.inputs['Depth'])
    assert leitor.room_slots(janela) is None and leitor.unreadable(janela)
    tree.links.remove(ligacao)
    no.inputs['Depth'].default_value = 1.0
scene.update()
if %(assar)r:
    scene.objects.active = ob
    ob.select = True
    assert 'FINISHED' in bpy.ops.object.bake_box_impostor(resolution='256', mode='AUTO', use_lod=False)
    assert bpy.data.images.get('predio_imp_interior'), 'sem dados de janela'
    scene.objects.unlink(ob)
'''


def testar(t):
    for nome, camera, pbr, luz in (('frente', (1.0, -9.0, 0.8), False, False), ('quina', (6.0, -7.0, 3.5), False, False),
                                   ('pbr', (6.0, -7.0, 3.5), True, False), ('pbr_sol', (6.0, -7.0, 3.5), True, True)):
        telas = {}
        for assar in (False, True):
            chave = '%s_%s' % (nome, 'card' if assar else 'real')
            j = t.jogo(t.gerar(CENA % {'camera': camera, 'assar': assar, 'pbr': pbr, 'luz': luz}, nome=chave))
            j.esperar(frames=5)
            arq = str(t.pasta / (chave + '.png'))
            j.tela(arquivo=arq)
            telas[assar] = BASE['abrir'](arq)
            j.fechar()
        real, card = telas[False], telas[True]
        dif = ImageChops.difference(real, card).convert('L').point(lambda v: 255 if v > 40 else 0)
        dif.save(str(t.pasta / (nome + '_dif.png')))
        if nome == 'pbr':
            sem_luz = real
        if luz:
            # So as janelas (iguais com e sem o Sol no predio real): o comodo nao pode receber a luz da parede.
            igual = ImageChops.difference(real, sem_luz).convert('L').point(lambda v: 255 if v < 6 else 0)
            janelas = [m and max(c) - min(c) > 60 for m, c in zip(igual.getdata(), real.getdata())]
            pixels, ruins = sum(janelas), sum(1 for m, v in zip(janelas, dif.getdata()) if m and v)
            t.nota('%s janelas: %d de %d pixels fora' % (nome, ruins, pixels))
            assert 20000 < pixels and ruins < pixels * 0.02, (nome, ruins, pixels)
            continue
        # o ceu e um degrade quase cinza; o predio tem cores fortes
        pixels = sum(1 for c in real.getdata() if max(c) - min(c) > 60)
        ruins = sum(1 for v in dif.getdata() if v)
        t.nota('%s %d de %d pixels fora (%s)' % (nome, ruins, pixels, t.pasta))
        # contornos (bordas de parede, janela e silhueta) caem em texels diferentes
        assert 50000 < pixels and ruins < pixels * 0.02, (nome, ruins, pixels)
