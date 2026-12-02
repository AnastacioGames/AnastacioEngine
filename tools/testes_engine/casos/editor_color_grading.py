"""Presets de Color Grading na faixa de efeitos do compositor: Grade Warm/Cool/Desaturated criam
Color Balance + Hue/Saturation (+ Brightness/Contrast) num Frame antes do Composite."""
from rodar import py

CENA = '''
bpy.ops.object.camera_add(location=(0, -8, 3), rotation=(1.2, 0, 0))
bpy.context.scene.camera = bpy.context.object
'''

CODIGO = '''
area = [a for a in bpy.context.screen.areas if a.type == 'VIEW_3D'][0]
area.type = 'NODE_EDITOR'
area.spaces.active.tree_type = 'CompositorNodeTree'
ctx = {'window': bpy.context.window, 'screen': bpy.context.screen, 'area': area,
       'region': [r for r in area.regions if r.type == 'WINDOW'][0], 'scene': bpy.context.scene}
res = {}
for eid in ('grade_warm', 'grade_cool', 'grade_desat'):
    r = bpy.ops.node.effect_add(ctx, effect=eid)
    res[eid] = list(r)
tree = bpy.context.scene.node_tree
res['tipos'] = sorted(n.bl_idname for n in tree.nodes)
comp = [n for n in tree.nodes if n.type == 'COMPOSITE'][0]
res['ligado'] = comp.inputs[0].is_linked and comp.inputs[0].links[0].from_node.bl_idname
sat = [n.inputs['Saturation'].default_value for n in tree.nodes if n.type == 'HUE_SAT']
res['sat'] = sorted(round(v, 2) for v in sat)
resultado = res
'''


def testar(t):
    cena = t.gerar(CENA)
    e = t.editor(cena)
    r = py(e, CODIGO)
    t.nota(str(r))
    for k in ('grade_warm', 'grade_cool', 'grade_desat'):
        assert r[k] == ['FINISHED'], r
    assert r['tipos'].count('CompositorNodeColorBalance') == 3, r
    assert r['tipos'].count('CompositorNodeHueSat') == 3, r
    assert r['tipos'].count('NodeFrame') == 3, r
    assert r['sat'] == [0.45, 1.05, 1.1], r
    assert r['ligado'] in ('CompositorNodeBrightContrast',), r
