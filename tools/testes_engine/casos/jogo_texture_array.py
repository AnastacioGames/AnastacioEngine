"""Texture Array no GLSL Script: "@param ground: image_array(4)" lê uma imagem de 4 tiles empilhados
como sampler2DArray (img_ground(uv, camada)). Um plano mostra 4 faixas, uma por camada
(vermelho, verde, azul, amarelo, da esquerda para a direita) e conferimos as cores na tela."""
from PIL import Image

GLSL = '''// @name Array Test
// @output color
// @surface
// @param ground: image_array(4)

vec4 node(vec2 uv)
{
    int layer = int(floor(clamp((script_surf_pos.x + 2.0) / 4.0, 0.0, 0.999) * 4.0));
    return img_ground(vec2(0.5, 0.5), layer);
}
'''

CENA = '''
import mathutils
img = bpy.data.images.new("tiles", 64, 256)
cores = [(1.0, 0.1, 0.1), (0.1, 1.0, 0.1), (0.1, 0.1, 1.0), (1.0, 1.0, 0.1)]
px = []
for y in range(256):
    r, g, b = cores[y // 64]
    for x in range(64):
        px += [r, g, b, 1.0]
img.pixels = px
img.pack(as_png=True)
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
bpy.ops.mesh.primitive_plane_add(radius=2, location=(0, 0, 0))
plano = bpy.context.object
plano.rotation_euler = (1.5707963, 0, 0)
mat = bpy.data.materials.new("arr")
mat.use_nodes = True
mat.use_shadeless = True
tree = mat.node_tree
for n in list(tree.nodes):
    tree.nodes.remove(n)
texto = bpy.data.texts.new("array_test.glsl")
texto.from_string(%(glsl)r)
out = tree.nodes.new("ShaderNodeOutput")
gs = tree.nodes.new("ShaderNodeGLSLScript")
gs.script = texto
tree.interface_update(bpy.context)
gs["img_ground"] = img
tree.interface_update(bpy.context)
sh = tree.nodes.new("ShaderNodeMaterial")
sh.material = mat
tree.links.new(gs.outputs["Color"], sh.inputs["Color"])
tree.links.new(sh.outputs["Color"], out.inputs["Color"])
plano.data.materials.append(mat)
bpy.ops.object.camera_add(location=(0, -6, 0))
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
    c = {'vermelho': 0, 'verde': 0, 'azul': 0, 'amarelo': 0}
    for r, g, b in im.getdata():
        if r > 200 and g < 140 and b < 140: c['vermelho'] += 1
        elif g > 200 and r < 140 and b < 140: c['verde'] += 1
        elif b > 200 and r < 140 and g < 140: c['azul'] += 1
        elif r > 200 and g > 200 and b < 140: c['amarelo'] += 1
    return c


def testar(t):
    j = t.jogo(t.gerar(CENA % {'glsl': GLSL}))
    j.esperar(frames=8)
    arq = str(t.pasta / 'array.png')
    j.tela(arquivo=arq)
    j.fechar()
    c = contar(arq)
    t.nota('array %s (print: %s)' % (c, arq))
    for cor, n in c.items():
        assert n > 300, (cor, c)
