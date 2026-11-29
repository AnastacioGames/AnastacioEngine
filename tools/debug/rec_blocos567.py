# Rec Play, blocos 5 a 7 do roteiro (docs/rec-play-roteiro-teste.md), no editor em area de trabalho invisivel:
# Use Take com objeto preso a osso, remocao de Take recusada com a UI ao vivo, Sample Rate fixo e o painel
# do Rec Studio. Gera a cena, grava, confere e tira prints.
#   python tools/debug/rec_blocos567.py <pasta de saida>
import json
import os
import subprocess
import sys
import time
from pathlib import Path

RAIZ = Path(__file__).resolve().parents[2]
SAIDA = Path(sys.argv[1]).resolve()
SAIDA.mkdir(parents=True, exist_ok=True)
os.environ['ANASTACIO_CONTROLE_PASTA'] = str(SAIDA / 'controle')
sys.path.insert(0, str(RAIZ / 'tools' / 'testes_engine'))
import controle  # noqa: E402

PREPARO = '''
import os
from mathutils import Matrix
sc = bpy.context.scene
boneco = bpy.data.objects['Boneco']
bpy.ops.mesh.primitive_cube_add(radius=0.2)
mao = sc.objects.active
mao.name = 'Mao'
mao.game.physics_type = 'NO_COLLISION'
mao.parent = boneco
mao.parent_type = 'BONE'
mao.parent_bone = 'Bone'
mao.matrix_parent_inverse = Matrix()
mao.location = (0.0, 0.0, 0.6)
texto = bpy.data.texts.new('obs.py')
texto.write("""import bge, json, os
def tick(cont):
    own = cont.owner
    n = own.get('n', 0)
    own['n'] = n + 1
    cena = own.scene
    if os.environ.get('FASE') == 'live':
        import bpy
        if n == 3:
            res = {'live': bpy.app.is_game_live_ui, 'play_take': cena.play_take(os.environ['TAKE'])}
            own['res'] = res
        elif n == 20:
            res = own['res']
            res['poll'] = bpy.ops.scene.rec_take_remove.poll()
            try:
                res['remover'] = str(bpy.ops.scene.rec_take_remove(index=0))
            except Exception as e:
                res['remover'] = str(e)
            res['takes'] = len(bpy.context.scene.ae_rec_takes)
        elif n == 40:
            with open(os.environ['OBS'], 'w') as f:
                json.dump(dict(own['res'].items()) if hasattr(own['res'], 'items') else own['res'], f)
            bge.logic.endGame()
        return
    boneco = cena.objects['Boneco']
    boneco.update()
    log = own.get('log')
    if log is None:
        log = own['log'] = []
    log.append({'mao': list(cena.objects['Mao'].worldPosition),
                'osso': [v for linha in boneco.channels[0].pose_matrix for v in linha]})
    with open(os.environ['OBS'], 'w') as f:
        json.dump(list(log), f)
""")
cam = sc.camera
sc.objects.active = cam
bpy.ops.logic.sensor_add(type='ALWAYS', object=cam.name)
bpy.ops.logic.controller_add(type='PYTHON', object=cam.name)
s, c = cam.game.sensors[-1], cam.game.controllers[-1]
s.use_pulse_true_level = True
c.mode = 'MODULE'
c.module = 'obs.tick'
s.link(c)
sc.ae_rec_countdown = 0
sc.ae_rec_max_duration = 2.0
'''

CTX = '''
import os, json
w = bpy.context.window_manager.windows[0]
a = max((a for a in w.screen.areas if a.type == 'VIEW_3D'), key=lambda a: a.width * a.height)
r = [r for r in a.regions if r.type == 'WINDOW'][0]
sc = bpy.context.scene
ctx = {'window': w, 'screen': w.screen, 'area': a, 'region': r, 'scene': sc, 'space_data': a.spaces[0]}
os.environ['REC_LOG'] = %r
os.environ['OBS'] = %r
'''


def py(codigo):
    r = controle.Editor().pedir('py', codigo=codigo)
    if not r['ok']:
        raise RuntimeError(r['traceback'])
    return r['resultado']


# Um contexto de 3D View passado por script vale tambem no redesenho com o jogo rodando e derruba as outras
# areas; maximizada, so a 3D View e desenhada. Um clique real no botao nao tem esse problema.
MAXIMIZAR = '''
w = bpy.context.window_manager.windows[0]
a = max((a for a in w.screen.areas if a.type == 'VIEW_3D'), key=lambda a: a.width * a.height)
bpy.ops.screen.screen_full_area({'window': w, 'screen': w.screen, 'area': a,
                                 'region': [r for r in a.regions if r.type == 'WINDOW'][0]})
'''


def tela(nome):
    time.sleep(1.0)
    controle.Editor().pedir('tela', arquivo=str(SAIDA / (nome + '.png')))


def contexto(obs):
    # Sem sobras de uma rodada anterior: se a gravacao falhar, a leitura falha junto.
    if (SAIDA / obs).exists():
        (SAIDA / obs).unlink()
    return CTX % (str(SAIDA / 'log.json'), str(SAIDA / obs))


def ler(nome):
    with open(SAIDA / nome) as f:
        return json.load(f)


def variacao(log):
    return max(max(abs(a - b) for a, b in zip(p['osso'], log[0]['osso'])) for p in log)


def dist(a, b):
    return sum((x - y) ** 2 for x, y in zip(a, b)) ** 0.5


def fechar():
    try:
        e = controle.Editor()
        e.canal.write(json.dumps({'cmd': 'fechar', 'token': e.sessao['token']}) + '\n')
        e.canal.flush()
        time.sleep(3)
    except OSError:
        pass


cena = SAIDA / 'r.range'
subprocess.run([str(controle.EDITOR), '-b', '--factory-startup', '--python',
                str(RAIZ / 'tools/debug/cenas/criar_cena_rec_play.py'), '--', str(cena)],
               check=True, capture_output=True)
controle.abrir(str(cena))
time.sleep(3)
py(PREPARO)
py(MAXIMIZAR)
time.sleep(1)

# Bloco 5: grava, Use Take, o objeto no osso acompanha.
print('rec', py(contexto('obs_rec.json') + "resultado = str(bpy.ops.view3d.game_record(ctx))"))
jogo = ler('obs_rec.json')
tela('gravado')
print('bloco 5: use take', py(contexto('x.json') + "sc.ae_rec_take_index = 0\n"
                              "resultado = str(bpy.ops.scene.rec_take_use())"))
editor = py('''
sc = bpy.context.scene
mao, boneco = bpy.data.objects['Mao'], bpy.data.objects['Boneco']
saida = []
for f in range(sc.frame_start, sc.frame_end + 1):
    sc.frame_set(f)
    cabeca = boneco.matrix_world * boneco.pose.bones[0].head
    saida.append((list(mao.matrix_world.translation), (mao.matrix_world.translation - cabeca).length))
sc.frame_set(sc.frame_start)
resultado = [saida, mao.animation_data is not None and mao.animation_data.action is not None]
''')
quadros, mao_com_action = editor
# Quadro i do editor contra o passo i+atraso do jogo (60 por segundo nos dois), para cada atraso fixo.
assert abs(len(jogo) - len(quadros)) <= 1, (len(jogo), len(quadros))
for atraso in range(-3, 4):
    erros = [dist(p, jogo[i + atraso]['mao']) for i, (p, _) in enumerate(quadros) if 0 <= i + atraso < len(jogo)]
    print('bloco 5: atraso %+d: mediana %.3f, max %.3f, quadros acima de 0,05: %d de %d'
          % (atraso, sorted(erros)[len(erros) // 2], max(erros), sum(e > 0.05 for e in erros), len(erros)))
distancias = [d for _, d in quadros]
percurso = max(dist(quadros[0][0], p) for p, _ in quadros)
print('bloco 5: quadros %d, mao andou %.2f, distancia ao osso %.3f..%.3f, '
      'Action propria %s' % (len(quadros), percurso, min(distancias), max(distancias), mao_com_action))

# Bloco 6.1: tocar o Take com a UI ao vivo e tentar apagar.
take = py("resultado = bpy.context.scene.ae_rec_takes[0].name")
py(contexto('live.json') + "os.environ['FASE'] = 'live'\nos.environ['TAKE'] = %r\n"
   "sc.game_settings.use_live_ui = True\nbpy.ops.view3d.game_start(ctx)" % take)
time.sleep(2)
print('bloco 6.1:', ler('live.json'), '| depois do jogo: takes', py(
    "import os\nos.environ['FASE'] = ''\nbpy.context.scene.game_settings.use_live_ui = False\n"
    "resultado = (len(bpy.context.scene.ae_rec_takes), bpy.ops.scene.rec_take_remove.poll())"))

# Bloco 6.2: Sample Rate fixo, o Watch toca a animacao.
# Com loop curto e depois com a animacao esticada para 5 s: as camadas so sao amostradas na taxa escolhida,
# entao um loop mais curto que o intervalo se perde.
LONGA = '''
for curva in bpy.data.actions['AnimA'].fcurves:
    ultima = curva.keyframe_points[-1]
    ultima.co.x = ultima.handle_right.x = ultima.handle_left.x = 300.0
    curva.update()
texto = bpy.data.texts['rec_teste.py']
fonte = texto.as_string().replace("'AnimA', 1, 30", "'AnimA', 1, 300").replace('elif n == 120', 'elif n == -1')
texto.clear()
texto.write(fonte)
'''
for anim, taxa in (('loop 0,5 s', 1), ('loop 0,5 s', 2), ('longa', 1), ('longa', 2)):
    if anim == 'longa' and taxa == 1:
        py(LONGA)
    py(contexto('obs_rec%d.json' % taxa) + "sc.ae_rec_sample_rate = 'FIXED'\nsc.ae_rec_fixed_rate = %d\n"
       "sc.ae_rec_make_keyframes = False\nassert bpy.ops.view3d.game_record(ctx) == {'FINISHED'}" % taxa)
    py(contexto('obs_watch%d.json' % taxa) + "bpy.ops.view3d.game_record(ctx, watch=True)")
    gravado, assistido = ler('obs_rec%d.json' % taxa), ler('obs_watch%d.json' % taxa)
    trocas = sum(1 for p, q in zip(assistido, assistido[1:]) if p['osso'] != q['osso'])
    print('bloco 6.2: %s, ' % anim, end='')
    print('taxa %d Hz: gravacao %d passos variacao do osso %.3f; Watch %d passos variacao %.3f, '
          'pose mudou em %d passos' % (taxa, len(gravado), variacao(gravado), len(assistido),
                                       variacao(assistido), trocas))

py(MAXIMIZAR)  # volta as areas
time.sleep(1)

# Bloco 7: o painel so existe no Rec Studio.
PAINEL = '''
import sys
w = bpy.context.window_manager.windows[-1]
a = max((a for a in w.screen.areas if a.type == 'VIEW_3D'), key=lambda a: a.width * a.height)
if not any(r.type == 'UI' and r.width > 1 for r in a.regions):
    bpy.ops.view3d.properties({'window': w, 'screen': w.screen, 'area': a,
                               'region': [r for r in a.regions if r.type == 'WINDOW'][0]})
class C: pass
c = C(); c.screen = w.screen
resultado = (w.screen.name, bpy.types.VIEW3D_PT_rec_studio.poll(c), len(bpy.context.window_manager.windows))
'''
print('bloco 7, 3D View comum:', py(PAINEL))
tela('painel_comum')
print('abrir Rec Studio:', py("w = bpy.context.window_manager.windows[0]\n"
                              "resultado = str(bpy.ops.screen.rec_studio_show({'window': w, 'screen': w.screen}, 'INVOKE_DEFAULT'))"))
time.sleep(3)
print('bloco 7, Rec Studio:', py(PAINEL))
time.sleep(1)
# controle.tela() so fotografa a primeira janela; o Rec Studio abre em outra.
py("""w = bpy.context.window_manager.windows[-1]
ctx = {'window': w, 'screen': w.screen}
bpy.ops.wm.redraw_timer(ctx, type='DRAW_WIN_SWAP', iterations=2)
bpy.ops.screen.screenshot(ctx, filepath=%r, full=True)""" % str(SAIDA / 'painel_studio.png'))
fechar()
