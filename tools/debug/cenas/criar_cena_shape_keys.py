# Cena de teste: shape keys no runtime (CV5 e CV6 de docs/auditoria-suspeitos.md).
# Uso: AnastacioEngine -b --factory-startup --python criar_cena_shape_keys.py -- <saida.range>
# Rodar: AnastacioRuntime <saida.range>  ->  result_shape_keys.json ao lado da cena (e fecha sozinho).
# 'Anim' tem a acao ShapeAct (valor do key 'Up' de 0 a 1); 'Const' tem a acao ConstAct (key parado em 0.5);
# 'Ref' (verde) nao tem shape key e da a escala.
# Mede pelos screenshots: getVertex le a malha original, nao a copia que o deformer altera.
# Esperado em "veredito": anim_deforma (Anim cresce entre os frames 8 e 22) e const_altura_1_25 (Const = 1.25 x Ref).
# Precisa de janela com desenho: no Linux headless (Xvfb) o resultado e inconclusivo; rode no Windows.
# 'Fixo' (amarelo) tem o key em 0.5 e nenhuma acao: o valor salvo deve valer (fixo_altura_1_25).
# Builds anteriores a 2026-12-13 ignoravam o valor salvo sem acao (o objeto nao entrava na lista de animados).
import sys
import bpy

out = sys.argv[sys.argv.index('--') + 1].replace(chr(92), '/')
res = out.rsplit('/', 1)[0] + '/result_shape_keys.json'
sc = bpy.context.scene
for o in list(sc.objects):
    sc.objects.unlink(o)
sc.render.engine = 'BLENDER_GAME'

def cubo(nome, x, animado, cor, sem_acao=False):
    bpy.ops.mesh.primitive_cube_add(location=(x, 6, 0))
    o = bpy.context.object
    o.name = nome
    m = bpy.data.materials.new(nome)
    m.diffuse_color = cor
    o.data.materials.append(m)
    o.shape_key_add('Basis')
    k = o.shape_key_add('Up')
    for v in k.data:
        if v.co.z > 0:
            v.co.z += 1.0
    if animado:
        K = o.data.shape_keys
        k.value = 0.0
        K.keyframe_insert('key_blocks["Up"].value', frame=1)
        k.value = 1.0
        K.keyframe_insert('key_blocks["Up"].value', frame=30)
        K.animation_data.action.name = 'ShapeAct'
    elif sem_acao:
        k.value = 0.5
    else:
        K = o.data.shape_keys
        k.value = 0.5
        K.keyframe_insert('key_blocks["Up"].value', frame=1)
        K.keyframe_insert('key_blocks["Up"].value', frame=30)
        K.animation_data.action.name = 'ConstAct'
    return o

cubo('Anim', -3, True, (1.0, 0.3, 0.3))
cubo('Const', 3, False, (0.3, 0.3, 1.0))
cubo('Fixo', 6, False, (1.0, 1.0, 0.3), True)
bpy.ops.mesh.primitive_cube_add(location=(0, 6, 0))
ref = bpy.context.object
ref.name = 'Ref'
m = bpy.data.materials.new('Ref')
m.diffuse_color = (0.3, 1.0, 0.3)
ref.data.materials.append(m)
bpy.ops.object.lamp_add(type='SUN', location=(0, 0, 8), rotation=(0.6, 0.2, 0.3))
sc.world = bpy.data.worlds.new('w')
sc.world.mist_settings.use_mist = False
bpy.ops.object.camera_add(location=(1.5, -6, 0), rotation=(1.5708, 0, 0))
cam = bpy.context.object
cam.data.lens = 16
sc.camera = cam

t = bpy.data.texts.new('sk.py')
t.write('''
import bge, json
ST = {"f": 0}
def alturas(path):
    img = bge.texture.ImageFFmpeg(path)
    img.scale = False
    data = bytes(bge.texture.imageToArray(img, "RGBA"))
    w, h = img.size
    linhas = [set(), set(), set(), set()]  # vermelho, verde, azul dominante e amarelo
    for y in range(h):
        row = data[y * w * 4:(y + 1) * w * 4]
        for x in range(0, w * 4, 16):
            px = row[x:x + 3]
            for c in range(3):
                if px[c] > max(px[(c + 1) % 3], px[(c + 2) % 3]) + 25:
                    linhas[c].add(y)
            if px[0] > px[2] + 25 and px[1] > px[2] + 25 and abs(px[0] - px[1]) < 40:
                linhas[3].add(y)
    return [len(n) for n in linhas]
def tick(cont):
    sc = bge.logic.getCurrentScene(); ST["f"] += 1; f = ST["f"]
    try:
        if f == 1:
            for nome, acao in (("Anim", "ShapeAct"), ("Const", "ConstAct")):
                sc.objects[nome].playAction(acao, 1, 30, play_mode=bge.logic.KX_ACTION_MODE_LOOP)
        if f in (8, 22):
            bge.render.makeScreenshot("SHOT%d.png" % f)
        if f == 90:
            (a8, r8, c8, f8), (a22, r22, c22, f22) = alturas("SHOT8.png"), alturas("SHOT22.png")
            v = {"anim_deforma": a22 - a8 > 0.2 * r22,
                 "const_altura_1_25": all(abs(c / r - 1.25) < 0.04 for c, r in ((c8, r8), (c22, r22))),
                 "fixo_altura_1_25": all(abs(c / r - 1.25) < 0.05 for c, r in ((f8, r8), (f22, r22)))}
            open("RES", "w").write(json.dumps({"veredito": v, "px_anim_ref_const_fixo": {"8": [a8, r8, c8, f8], "22": [a22, r22, c22, f22]}}))
            bge.logic.endGame()
    except Exception as e:
        open("RES", "w").write(json.dumps({"erro": repr(e)})); bge.logic.endGame()
'''.replace("RES", res).replace("SHOT", out.rsplit('/', 1)[0] + '/shot_'))
bpy.ops.logic.controller_add(type='PYTHON', object=cam.name)
c = cam.game.controllers[-1]
c.mode = 'MODULE'
c.module = 'sk.tick'
bpy.ops.logic.sensor_add(type='ALWAYS', object=cam.name)
s = cam.game.sensors[-1]
s.use_pulse_true_level = True
s.link(c)
bpy.ops.wm.save_as_mainfile(filepath=out)
