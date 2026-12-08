"""Material Atlas em cena Classic com materiais convertidos pelo seletor (dois lados na arvore).

build/bin/AnastacioEngine.exe -b --factory-startup --python-exit-code 1 --python tools/debug/cenas/testar_atlas_convertido.py
"""
import addon_utils
import bpy

bpy.ops.wm.read_factory_settings(use_empty=True)
addon_utils.enable('cycles', default_set=False)
scene = bpy.context.scene
scene.render.engine = 'BLENDER_GAME'
scene.game_settings.use_shading_nodes = False
bpy.ops.mesh.primitive_cube_add()
ob = bpy.context.object
ob.data.uv_textures.new()
mats = []
for name, color in (("A", (0.8, 0.1, 0.1)), ("B", (0.1, 0.8, 0.1))):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = color
    ob.data.materials.append(mat)
    mats.append(mat)
for i, poly in enumerate(ob.data.polygons):
    poly.material_index = i % 2


def atlas():
    return bpy.ops.material.anastacio_atlas_bake(resolution=256, margin=4, samples=1)


for i, mat in enumerate(mats):
    ob.active_material_index = i
    mat.ae_shading = 'PBR'
    assert bpy.ops.material.to_classic_nodes('EXEC_DEFAULT') == {'FINISHED'}
try:
    atlas()
    raise AssertionError("atlas aceitou material Classic")
except RuntimeError as error:
    assert "Classic material" in str(error), error
for mat in mats:
    mat.ae_shading = 'PBR'
assert atlas() == {'FINISHED'}
print("OK atlas", [m.name for m in ob.data.materials])
