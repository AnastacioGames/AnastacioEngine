# Cena de teste: shape keys no runtime (CV5 e CV6 de docs/auditoria-suspeitos.md).
# Uso: AnastacioEngine -b --factory-startup --python criar_cena_shape_keys.py -- <saida.range>
# Rodar: AnastacioRuntime <saida.range>  ->  result_shape_keys.json ao lado da cena (e fecha sozinho).
# 'Anim' tem a acao ShapeAct (valor do key 'Up' de 0 a 1); 'Const' tem o key fixo em 0.5 e nenhuma acao.
# Esperado em "veredito": anim_deforma (altura maxima sobe de ~1 a ~2) e const_altura_1_5 (altura fixa 1.5, sem remarcar a malha).
# No Linux headless (Xvfb) a malha quase nao e desenhada e a altura fica 1.0: la o teste e inconclusivo; rode no Windows.
import sys
import bpy

out = sys.argv[sys.argv.index('--') + 1].replace(chr(92), '/')
res = out.rsplit('/', 1)[0] + '/result_shape_keys.json'
sc = bpy.context.scene
for o in list(sc.objects):
    sc.objects.unlink(o)
sc.render.engine = 'BLENDER_GAME'

def cubo(nome, x, animado, cor):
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
    else:
        k.value = 0.5
    return o

cubo('Anim', -3, True, (1.0, 0.3, 0.3))
cubo('Const', 3, False, (0.3, 0.3, 1.0))
bpy.ops.object.lamp_add(type='SUN', location=(0, 0, 8), rotation=(0.6, 0.2, 0.3))
sc.world = bpy.data.worlds.new('w')
sc.world.mist_settings.use_mist = False
bpy.ops.object.camera_add(location=(0, -6, 0), rotation=(1.5708, 0, 0))
cam = bpy.context.object
sc.camera = cam

t = bpy.data.texts.new('sk.py')
t.write('''
import bge, json
ST = {"f": 0, "anim": [], "const": []}
def altura(o):
    m = o.meshes[0]
    zs = [m.getVertex(s, i).z for s in range(m.numMaterials) for i in range(m.getVertexArrayLength(s))]
    return max(zs) if zs else -1
def tick(cont):
    sc = bge.logic.getCurrentScene(); ST["f"] += 1; f = ST["f"]
    try:
        if f == 1:
            sc.objects["Anim"].playAction("ShapeAct", 1, 30, play_mode=bge.logic.KX_ACTION_MODE_LOOP)
        if f > 5:
            ST["anim"].append(round(altura(sc.objects["Anim"]), 3)); ST["const"].append(round(altura(sc.objects["Const"]), 3))
        if f == 90:
            a, c = ST["anim"], ST["const"]
            v = {"anim_deforma": max(a) - min(a) > 0.5, "const_altura_1_5": all(abs(x - 1.5) < 0.01 for x in c)}
            open("RES", "w").write(json.dumps({"veredito": v, "anim": a, "const": c}))
            bge.logic.endGame()
    except Exception as e:
        open("RES", "w").write(json.dumps({"erro": repr(e)})); bge.logic.endGame()
'''.replace("RES", res))
bpy.ops.logic.controller_add(type='PYTHON', object=cam.name)
c = cam.game.controllers[-1]
c.mode = 'MODULE'
c.module = 'sk.tick'
bpy.ops.logic.sensor_add(type='ALWAYS', object=cam.name)
s = cam.game.sensors[-1]
s.use_pulse_true_level = True
s.link(c)
bpy.ops.wm.save_as_mainfile(filepath=out)
