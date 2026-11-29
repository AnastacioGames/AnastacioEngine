# Aceite do Rec Play com janela: grava duas vezes pela view3d.game_record, toca a Action no editor
# e compara com a matriz real que o jogo registrou. Depois de Ctrl+Z, deixa a animacao tocando.
# REC_LOG = log do jogo; REC_RES = relatorio.
#   AnastacioEngine.exe cena.range --python tools/debug/editor_rec_play.py
import bpy
import json
import os
import traceback
from mathutils import Matrix

ATORES = ('Cubo', 'Girador', 'Filho')
PASSO = 1.0 / 60.0
state = {'updates': 0, 'done': False}


def report(text):
    with open(os.environ['REC_RES'], 'a') as f:
        f.write(text + '\n')


def takes(scene):
    return [(t.name, round(t.duration, 2), len(t.actors)) for t in scene.ae_rec_takes]


def actions():
    return sorted((a.name, a.users, a.use_fake_user) for a in bpy.data.actions)


def compare(scene):
    with open(os.environ['REC_LOG']) as f:
        log = json.load(f)
    report('passos do jogo: %d' % len(log))
    for nome in ATORES:
        ob = bpy.data.objects[nome]
        act = ob.animation_data.action
        chaves = sum(len(c.keyframe_points) for c in act.fcurves)
        report('%s: action=%s curvas=%d chaves=%d rotation_mode=%s' % (
            nome, act.name, len(act.fcurves), chaves, ob.rotation_mode))
        for atraso in (0, 1):
            pos = rot = 0.0
            for i in range(len(log) - 1 - atraso):
                frame = scene.frame_start + i * PASSO * scene.render.fps
                scene.frame_set(int(frame), frame - int(frame))
                real = Matrix(log[i + atraso][nome])
                pos = max(pos, (ob.matrix_world.translation - real.translation).length)
                a, b = ob.matrix_world.to_3x3(), real.to_3x3()
                rot = max(rot, max(abs(a[r][c] - b[r][c]) for r in range(3) for c in range(3)))
            report('  log+%d passo: erro max posicao=%.4f matriz=%.4f' % (atraso, pos, rot))


# Roda na camera: a logica dos atores fica suspensa enquanto o Take toca.
REPLAY = '''import bge, json, os
def nada(cont):
    pass
def tick(cont):
    own = cont.owner
    n = own.get('n', 0)
    own['n'] = n + 1
    if n == 0:
        own.scene.play_cutscene(0)
    log = own.get('log')
    if log is None:
        log = own['log'] = []
    log.append({o.name: [list(r) for r in o.worldTransform] for o in own.scene.objects
                if o.name in ('Cubo', 'Girador', 'Filho')})
    boneco = own.scene.objects['Boneco']
    boneco.update()
    log[-1]['osso'] = [v for linha in boneco.channels[0].pose_matrix for v in linha]
    if n >= 330:
        with open(os.environ['REC_REPLAY'], 'w') as f:
            json.dump(log, f)
        bge.logic.endGame()
'''


def mover_logica_para_camera(scene):
    bpy.data.objects['Girador'].game.controllers[-1].module = 'rec_teste.nada'
    camera = scene.camera
    scene.objects.active = camera
    bpy.ops.logic.sensor_add(type='ALWAYS', object=camera.name)
    bpy.ops.logic.controller_add(type='PYTHON', object=camera.name)
    sensor, controlador = camera.game.sensors[-1], camera.game.controllers[-1]
    sensor.use_pulse_true_level = True
    controlador.mode = 'MODULE'
    controlador.module = 'rec_teste.tick'
    sensor.link(controlador)


class RecFim(bpy.types.Operator):
    """Desfaz pelo laco de eventos, como Ctrl+Z: dentro do handler a cena em uso seria liberada."""
    bl_idname = 'wm.rec_fim'
    bl_label = 'Rec Fim'

    def invoke(self, context, event):
        self.timer = context.window_manager.event_timer_add(0.2, context.window)
        context.window_manager.modal_handler_add(self)
        return {'RUNNING_MODAL'}

    def modal(self, context, event):
        if event.type != 'TIMER':
            return {'PASS_THROUGH'}
        context.window_manager.event_timer_remove(self.timer)
        try:
            bpy.ops.ed.undo()
            report('depois do undo: %s' % actions())
            report('takes: %s' % takes(bpy.context.scene))
            bpy.context.scene.ae_rec_take_index = 0
            report('use take 1: %s' % bpy.ops.scene.rec_take_use())
            report('frame_end=%d' % bpy.context.scene.frame_end)
            report('cutscene: %s' % bpy.ops.scene.rec_take_to_cutscene())
            bpy.context.scene.ae_rec_take_index = 1
            bpy.ops.scene.rec_take_to_cutscene()
            sequence = bpy.context.scene.cutscene_settings.sequences[0]
            report('eventos: %s' % [(e.type, e.take_name, round(e.time, 2)) for e in sequence.events])
            # Copia em que o script so toca a cutscene: o Take 1 tem de repetir o registro do jogo.
            texto = bpy.data.texts['rec_teste.py']
            texto.clear()
            texto.write(REPLAY)
            mover_logica_para_camera(bpy.context.scene)
            bpy.ops.wm.save_as_mainfile(filepath=os.environ['REC_CUT'], copy=True)
            report('Cubo usa: %s' % bpy.data.objects['Cubo'].animation_data.action.name)
            bpy.context.scene.frame_set(bpy.context.scene.frame_start)
            bpy.ops.screen.animation_play()
        except Exception:
            report('ERRO\n' + traceback.format_exc())
        report('FIM')
        return {'FINISHED'}


def run(scene):
    state['updates'] += 1
    if state['done'] or state['updates'] < 3:
        return
    window = bpy.context.window_manager.windows[0]

    def context():
        screen = window.screen
        area = next(a for a in screen.areas if a.type == 'VIEW_3D')
        region = next(r for r in area.regions if r.type == 'WINDOW')
        return {'window': window, 'screen': screen, 'area': area, 'region': region, 'scene': scene}

    # O contexto forcado vale tambem no redesenho antes do jogo e quebra outras areas (Outliner):
    # em tela cheia so a 3D View e desenhada. Um clique real no botao nao tem esse problema.
    if not state.get('full'):
        state['full'] = True
        state['updates'] = 0
        bpy.ops.screen.screen_full_area(context())
        return
    state['done'] = True
    bpy.app.handlers.scene_update_post.remove(run)
    try:
        override = context()
        report('tolerancia=%s' % scene.ae_rec_keyframe_tolerance)
        report('rec 1: %s' % bpy.ops.view3d.game_record(override))
        report('actions: %s' % actions())
        compare(scene)
        report('takes: %s' % takes(scene))
        report('atores: %s' % [(a.object_name, a.action_name, a.track_prefix) for a in scene.ae_rec_takes[0].actors])
        boneco = bpy.data.objects['Boneco']
        for track in boneco.animation_data.nla_tracks:
            faixas = [(s.action.name, round(s.frame_start, 1), round(s.frame_end, 1)) for s in track.strips]
            report('NLA %s: %d faixas, primeiras %s' % (track.name, len(faixas), faixas[:3]))
        scene.frame_set(scene.frame_start)
        scene.ae_rec_max_duration = 2.0
        report('rec 2 (limite 2 s): %s' % bpy.ops.view3d.game_record(override))
        report('takes: %s' % takes(scene))
        scene.ae_rec_max_duration = 1.0
        scene.ae_rec_replace_take = True
        report('rec 3 (substitui, limite 1 s): %s' % bpy.ops.view3d.game_record(override))
        report('takes: %s' % takes(scene))
        report('actions: %s' % actions())
        bpy.utils.register_class(RecFim)
        bpy.ops.wm.rec_fim('INVOKE_DEFAULT')
    except Exception:
        report('ERRO\n' + traceback.format_exc())
        report('FIM')


bpy.app.handlers.scene_update_post.append(run)
