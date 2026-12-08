"""Classic|PBR selector (Material.ae_shading) in a Classic scene. Run on the scene of criar_cena_pbr_misto.py:
AnastacioEngine -b <scene.range> --python-exit-code 1 --python this.py -- <output.range>"""
import bpy
import sys
import nodeitems_utils

scene = bpy.context.scene
ob = next(o for o in scene.objects if o.active_material and o.active_material.name == "ClassicRed")
scene.objects.active = ob
ma = ob.active_material


def categories(mat):
    class Space:
        tree_type = 'ShaderNodeTree'
        id = mat

    class Context:
        space_data = Space
    Context.scene = scene
    return {c.identifier for c in nodeitems_utils.node_categories_iter(Context)}


def nodes(idname):
    return [n for n in ma.node_tree.nodes if n.bl_idname == idname]


# Classic sem nos: ida e volta, sem perder o que foi editado no PBR.
assert ma.ae_shading == 'CLASSIC' and ma.node_tree is None
ma.ae_shading = 'PBR'
assert ma.ae_pbr and ma.use_nodes and nodes("ShaderNodeBsdfPrincipled")
assert "SH_NEW_SHADER" in categories(ma)
nodes("ShaderNodeBsdfPrincipled")[0].inputs["Roughness"].default_value = 0.11
count = len(ma.node_tree.nodes)
for i in range(3):
    ma.ae_shading = 'CLASSIC'
    assert not ma.use_nodes and "SH_NEW_SHADER" not in categories(ma)
    ma.ae_shading = 'PBR'
assert len(ma.node_tree.nodes) == count
assert abs(nodes("ShaderNodeBsdfPrincipled")[0].inputs["Roughness"].default_value - 0.11) < 1e-6
print("OK sem nos")

# Gerar o lado Classic em nos mantem o PBR; refazer nao duplica.
for i in range(2):
    assert bpy.ops.material.to_classic_nodes('EXEC_DEFAULT') == {'FINISHED'}
    assert not ma.ae_pbr and ma.use_nodes and not scene.game_settings.use_shading_nodes
    assert len(nodes("ShaderNodeOutput")) == 1 and len(nodes("ShaderNodeOutputMaterial")) == 1
base = nodes("ShaderNodeExtendedMaterial")[0].material
both = len(ma.node_tree.nodes)
ma.ae_shading = 'PBR'
ma.ae_shading = 'CLASSIC'
assert ma.use_nodes and len(ma.node_tree.nodes) == both
assert nodes("ShaderNodeExtendedMaterial")[0].material == base
assert abs(nodes("ShaderNodeBsdfPrincipled")[0].inputs["Roughness"].default_value - 0.11) < 1e-6

# Alpha de cada lado e guardado.
ma.use_transparency, ma.alpha = False, 1.0
ma.ae_shading = 'PBR'
ma.use_transparency, ma.alpha = True, 0.5
ma.ae_shading = 'CLASSIC'
assert not ma.use_transparency and ma.alpha == 1.0
ma.ae_shading = 'PBR'
assert ma.use_transparency and ma.alpha == 0.5
print("OK dois lados")

# Refazer o PBR a partir do Classic substitui so o PBR.
assert bpy.ops.material.to_pbr_nodes('EXEC_DEFAULT') == {'FINISHED'}
assert ma.ae_pbr and len(nodes("ShaderNodeOutput")) == 1 and len(nodes("ShaderNodeOutputMaterial")) == 1
assert len(nodes("ShaderNodeBsdfPrincipled")) == 1
assert not scene.game_settings.use_shading_nodes
print("OK refazer")

# Alpha do material (sem mapa) vira Mix com Transparent no PBR, e volta igual.
glass = bpy.data.materials.new("Glass")
glass.use_transparency, glass.alpha = True, 0.35
ob.active_material = glass
ma = glass
ma.ae_shading = 'PBR'
mix = nodes("ShaderNodeMixShader")[0]
assert abs(mix.inputs["Fac"].default_value - 0.35) < 1e-6 and ma.game_settings.alpha_blend == 'ALPHA'
assert bpy.ops.material.to_classic_nodes('EXEC_DEFAULT') == {'FINISHED'}
assert ma.use_transparency and abs(nodes("ShaderNodeExtendedMaterial")[0].material.alpha - 0.35) < 1e-6
ma.ae_shading = 'PBR'
assert nodes("ShaderNodeMixShader")
print("OK transparencia")
# Rebuild mantem o no que o usuario pos dentro do Frame.
frame = next(n for n in ma.node_tree.nodes if n.bl_idname == "NodeFrame" and n.label == "PBR")
mine = ma.node_tree.nodes.new("ShaderNodeValue")
mine.name, mine.parent = "MeuNo", frame
assert bpy.ops.material.to_pbr_nodes('EXEC_DEFAULT') == {'FINISHED'}
assert "MeuNo" in ma.node_tree.nodes and len(nodes("ShaderNodeMixShader")) == 1
print("OK no do usuario")

# Salvar e reabrir mantem o lado escolhido; a caixa antiga "ae_pbr" continua valendo.
marked = [m.name for m in bpy.data.materials if m.users and m.get("ae_pbr") and m.name != "Glass"]
before = {m.name: (m.ae_shading, len(m.node_tree.nodes) if m.node_tree else 0)
          for m in bpy.data.materials if m.users}
out = sys.argv[sys.argv.index("--") + 1]
bpy.ops.wm.save_as_mainfile(filepath=out)
bpy.ops.wm.open_mainfile(filepath=out)
for name, state in before.items():
    m = bpy.data.materials[name]
    assert (m.ae_shading, len(m.node_tree.nodes) if m.node_tree else 0) == state, name
assert all(bpy.data.materials[n].ae_shading == 'PBR' for n in marked), marked
print("OK reabrir", before, marked)

