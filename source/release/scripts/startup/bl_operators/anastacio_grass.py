"""Grass: espalha lâminas de grama sobre uma malha em células estáticas (uma malha por célula).

Cada célula vira um objeto com todas as lâminas fundidas (1 draw call), com o material de
foliage em modo grama (vento); além de "Fade Distance" o vento para (a grama continua desenhada;
quem tira a grama distante do desenho é o LOD, veja lod_distance). Células ficam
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


LOD_LAYER = 19  # camada escondida dos objetos de LOD (a mesma do LOD automático)


def _cell_mesh(name, pts, cx, cy, rnd, height, width, mat):
    verts, faces = [], []
    for pt in pts:
        vs, fs = _blade(rnd, pt.x - cx, pt.y - cy, pt.z, height, width)
        base = len(verts)
        verts += vs
        faces += [tuple(base + i for i in f) for f in fs]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    mesh.materials.append(mat)
    return mesh


def _add_lod(scene, ob, mesh, distance):
    """Nível de LOD nativo da engine acima de `distance`: troca a malha da célula, ou, com
    `mesh` None, deixa a célula invisível (a engine só atualiza o LOD de objetos que ainda passam
    no culling, então uma malha vazia nunca voltaria; o nível invisível mantém os limites)."""
    scene.objects.active = ob
    bpy.ops.object.lod_add()
    level = ob.lod_levels[len(ob.lod_levels) - 1]
    if mesh is None:
        level.use_invisible_mesh = True
    else:
        lod = bpy.data.objects.new(mesh.name, mesh)
        scene.objects.link(lod)
        lod.layers = [k == LOD_LAYER for k in range(20)]
        lod.location = ob.location
        lod.hide_render = True
        lod.game.physics_type = 'NO_COLLISION'
        level.object = lod
        level.use_mesh = True
    level.use_object_hysteresis = True
    level.object_hysteresis_percentage = 0  # a histerese é % da distância do nível: 10% empurrava a troca de 102 m para 112 m
    level.distance = distance


def build_grass(context, ground, density, cell, height, width, distance, seed, max_blades,
                lod_distance=0.0):
    """Cria as células de grama sobre `ground`. Devolve (empty, número de células, lâminas).

    `lod_distance` > 0 liga o LOD por célula: até essa distância a célula tem todas as lâminas;
    entre ela e `distance` ficam 1 de cada 3 (mais largas); depois disso a célula fica invisível
    (a célula some do desenho, o "streaming" da grama distante)."""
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
        cx, cy = (ix + 0.5) * cell, (iy + 0.5) * cell
        mesh = _cell_mesh("Grass_%d_%d" % (ix, iy), pts, cx, cy, rnd, height, width, mat)
        ob = bpy.data.objects.new("Grass_%d_%d" % (ix, iy), mesh)
        ob.location = (cx, cy, 0.0)
        ob.parent = root
        ob.game.physics_type = 'NO_COLLISION'
        scene.objects.link(ob)
        if lod_distance > 0.0:
            _add_lod(scene, ob, _cell_mesh("Grass_%d_%d_LOD1" % (ix, iy), pts[::3], cx, cy,
                                           random.Random(seed + ix * 131 + iy), height, width * 1.7, mat),
                     lod_distance)
            _add_lod(scene, ob, None, distance if distance > lod_distance else lod_distance * 1.5)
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
    distance = FloatProperty(name="Fade Distance", description="Além desta distância da câmera o vento da grama para; com LOD Distance a célula também sai do desenho",
                             default=40.0, min=1.0, max=1000.0)
    lod_distance = FloatProperty(name="LOD Distance",
                                 description="Até aqui a célula tem todas as lâminas; depois, 1 de cada 3; "
                                             "além de Fade Distance a célula sai do desenho. 0 = sem LOD. ",
                                 default=0.0, min=0.0, max=1000.0)
    seed = IntProperty(name="Seed", default=1, min=0)
    max_blades = IntProperty(name="Max Blades", description="Limite de segurança de lâminas",
                             default=200000, min=100, max=5000000)

    @classmethod
    def poll(cls, context):
        ob = context.active_object
        return ob is not None and ob.type == 'MESH' and not ob.name.startswith("Grass")

    def invoke(self, context, event):
        return context.window_manager.invoke_props_dialog(self)

    def execute(self, context):
        root, ncells, total = build_grass(context, context.active_object, self.density, self.cell_size,
                                          self.height, self.width, self.distance, self.seed,
                                          self.max_blades, self.lod_distance)
        if root is None:
            self.report({'WARNING'}, bpy.app.translations.pgettext_tip("The active mesh has no faces"))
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
