"""Medicao: terreno com 8 materiais de chao misturados por pesos. Compara 8 imagens separadas
(4 samplers) com 1 Texture Array (image_array(4), e 8). Mede tempo de CPU/GPU por frame pelo
getProfileInfo e confere que os dois modos desenham o mesmo (cor media parecida)."""
from PIL import Image

N = 4  # o no GLSL aceita no maximo 4 imagens separadas

GLSL_ARR_T = '''// @name Splat Array
// @output color
// @surface
// @param ground: image_array(%(k)d)

vec4 node(vec2 uv)
{
    vec2 p = script_surf_pos.xy * 0.5;
    float f = script_surf_pos.x * 0.15 + script_surf_pos.y * 0.07;
    vec4 c = vec4(0.0);
    float tot = 0.0;
    for (int i = 0; i < %(k)d; i++) {
        float w = max(0.0, 1.0 - abs(fract(f * 0.5 + 0.5) * %(k)d.0 - float(i) - 0.5) * 0.5);
        c += w * img_ground(p, i);
        tot += w;
    }
    return c / max(tot, 0.001);
}
'''

GLSL_SEP = '''// @name Splat Sep
// @output color
// @surface
%(params)s

vec4 node(vec2 uv)
{
    vec2 p = script_surf_pos.xy * 0.5;
    float f = script_surf_pos.x * 0.15 + script_surf_pos.y * 0.07;
    vec4 c = vec4(0.0);
    float tot = 0.0;
%(body)s
    return c / max(tot, 0.001);
}
''' 

def glsl_sep():
    params = '\n'.join('// @param g%d: image' % i for i in range(N))
    body = ''
    for i in range(N):
        body += ('    { float w = max(0.0, 1.0 - abs(fract(f * 0.5 + 0.5) * 4.0 - %d.0 - 0.5) * 0.5);'
                 ' c += w * img_g%d(p); tot += w; }\n' % (i, i))
    return GLSL_SEP % {'params': params, 'body': body}

CENA = '''
import mathutils, random
random.seed(3)
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
S = 256
def tile(i):
    base = [(0.8,0.2,0.2),(0.2,0.8,0.2),(0.2,0.2,0.8),(0.8,0.8,0.2),(0.8,0.2,0.8),(0.2,0.8,0.8),(0.6,0.6,0.6),(0.9,0.5,0.1)][i]
    px = []
    for y in range(S):
        for x in range(S):
            n = 0.75 + 0.25 * (((x // 16) + (y // 16)) %% 2)
            px += [base[0]*n, base[1]*n, base[2]*n, 1.0]
    return px
mat = bpy.data.materials.new("splat")
mat.use_nodes = True
mat.use_shadeless = True
tree = mat.node_tree
for n in list(tree.nodes):
    tree.nodes.remove(n)
texto = bpy.data.texts.new("splat.glsl")
texto.from_string(%(glsl)r)
out = tree.nodes.new("ShaderNodeOutput")
gs = tree.nodes.new("ShaderNodeGLSLScript")
gs.script = texto
tree.interface_update(bpy.context)
if %(array)s:
    img = bpy.data.images.new("tiles", S, S * %(k)d)
    px = []
    for i in range(%(k)d):
        px += tile(i)
    img.pixels = px
    img.pack(as_png=True)
    gs["img_ground"] = img
else:
    for i in range(%(k)d):
        img = bpy.data.images.new("t%%d" %% i, S, S)
        img.pixels = tile(i)
        img.pack(as_png=True)
        gs["img_g%%d" %% i] = img
tree.interface_update(bpy.context)
sh = tree.nodes.new("ShaderNodeMaterial")
sh.material = mat
tree.links.new(gs.outputs["Color"], sh.inputs["Color"])
tree.links.new(sh.outputs["Color"], out.inputs["Color"])
bpy.ops.mesh.primitive_plane_add(radius=20, location=(0, 0, 0))
bpy.context.object.data.materials.append(mat)
bpy.ops.object.camera_add(location=(0, 0, 18))
bpy.context.scene.camera = bpy.context.object
'''

LER = '''
import time
p = logic.getProfileInfo()
resultado = {k: v[0] for k, v in p.items()}
'''


def medir(t, arr, nome, k=4):
    glsl = (GLSL_ARR_T % {'k': k}) if arr else glsl_sep()
    j = t.jogo(t.gerar(CENA % {'glsl': glsl, 'array': arr, 'k': k}, nome=nome))
    j.esperar(frames=60)
    arq = str(t.pasta / (nome + '.png'))
    j.tela(arquivo=arq)
    soma = {}
    n = 6
    for _ in range(n):
        j.esperar(frames=20)
        r = j.py(codigo=LER)
        for k, v in r.items():
            try:
                soma[k] = soma.get(k, 0.0) + float(v)
            except Exception:
                pass
    j.fechar()
    return {k: round(v / n, 3) for k, v in soma.items()}, arq


def media(arq):
    import time
    for _ in range(20):
        try:
            im = Image.open(arq).convert('RGB'); break
        except OSError:
            time.sleep(0.3)
    px = list(im.getdata())
    return tuple(sum(p[i] for p in px) // len(px) for i in range(3))


def testar(t):
    a, arq_a = medir(t, True, 'splat_array')
    a8, _ = medir(t, True, 'splat_array8', 8)
    t.nota('ARRAY 8 camadas perfil: %s' % a8)
    s, arq_s = medir(t, False, 'splat_sep')
    ma, ms = media(arq_a), media(arq_s)
    t.nota('ARRAY perfil: %s' % a)
    t.nota('SEPARADO perfil: %s' % s)
    t.nota('cor media array %s separado %s' % (ma, ms))
    assert all(abs(x - y) < 25 for x, y in zip(ma, ms)), (ma, ms)
