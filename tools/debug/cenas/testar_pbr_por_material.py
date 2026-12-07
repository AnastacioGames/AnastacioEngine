"""Material.ae_pbr in a Classic scene. Run on the scene of criar_cena_pbr_misto.py:
AnastacioEngine -b <scene.range> --python this.py -- <output.range>"""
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


assert not ma.ae_pbr and ma.node_tree is None
assert "SH_NEW_SHADER" not in categories(ma)
ma.ae_pbr = True
assert ma.use_nodes and any(n.bl_idname == "ShaderNodeBsdfPrincipled" for n in ma.node_tree.nodes)
assert "SH_NEW_SHADER" in categories(ma) and "SH_OUTPUT" not in categories(ma)
ma.ae_pbr = False
assert not ma.use_nodes and "SH_NEW_SHADER" not in categories(ma)
ma.ae_pbr = True
assert ma.use_nodes
print("OK checkbox")

assert bpy.ops.material.to_classic_nodes('EXEC_DEFAULT') == {'FINISHED'}
assert not ma.ae_pbr and ma.use_nodes and not scene.game_settings.use_shading_nodes
assert bpy.ops.material.to_pbr_nodes('EXEC_DEFAULT') == {'FINISHED'}
assert ma.ae_pbr and not scene.game_settings.use_shading_nodes
print("OK convert")
bpy.ops.wm.save_as_mainfile(filepath=sys.argv[sys.argv.index("--") + 1])
