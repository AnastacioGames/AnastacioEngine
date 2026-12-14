# Receitas de material: montam árvores de nós prontas para quem não quer ligar nós à mão.
# Cada receita funciona nos dois caminhos do Game: PBR (Shading Nodes ligado, nós do Cycles) e
# legado (nós do Blender Internal). Os nós criados recebem nomes "AE_*" para o painel achá-los depois.

import math
import os
import re

import bpy
from bpy.types import Operator
from bpy.props import (
    BoolProperty, EnumProperty, FloatProperty, IntProperty, StringProperty, CollectionProperty)


RECIPE_KEY = "anastacio_recipe"
LAYERS = ("AE_layer_base", "AE_layer_r", "AE_layer_g", "AE_layer_b")
LAYER_LABELS = ("Base (black)", "Red", "Green", "Blue")
MASK = "AE_mask"
MAPPING = "AE_mapping"
WET_MASK = "AE_wet_mask"
MATCAP = "AE_matcap"
MATCAP_ADJUST = "AE_matcap_adjust"
MATCAP_TINT = "AE_matcap_tint"
MATCAP_DIR = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "node_effects"))
MATCAPS = (
    ("chrome", "Chrome"),
    ("gold", "Gold"),
    ("car_paint", "Car Paint"),
    ("black_gloss", "Black Gloss"),
    ("clay", "Clay"),
    ("jade", "Jade"),
    ("pearl", "Pearl"),
    ("toon", "Toon"),
)

# Sufixos comuns dos pacotes de textura (Poly Haven, ambientCG, Substance, Quixel...).
MAP_WORDS = (
    ("normal", ("normal", "normalgl", "normaldx", "nor", "nrm", "norm", "nor_gl", "nor_dx")),
    ("roughness", ("roughness", "rough", "rgh")),
    ("gloss", ("glossiness", "gloss", "smoothness")),
    ("metallic", ("metallic", "metalness", "metal", "mtl")),
    ("ao", ("ambientocclusion", "ambient_occlusion", "occlusion", "ao")),
    ("color", ("basecolor", "base_color", "albedo", "diffuse", "diff", "color", "colour", "col")),
)
IMAGE_EXTS = {".png", ".jpg", ".jpeg", ".tga", ".tif", ".tiff", ".bmp", ".dds", ".exr", ".hdr", ".webp"}


# Os dois lados (Classic e PBR) moram na mesma árvore, cada um com a sua saída; o motor usa só a
# saída do caminho que está desenhando. Trocar de lado não apaga o outro.
SIDE_OUTPUT = {'CLASSIC': "ShaderNodeOutput", 'PBR': "ShaderNodeOutputMaterial"}
PBR_SURFACES = {"ShaderNodeBsdfPrincipled", "ShaderNodeEmission", "ShaderNodeBsdfGlass"}
SIDE_KEYS = ("ae_side_now", "ae_nodes_off", "ae_pbr_auto", "ae_state_CLASSIC", "ae_state_PBR")


def linked_side(mat):
    """O lado que os nós do material pedem sozinhos; None se não há nós ou há os dois.
    Mesma regra de GPU_material_blender_uses_pbr (gpu_material.c)."""
    scene = bpy.context.scene
    if not (mat and mat.use_nodes) or (scene and not scene.game_settings.use_glsl_nodes):
        return None
    targets = shading_targets(mat)
    sides = [side for side, idname in SIDE_OUTPUT.items() if idname in targets]
    return sides[0] if len(sides) == 1 else None


def material_uses_pbr(context, mat):
    side = linked_side(mat)
    if side:
        return side == 'PBR'
    return bool(mat and mat.ae_pbr)


def shading_targets(mat):
    """Tipos de saída que recebem alguma ligação de shading (Vertex Offset sozinho não conta)."""
    tree = mat.node_tree
    if not tree:
        return set()
    return {link.to_node.bl_idname for link in tree.links if link.to_socket.identifier != "Vertex Offset"
            and getattr(link.to_node, "is_active_output", True)}


def has_side(mat, side):
    # Saída solta não conta como lado pronto: o seletor monta o lado de novo.
    return SIDE_OUTPUT[side] in shading_targets(mat)


def drop_key(mat, key):
    if key in mat:
        del mat[key]


def save_side_state(mat, side):
    """Alpha e blend são do material e os dois lados mexem neles: guarda os do lado que sai."""
    mat["ae_state_" + side] = {"alpha": mat.alpha, "transparent": int(mat.use_transparency),
                               "blend": mat.game_settings.alpha_blend}


def restore_side_state(mat, side):
    state = mat.get("ae_state_" + side)
    if state:
        mat.alpha = state["alpha"]
        mat.use_transparency = bool(state["transparent"])
        mat.game_settings.alpha_blend = state["blend"]


def leave_side(mat, side):
    save_side_state(mat, side)
    if side == 'CLASSIC':
        # Material Classic sem nós volta a ficar sem nós.
        mat["ae_nodes_off"] = not mat.use_nodes


# Pedaços do nome que não dizem o mapa: resolução ("4k", "2048") e variante do normal.
NOISE = re.compile(r"^(\d+k|\d+|gl|dx|opengl|directx)$")


def classify(filename):
    """Diz que mapa (color, normal, ...) o arquivo é, pelo nome; None se não reconhecer."""
    stem = os.path.splitext(filename)[0].lower()
    tokens = [t for t in re.split(r"[_\-. ]+", stem) if t]
    # O último pedaço que é nome de mapa vence ("metal_plate_diff_4k" é color).
    for t in reversed(tokens):
        if NOISE.match(t):
            continue
        for kind, words in MAP_WORDS:
            if t in words:
                return kind
    # Nomes colados ("brickAlbedo"): procura a palavra no fim do nome.
    for kind, words in MAP_WORDS:
        for w in words:
            if len(w) > 3 and stem.endswith(w):
                return kind
    return None


def set_stem(filename):
    """Nome do conjunto sem o sufixo do mapa ("bricks_rough_4k.png" -> "bricks")."""
    stem = os.path.splitext(filename)[0]
    parts = re.split(r"([_\-. ]+)", stem)
    mapped = False
    while len(parts) > 2:
        last = parts[-1].lower()
        if NOISE.match(last):
            parts = parts[:-2]
        elif not mapped and classify(last + ".png"):
            parts = parts[:-2]
            mapped = True
        else:
            break
    return "".join(parts) if mapped else stem


def find_texture_set(filepath):
    """A partir de um arquivo, acha os mapas irmãos na mesma pasta com o mesmo prefixo."""
    folder, name = os.path.split(filepath)
    stem = set_stem(name).lower()
    found = {}
    try:
        names = sorted(os.listdir(folder))
    except OSError:
        names = [name]
    for n in names:
        if os.path.splitext(n)[1].lower() not in IMAGE_EXTS:
            continue
        low = n.lower()
        # "bricks" não pode pegar "bricks2_diff": depois do prefixo vem separador.
        if not low.startswith(stem) or low[len(stem):len(stem) + 1] not in ("_", "-", ".", " "):
            continue
        kind = classify(n)
        if kind and kind not in found:
            found[kind] = os.path.join(folder, n)
    if not found:
        found["color"] = filepath
    return found


def load_image(path, data=False):
    img = bpy.data.images.load(path, check_existing=True)
    if data:
        img.colorspace_settings.name = 'Non-Color'
    return img


def ensure_uv(ob):
    """Cria a UV que falta com Smart UV Project. A UV padrão do uv_textures.new() põe cada face na imagem
    inteira: numa esfera são centenas de faces sobrepostas, e pintar a máscara fica pesadíssimo."""
    if not ob or ob.type != 'MESH' or ob.data.uv_textures:
        return False
    ob.data.uv_textures.new()
    mode = ob.mode
    if mode != 'EDIT':
        bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(island_margin=0.02)
    bpy.ops.object.mode_set(mode=mode)
    return True


def active_material(context):
    """Material do editor de Propriedades, ou o ativo do objeto fora dele."""
    mat = getattr(context, "material", None)
    if mat is None and context.object:
        mat = context.object.active_material
    return mat


def target_material(context, name):
    """Material ativo do objeto; cria um se o slot estiver vazio."""
    ob = context.object
    mat = active_material(context)
    if mat is None:
        mat = bpy.data.materials.new(name)
        if ob.material_slots:
            ob.active_material = mat
        else:
            ob.data.materials.append(mat)
    return mat


class TreeBuilder:
    """Ajuda a criar nós em colunas e ligá-los com pouca repetição."""

    def __init__(self, mat, side=None):
        """Sem side a árvore é refeita do zero (receitas). Com side só aquele lado é substituído."""
        mat.use_nodes = True
        self.tree = mat.node_tree
        # Material base já ligado a um nó (ex.: o criado pelo botão de nós) é reaproveitado.
        self.base = next((n.material for n in self.tree.nodes
                          if n.bl_idname in {"ShaderNodeMaterial", "ShaderNodeExtendedMaterial"}
                          and n.material and n.material != mat), None)
        self.side = side
        if side is None:
            self.tree.nodes.clear()
            for key in SIDE_KEYS:
                drop_key(mat, key)
        else:
            self._remove_side(side)
        self.old = {n.name for n in self.tree.nodes}
        self.nodes = self.tree.nodes
        self.links = self.tree.links

    def _remove_side(self, side):
        def generated(node):
            if node.get("ae_side") == side:
                return True
            # Árvore antiga marcava só o Frame: ali tudo que está dentro é do lado.
            parent = node.parent
            while parent:
                if parent.get("ae_side") == side and not parent.get("ae_tagged"):
                    return True
                parent = parent.parent
            return False

        # Nó gerado que o usuário também ligou no outro lado fica na árvore.
        other = SIDE_OUTPUT['CLASSIC' if side == 'PBR' else 'PBR']
        shared = set()
        pending = [n for n in self.tree.nodes if n.bl_idname == other]
        while pending:
            for socket in pending.pop().inputs:
                for link in socket.links:
                    if link.from_node.name not in shared:
                        shared.add(link.from_node.name)
                        pending.append(link.from_node)

        doomed = [n.name for n in self.tree.nodes
                  if n.bl_idname == SIDE_OUTPUT[side] or (generated(n) and n.name not in shared)]
        for name in doomed:
            self.tree.nodes.remove(self.tree.nodes[name])

    def finish_side(self):
        """Põe os nós novos num Frame com o nome do lado, abaixo do que já existia."""
        old = [n for n in self.tree.nodes if n.name in self.old and n.parent is None]
        new = [n for n in self.tree.nodes if n.name not in self.old and n.parent is None]
        if old and new:
            shift = min(n.location.y for n in old) - 600 - max(n.location.y for n in new)
            for n in new:
                n.location.y += shift
        active = self.tree.nodes.active
        frame = self.frame("PBR" if self.side == 'PBR' else "Classic", new)
        frame["ae_side"] = self.side
        # Cada nó gerado leva a marca: o que o usuário puser no Frame sobrevive ao Rebuild.
        frame["ae_tagged"] = True
        for n in self.tree.nodes:
            if n.name not in self.old:
                n["ae_side"] = self.side
        self.tree.nodes.active = active
        self._share_vertex_offset()

    def _share_vertex_offset(self):
        """Vertex Offset é de cada saída: o lado novo usa a mesma ligação do outro."""
        other = 'CLASSIC' if self.side == 'PBR' else 'PBR'
        source = next((n.inputs["Vertex Offset"].links[0].from_socket for n in self.tree.nodes
                       if n.bl_idname == SIDE_OUTPUT[other] and n.inputs.get("Vertex Offset")
                       and n.inputs["Vertex Offset"].is_linked), None)
        if source is None:
            return
        for n in self.tree.nodes:
            if n.bl_idname == SIDE_OUTPUT[self.side]:
                socket = n.inputs.get("Vertex Offset")
                if socket and not socket.is_linked:
                    self.links.new(source, socket)

    def add(self, idname, x, y, name=None, label=None):
        n = self.nodes.new(idname)
        n.location = (x, y)
        if name:
            n.name = name
        if label:
            n.label = label
        return n

    def link(self, a, b):
        self.links.new(a, b)

    def frame(self, label, nodes):
        """Agrupa nós dentro de um Frame (caixa com título) para organizar o editor de nós."""
        f = self.add("NodeFrame", 0, 0, label=label)
        f.label_size = 18
        for n in nodes:
            n.parent = f
        return f

    def note(self, label, body, x, y, width=380, height=140):
        """Caixa só com texto (sem nós dentro), para explicar o grafo no editor de nós.
        O Frame do Blender mostra o conteúdo de um Text (bpy.data.texts) dentro dele."""
        f = self.add("NodeFrame", x, y, label=label)
        f.label_size = 16
        f.shrink = False
        f.width = width
        f.height = height
        name = "AE_Note_" + label
        txt = bpy.data.texts.get(name) or bpy.data.texts.new(name)
        txt.from_string(body)
        f.text = txt
        return f

    # Imagem: no PBR é o Image Texture; no legado é o nó Texture com um Texture do tipo Image.
    def image(self, pbr, img, x, y, name=None, label=None, data=False):
        if pbr:
            n = self.add("ShaderNodeTexImage", x, y, name, label)
            n.image = img
            if data:
                n.color_space = 'NONE'
            return n, n.outputs["Color"]
        n = self.add("ShaderNodeTexture", x, y, name, label)
        tex = bpy.data.textures.new(label or name or "Texture", 'IMAGE')
        tex.image = img
        n.texture = tex
        return n, n.outputs["Color"]

    def uv(self, pbr, x, y):
        if pbr:
            n = self.add("ShaderNodeTexCoord", x, y)
            return n.outputs["UV"]
        n = self.add("ShaderNodeGeometry", x, y)
        return n.outputs["UV"]

    def mapping(self, src, scale, x, y):
        m = self.add("ShaderNodeMapping", x, y, MAPPING, "Tiling")
        m.vector_type = 'POINT'
        set_tiling(m, scale)
        self.link(src, m.inputs["Vector"])
        return m.outputs["Vector"]

    def mix(self, a, b, fac, x, y, blend='MIX'):
        m = self.add("ShaderNodeMixRGB", x, y)
        m.blend_type = blend
        if fac is None:
            m.inputs["Fac"].default_value = 1.0
        else:
            self.link(fac, m.inputs["Fac"])
        self.link(a, m.inputs["Color1"])
        self.link(b, m.inputs["Color2"])
        return m.outputs["Color"]

    def legacy_output(self, mat, x, y):
        """Nó Material (BI) apontando para um material base sem nós + Output."""
        base = self.base
        # A conversão (side) nunca escreve num material base montado pelo usuário.
        if self.side and base and not base.get("ae_generated"):
            base = None
        if base is None:
            base = bpy.data.materials.new(mat.name + " Base")
            base["ae_generated"] = True
        elif base.get("ae_generated"):
            # base reaproveitado: nada do preset anterior (slots, shadeless da matcap) sobra
            base.use_shadeless = False
            for i, slot in enumerate(base.texture_slots):
                if slot is not None:
                    base.texture_slots.clear(i)
        base.specular_intensity = 0.3
        base.specular_metallic_bsdf = 0.0
        mnode = self.add("ShaderNodeExtendedMaterial", x, y)
        mnode.material = base
        out = self.add("ShaderNodeOutput", x + 250, y)
        self.link(mnode.outputs["Color"], out.inputs["Color"])
        self.link(mnode.outputs["Alpha"], out.inputs["Alpha"])
        return mnode

    def pbr_output(self, x, y):
        bsdf = self.add("ShaderNodeBsdfPrincipled", x, y)
        out = self.add("ShaderNodeOutputMaterial", x + 300, y)
        self.link(bsdf.outputs["BSDF"], out.inputs["Surface"])
        return bsdf


def normal_map(b, pbr, color, x, y):
    n = b.add("ShaderNodeNormalMap", x, y)
    b.link(color, n.inputs["Color"])
    return n.outputs["Normal"]


def build_texture_set(mat, maps, pbr, scale):
    b = TreeBuilder(mat)
    uv = b.mapping(b.uv(pbr, -1100, 0), scale, -900, 0)
    y = 300
    out = {}
    for kind in ("color", "ao", "roughness", "gloss", "metallic", "normal"):
        if kind not in maps:
            continue
        img = load_image(maps[kind], data=(kind != "color"))
        node, color = b.image(pbr, img, -600, y, "AE_map_" + kind, kind.capitalize(), data=(kind != "color"))
        b.link(uv, node.inputs["Vector"])
        out[kind] = color
        y -= 280

    color = out.get("color")
    if color and "ao" in out:
        color = b.mix(color, out["ao"], None, -300, 400, 'MULTIPLY')

    if pbr:
        bsdf = b.pbr_output(0, 0)
        if color:
            b.link(color, bsdf.inputs["Base Color"])
        if "roughness" in out:
            b.link(out["roughness"], bsdf.inputs["Roughness"])
        elif "gloss" in out:
            inv = b.add("ShaderNodeInvert", -300, -100)
            b.link(out["gloss"], inv.inputs["Color"])
            b.link(inv.outputs["Color"], bsdf.inputs["Roughness"])
        if "metallic" in out:
            b.link(out["metallic"], bsdf.inputs["Metallic"])
        if "normal" in out:
            b.link(normal_map(b, pbr, out["normal"], -300, -400), bsdf.inputs["Normal"])
        return

    mnode = b.legacy_output(mat, 0, 0)
    if color:
        b.link(color, mnode.inputs["Color"])
    # No BI o brilho é Spec: superfície áspera brilha pouco.
    if "roughness" in out:
        inv = b.add("ShaderNodeInvert", -300, -100)
        b.link(out["roughness"], inv.inputs["Color"])
        b.link(inv.outputs["Color"], mnode.inputs["Spec"])
    elif "gloss" in out:
        b.link(out["gloss"], mnode.inputs["Spec"])
    if "normal" in out:
        b.link(normal_map(b, pbr, out["normal"], -300, -400), mnode.inputs["Normal"])


def placeholder_image(name, color):
    img = bpy.data.images.get(name)
    if img is None:
        img = bpy.data.images.new(name, 64, 64)
        img.generated_color = color
    return img


LAYER_COLORS = (
    (0.35, 0.35, 0.35, 1.0),
    (0.6, 0.25, 0.2, 1.0),
    (0.25, 0.5, 0.2, 1.0),
    (0.2, 0.3, 0.6, 1.0),
)
# Mapas que cada camada pode ter além da cor; camada sem o mapa usa um valor neutro.
LAYER_MAPS = ("normal", "roughness")


def neutral_image(kind):
    if kind == "normal":
        img = placeholder_image("AE Flat Normal", (0.5, 0.5, 1.0, 1.0))
    else:
        img = placeholder_image("AE Roughness 0.8", (0.8, 0.8, 0.8, 1.0))
    img.colorspace_settings.name = 'Non-Color'
    return img


def layer_node_name(i, kind):
    return LAYERS[i] if kind == "color" else LAYERS[i] + "_" + kind


def default_layers():
    return [{"color": placeholder_image("AE " + LAYER_LABELS[i], LAYER_COLORS[i])} for i in range(len(LAYERS))]


def current_layers(mat):
    """Imagens que cada camada usa hoje (inclusive as trocadas à mão no painel)."""
    layers = default_layers()
    for i in range(len(LAYERS)):
        for kind in ("color",) + LAYER_MAPS:
            img = node_image(find_node(mat, layer_node_name(i, kind)))
            if img and not img.name.startswith("AE Flat Normal") and not img.name.startswith("AE Roughness"):
                layers[i][kind] = img
    return layers


def build_mask_blend(mat, pbr, scale, mask_img, layers=None):
    layers = layers or default_layers()
    kinds = ["color"] + [k for k in LAYER_MAPS if any(k in l for l in layers)]
    b = TreeBuilder(mat)
    uv_raw = b.uv(pbr, -1700, 0)
    uv = b.mapping(uv_raw, scale, -1450, 300)

    mask, mask_color = b.image(pbr, mask_img, -1450, -300, MASK, "Mask (paint R, G, B)")
    # A máscara cobre o objeto uma vez só, sem repetir.
    b.link(uv_raw, mask.inputs["Vector"])
    sep = b.add("ShaderNodeSeparateRGB", -1450, -650)
    b.link(mask_color, sep.inputs["Image"])

    # Uma coluna por mapa: as 4 camadas misturadas pela máscara.
    mixed = {}
    for k, kind in enumerate(kinds):
        outs = []
        for i in range(len(LAYERS)):
            img = layers[i].get(kind) or neutral_image(kind)
            data = kind != "color"
            node, out = b.image(pbr, img, -1100, 900 - (i + 4 * k) * 260, layer_node_name(i, kind),
                                "%s: %s" % (LAYER_LABELS[i], kind.capitalize()), data=data)
            b.link(uv, node.inputs["Vector"])
            outs.append(out)
        out = outs[0]
        for i, ch in enumerate(("R", "G", "B")):
            out = b.mix(out, outs[i + 1], sep.outputs[ch], -700 + i * 180, 900 - k * 1040 - i * 120)
        mixed[kind] = out

    normal = normal_map(b, pbr, mixed["normal"], -100, -500) if "normal" in mixed else None
    if pbr:
        bsdf = b.pbr_output(400, 0)
        bsdf.inputs["Roughness"].default_value = 0.8
        b.link(mixed["color"], bsdf.inputs["Base Color"])
        if "roughness" in mixed:
            b.link(mixed["roughness"], bsdf.inputs["Roughness"])
        if normal:
            b.link(normal, bsdf.inputs["Normal"])
    else:
        mnode = b.legacy_output(mat, 400, 0)
        b.link(mixed["color"], mnode.inputs["Color"])
        if "roughness" in mixed:
            inv = b.add("ShaderNodeInvert", 100, -200)
            b.link(mixed["roughness"], inv.inputs["Color"])
            b.link(inv.outputs["Color"], mnode.inputs["Spec"])
        if normal:
            b.link(normal, mnode.inputs["Normal"])


def build_wet_patches(mat, pbr, scale, mask_img):
    b = TreeBuilder(mat)
    uv_raw = b.uv(pbr, -1500, 0)
    uv = b.mapping(uv_raw, scale, -1250, 250)

    mask, mask_color = b.image(pbr, mask_img, -1250, -250, WET_MASK, "Wet Mask (paint white)")
    b.link(uv_raw, mask.inputs["Vector"])
    sep = b.add("ShaderNodeSeparateRGB", -1000, -250)
    b.link(mask_color, sep.inputs["Image"])
    fac = sep.outputs["R"]

    asphalt = b.add("ShaderNodeTexNoise", -1000, 350, "AE_asphalt_noise", "Asphalt Grain")
    asphalt.inputs["Scale"].default_value = 55.0
    asphalt.inputs["Detail"].default_value = 12.0
    b.link(uv, asphalt.inputs["Vector"])

    asphalt_color = b.add("ShaderNodeValToRGB", -760, 350, "AE_asphalt_color", "Asphalt Color")
    asphalt_color.color_ramp.elements[0].position = 0.22
    asphalt_color.color_ramp.elements[0].color = (0.035, 0.038, 0.04, 1.0)
    asphalt_color.color_ramp.elements[1].position = 1.0
    asphalt_color.color_ramp.elements[1].color = (0.22, 0.23, 0.22, 1.0)
    b.link(asphalt.outputs["Fac"], asphalt_color.inputs["Fac"])

    wet_tint = b.add("ShaderNodeMixRGB", -500, 320, "AE_wet_tint", "Wet Patch Darkens Surface")
    wet_tint.blend_type = 'MIX'
    wet_tint.inputs["Color2"].default_value = (0.015, 0.025, 0.035, 1.0)
    b.link(fac, wet_tint.inputs["Fac"])
    b.link(asphalt_color.outputs["Color"], wet_tint.inputs["Color1"])

    rough = b.add("ShaderNodeMixRGB", -500, 40, "AE_wet_roughness", "Roughness: dry to wet")
    rough.inputs["Color1"].default_value = (0.82, 0.82, 0.82, 1.0)
    rough.inputs["Color2"].default_value = (0.025, 0.025, 0.025, 1.0)
    b.link(fac, rough.inputs["Fac"])

    wet_noise = b.add("ShaderNodeTexNoise", -760, -520, "AE_wet_micro_detail", "Wet Micro Detail")
    wet_noise.inputs["Scale"].default_value = 95.0
    wet_noise.inputs["Detail"].default_value = 8.0
    b.link(uv, wet_noise.inputs["Vector"])

    asphalt_bump = b.add("ShaderNodeBump", -260, -300, "AE_asphalt_bump", "Asphalt Bump")
    asphalt_bump.inputs["Strength"].default_value = 0.06
    asphalt_bump.inputs["Distance"].default_value = 0.055
    b.link(asphalt.outputs["Fac"], asphalt_bump.inputs["Height"])

    wet_bump = b.add("ShaderNodeBump", -260, -560, "AE_wet_bump", "Wet Smooth Bump")
    wet_bump.inputs["Strength"].default_value = 0.018
    wet_bump.inputs["Distance"].default_value = 0.018
    b.link(wet_noise.outputs["Fac"], wet_bump.inputs["Height"])

    normal_mix = b.add("ShaderNodeMixRGB", 0, -420, "AE_wet_normal_mix", "Mask mixes dry/wet normal")
    b.link(fac, normal_mix.inputs["Fac"])
    b.link(asphalt_bump.outputs["Normal"], normal_mix.inputs["Color1"])
    b.link(wet_bump.outputs["Normal"], normal_mix.inputs["Color2"])

    if pbr:
        bsdf = b.pbr_output(260, 0)
        b.link(wet_tint.outputs["Color"], bsdf.inputs["Base Color"])
        b.link(rough.outputs["Color"], bsdf.inputs["Roughness"])
        b.link(normal_mix.outputs["Color"], bsdf.inputs["Normal"])
    else:
        mnode = b.legacy_output(mat, 260, 0)
        base = mnode.material
        base.diffuse_color = (0.08, 0.085, 0.08)
        base.specular_intensity = 0.95
        base.specular_hardness = 420
        base.specular_roughness_bsdf = 0.04
        b.link(wet_tint.outputs["Color"], mnode.inputs["Color"])
        inv = b.add("ShaderNodeInvert", 0, 40)
        b.link(rough.outputs["Color"], inv.inputs["Color"])
        b.link(inv.outputs["Color"], mnode.inputs["Spec"])
        b.link(normal_mix.outputs["Color"], mnode.inputs["Normal"])

    # Organiza o grafo em caixas (Frames) e deixa uma nota explicando a receita.
    uv_node = uv_raw.node
    b.frame("UV / Tiling", [uv_node, b.nodes[MAPPING]])
    b.frame("Wet Mask (pinte branco = poça)", [mask, sep])
    b.frame("Asfalto Procedural", [asphalt, asphalt_color])
    b.frame("Mistura Seco / Molhado", [wet_tint, rough, wet_noise, asphalt_bump, wet_bump, normal_mix])
    b.note(
        "Como usar",
        "Pinte BRANCO na mascara 'Wet Mask' para marcar poca/mancha\n"
        "molhada (barro, oleo ou agua); PRETO volta ao asfalto seco.\n"
        "Use o botao 'Paint the Mask' no painel: ele ja troca o pincel\n"
        "para branco e da uma borda irregular (nao um circulo perfeito),\n"
        "para parecer poca/mancha de verdade em vez de um disco liso.",
        -1250, 650, width=620, height=260,
    )


def get_tiling(mapping):
    # Neste fork a escala do Mapping é uma entrada (socket); no 2.79 original, uma propriedade.
    if "Scale" in mapping.inputs:
        return mapping.inputs["Scale"].default_value[0]
    return mapping.scale[0]


def set_tiling(mapping, value):
    if "Scale" in mapping.inputs:
        mapping.inputs["Scale"].default_value = (value, value, value)
    else:
        mapping.scale = (value, value, value)


def set_mapping(mapping, translation, rotation, scale):
    """Preenche um nó Mapping nas duas formas que ele já teve: sockets (Location/
    Rotation/Scale) no nó atual, propriedades no antigo."""
    if "Location" in mapping.inputs:
        mapping.inputs["Location"].default_value = translation
        mapping.inputs["Rotation"].default_value = rotation
        mapping.inputs["Scale"].default_value = scale
    else:
        mapping.translation = translation
        mapping.rotation = rotation
        mapping.scale = scale


def find_node(mat, name):
    if mat and mat.use_nodes and mat.node_tree:
        return mat.node_tree.nodes.get(name)
    return None


def node_image(node):
    """Imagem de um nó de imagem nos dois caminhos (Image Texture ou Texture do BI)."""
    if node is None:
        return None
    if node.bl_idname == "ShaderNodeTexture":
        return node.texture.image if node.texture else None
    return node.image


class MATERIAL_OT_recipe_texture_set(Operator):
    """Pick one texture of a set (color, normal, roughness...): the other maps in the folder are found by name and connected"""
    bl_idname = "material.recipe_texture_set"
    bl_label = "Material from Texture Set"
    bl_options = {'REGISTER', 'UNDO'}

    filepath: StringProperty(subtype='FILE_PATH')
    filter_image: bpy.props.BoolProperty(default=True, options={'HIDDEN', 'SKIP_SAVE'})
    filter_folder: bpy.props.BoolProperty(default=True, options={'HIDDEN', 'SKIP_SAVE'})
    tiling: FloatProperty(name="Tiling", description="How many times the texture repeats over the UV",
                           default=1.0, min=0.01, soft_max=64.0)

    @classmethod
    def poll(cls, context):
        return context.object is not None and context.object.type == 'MESH'

    def invoke(self, context, event):
        context.window_manager.fileselect_add(self)
        return {'RUNNING_MODAL'}

    def execute(self, context):
        if not self.filepath or not os.path.isfile(self.filepath):
            self.report({'ERROR'}, "Choose an image file")
            return {'CANCELLED'}
        maps = find_texture_set(self.filepath)
        name = set_stem(os.path.basename(self.filepath))
        mat = target_material(context, name)
        pbr = material_uses_pbr(context, mat)
        build_texture_set(mat, maps, pbr, self.tiling)
        mat[RECIPE_KEY] = "texture_set"
        if ensure_uv(context.object):
            self.report({'WARNING'}, "The mesh had no UV map: one was created with Smart UV Project")
        self.report({'INFO'}, "Maps connected: " + ", ".join(sorted(maps)))
        return {'FINISHED'}


class MATERIAL_OT_recipe_mask_blend(Operator):
    """One material that blends 4 textures with an RGB mask painted on the object (terrain, walls, roads), in one draw call"""
    bl_idname = "material.recipe_mask_blend"
    bl_label = "Blend Textures by Mask"
    bl_options = {'REGISTER', 'UNDO'}

    tiling: FloatProperty(name="Tiling", description="How many times the layer textures repeat over the UV",
                           default=8.0, min=0.01, soft_max=256.0)
    mask_size: IntProperty(name="Mask Size", description="Resolution of the mask image to paint",
                            default=1024, min=64, max=8192)

    @classmethod
    def poll(cls, context):
        return context.object is not None and context.object.type == 'MESH'

    def invoke(self, context, event):
        return context.window_manager.invoke_props_dialog(self)

    def execute(self, context):
        ob = context.object
        mat = target_material(context, ob.name + " Blend")
        mask = bpy.data.images.new(mat.name + " Mask", self.mask_size, self.mask_size)
        mask.generated_color = (0.0, 0.0, 0.0, 1.0)
        mask.colorspace_settings.name = 'Non-Color'
        build_mask_blend(mat, material_uses_pbr(context, mat), self.tiling, mask)
        mat[RECIPE_KEY] = "mask_blend"
        if ensure_uv(ob):
            self.report({'WARNING'}, "The mesh had no UV map: one was created with Smart UV Project")
        return {'FINISHED'}


class MATERIAL_OT_recipe_wet_patches(Operator):
    """Asphalt material with a paintable wet mask: paint white where reflective wet patches should appear"""
    bl_idname = "material.recipe_wet_patches"
    bl_label = "Wet/Reflective Patches"
    bl_options = {'REGISTER', 'UNDO'}

    tiling: FloatProperty(name="Surface Tiling", description="How many times the surface grain repeats over the UV",
                           default=12.0, min=0.01, soft_max=256.0)
    mask_size: IntProperty(name="Mask Size", description="Resolution of the wet/reflection mask image to paint",
                            default=1024, min=64, max=8192)

    @classmethod
    def poll(cls, context):
        return context.object is not None and context.object.type == 'MESH'

    def invoke(self, context, event):
        return context.window_manager.invoke_props_dialog(self)

    def execute(self, context):
        ob = context.object
        mat = target_material(context, ob.name + " Wet Surface")
        pbr = material_uses_pbr(context, mat)
        mask = bpy.data.images.new(mat.name + " Wet Mask", self.mask_size, self.mask_size)
        mask.generated_color = (0.0, 0.0, 0.0, 1.0)
        mask.colorspace_settings.name = 'Non-Color'
        build_wet_patches(mat, pbr, self.tiling, mask)
        mat[RECIPE_KEY] = "wet_patches"
        if ensure_uv(ob):
            self.report({'WARNING'}, "The mesh had no UV map: one was created with Smart UV Project")
        return {'FINISHED'}


class MATERIAL_OT_recipe_layer_set(Operator):
    """Pick one texture of a set for this layer: its normal and roughness are found by name and connected too"""
    bl_idname = "material.recipe_layer_set"
    bl_label = "Load Texture Set into Layer"
    bl_options = {'REGISTER', 'UNDO'}

    layer: IntProperty(min=0, max=len(LAYERS) - 1, options={'HIDDEN'})
    filepath: StringProperty(subtype='FILE_PATH')
    filter_image: bpy.props.BoolProperty(default=True, options={'HIDDEN', 'SKIP_SAVE'})
    filter_folder: bpy.props.BoolProperty(default=True, options={'HIDDEN', 'SKIP_SAVE'})

    @classmethod
    def poll(cls, context):
        mat = active_material(context)
        return mat is not None and mat.get(RECIPE_KEY) == "mask_blend"

    def invoke(self, context, event):
        context.window_manager.fileselect_add(self)
        return {'RUNNING_MODAL'}

    def execute(self, context):
        if not self.filepath or not os.path.isfile(self.filepath):
            self.report({'ERROR'}, "Choose an image file")
            return {'CANCELLED'}
        mat = active_material(context)
        mask = node_image(find_node(mat, MASK))
        mapping = find_node(mat, MAPPING)
        scale = get_tiling(mapping) if mapping else 8.0
        layers = current_layers(mat)
        maps = find_texture_set(self.filepath)
        layer = {"color": load_image(maps.get("color", self.filepath))}
        for kind in LAYER_MAPS:
            if kind in maps:
                layer[kind] = load_image(maps[kind], data=True)
        layers[self.layer] = layer
        build_mask_blend(mat, material_uses_pbr(context, mat), scale, mask, layers)
        found = sorted(k for k in layer)
        self.report({'INFO'}, "%s: %s" % (LAYER_LABELS[self.layer], ", ".join(found)))
        return {'FINISHED'}


def ensure_puddle_brush_texture():
    """Textura 'Nuvens' para o pincel: dá borda irregular (poça), não um círculo perfeito.
    Girando/redimensionando essa textura no pincel (R/S em modo pintura) muda o formato."""
    tex = bpy.data.textures.get("AE_Puddle_Shape")
    if tex is None:
        tex = bpy.data.textures.new("AE_Puddle_Shape", 'CLOUDS')
        tex.noise_basis = 'BLENDER_ORIGINAL'
        tex.noise_scale = 0.6
        tex.intensity = 1.3
        tex.contrast = 2.2
    return tex


def apply_puddle_brush(context, color):
    ip = context.scene.tool_settings.image_paint
    brush = ip.brush
    if not brush:
        return
    brush.color = color
    brush.use_alpha = True
    brush.texture = ensure_puddle_brush_texture()
    # TILED: a textura acompanha o pincel no cursor (dá a borda irregular em cada
    # pincelada); diferente de STENCIL, que fica fixa e grande sobre a 3D view.
    brush.texture_slot.map_mode = 'TILED'


class MATERIAL_OT_recipe_paint_mask(Operator):
    """Enter Texture Paint on the blend mask: paint red, green or blue to show each layer, black for the base"""
    bl_idname = "material.recipe_paint_mask"
    bl_label = "Paint the Mask"

    @classmethod
    def poll(cls, context):
        mat = active_material(context)
        return (node_image(find_node(mat, MASK)) is not None or
                node_image(find_node(mat, WET_MASK)) is not None)

    def execute(self, context):
        mat = active_material(context)
        img = node_image(find_node(mat, WET_MASK)) or node_image(find_node(mat, MASK))
        ip = context.scene.tool_settings.image_paint
        ip.mode = 'IMAGE'
        ip.canvas = img
        if context.object.mode == 'EDIT':
            bpy.ops.object.mode_set(mode='OBJECT')
        if context.object.mode != 'TEXTURE_PAINT':
            if not bpy.ops.paint.texture_paint_toggle.poll():
                self.report({'ERROR'}, "Can't enter Texture Paint on this object (needs to be a mesh, "
                                        "not linked, and out of Edit Mode)")
                return {'CANCELLED'}
            bpy.ops.paint.texture_paint_toggle()
        if mat.get(RECIPE_KEY) == "wet_patches":
            apply_puddle_brush(context, (1.0, 1.0, 1.0))
            self.report({'INFO'}, "Paint white for wet/reflective patches, black for dry. The brush edge is "
                                   "irregular (puddle-shaped) instead of a perfect circle")
        else:
            brush = ip.brush
            if brush:
                brush.color = (1.0, 0.0, 0.0)
            self.report({'INFO'}, "Red, green and blue show layers; black shows the base. Save the mask image when done")
        return {'FINISHED'}


class MATERIAL_OT_recipe_brush_color(Operator):
    """Set the paint brush to the color of this layer"""
    bl_idname = "material.recipe_brush_color"
    bl_label = "Brush Color"

    channel: IntProperty(default=0, min=0, max=3, options={'SKIP_SAVE'})

    def execute(self, context):
        brush = context.scene.tool_settings.image_paint.brush
        if brush:
            brush.color = ((0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1))[self.channel]
        return {'FINISHED'}


class MATERIAL_OT_recipe_tiling(Operator):
    """Change how many times the textures repeat"""
    bl_idname = "material.recipe_tiling"
    bl_label = "Set Tiling"
    bl_options = {'REGISTER', 'UNDO'}

    tiling: FloatProperty(name="Tiling", default=1.0, min=0.01, soft_max=256.0)

    def invoke(self, context, event):
        m = find_node(active_material(context), MAPPING)
        if m:
            self.tiling = get_tiling(m)
        return context.window_manager.invoke_props_popup(self, event)

    def execute(self, context):
        m = find_node(active_material(context), MAPPING)
        if m is None:
            return {'CANCELLED'}
        set_tiling(m, self.tiling)
        return {'FINISHED'}


# GLSL dos materiais prontos. Normal e Incoming vêm do nó Geometry, em espaço de mundo.
_STUDIO_GLSL = """// Fake studio reflection: sky above, dark floor below and two soft boxes.
void main(vec3 Normal, vec3 Incoming, vec4 Color, float Strength, float Edge, out vec4 Result,
          out float Alpha)
{
	vec3 n = normalize(gl_FrontFacing ? Normal : -Normal);
	vec3 v = normalize(Incoming);
	vec3 r = reflect(-v, n);
	vec3 env = mix(vec3(0.16, 0.13, 0.11), vec3(0.34, 0.33, 0.32), smoothstep(-0.9, -0.05, r.z));
	env = mix(env, vec3(0.45, 0.55, 0.72), smoothstep(-0.02, 0.06, r.z));
	env = mix(env, vec3(0.85, 0.9, 1.0), smoothstep(0.1, 0.9, r.z));
	env += vec3(0.9) * smoothstep(0.80, 0.97, dot(r, normalize(vec3(0.6, -0.5, 0.62))));
	env += vec3(0.5, 0.55, 0.65) * smoothstep(0.86, 0.98, dot(r, normalize(vec3(-0.85, -0.3, 0.25))));
	// Edge 0: reflects everywhere (metal); 1: only at grazing angles (plastic, glass)
	float fresnel = pow(1.0 - clamp(dot(n, v), 0.0, 1.0), 3.0);
	Result = vec4(env * Color.rgb * Strength * mix(1.0, 0.04 + fresnel, Edge), 1.0);
	// opacity of glass: clear in the middle, solid at the edge and on the soft boxes
	Alpha = clamp(0.1 + fresnel + smoothstep(1.0, 1.6, env.g), 0.0, 1.0);
}
"""

_WOOD_GLSL = """// Wood: growth rings around the Z axis of the object, bent by noise, plus fine fibres.
float hash(vec3 p)
{
	return fract(sin(dot(p, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
}

float noise(vec3 p)
{
	vec3 i = floor(p), f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(mix(hash(i), hash(i + vec3(1, 0, 0)), f.x),
	               mix(hash(i + vec3(0, 1, 0)), hash(i + vec3(1, 1, 0)), f.x), f.y),
	           mix(mix(hash(i + vec3(0, 0, 1)), hash(i + vec3(1, 0, 1)), f.x),
	               mix(hash(i + vec3(0, 1, 1)), hash(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}

void main(vec3 Position, vec4 Light, vec4 Dark, float Scale, out vec4 Result)
{
	vec3 p = Position * Scale;
	float bend = noise(p * vec3(0.9, 0.9, 0.35)) * 1.6 + noise(p * vec3(2.5, 2.5, 0.8)) * 0.4;
	float ring = fract(length(p.xy + vec2(1.7, 0.6)) * 1.8 + bend);
	float grain = smoothstep(0.45, 0.85, ring) * (1.0 - smoothstep(0.88, 1.0, ring));
	float fibre = noise(p * vec3(28.0, 28.0, 2.0));
	vec3 col = mix(Light.rgb, Dark.rgb, clamp(grain * 0.85 + (fibre - 0.5) * 0.45, 0.0, 1.0));
	Result = vec4(col * (0.9 + 0.2 * noise(p * 0.7)), 1.0);
}
"""

_GLOW_GLSL = """// Glow: hot centre, saturated edge and a slow pulse.
void main(vec3 Normal, vec3 Incoming, vec4 Color, vec4 Core, float Pulse, out vec4 Result)
{
	vec3 n = normalize(Normal);
	float facing = clamp(abs(dot(n, normalize(Incoming))), 0.0, 1.0);
	vec3 col = mix(Color.rgb, Core.rgb, pow(facing, 2.5));
	col += Color.rgb * pow(1.0 - facing, 3.0) * 0.6;
	Result = vec4(col * (1.0 + Pulse * sin(TIME * 2.5)), 1.0);
}
"""

# Reflexo de estúdio de cada material: (força, 0 = em toda a superfície / 1 = só nas bordas).
STUDIO = {"PLASTIC": (0.55, 1.0), "METAL": (0.75, 0.0), "GOLD": (0.8, 0.0),
          "RUBBER": (0.12, 1.0), "WOOD": (0.25, 1.0), "GLASS": (1.0, 1.0)}


def _script_node(b, name, code, x, y):
    text = bpy.data.texts.get(name)
    if text is None or text.as_string().strip() != code.strip():
        text = bpy.data.texts.new(name)
        text.from_string(code)
    node = b.add("ShaderNodeGLSLScript", x, y)
    node.script = text
    node.update()
    return node


def _link_view(b, node, x, y):
    geometry = b.add("ShaderNodeNewGeometry", x, y)
    b.link(geometry.outputs["Normal"], node.inputs["Normal"])
    b.link(geometry.outputs["Incoming"], node.inputs["Incoming"])


def studio_node(b, preset, color, x, y):
    node = _script_node(b, "studio_reflection.glsl", _STUDIO_GLSL, x, y)
    node.label = "Studio Reflection"
    _link_view(b, node, x - 200, y - 100)
    strength, edge = STUDIO[preset]
    tint = {'METAL': color, 'GOLD': (1.0, 0.68, 0.22)}.get(preset, (1.0, 1.0, 1.0))
    node.inputs["Color"].default_value = tuple(tint) + (1.0,)
    node.inputs["Strength"].default_value = strength
    node.inputs["Edge"].default_value = edge
    return node


def wood_node(b, color, x, y):
    node = _script_node(b, "wood.glsl", _WOOD_GLSL, x, y)
    node.label = "Wood Grain"
    coord = b.add("ShaderNodeTexCoord", x - 200, y)
    b.link(coord.outputs["Object"], node.inputs["Position"])
    node.inputs["Light"].default_value = tuple(min(1.0, c * 1.35) for c in color) + (1.0,)
    node.inputs["Dark"].default_value = tuple(c * 0.35 for c in color) + (1.0,)
    node.inputs["Scale"].default_value = 2.0
    return node


def glow_node(b, color, x, y):
    node = _script_node(b, "glow.glsl", _GLOW_GLSL, x, y)
    node.label = "Glow"
    _link_view(b, node, x - 200, y)
    node.inputs["Color"].default_value = (color[0], color[1] * 0.6, color[2] * 0.25, 1.0)
    node.inputs["Core"].default_value = (1.0, 0.93, 0.7, 1.0)
    node.inputs["Pulse"].default_value = 0.08
    return node


# Pontos de partida com valores que todo mundo procura.
PRESETS = (
    ("PLASTIC", "Plastic", (0.8, 0.1, 0.1), 0.0, 0.35, 1.0, 0.0),
    ("METAL", "Metal", (0.8, 0.8, 0.8), 1.0, 0.25, 1.0, 0.0),
    ("GOLD", "Gold", (1.0, 0.77, 0.34), 1.0, 0.2, 1.0, 0.0),
    ("RUBBER", "Rubber", (0.05, 0.05, 0.05), 0.0, 0.9, 1.0, 0.0),
    ("WOOD", "Wood (no texture)", (0.45, 0.28, 0.14), 0.0, 0.6, 1.0, 0.0),
    ("GLASS", "Glass", (1.0, 1.0, 1.0), 0.0, 0.0, 0.15, 0.0),
    ("EMISSIVE", "Glowing", (1.0, 0.6, 0.2), 0.0, 0.5, 1.0, 4.0),
    ("REFLECTIVE", "Reflective (signs, vests)", (0.35, 0.36, 0.38), 0.0, 0.7, 1.0, 0.0),
)


class MATERIAL_OT_recipe_preset(Operator):
    """Replace the material with a ready-made starting point"""
    bl_idname = "material.recipe_preset"
    bl_label = "Material Preset"
    bl_options = {'REGISTER', 'UNDO'}

    preset: EnumProperty(name="Preset", items=[(p[0], p[1], "") for p in PRESETS])

    @classmethod
    def poll(cls, context):
        return context.object is not None and context.object.type in {'MESH', 'CURVE', 'SURFACE', 'FONT'}

    def execute(self, context):
        _id, label, color, metal, rough, alpha, emit = next(p for p in PRESETS if p[0] == self.preset)
        mat = target_material(context, label)
        mat[RECIPE_KEY] = "preset"
        # Retrorreflexão (placa, colete): cinza de dia, branco com a luz junto do olho.
        mat.retroreflection = 18.0 if self.preset == 'REFLECTIVE' else 0.0
        mat.retroreflection_angle = 25.0
        # Reaplicar num material que já era vidro não pode deixar o Alpha ligado.
        mat.game_settings.alpha_blend = 'ALPHA' if alpha < 1.0 else 'OPAQUE'
        if material_uses_pbr(context, mat):
            build_pbr_preset(mat, self.preset, color, metal, rough, alpha, emit)
            return {'FINISHED'}
        # Game legado: nó Material + borda Fresnel para cada preset ter cara própria.
        build_legacy_preset(mat, self.preset, color, metal, rough, alpha, emit)
        return {'FINISHED'}


def build_matcap(mat, image, side, convert=False):
    """Matcap: a normal vista pela câmera escolhe o ponto da imagem. Sem luz da cena.
    Com convert, só o lado pedido é refeito e o outro fica."""
    pbr = side == 'PBR'
    # ajustes do outro lado, para a conversão não voltar ao padrão
    old = matcap_controls(mat, 'CLASSIC' if pbr else 'PBR') if convert else None
    values = [s.default_value for s in old[0].inputs[:3]] + [tuple(old[1].inputs["Color2"].default_value)] if old else None
    b = TreeBuilder(mat, side if convert else None)
    if pbr:
        geo = b.add("ShaderNodeNewGeometry", -800, 0)
        vt = b.add("ShaderNodeVectorTransform", -600, 0, label="Normal (camera)")
        vt.vector_type = 'NORMAL'
        vt.convert_from = 'WORLD'
        vt.convert_to = 'CAMERA'
        b.link(geo.outputs["Normal"], vt.inputs["Vector"])
        m = b.add("ShaderNodeMapping", -400, 0, label="Matcap coordinates")
        m.vector_type = 'POINT'
        # um pouco menos que 0.5: a borda da imagem não vaza na silhueta
        set_mapping(m, (0.5, 0.5, 0.0), (0.0, 0.0, 0.0), (0.49, 0.49, 1.0))
        b.link(vt.outputs["Vector"], m.inputs["Vector"])
        node, color = b.image(True, image, 0, 0, name=MATCAP, label="Matcap")
        node.extension = 'EXTEND'
        b.link(m.outputs["Vector"], node.inputs["Vector"])
        color = matcap_adjust(b, color, 250, values)
        emission = b.add("ShaderNodeEmission", 650, 0)
        out = b.add("ShaderNodeOutputMaterial", 850, 0)
        b.link(color, emission.inputs["Color"])
        b.link(emission.outputs["Emission"], out.inputs["Surface"])
    else:
        # Coordenada Normal do slot: sempre no espaço da câmera. O nó Geometry muda de espaço
        # quando a cena usa nós PBR.
        mnode = b.legacy_output(mat, 0, 0)
        mnode.name, mnode.label = MATCAP, "Matcap"
        base = mnode.material
        if not base.get("ae_generated"):
            # nunca muda um material montado pelo usuário
            base = mnode.material = bpy.data.materials.new(mat.name + " Base")
            base["ae_generated"] = True
        base.use_shadeless = True
        tex = bpy.data.textures.new("Matcap", 'IMAGE')
        tex.image = image
        tex.extension = 'EXTEND'
        slot = base.texture_slots.add()
        slot.texture = tex
        slot.texture_coords = 'NORMAL'
        slot.scale = (0.98, 0.98, 1.0)
        color = matcap_adjust(b, mnode.outputs["Color"], 300, values)
        out = next(n for n in b.tree.nodes if n.bl_idname == "ShaderNodeOutput" and n.name not in b.old)
        out.location = (750, 0)
        b.link(color, out.inputs["Color"])
    if convert:
        b.finish_side()


def matcap_adjust(b, color, x, values):
    """Nós para o usuário mudar a cor da matcap sem trocar a imagem."""
    hsv = b.add("ShaderNodeHueSaturation", x, 0, name=MATCAP_ADJUST, label="Adjust")
    b.link(color, hsv.inputs["Color"])
    tint = b.add("ShaderNodeMixRGB", x + 200, 0, name=MATCAP_TINT, label="Tint")
    tint.blend_type = 'MULTIPLY'
    tint.inputs["Fac"].default_value = 1.0
    tint.inputs["Color2"].default_value = (1.0, 1.0, 1.0, 1.0)
    b.link(hsv.outputs["Color"], tint.inputs["Color1"])
    if values:
        for socket, value in zip(hsv.inputs[:3], values):
            socket.default_value = value
        tint.inputs["Color2"].default_value = values[3]
    return tint.outputs["Color"]


def matcap_nodes(mat, side):
    """Nós ligados à saída do lado. O lado criado primeiro não tem marca, só as ligações dizem."""
    if not mat.node_tree:
        return []
    found = []
    for out in mat.node_tree.nodes:
        if out.bl_idname == SIDE_OUTPUT[side]:
            for socket in out.inputs:
                found.extend(_nodes_upstream(socket))
    return found


def matcap_controls(mat, side):
    """(Adjust, Tint) do lado, ou None."""
    nodes = matcap_nodes(mat, side)
    found = [next((n for n in nodes if n.name.startswith(name)), None)
             for name in (MATCAP_ADJUST, MATCAP_TINT)]
    return found if all(found) else None


def matcap_image_owner(mat, side):
    """Quem guarda a imagem da matcap do lado: o nó (PBR) ou a textura (Classic)."""
    for node in matcap_nodes(mat, side):
        if node.name.startswith(MATCAP):
            if node.bl_idname == "ShaderNodeTexImage":
                return node
            base = getattr(node, "material", None)
            slot = base.texture_slots[0] if base else None
            if slot and slot.texture:
                return slot.texture
    return None


def matcap_image(mat, side):
    """Imagem da matcap do lado, ou None se ele não é (mais) uma matcap."""
    if mat.get(RECIPE_KEY) != "matcap":
        return None
    return getattr(matcap_image_owner(mat, side), "image", None)


def apply_matcap(context, path):
    mat = target_material(context, "Matcap")
    image = load_image(path)
    # a imagem vai dentro do arquivo: o jogo exportado não depende da pasta do editor
    if not image.packed_file:
        image.pack()
    mat[RECIPE_KEY] = "matcap"
    mat.retroreflection = 0.0
    mat.game_settings.alpha_blend = 'OPAQUE'
    mat.use_transparency = False
    mat.alpha = 1.0
    build_matcap(mat, image, 'PBR' if material_uses_pbr(context, mat) else 'CLASSIC')


class MATERIAL_OT_recipe_matcap(Operator):
    """Material painted by a picture of a lit sphere (matcap): very cheap, ignores the scene lights"""
    bl_idname = "material.recipe_matcap"
    bl_label = "Matcap Material"
    bl_options = {'REGISTER', 'UNDO'}

    preset: EnumProperty(name="Matcap", items=[(m[0], m[1], "") for m in MATCAPS])

    @classmethod
    def poll(cls, context):
        return context.object is not None and context.object.type in {'MESH', 'CURVE', 'SURFACE', 'FONT'}

    def execute(self, context):
        apply_matcap(context, os.path.join(MATCAP_DIR, "matcap_%s.png" % self.preset))
        return {'FINISHED'}


class MATERIAL_OT_recipe_matcap_image(Operator):
    """Use your own matcap picture (a lit sphere filling a square image)"""
    bl_idname = "material.recipe_matcap_image"
    bl_label = "Matcap from Image"
    bl_options = {'REGISTER', 'UNDO'}

    filepath: StringProperty(subtype='FILE_PATH')
    filter_image: bpy.props.BoolProperty(default=True, options={'HIDDEN', 'SKIP_SAVE'})
    filter_folder: bpy.props.BoolProperty(default=True, options={'HIDDEN', 'SKIP_SAVE'})

    @classmethod
    def poll(cls, context):
        return context.object is not None and context.object.type in {'MESH', 'CURVE', 'SURFACE', 'FONT'}

    def invoke(self, context, event):
        context.window_manager.fileselect_add(self)
        return {'RUNNING_MODAL'}

    def execute(self, context):
        if not self.filepath or not os.path.isfile(self.filepath):
            self.report({'ERROR'}, "Choose an image file")
            return {'CANCELLED'}
        apply_matcap(context, self.filepath)
        return {'FINISHED'}


def build_pbr_preset(mat, preset, color, metal, rough, alpha, emit):
    b = TreeBuilder(mat)
    bsdf = b.pbr_output(0, 0)
    out = b.nodes["Material Output"]
    if preset == 'EMISSIVE':
        glow = glow_node(b, color, -250, -200)
        emission = b.add("ShaderNodeEmission", 50, -200)
        b.link(glow.outputs["Result"], emission.inputs["Color"])
        b.link(emission.outputs["Emission"], out.inputs["Surface"])
        b.nodes.remove(bsdf)
        return
    if preset == 'GLASS':
        # o Glass BSDF sai branco no jogo: transparente misturado com o reflexo de estúdio
        b.nodes.remove(bsdf)
        studio = studio_node(b, preset, color, -250, -200)
        studio.inputs["Edge"].default_value = 0.35
        emission = b.add("ShaderNodeEmission", 50, -300)
        b.link(studio.outputs["Result"], emission.inputs["Color"])
        clear = b.add("ShaderNodeBsdfTransparent", 50, -100)
        mix = b.add("ShaderNodeMixShader", 300, -200)
        b.link(studio.outputs["Alpha"], mix.inputs[0])
        b.link(clear.outputs[0], mix.inputs[1])
        b.link(emission.outputs[0], mix.inputs[2])
        b.link(mix.outputs[0], out.inputs["Surface"])
        return
    else:
        surface = bsdf
        bsdf.inputs["Base Color"].default_value = color + (1.0,)
        # um metal 100% reflete só o ambiente da cena: deixa um resto de difuso
        bsdf.inputs["Metallic"].default_value = metal * 0.85
        bsdf.inputs["Roughness"].default_value = rough
        if preset == 'WOOD':
            wood = wood_node(b, color, -300, 0)
            b.link(wood.outputs["Result"], bsdf.inputs["Base Color"])
    if preset not in STUDIO:
        return
    studio = studio_node(b, preset, color, -250, -600)
    emission = b.add("ShaderNodeEmission", 50, -600)
    emission.inputs["Strength"].default_value = 0.6 if metal else 1.0
    b.link(studio.outputs["Result"], emission.inputs["Color"])
    add = b.add("ShaderNodeAddShader", 250, -250)
    b.link(surface.outputs[0], add.inputs[0])
    b.link(emission.outputs["Emission"], add.inputs[1])
    b.link(add.outputs["Shader"], out.inputs["Surface"])


# Brilho de borda por preset (cor, força, expoente): metal reflete a própria cor,
# plástico e vidro refletem branco, borracha quase nada.
LEGACY_RIM = {
    "PLASTIC": (None, 0.25, 4.0),
    "METAL": ("SELF", 0.25, 2.0),
    "GOLD": ("SELF", 0.25, 2.0),
    "RUBBER": (None, 0.03, 5.0),
    "WOOD": (None, 0.1, 4.0),
    "GLASS": (None, 1.0, 3.0),
    "REFLECTIVE": (None, 0.0, 4.0),
    "EMISSIVE": ("SELF", 0.6, 2.0),
}


def build_legacy_preset(mat, preset, color, metal, rough, alpha, emit):
    b = TreeBuilder(mat)
    mnode = b.legacy_output(mat, 400, 0)
    base = mnode.material
    out = b.nodes["Output"]
    base.retroreflection = mat.retroreflection
    base.retroreflection_angle = mat.retroreflection_angle
    if preset == 'EMISSIVE':
        glow = glow_node(b, color, 650, 0)
        b.link(glow.outputs["Result"], out.inputs["Color"])
        out.location = (1050, 0)
        return
    if preset == 'WOOD':
        base.diffuse_color = (1.0, 1.0, 1.0)
        wood = wood_node(b, color, 100, 0)
        b.link(wood.outputs["Result"], mnode.inputs["Color"])
    base.diffuse_color = tuple(c * 0.25 for c in color) if metal else color
    base.diffuse_intensity = 1.0 if metal else 0.8
    base.specular_color = color if metal else (1.0, 1.0, 1.0)
    base.specular_intensity = (1.0 - rough) * (1.0 if metal else 0.6)
    base.specular_hardness = int(5 + (1.0 - rough) ** 2 * 450)
    # Metallic/Roughness do material do fork (padrão 0.5/0.5 deixava tudo igual).
    base.specular_metallic_bsdf = metal
    base.specular_roughness_bsdf = max(rough, 0.05)
    base.use_transparency = alpha < 1.0
    base.alpha = alpha
    mat.use_transparency = alpha < 1.0
    mat.alpha = alpha

    # Fresnel: (1 - |N.V|) ^ expoente
    rim_kind, rim_strength, rim_power = LEGACY_RIM.get(preset, (None, 0.2, 4.0))
    geo = b.add("ShaderNodeGeometry", -400, -300)
    dot = b.add("ShaderNodeVectorMath", -200, -300)
    dot.operation = 'DOT_PRODUCT'
    b.link(geo.outputs["Normal"], dot.inputs[0])
    b.link(geo.outputs["View"], dot.inputs[1])
    ab = b.add("ShaderNodeMath", 0, -300)
    ab.operation = 'ABSOLUTE'
    b.link(dot.outputs["Value"], ab.inputs[0])
    inv = b.add("ShaderNodeMath", 150, -300)
    inv.operation = 'SUBTRACT'
    inv.inputs[0].default_value = 1.0
    b.link(ab.outputs["Value"], inv.inputs[1])
    pw = b.add("ShaderNodeMath", 300, -300, name="AE_fresnel", label="Fresnel")
    pw.operation = 'POWER'
    pw.inputs[1].default_value = rim_power
    b.link(inv.outputs["Value"], pw.inputs[0])
    fac = b.add("ShaderNodeMath", 450, -300)
    fac.operation = 'MULTIPLY'
    fac.inputs[1].default_value = rim_strength
    b.link(pw.outputs["Value"], fac.inputs[0])

    rim = b.add("ShaderNodeMixRGB", 650, 0, name="AE_rim", label="Edge Shine")
    rim.blend_type = 'ADD'
    b.link(fac.outputs["Value"], rim.inputs["Fac"])
    b.link(mnode.outputs["Color"], rim.inputs["Color1"])
    rim_color = color if rim_kind == "SELF" else (1.0, 1.0, 1.0)
    rim.inputs["Color2"].default_value = tuple(rim_color) + (1.0,)
    last = rim.outputs["Color"]

    if preset in STUDIO:
        studio = studio_node(b, preset, color, 650, 300)
        add = b.add("ShaderNodeMixRGB", 850, 0, name="AE_studio", label="Reflection")
        add.blend_type = 'ADD'
        add.inputs["Fac"].default_value = 1.0
        b.link(last, add.inputs["Color1"])
        b.link(studio.outputs["Result"], add.inputs["Color2"])
        last = add.outputs["Color"]

    out.location = (1050, 0)
    b.link(last, out.inputs["Color"])
    if alpha < 1.0:
        # Vidro: mais opaco nas bordas.
        a = b.add("ShaderNodeMath", 650, -300)
        a.operation = 'ADD'
        a.use_clamp = True
        a.inputs[0].default_value = alpha
        b.link(pw.outputs["Value"], a.inputs[1])
        b.link(a.outputs["Value"], out.inputs["Alpha"])

# ---------------------------------------------------------------------------
# Converter material do jeito antigo (slots de textura) para nós PBR
# ---------------------------------------------------------------------------

# Que papel cada "Influence" do slot cumpre no grafo novo. A ordem importa: é a ordem
# em que os slots são lidos e empilhados.
SLOT_ROLES = (
    ("use_map_color_diffuse", "color"),
    ("use_map_normal", "normal"),
    ("use_map_specular", "specular"),
    ("use_map_hardness", "roughness"),
    ("use_map_alpha", "alpha"),
    ("use_map_emit", "emit"),
)


def legacy_slots(mat):
    """Slots de textura ligados do material, como (slot, imagem ou None, [papéis])."""
    out = []
    for i, slot in enumerate(mat.texture_slots):
        if slot is None or not mat.use_textures[i] or slot.texture is None:
            continue
        roles = [role for prop, role in SLOT_ROLES if getattr(slot, prop, False)]
        if not roles:
            continue
        tex = slot.texture
        img = tex.image if tex.type == 'IMAGE' else None
        out.append((slot, img, roles))
    return out


def first_uv_layer_name(ob):
    """Nome da primeira UV do mesh ativo, ou vazio quando o material não tem mesh/UV associado."""
    if ob is None or ob.type != 'MESH':
        return ""
    uv_textures = getattr(ob.data, "uv_textures", None)
    return uv_textures[0].name if uv_textures and len(uv_textures) else ""


def build_pbr_from_legacy(mat, ob=None):
    """Monta um grafo Principled a partir dos slots de textura do material.

    Devolve (trazidos, ignorados): nomes de textura que entraram no grafo e os que não
    deram (texturas procedurais do BI não têm equivalente direto em nó do Cycles).
    """
    image = matcap_image(mat, 'CLASSIC')
    if image:
        build_matcap(mat, image, 'PBR', convert=True)
        return [image.name], []
    # Antes do TreeBuilder, que liga os nós.
    classic_nodes = mat.use_nodes and has_side(mat, 'CLASSIC')
    b = TreeBuilder(mat, 'PBR')
    # Lado Classic montado com nós: a origem é o material base dele.
    source = b.base if classic_nodes and b.base else mat
    slots = legacy_slots(source)

    bsdf = b.add("ShaderNodeBsdfPrincipled", 300, 0)
    out = b.add("ShaderNodeOutputMaterial", 900, 0)

    # Valores do material entram como ponto de partida; textura, quando houver, sobrescreve.
    # O BI multiplica a cor pelo Intensity; sem isso o cubo padrão (0.8 x 0.8) clareia.
    k = source.diffuse_intensity
    bsdf.inputs["Base Color"].default_value = tuple(c * k for c in source.diffuse_color) + (1.0,)
    # Metallic/Roughness BSDF só valem com os shaders GGX/Lambert Custom. Todo material
    # nasce com metallic_bsdf = 0.5 (BKE_material_init), então copiar sem checar deixava
    # o cubo padrão meio metálico: escuro e espelhado.
    # No GLSL clássico (gpu_material.c) metallic_bsdf/roughness_bsdf valem para QUALQUER
    # shader: o difuso é multiplicado por (1 - metallic), o specular e o ambiente usam os
    # dois. O cubo inicial (CookTorr, metallic 0.95, roughness 0.01) depende disso.
    metallic = source.specular_metallic_bsdf
    roughness = source.specular_roughness_bsdf
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Roughness"].default_value = max(roughness, 0.02)
    bsdf.inputs["Specular"].default_value = min(source.specular_intensity, 1.0)

    coords = {}
    default_uv_layer = first_uv_layer_name(ob)

    def coord_source(slot):
        """Fonte de coordenada do slot, reaproveitada entre slots que usam a mesma."""
        # O BI usa a primeira UV do mesh quando o slot está em UV mas o campo Map ficou
        # vazio. Torne esse fallback explícito no grafo PBR; além de documentar a intenção,
        # evita que o nó Texture Coordinate escolha outra UV conforme muda a UV ativa.
        uv_layer = (slot.uv_layer or default_uv_layer) if slot.texture_coords == 'UV' else ""
        key = (slot.texture_coords, uv_layer)
        if key not in coords:
            y = 400 - 220 * len(coords)
            if slot.texture_coords == 'UV':
                label = "UV: " + uv_layer if uv_layer else "UV Map"
                n = b.add("ShaderNodeUVMap", -1500, y, label=label)
                n.uv_map = uv_layer
                coords[key] = n.outputs["UV"]
            elif slot.texture_coords in {'REFLECTION', 'NORMAL'}:
                # Matcap e afins: o BI usa o vetor em espaço de câmera e remapeia de -1..1
                # para 0..1 (mtex_2d_mapping). O Texture Coordinate devolve em espaço de
                # mundo, então volta para câmera e aplica o mesmo remapeamento.
                n = b.add("ShaderNodeTexCoord", -1900, y)
                vt = b.add("ShaderNodeVectorTransform", -1700, y,
                           label=slot.texture_coords.title() + " (camera)")
                vt.vector_type = 'NORMAL' if slot.texture_coords == 'NORMAL' else 'VECTOR'
                vt.convert_from = 'WORLD'
                vt.convert_to = 'CAMERA'
                if slot.texture_coords == 'NORMAL':
                    geo = b.add("ShaderNodeNewGeometry", -1900, y - 200)
                    b.link(geo.outputs["Normal"], vt.inputs["Vector"])
                else:
                    b.link(n.outputs["Reflection"], vt.inputs["Vector"])
                m = b.add("ShaderNodeMapping", -1500, y, label="-1..1 -> 0..1")
                m.vector_type = 'POINT'
                set_mapping(m, (0.5, 0.5, 0.0), (0.0, 0.0, 0.0), (0.5, 0.5, 1.0))
                b.link(vt.outputs["Vector"], m.inputs["Vector"])
                coords[key] = m.outputs["Vector"]
            else:
                n = b.add("ShaderNodeTexCoord", -1500, y)
                coords[key] = n.outputs["Generated" if slot.texture_coords == 'ORCO' else "UV"]
        return coords[key]

    def place(slot, node, y):
        """Liga a coordenada no nó de imagem com o Offset/Size/Rotation do painel.

        O shader do jogo faz (gpu_shader_material.glsl, mtex_mapping_transform):

            out = R(rot) * (co - 0.5) * size + 0.5 + ofs      # gira, depois escala

        Já um Mapping -- tanto o nó quanto o texture_mapping embutido do nó de imagem,
        que BKE_texture_mapping_init monta como loc*rot*size -- faz o contrário:

            out = loc + R(rot) * (size * co)                  # escala, depois gira

        Os dois batem quando a rotação e a escala comutam: sem rotação, ou com escala
        igual em X e Y. Aí a conta toda cabe numa matriz só, com
        loc = (ofs + 0.5) - R*(0.5*size), e vale a pena usar o texture_mapping do
        próprio nó em vez de um nó Mapping separado: o modo Texture da 3D view não roda
        GLSL, ele só carrega essa matriz (drawmesh.c, tex_mat_set_texture_cb), então
        mapping que mora num nó à parte simplesmente some ali.

        Com rotação E escala diferente em X/Y não existe matriz única equivalente, e aí
        volta a cadeia de três nós (centraliza, gira, escala+offset) para não trocar a
        ordem e cisalhar a textura. Nesse caso o modo Texture fica sem o mapping; o modo
        Material e o jogo continuam certos.
        """
        src = coord_source(slot)
        size = tuple(slot.scale)
        ofs = tuple(slot.offset)
        rot = slot.rotation

        if size != (1.0, 1.0, 1.0) or ofs != (0.0, 0.0, 0.0) or rot != 0.0:
            if rot == 0.0 or abs(size[0] - size[1]) < 1e-6:
                c, s = math.cos(rot), math.sin(rot)
                hx, hy, hz = 0.5 * size[0], 0.5 * size[1], 0.5 * size[2]
                tm = node.texture_mapping
                tm.vector_type = 'POINT'
                tm.translation = (ofs[0] + 0.5 - (hx * c - hy * s),
                                  ofs[1] + 0.5 - (hx * s + hy * c),
                                  ofs[2] + 0.5 - hz)
                tm.rotation = (0.0, 0.0, rot)
                tm.scale = size
            else:
                steps = [
                    ("Centro", (-0.5, -0.5, -0.5), 0.0, (1.0, 1.0, 1.0)),
                    ("Rotation", (0.0, 0.0, 0.0), rot, (1.0, 1.0, 1.0)),
                    ("Offset/Size", (ofs[0] + 0.5, ofs[1] + 0.5, ofs[2] + 0.5), 0.0, size),
                ]
                x = -1050 - 150 * (len(steps) - 1)
                for label, translation, rotation, scale in steps:
                    m = b.add("ShaderNodeMapping", x, y + 150, label=label)
                    m.vector_type = 'POINT'
                    set_mapping(m, translation, (0.0, 0.0, rotation), scale)
                    b.link(src, m.inputs["Vector"])
                    src = m.outputs["Vector"]
                    x += 150

        b.link(src, node.inputs["Vector"])

    brought, skipped = [], []
    color_out = None
    alpha_out = None
    emit_out = None
    row = 0

    for slot, img, roles in slots:
        if img is None:
            skipped.append("%s (%s)" % (slot.texture.name, slot.texture.type.lower()))
            continue
        y = 300 - 320 * row
        row += 1
        # Normal/specular/roughness/alpha são dados, não cor: fora do espaço sRGB.
        data = roles != ["color"]
        node, img_color = b.image(True, img, -850, y, label=slot.texture.name, data=data)
        place(slot, node, y)
        brought.append("%s -> %s" % (slot.texture.name, "/".join(roles)))

        for role in roles:
            if role == "color":
                first = color_out is None
                if first and slot.blend_type == 'MIX' and slot.diffuse_color_factor >= 1.0:
                    color_out = img_color
                    # Nó de textura ativo: é ele que o modo Texture da 3D view desenha
                    # (nodeGetActiveTexture) e o que o Texture Paint pinta. Sem marcar,
                    # sobra o primeiro nó de textura da lista, que pode ser o normal map.
                    b.tree.nodes.active = node
                else:
                    # Segundo slot de cor em diante: empilha com o blend do próprio slot.
                    m = b.add("ShaderNodeMixRGB", -550, y, label="Layer: " + slot.texture.name)
                    # Os modos do slot do BI e os do MixRGB quase coincidem; o que não existir
                    # lá vira MIX em vez de estourar.
                    try:
                        m.blend_type = slot.blend_type
                    except TypeError:
                        m.blend_type = 'MIX'
                    m.inputs["Fac"].default_value = slot.diffuse_color_factor
                    if first:
                        # Primeiro slot com Multiply/Add/fator < 1: no BI ele se mistura
                        # com a cor do material, não a substitui.
                        m.inputs["Color1"].default_value = bsdf.inputs["Base Color"].default_value[:]
                        b.tree.nodes.active = node
                    else:
                        b.link(color_out, m.inputs["Color1"])
                    b.link(img_color, m.inputs["Color2"])
                    color_out = m.outputs["Color"]
            elif role == "normal" and not getattr(slot.texture, "use_normal_map", False):
                # Sem "Normal Map" marcado na textura o BI usa a imagem como altura (bump),
                # mesmo que ela seja um normal map: vira nó Bump, não Normal Map.
                bp = b.add("ShaderNodeBump", -550, y - 150, label="Bump")
                # Mesma conta do GLSL clássico (gpu_material.c, bump ntap): a altura entra
                # com hScale = -0.1 * Normal sobre a normal negada do BI. No node_bump isso
                # é Distance = 0.1 * |Normal|, invertido quando o fator é positivo, com
                # Strength cheio. Strength = fator e Distance = 1 deixava o relevo 100x
                # mais forte e virado ao contrário.
                bp.invert = slot.normal_factor > 0.0
                bp.inputs["Strength"].default_value = 1.0
                bp.inputs["Distance"].default_value = 0.1 * abs(slot.normal_factor)
                b.link(img_color, bp.inputs["Height"])
                b.link(bp.outputs["Normal"], bsdf.inputs["Normal"])
            elif role == "normal":
                nm = b.add("ShaderNodeNormalMap", -550, y - 150)
                nm.inputs["Strength"].default_value = abs(slot.normal_factor)
                b.link(img_color, nm.inputs["Color"])
                b.link(nm.outputs["Normal"], bsdf.inputs["Normal"])
            elif role == "specular":
                b.link(img_color, bsdf.inputs["Specular"])
            elif role == "roughness":
                # No BI o mapa é de Hardness: mais claro = mais liso, ou seja, roughness invertido.
                inv = b.add("ShaderNodeInvert", -550, y - 150, label="Hardness -> Roughness")
                b.link(img_color, inv.inputs["Color"])
                b.link(inv.outputs["Color"], bsdf.inputs["Roughness"])
            elif role == "alpha":
                alpha_out = node.outputs["Alpha"] if img.depth in {32, 64, 128} else img_color
            elif role == "emit":
                emit_out = img_color

    if color_out is not None:
        b.link(color_out, bsdf.inputs["Base Color"])

    surface = bsdf.outputs["BSDF"]

    if emit_out is not None:
        em = b.add("ShaderNodeEmission", 550, -250, label="Emit")
        em.inputs["Strength"].default_value = max(source.emit, 0.1)
        b.link(emit_out, em.inputs["Color"])
        add = b.add("ShaderNodeAddShader", 720, -100)
        b.link(surface, add.inputs[0])
        b.link(em.outputs["Emission"], add.inputs[1])
        surface = add.outputs["Shader"]

    # Sem mapa de alpha, o Alpha do próprio material (só vale com Transparency ligado).
    see_through = source.use_transparency and source.alpha < 1.0
    if alpha_out is not None or see_through:
        tr = b.add("ShaderNodeBsdfTransparent", 550, 250)
        mix = b.add("ShaderNodeMixShader", 720, 150, label="Alpha")
        if alpha_out is not None:
            b.link(alpha_out, mix.inputs["Fac"])
        else:
            mix.inputs["Fac"].default_value = source.alpha
        if mat.game_settings.alpha_blend == 'OPAQUE':
            mat.game_settings.alpha_blend = 'ALPHA'
        b.link(tr.outputs["BSDF"], mix.inputs[1])
        b.link(surface, mix.inputs[2])
        surface = mix.outputs["Shader"]
        # GPU_material_from_blender só liga o blend quando ma->alpha < 1, mesmo com a
        # transparência vindo de nó; sem isto o mapa de alpha não recorta nada.
        mat.use_transparency = True
        if mat.alpha >= 1.0:
            mat.alpha = 0.999

    b.link(surface, out.inputs["Surface"])
    b.finish_side()
    return brought, skipped


def _nodes_upstream(socket, seen=None):
    """Nós ligados acima de um socket, na ordem mais próxima -> mais distante."""
    if socket is None or not socket.is_linked:
        return []
    seen = set() if seen is None else seen
    out = []
    for link in socket.links:
        node = link.from_node
        key = node.as_pointer()
        if key in seen:
            continue
        seen.add(key)
        out.append(node)
        for node_input in node.inputs:
            out.extend(_nodes_upstream(node_input, seen))
    return out


def _upstream_images(socket):
    images = []
    for node in _nodes_upstream(socket):
        if node.bl_idname == "ShaderNodeTexImage" and node.image and node not in images:
            images.append(node)
    return images


def _input_value(node, name, default):
    socket = node.inputs.get(name) if node else None
    if socket is None:
        return default
    value = socket.default_value
    try:
        return tuple(value)
    except TypeError:
        return value


def _image_uv_layer(image_node, ob):
    vector = image_node.inputs.get("Vector")
    for node in _nodes_upstream(vector):
        if node.bl_idname == "ShaderNodeUVMap":
            return node.uv_map or first_uv_layer_name(ob)
        if node.bl_idname == "ShaderNodeTexCoord":
            return first_uv_layer_name(ob)
    return first_uv_layer_name(ob)


def _transparent_alpha(surface_socket):
    """Retorna (socket do alpha, valor padrão, inverter) para um Mix com Transparent."""
    for node in _nodes_upstream(surface_socket):
        if node.bl_idname != "ShaderNodeMixShader":
            continue
        left = _nodes_upstream(node.inputs[1])
        right = _nodes_upstream(node.inputs[2])
        left_transparent = any(n.bl_idname == "ShaderNodeBsdfTransparent" for n in left)
        right_transparent = any(n.bl_idname == "ShaderNodeBsdfTransparent" for n in right)
        if left_transparent != right_transparent:
            # Mix(Transparent, Surface, fac): fac já é a opacidade. Se o Transparent
            # estiver do outro lado, a opacidade é 1-fac.
            fac = node.inputs[0]
            return fac, float(fac.default_value), right_transparent
    return None, 1.0, False


def _classic_texture_slot(base, image, uv_layer, role, invert=False,
                          normal_factor=1.0, use_normal_map=False):
    slot = base.texture_slots.add()
    if slot is None:
        return None
    texture = bpy.data.textures.new(image.name + " " + role.title(), 'IMAGE')
    texture.image = image
    texture.use_alpha = True
    slot.texture = texture
    slot.texture_coords = 'UV'
    slot.uv_layer = uv_layer
    slot.invert = invert

    for prop, unused_role in SLOT_ROLES:
        setattr(slot, prop, unused_role == role)
    if role == "normal":
        texture.use_normal_map = use_normal_map
        slot.normal_factor = normal_factor
    return slot


def build_classic_from_pbr(mat, ob=None):
    """Converte o subconjunto compatível de um grafo PBR para nós/material Classic.

    Os Texts de Vertex/Geometry/Fragment pertencem ao Material, não à árvore, então são
    preservados. Retorna (itens convertidos, avisos de aproximação).
    """
    image = matcap_image(mat, 'PBR')
    if image:
        build_matcap(mat, image, 'CLASSIC', convert=True)
        return [image.name], []
    tree = mat.node_tree
    # Vale também com os nós desligados: o material Classic sem nós guarda o lado PBR.
    if tree is None or not has_side(mat, 'PBR'):
        return [], ["the material has no PBR node tree"]

    outputs = [n for n in tree.nodes if n.bl_idname == "ShaderNodeOutputMaterial"]
    output = tree.nodes.active if tree.nodes.active in outputs else (outputs[0] if outputs else None)
    surface_socket = output.inputs.get("Surface") if output else None
    surface_nodes = _nodes_upstream(surface_socket)
    principled = [n for n in surface_nodes if n.bl_idname == "ShaderNodeBsdfPrincipled"]
    emissions = [n for n in surface_nodes if n.bl_idname == "ShaderNodeEmission"]
    glasses = [n for n in surface_nodes if n.bl_idname == "ShaderNodeBsdfGlass"]
    warnings = []
    brought = []

    if not principled and not emissions and not glasses:
        return [], ["no Principled, Emission or Glass surface was found"]
    if len(principled) > 1:
        warnings.append("multiple Principled shaders: the first one was used")

    shader = principled[0] if principled else None
    if shader:
        base_color = _input_value(shader, "Base Color", (0.8, 0.8, 0.8, 1.0))
        metallic = float(_input_value(shader, "Metallic", 0.0))
        roughness = float(_input_value(shader, "Roughness", 0.5))
        specular = float(_input_value(shader, "Specular", 0.5))
        normal_socket = shader.inputs.get("Normal")
        normal_nodes = _nodes_upstream(normal_socket)
        normal_strength = 1.0
        for node in normal_nodes:
            if node.bl_idname in {"ShaderNodeNormalMap", "ShaderNodeBump"}:
                normal_strength = float(_input_value(node, "Strength", 1.0))
                break
        unsupported = (
            ("Subsurface", 0.0), ("Anisotropic", 0.0), ("Sheen", 0.0),
            ("Clearcoat", 0.0), ("Transmission", 0.0),
        )
        used = [name for name, zero in unsupported
                if float(_input_value(shader, name, zero)) > zero]
        if used:
            warnings.append("no Classic equivalent for " + ", ".join(used))
    elif glasses:
        glass = glasses[0]
        base_color = _input_value(glass, "Color", (1.0, 1.0, 1.0, 1.0))
        metallic, roughness, specular = 0.0, float(_input_value(glass, "Roughness", 0.0)), 1.0
        normal_socket, normal_strength = glass.inputs.get("Normal"), 1.0
        warnings.append("Glass was approximated with a transparent Classic material")
    else:
        emission = emissions[0]
        base_color = _input_value(emission, "Color", (1.0, 1.0, 1.0, 1.0))
        metallic, roughness, specular = 0.0, 0.5, 0.0
        normal_socket, normal_strength = None, 1.0

    alpha_socket, alpha, invert_alpha = _transparent_alpha(surface_socket)
    # Transparent na segunda entrada: o valor do Fac é a transparência, não a opacidade.
    if invert_alpha and not alpha_socket.is_linked:
        alpha = 1.0 - alpha
    if glasses and not principled:
        alpha = 0.15

    emit = 0.0
    emission_color_socket = None
    if emissions:
        emission = emissions[0]
        emit = max(float(_input_value(emission, "Strength", 1.0)), 0.0)
        emission_color_socket = emission.inputs.get("Color")
        if shader and tuple(_input_value(emission, "Color", base_color))[:3] != tuple(base_color)[:3]:
            warnings.append("Emission color was approximated with the base color")

    role_sockets = []
    if shader:
        role_sockets.extend((
            ("color", shader.inputs.get("Base Color"), False, 1.0, False),
            ("specular", shader.inputs.get("Specular"), False, 1.0, False),
            ("roughness", shader.inputs.get("Roughness"), True, 1.0, False),
            ("normal", normal_socket, False, normal_strength,
             any(n.bl_idname == "ShaderNodeNormalMap" for n in normal_nodes)),
        ))
    if emission_color_socket:
        role_sockets.append(("emit", emission_color_socket, False, 1.0, False))
    if alpha_socket:
        role_sockets.append(("alpha", alpha_socket, invert_alpha, 1.0, False))

    extracted = []
    for role, socket, invert, factor, use_normal_map in role_sockets:
        images = _upstream_images(socket)
        if len(images) > 1:
            warnings.append("%s uses multiple images: only the nearest one was converted" % role)
        if images:
            image_node = images[0]
            extracted.append((role, image_node.image, _image_uv_layer(image_node, ob),
                              invert, factor, use_normal_map))

    # O grafo PBR fica; só o lado Classic é (re)feito.
    b = TreeBuilder(mat, 'CLASSIC')
    material_node = b.legacy_output(mat, 250, 0)
    base = material_node.material
    b.tree.nodes.active = material_node

    base.diffuse_color = tuple(base_color[:3])
    base.diffuse_intensity = 1.0
    base.specular_color = (1.0, 1.0, 1.0)
    base.specular_intensity = max(0.0, min(specular, 1.0))
    base.specular_metallic_bsdf = max(0.0, min(metallic, 1.0))
    base.specular_roughness_bsdf = max(0.02, min(roughness, 1.0))
    try:
        base.specular_shader = 'GGX'
        base.diffuse_shader = 'LAMBERT_CUSTOM'
    except TypeError:
        pass
    base.emit = emit
    base.alpha = max(0.0, min(alpha, 1.0))
    base.use_transparency = (base.alpha < 1.0 or
                             any(item[0] == "alpha" for item in extracted))
    mat.alpha = base.alpha
    mat.use_transparency = base.use_transparency
    if base.use_transparency:
        mat.game_settings.alpha_blend = 'ALPHA'

    for role, image, uv_layer, invert, factor, use_normal_map in extracted:
        slot = _classic_texture_slot(base, image, uv_layer, role, invert, factor, use_normal_map)
        if slot is None:
            warnings.append("Classic texture-slot limit reached")
            break
        brought.append("%s -> %s" % (image.name, role))

    b.finish_side()
    if not brought:
        brought.append("Principled values")
    return brought, warnings


class MATERIAL_OT_material_to_pbr(Operator):
    """(Re)build the PBR side of this material from the Classic one. The Classic side is kept"""
    bl_idname = "material.to_pbr_nodes"
    bl_label = "Convert Material to PBR Nodes"
    bl_options = {'REGISTER', 'UNDO'}

    keep_slots: BoolProperty(
        name="Keep Texture Slots", default=True,
        description="Leave the old texture slots in place, so the Classic side keeps its textures")

    @classmethod
    def poll(cls, context):
        return active_material(context) is not None

    def invoke(self, context, event):
        # Refazer descarta o que foi editado no lado PBR: confirma antes.
        if has_side(active_material(context), 'PBR'):
            return context.window_manager.invoke_confirm(self, event)
        return self.execute(context)

    def execute(self, context):
        mat = active_material(context)
        brought, skipped = convert_to(mat, context.object, 'PBR')
        if not self.keep_slots:
            for i, slot in enumerate(mat.texture_slots):
                if slot is not None and slot.texture is not None:
                    mat.texture_slots.clear(i)
        if skipped:
            self.report({'WARNING'},
                        "Not converted (no node equivalent): " + ", ".join(skipped))
        elif not brought:
            self.report({'WARNING'},
                        "The material had no active texture slot: only its colors were carried over")
        else:
            self.report({'INFO'}, "Converted %d texture(s) to nodes" % len(brought))
        return {'FINISHED'}


class MATERIAL_OT_material_to_classic(Operator):
    """(Re)build the Classic side of this material from the PBR nodes. The PBR side is kept"""
    bl_idname = "material.to_classic_nodes"
    bl_label = "Convert Material to Classic Nodes"
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        mat = active_material(context)
        return (mat is not None and mat.node_tree is not None and
                any(node.bl_idname in {"ShaderNodeBsdfPrincipled", "ShaderNodeEmission",
                                       "ShaderNodeBsdfGlass"}
                    for node in mat.node_tree.nodes))

    def invoke(self, context, event):
        if has_side(active_material(context), 'CLASSIC'):
            return context.window_manager.invoke_confirm(self, event)
        return self.execute(context)

    def execute(self, context):
        mat = active_material(context)
        brought, warnings = convert_to(mat, context.object, 'CLASSIC')
        if not brought:
            self.report({'ERROR'}, warnings[0] if warnings else "The material could not be converted")
            return {'CANCELLED'}
        if warnings:
            self.report({'WARNING'}, "Converted with approximations: " + "; ".join(warnings))
        else:
            self.report({'INFO'}, "Converted %d item(s) to Classic nodes" % len(brought))
        return {'FINISHED'}


def convert_to(mat, ob, side):
    """(Re)monta um lado a partir do outro e passa o material para ele."""
    other = 'CLASSIC' if side == 'PBR' else 'PBR'
    now = mat.get("ae_side_now", 'PBR' if mat.ae_pbr else 'CLASSIC')
    if now == other:
        leave_side(mat, other)
    if side == 'PBR':
        if now == side:
            # Refazendo o PBR: o alpha a copiar é o do Classic, não o que o PBR deixou.
            restore_side_state(mat, 'CLASSIC')
        result = build_pbr_from_legacy(mat, ob)
    else:
        result = build_classic_from_pbr(mat, ob)
        if not result[0]:
            return result
        drop_key(mat, "ae_nodes_off")
        drop_key(mat, "ae_pbr_auto")
    drop_key(mat, "ae_state_" + side)
    mat["ae_side_now"] = side
    mat.ae_pbr = side == 'PBR'
    return result


def update_material_pbr(mat, context):
    """Material.ae_pbr changed: show that side, building it only the first time."""
    side = 'PBR' if mat.ae_pbr else 'CLASSIC'
    other = 'CLASSIC' if mat.ae_pbr else 'PBR'
    # Sem mudança de lado (convert_to já deixou tudo pronto): só recompila.
    if mat.get("ae_side_now") != side or linked_side(mat) not in {None, side}:
        leave_side(mat, other)
        mat["ae_side_now"] = side
        if side == 'PBR':
            if has_side(mat, 'PBR'):
                mat.use_nodes = True
                restore_side_state(mat, side)
            else:
                build_pbr_from_legacy(mat, context.object)
        else:
            restore_side_state(mat, side)
            if mat.get("ae_nodes_off") or "ae_pbr_auto" in mat:
                mat.use_nodes = False
            elif has_side(mat, 'CLASSIC'):
                mat.use_nodes = True
            elif mat.use_nodes and not build_classic_from_pbr(mat, context.object)[0]:
                # Grafo PBR sem equivalente: o material Classic sem nós ainda desenha.
                mat.use_nodes = False
    mat.update_tag()
    # The 3D View header shows the PBR icon of the active material.
    if context.screen:
        for area in context.screen.areas:
            if area.type == 'VIEW_3D':
                area.tag_redraw()


classes = (
    MATERIAL_OT_recipe_texture_set,
    MATERIAL_OT_recipe_mask_blend,
    MATERIAL_OT_recipe_wet_patches,
    MATERIAL_OT_recipe_layer_set,
    MATERIAL_OT_recipe_paint_mask,
    MATERIAL_OT_recipe_brush_color,
    MATERIAL_OT_recipe_tiling,
    MATERIAL_OT_recipe_preset,
    MATERIAL_OT_recipe_matcap,
    MATERIAL_OT_recipe_matcap_image,
    MATERIAL_OT_material_to_pbr,
    MATERIAL_OT_material_to_classic,
)


def get_shading(mat):
    return int(material_uses_pbr(bpy.context, mat))


def set_shading(mat, value):
    if value != get_shading(mat):
        mat.ae_pbr = bool(value)


def register_props():
    bpy.types.Material.ae_pbr = BoolProperty(
        name="Use PBR in this Material",
        description="Draw only this material with PBR nodes, keeping the scene Classic",
        update=update_material_pbr)
    bpy.types.Material.ae_shading = EnumProperty(
        name="Shading",
        description="How this material is drawn. Switching keeps the nodes of both sides",
        items=(('CLASSIC', "Classic", "Classic material", 0),
               ('PBR', "PBR", "PBR nodes", 1)),
        get=get_shading, set=set_shading)


def unregister_props():
    del bpy.types.Material.ae_shading
    del bpy.types.Material.ae_pbr
