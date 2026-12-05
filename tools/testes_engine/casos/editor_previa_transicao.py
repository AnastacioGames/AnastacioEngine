"""Botão Preview do atuador Scene: cada efeito compila no editor e desenha sobre a 3D View."""
from PIL import Image, ImageChops

from rodar import py

PREPARAR = '''
cam = bpy.context.scene.camera
bpy.context.scene.objects.active = cam
bpy.ops.logic.actuator_add(type='SCENE', object=cam.name)
cam.game.actuators[-1].mode = 'SET'
resultado = True
'''

COMPILA = '''
from bl_operators import anastacio_transition_preview as m
import bgl
falhas = []
for item in bpy.types.SceneActuator.bl_rna.properties['transition'].enum_items[1:-1]:  # sem NONE e CUSTOM
    body = m.effect_source(item.identifier)
    program = body and m._compile(m._HEADER + body + m._MAIN)
    if program:
        bgl.glDeleteProgram(program)
    else:
        falhas.append(item.identifier)
resultado = falhas
'''

MODELO = '''
from bl_operators import anastacio_transition_preview as m
import bgl
act = bpy.context.scene.camera.game.actuators[-1]
act.transition = 'CUSTOM'
bpy.ops.logic.scene_transition_new_text({'window': bpy.context.window, 'screen': bpy.context.screen,
                                         'scene_actuator': act})
resultado = []
for body in (act.transition_text.as_string() + chr(10), 'isto nao compila'):
    program = m._compile(m._HEADER + body + m._MAIN)
    resultado.append(bool(program))
    if program:
        bgl.glDeleteProgram(program)
'''

TOCAR = '''
act = bpy.context.scene.camera.game.actuators[-1]
act.transition = 'CIRCLE'
act.transition_duration = 6.0
resultado = list(bpy.ops.logic.scene_transition_preview({'window': bpy.context.window, 'screen': bpy.context.screen,
                                                         'scene_actuator': act}, 'INVOKE_DEFAULT'))
'''


ESTADO = '''
from bl_operators import anastacio_transition_preview as m
r = m._last
resultado = r and [r.frames, r.program, r.failed, r.error, m._running is not None]
'''


# Cor do fundo de cada imagem, ao lado da letra (as linhas vêm de baixo para cima).
FUNDOS = '''
from bl_operators import anastacio_transition_preview as m
w, h = m.SIZE
resultado = [list(m._example_image(second)[(h // 2 * w + w // 4) * 4:][:3]) for second in (False, True)]
'''


def tela(e, arquivo):
    r = e.pedir('tela', arquivo=arquivo, editor='VIEW_3D')
    assert r['ok'], r.get('traceback') or r['erro']
    return Image.open(arquivo).convert('RGB')


def testar(t):
    e = t.editor(t.gerar("bpy.ops.object.camera_add(); bpy.context.scene.camera = bpy.context.object"))
    assert py(e, PREPARAR)
    assert py(e, COMPILA) == []
    # Custom: o modelo criado pelo botão compila; um texto inválido não.
    assert py(e, MODELO) == [True, False]
    antes = tela(e, str(t.pasta / 'antes.png'))
    assert py(e, TOCAR) == ['RUNNING_MODAL']
    py(e, "import time; time.sleep(2.5); resultado = True")
    depois = tela(e, str(t.pasta / 'previa.png'))
    t.nota(str(py(e, ESTADO)))
    caixa = ImageChops.difference(antes, depois).getbbox()
    estado = py(e, ESTADO)
    assert estado and estado[0] > 0 and not estado[2], estado
    # As duas imagens ao mesmo tempo: o A fora do círculo e o B dentro dele.
    cores = [c for _, c in depois.getcolors(1 << 22)]
    for alvo in py(e, FUNDOS):
        assert any(max(abs(a - b) for a, b in zip(c, alvo)) < 5 for c in cores), 'sem a cor %s da previa' % (alvo,)
    t.nota('previa em %s, %s' % (caixa, t.pasta / 'previa.png'))
