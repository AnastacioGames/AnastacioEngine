"""Grass: espalha lâminas de grama sobre uma malha em células estáticas (uma malha por célula).

Cada célula vira um objeto com todas as lâminas fundidas (1 draw call), com o material de
foliage em modo grama (vento) e "Stop Beyond Distance" (a grama some longe). Células ficam
sob um Empty "Grass" e o motor só desenha as que estão no frustum. Não usa instancing,
então roda em GL 2.1 e WebGL2. A grama não projeta sombra.
"""
import bpy
import math
import random
from bpy.props import FloatProperty, IntProperty


def _material(name, height, distance):
    mat = bpy.data.materials.get(name)
    if mat is None:
        mat = bpy.data.materials.new(name)
        mat.diffuse_color = (0.18, 0.45, 0.10)
        mat.specular_intensity = 0.0
    mat.use_foliage = True
    mat.foliage_grass = True
    mat.use_foliage_optimization = True
    mat.foliage_distance = distance
    return mat


def _blade(rnd, x, y, z, height, width):
    """Dois quads cruzados (X) numa posição. Retorna (verts, faces) locais ao início do bloco."""
    ang = rnd.random() * math.pi
    h = height * (0.6 + 0.8 * rnd.random())
    w = width * (0.7 + 0.6 * rnd.random())
    verts = []
    for k in range(2):
        a = ang + k * math.pi / 2.0
        dx, dy = math.cos(a) * w * 0.5, math.sin(a) * w * 0.5
        verts += [(x - dx, y - dy, z), (x + dx, y + dy, z),
                  (x + dx * 0.15, y + dy * 0.15, z + h), (x - dx * 0.15, y - dy * 0.15, z + h)]
    faces = [(0, 1, 2, 3), (4, 5, 6, 7)]
    return verts, faces


def build_grass(context, ground, density, cell, height, width, distance, seed, max_blades):
    """Cria as células de grama sobre `ground`. Devolve (empty, número de células, lâminas)."""
    scene = context.scene
    me = ground.data
    mw = ground.matrix_world
    rnd = random.Random(seed)

    # Triângulos em coordenadas de mundo com a área, para amostrar proporcional à área.
    tris = []
    for p in me.polygons:
        idx = list(p.vertices)
        for i in range(1, len(idx) - 1):
            a, b, c = (mw * me.vertices[idx[0]].co, mw * me.vertices[idx[i]].co,
                       mw * me.vertices[idx[i + 1]].co)
            area = (b - a).cross(c - a).length * 0.5
            if area > 1e-9:
                tris.append((a, b, c, area))
    if not tris:
        return None, 0, 0

    # Se passar do limite, reduz a densidade por igual (não corta o fim da malha).
    esperado = sum(t[3] for t in tris) * density
    if esperado > max_blades:
        density *= max_blades / esperado

    cells = {}  # (ix, iy) -> [pontos]
    total = 0
    for a, b, c, area in tris:
        n = area * density
        count = int(n) + (1 if rnd.random() < n - int(n) else 0)
        for _ in range(count):
            if total >= max_blades:
                break
            u, v = rnd.random(), rnd.random()
            if u + v > 1.0:
                u, v = 1.0 - u, 1.0 - v
            pt = a + (b - a) * u + (c - a) * v
            cells.setdefault((int(math.floor(pt.x / cell)), int(math.floor(pt.y / cell))), []).append(pt)
            total += 1

    mat = _material("AE_Grass", height, distance)
    root = bpy.data.objects.new("Grass", None)
    scene.objects.link(root)

    ncells = 0
    for (ix, iy), pts in sorted(cells.items()):
        verts, faces = [], []
        cx, cy = (ix + 0.5) * cell, (iy + 0.5) * cell
        for pt in pts:
            vs, fs = _blade(rnd, pt.x - cx, pt.y - cy, pt.z, height, width)
            base = len(verts)
            verts += vs
            faces += [tuple(base + i for i in f) for f in fs]
        mesh = bpy.data.meshes.new("Grass_%d_%d" % (ix, iy))
        mesh.from_pydata(verts, [], faces)
        mesh.update()
        mesh.materials.append(mat)
        ob = bpy.data.objects.new("Grass_%d_%d" % (ix, iy), mesh)
        ob.location = (cx, cy, 0.0)
        ob.parent = root
        ob.hide_render = True  # sem sombra/render offline pesado; o jogo desenha normalmente
        ob.game.physics_type = 'NO_COLLISION'
        scene.objects.link(ob)
        ncells += 1
    return root, ncells, total


class OBJECT_OT_grass_build(bpy.types.Operator):
    """Espalha grama sobre a malha ativa em células estáticas (1 draw call por célula)"""
    bl_idname = "object.grass_build"
    bl_label = "Build Grass"
    bl_options = {'REGISTER', 'UNDO'}

    density = FloatProperty(name="Density", description="Lâminas por metro quadrado",
                            default=20.0, min=0.1, max=500.0)
    cell_size = FloatProperty(name="Cell Size", description="Lado de cada célula em metros",
                              default=16.0, min=2.0, max=200.0)
    height = FloatProperty(name="Height", default=0.5, min=0.02, max=5.0)
    width = FloatProperty(name="Width", default=0.12, min=0.01, max=2.0)
    distance = FloatProperty(name="Fade Distance", description="A grama some além desta distância da câmera",
                             default=40.0, min=1.0, max=1000.0)
    seed = IntProperty(name="Seed", default=1, min=0)
    max_blades = IntProperty(name="Max Blades", description="Limite de segurança de lâminas",
                             default=200000, min=100, max=5000000)

    @classmethod
    def poll(cls, context):
        ob = context.active_object
        return ob is not None and ob.type == 'MESH' and not ob.name.startswith("Grass")

    def execute(self, context):
        root, ncells, total = build_grass(context, context.active_object, self.density, self.cell_size,
                                          self.height, self.width, self.distance, self.seed,
                                          self.max_blades)
        if root is None:
            self.report({'WARNING'}, "A malha ativa não tem faces")
            return {'CANCELLED'}
        self.report({'INFO'}, "Grass: %d lâminas em %d células" % (total, ncells))
        return {'FINISHED'}


classes = (OBJECT_OT_grass_build,)


def register():
    for c in classes:
        bpy.utils.register_class(c)


def unregister():
    for c in reversed(classes):
        bpy.utils.unregister_class(c)
