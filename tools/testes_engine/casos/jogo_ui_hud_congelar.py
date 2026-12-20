"""UI Tree: Freeze HUD para o Diálogo do HUD enquanto a Pausa está aberta."""

CENA = '''
import range_ui_tree as ui
sc = bpy.context.scene
camera = bpy.data.objects['Camera']
tree = bpy.data.node_groups.new('Menu UI', ui.UITree.bl_idname)
tree.use_fake_user = True


def tela(nome, y, hud=False):
    f = tree.nodes.new('NodeFrame')
    f.name = f.label = nome
    f.ui_screen, f.shrink = True, False
    f.ui_hud = hud
    f.location = (0, y)
    f.width, f.height = 640, 360
    return f


hud, pausa = tela('HUD', 0, True), tela('Pausa', -500)
d = tree.nodes.new(ui.UIDialogueNode.bl_idname)
d.parent, d.location, d.text, d.speed = hud, (20, -20), 'Um|Dois|Tres', 0.0
b = tree.nodes.new(ui.UIButtonNode.bl_idname)
b.text, b.parent, b.location, b.width = 'Continuar', pausa, (220, -120), 200
a = tree.nodes.new(ui.UIScreenNode.bl_idname)
a.value, a.location = '', (800, 0)
tree.links.new(b.outputs['On Click'], a.inputs[0])
ui.write_bake(tree, sc)
ui.setup_game_logic(camera, tree)
camera.game.properties['ui_screen'].value = ''
camera.game.properties['ui_hud'].value = True
'''

def testar(t):
    """Freeze HUD: com a Pausa aberta o Diálogo do HUD não digita; sem a opção, digita."""
    cena = CENA.replace("d.text, d.speed = 'Um|Dois|Tres', 0.0", "d.text, d.speed = 'Um|Dois|Tres', 0.0")
    cena = cena.replace("d.parent, d.location, d.text, d.speed = hud, (20, -20), 'Um|Dois|Tres', 0.0",
                        "d.parent, d.location, d.text, d.speed = hud, (20, -20), 'Um|Dois|Tres', 1.0")
    cena = cena.replace("ui.write_bake", "pausa.ui_freeze_hud = True\nui.write_bake", 1)
    j = t.jogo(t.gerar(cena))
    j.esperar(frames=5)
    j.py(codigo="import range_ui_runtime as r; r.show('Pausa')")
    j.esperar(frames=5)
    q = "import range_ui_runtime as r; resultado = r.get().huds[0].dialogues[0].shown"
    a = j.py(codigo=q)
    j.esperar(frames=60)
    assert j.py(codigo=q) == a, 'o HUD deveria estar congelado com a Pausa aberta'
    j.py(codigo="import range_ui_runtime as r; r.show('')")
    j.esperar(frames=60)
    assert j.py(codigo=q) > a, 'o HUD deveria voltar a digitar sem a Pausa'
