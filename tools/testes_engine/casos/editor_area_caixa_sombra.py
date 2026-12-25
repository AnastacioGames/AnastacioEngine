"""Show Shadow Box na Area Lamp desenha o volume da sombra na 3D View, só com Use Shadow ligado."""
from PIL import Image, ImageChops
from rodar import py

CENA = '''
bpy.context.scene.render.engine = 'BLENDER_GAME'
bpy.ops.object.lamp_add(type='AREA', location=(0, 0, 3))
la = bpy.context.object.data
la.shadow_buffer_clip_start = 0.5
la.shadow_buffer_clip_end = 3
'''
LIGA = '''
for a in bpy.context.screen.areas:
    if a.type == 'VIEW_3D':
        a.spaces.active.viewport_shade = 'SOLID'
la = bpy.context.active_object.data
la.use_shadow = %s
la.show_shadow_box = %s
resultado = la.use_shadow
'''


def testar(t):
    e = t.editor(t.gerar(CENA))
    fotos = {}
    for nome, s, c in (('nada', False, False), ('so_caixa', False, True), ('so_sombra', True, False), ('ambos', True, True)):
        py(e, LIGA % (s, c))
        arq = str(t.pasta / (nome + '.png'))
        r = e.pedir('tela', arquivo=arq, editor='VIEW_3D')
        assert r['ok'], r.get('traceback') or r['erro']
        fotos[nome] = Image.open(arq).convert('L')

    def mudou(a, b):
        h = ImageChops.difference(fotos[a], fotos[b]).histogram()
        return sum(h[8:]) / sum(h)
    com, sem = mudou('ambos', 'so_sombra'), mudou('so_caixa', 'nada')
    t.nota('caixa com sombra: %.1f%% da tela; sem sombra: %.1f%%' % (com * 100, sem * 100))
    assert com > 0.01, 'Show Shadow Box não desenha na Area Lamp'
    assert sem < com / 4, 'caixa aparece com Use Shadow desligado'
