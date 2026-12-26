"""O destino guardado das curvas (animsys_evaluate_action_pose_cached) dá a mesma pose que o caminho antigo
(RANGE_ANIM_NOBIND=1): troca de action, mistura de camadas, curva desligada, cópia em jogo e remoção."""

OSSOS = 12

CENA = '''
import math
bpy.context.scene.game_settings.sleep_timer = 1  # Max Logic Frames
bpy.ops.object.armature_add(location=(0, 0, 0))
arm = bpy.context.object
arm.name = 'Rig'
arm.game.physics_type = 'NO_COLLISION'
arm.data.culling_method = 'NONE'
bpy.ops.object.mode_set(mode='EDIT')
pai = arm.data.edit_bones[0]
pai.name = 'O0'
for i in range(1, %d):
    b = arm.data.edit_bones.new('O%%d' %% i)
    b.head = pai.tail
    b.tail = pai.tail + pai.vector
    b.parent = pai
    pai = b
bpy.ops.object.mode_set(mode='POSE')
for nome, sinal in (('Anda', 1.0), ('Acena', -0.6)):
    arm.animation_data_clear()
    for i, b in enumerate(arm.pose.bones):
        for quadro in (1, 11, 21):
            a = sinal * math.sin(quadro * 0.3 + i) * 0.5
            b.rotation_quaternion = (math.cos(a), math.sin(a), 0, 0)
            b.location = (a * 0.1, 0, 0)
            b.scale = (1 + a * 0.2,) * 3
            for canal in ('rotation_quaternion', 'location', 'scale'):
                b.keyframe_insert(canal, frame=quadro)
    acao = arm.animation_data.action
    acao.name = nome
    acao.use_fake_user = True
bpy.data.actions['Acena'].fcurves[5].mute = True
arm.animation_data_clear()
for b in arm.pose.bones:
    b.rotation_quaternion, b.location, b.scale = (1, 0, 0, 0), (0, 0, 0), (1, 1, 1)
bpy.ops.object.mode_set(mode='OBJECT')
# addObject só copia de camada inativa
extra = arm.copy()
extra.name = 'RigExtra'
bpy.context.scene.objects.link(extra)
extra.layers = [i == 1 for i in range(20)]
''' % OSSOS

# velocidade 0 e quadro escolhido: a pose não depende do ritmo dos frames
TOCAR = '''
for i, o in enumerate(o for o in cena().objects if o.name.startswith('Rig')):
    o.stopAction(0)
    o.stopAction(1)
    o.playAction(%r, 1, 21, layer=0, speed=0.0)
    o.setActionFrame(%r + i, 0)
    if %r:
        o.playAction(%r, 1, 21, layer=1, layer_weight=0.4, speed=0.0)
        o.setActionFrame(%r, 1)
'''
# o que as curvas gravam (pose_matrix só atualiza com malha presa à armature)
POSE = '''
resultado = [[v for c in o.channels for campo in (c.rotation_quaternion, c.location, c.scale) for v in campo]
             for o in cena().objects if o.name.startswith('Rig')]
'''


def rodar(t, cena, env):
    j = t.jogo(cena, env_extra=env)
    j.esperar(frames=3)
    poses = []

    def passo(acao, f, mistura=''):
        j.py(codigo=TOCAR % (acao, f, mistura, mistura, f + 3))
        j.esperar(frames=4)
        poses.append(j.py(codigo=POSE))

    for f in (1, 6.5, 14):
        passo('Anda', f)
    passo('Acena', 8)
    passo('Anda', 8, 'Acena')
    j.py(codigo="s = cena(); s.addObject('RigExtra', s.objects['Rig'])")
    j.esperar(frames=3)
    passo('Anda', 12, 'Acena')
    passo('Acena', 3)
    j.py(codigo="cena().objects['RigExtra'].endObject()")
    j.esperar(frames=3)
    passo('Anda', 17)
    j.fechar()
    return poses


def testar(t):
    cena = t.gerar(CENA)
    novo = rodar(t, cena, {})
    antigo = rodar(t, cena, {'RANGE_ANIM_NOBIND': '1'})
    maior = 0.0
    for n, (a, b) in enumerate(zip(novo, antigo)):
        assert len(a) == len(b) and a, 'passo %d: %d e %d armatures' % (n, len(a), len(b))
        for x, y in zip(a, b):
            assert len(x) == len(y) == OSSOS * 10, 'passo %d: canais faltando' % n
            maior = max(maior, max(abs(p - q) for p, q in zip(x, y)))
    assert maior < 1e-6, 'pose difere do caminho antigo em até %g' % maior
    # a pose muda mesmo entre os passos: sem isto, uma animação parada também passaria
    for n in range(1, len(novo)):
        dif = max(abs(p - q) for p, q in zip(novo[n - 1][0], novo[n][0]))
        assert dif > 1e-3, 'a pose não mudou no passo %d' % n
    assert [len(p) for p in novo] == [1, 1, 1, 1, 1, 2, 2, 1], [len(p) for p in novo]
    t.nota('%d passos, diferença máxima %g' % (len(novo), maior))
