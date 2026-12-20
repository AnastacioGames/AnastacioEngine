"""UI Tree: com a Screen de pausa por cima, o clique não atravessa para o Diálogo do HUD."""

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

PAGINA = "import range_ui_runtime as r; u = r.get(); resultado = [d.page for d in u.huds[0].dialogues][0]"
CENTRO = '''
import Range, range_ui_runtime as r
u = r.get()
b = u.screen.focusables[0]
x, y, w, h = u.screen.place(b.data, Range.render.getWindowWidth(), Range.render.getWindowHeight())
resultado = [x + w / 2, Range.render.getWindowHeight() - (y + h / 2)]
'''


def clicar(j, x, y):
    j.mouse(x=int(x), y=int(y))
    j.esperar(frames=3)
    j.tecla(tecla='LEFTMOUSE', frames=3)
    j.esperar(frames=10)


def testar(t):
    j = t.jogo(t.gerar(CENA))
    j.esperar(frames=15)
    clicar(j, 5, 5)
    assert j.py(codigo=PAGINA) == 1, 'sem menu o clique deveria avançar o Diálogo: %s' % j.py(codigo=PAGINA)
    j.py(codigo="import range_ui_runtime as r; r.show('Pausa')")
    j.esperar(frames=20)
    clicar(j, *j.py(codigo=CENTRO))
    assert j.py(codigo=PAGINA) == 1, 'o clique na Pausa atravessou para o Diálogo do HUD'
    j.esperar(frames=20)
    clicar(j, 5, 5)
    assert j.py(codigo=PAGINA) == 2, 'sem menu o Diálogo deveria voltar a avançar: %s' % j.py(codigo=PAGINA)
