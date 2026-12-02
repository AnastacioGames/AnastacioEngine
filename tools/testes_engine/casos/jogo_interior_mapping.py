"""Preset GLSL Interior Mapping: uma fachada plana mostra quartos (fundo azul, parede verde, piso
vermelho, teto amarelo do atlas 2x2) por raio. Confere que o shader compila e que as quatro cores
aparecem na tela vista de lado."""
import os
from PIL import Image

CENA = '''
import os, mathutils
preset = os.path.join(%(raiz)r, "source", "release", "scripts", "presets", "glsl_nodes", "interior_mapping.glsl")
img = bpy.data.images.new("atlas", 64, 64)
px = []
cores = {(0, 0): (0.1, 0.1, 1.0), (1, 0): (0.1, 1.0, 0.1), (0, 1): (1.0, 0.1, 0.1), (1, 1): (1.0, 1.0, 0.1)}
for y in range(64):
    for x in range(64):
        r, g, b = cores[(x // 32, y // 32)]
        px += [r, g, b, 1.0]
img.pixels = px
img.pack(as_png=True)
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
bpy.ops.mesh.primitive_plane_add(radius=5)
fachada = bpy.context.object
fachada.rotation_euler = (1.5707963, 0, 0)
mat = bpy.data.materials.new("interior")
mat.use_nodes = True
mat.use_shadeless = True
tree = mat.node_tree
for n in list(tree.nodes):
    tree.nodes.remove(n)
texto = bpy.data.texts.new("interior_mapping.glsl")
texto.from_string(open(preset, encoding="utf-8").read())
out = tree.nodes.new("ShaderNodeOutput")
gs = tree.nodes.new("ShaderNodeGLSLScript")
gs.script = texto
tree.interface_update(bpy.context)
gs["img_atlas"] = img
tree.interface_update(bpy.context)
gs.inputs["Dark Rooms"].default_value = 0.0
gs.inputs["Variation"].default_value = 0.0
sh = tree.nodes.new("ShaderNodeMaterial")
sh.material = mat
tree.links.new(gs.outputs["Color"], sh.inputs["Color"])
tree.links.new(sh.outputs["Color"], out.inputs["Color"])
fachada.data.materials.append(mat)
bpy.ops.object.camera_add(location=(1.5, -7, -1.5))
cam = bpy.context.object
cam.rotation_euler = (mathutils.Vector((0, 0, 0)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
bpy.context.scene.camera = cam
'''


def contar(arq):
    import time
    for _ in range(20):
        try:
            im = Image.open(arq).convert('RGB')
            break
        except OSError:
            time.sleep(0.3)
    cont = {'azul': 0, 'verde': 0, 'vermelho': 0, 'amarelo': 0}
    for r, g, b in im.getdata():
        if b > 180 and r < 90 and g < 90: cont['azul'] += 1
        elif g > 180 and r < 90 and b < 90: cont['verde'] += 1
        elif r > 180 and g < 90 and b < 90: cont['vermelho'] += 1
        elif r > 180 and g > 180 and b < 90: cont['amarelo'] += 1
    return cont


MOVER = """
cam = cena().active_camera
cam.worldPosition = (1.5, -7, 4.5)
d = -cam.worldPosition
cam.alignAxisToVect(-d, 2, 1.0)
cam.alignAxisToVect((0, 0, 1), 1, 1.0)
resultado = 1
"""


def testar(t):
    raiz = str(__import__('pathlib').Path(__file__).resolve().parents[3])
    j = t.jogo(t.gerar(CENA % {'raiz': raiz}))
    j.esperar(frames=5)
    # camera abaixo do meio dos quartos: fundo, parede e teto
    baixo = str(t.pasta / 'baixo.png')
    j.tela(arquivo=baixo)
    c1 = contar(baixo)
    t.nota('baixo %s' % c1)
    assert c1['azul'] > 50 and c1['verde'] > 50 and c1['amarelo'] > 50, c1
    # camera acima: piso
    j.py(codigo=MOVER)
    j.esperar(frames=5)
    alto = str(t.pasta / 'alto.png')
    j.tela(arquivo=alto)
    c2 = contar(alto)
    t.nota('alto %s' % c2)
    assert c2['vermelho'] > 50 and c2['azul'] > 50, c2
