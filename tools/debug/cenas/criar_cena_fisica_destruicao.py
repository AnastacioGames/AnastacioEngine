# Cena de teste: fisica (corpos rigidos), veiculo (KX_VehicleWrapper) e destruicao (bomba com pavio).
# Uso: AnastacioEngine -b --factory-startup --python criar_cena_fisica_destruicao.py -- <saida.range>
# Rodar: AnastacioRuntime <saida.range>  ->  result_fisica_destruicao.json ao lado da cena (e fecha sozinho).
# Resultado esperado (ver "veredito" no JSON): veiculo com 4 rodas anda mais de 5 m (para -Y), torre perto da bomba empurrada, bomba some,
# atributos de destruicao leem e gravam. useLightFlash/flashStrength/flashDuration so existem em builds com
# a mudanca de KX_GameObject::Attributes[]; o resultado diz se existem ('flash_attrs').
import sys
import bpy
import bmesh
from math import radians
from mathutils import Vector

out = sys.argv[sys.argv.index('--') + 1].replace(chr(92), '/')
sc = bpy.context.scene
for o in list(sc.objects):
    sc.objects.unlink(o)
sc.render.engine = 'BLENDER_GAME'
sc.game_settings.physics_engine = 'BULLET'

def box(name, loc, size, color, phys=None, mass=1.0):
    me = bpy.data.meshes.new(name)
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1)
    # O tamanho fica nos vertices (escala do objeto = 1): a forma de colisao e a malha concordam.
    # (No bmesh 2.79 o cubo com size=1 tem 2 de aresta, por isso mede-se a extensao real.)
    ext = [max(v.co[i] for v in bm.verts) - min(v.co[i] for v in bm.verts) for i in range(3)]
    for v in bm.verts:
        v.co = Vector([v.co[i] * size[i] / ext[i] for i in range(3)])
    bm.to_mesh(me); bm.free()
    ob = bpy.data.objects.new(name, me)
    sc.objects.link(ob)
    ob.location = loc
    ma = bpy.data.materials.new(name); ma.diffuse_color = color
    me.materials.append(ma)
    if phys:
        ob.game.physics_type = phys
        ob.game.mass = mass
        if phys == 'RIGID_BODY':
            # Sem limites de colisao o corpo rigido vira uma esfera de raio 1 (game.radius).
            ob.game.use_collision_bounds = True
            ob.game.collision_bounds_type = 'BOX'
    return ob

box('Chao', (0, 0, -0.5), (60, 60, 1), (0.45, 0.5, 0.45), 'STATIC')
chassis = box('Chassi', (0, -10, 1.0), (1.0, 2.0, 0.4), (0.1, 0.3, 0.8), 'RIGID_BODY', 800.0)
# Rodas: Empties sem fisica (a engine recusa roda com colisao) filhos do chassi, como no veiculo nativo.
chassis.game.is_vehicle = True
for i, (x, y) in enumerate(((-0.9, -1.3), (0.9, -1.3), (-0.9, 1.3), (0.9, 1.3))):
    w = bpy.data.objects.new('Roda%d' % i, None)
    sc.objects.link(w)
    w.location = (x, -10 + y, 1.0)
    w.parent = chassis
    w.matrix_parent_inverse = chassis.matrix_world.inverted()
    sc.objects.active = chassis
    bpy.ops.object.vehicle_wheel_add()
    wh = chassis.vehicle_wheels[-1]
    wh.object = w
    wh.radius = 0.35
    wh.suspension_rest_length = 0.6
    wh.has_steering = i >= 2
    wh.has_drive = True
for i in range(3):
    box('Torre%d' % i, (12.0, 1.2, 0.5 + i * 1.05), (1.0, 1.0, 1.0), (0.85, 0.7, 0.2), 'RIGID_BODY', 5.0)
bomb = box('Bomba', (12.0, 0.0, 0.5), (0.8, 0.8, 0.8), (0.7, 0.1, 0.05), 'RIGID_BODY', 5.0)
bomb.game.use_explosive = True
ex = bomb.game.explosive
ex.fuse = 6.0
ex.use_explode_on_impact = False
ex.use_chain_reaction = False
ex.use_particle_explosion = True
ex.particle_size = 'MEDIUM'
ex.use_light_flash = True

sun = bpy.data.objects.new('sol', bpy.data.lamps.new('sol', 'SUN'))
sun.data.energy = 1.0
sun.rotation_euler = (radians(50), 0, radians(30))
sc.objects.link(sun)
if sc.world is None:
    sc.world = bpy.data.worlds.new('mundo')
sc.world.mist_settings.use_mist = False
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam'))
cam.data.lens = 16
cam.location = (6, -22, 9)
cam.rotation_euler = (Vector((6, 0, 1)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
sc.objects.link(cam)
sc.camera = cam

SCRIPT = '''import json
import Range
from Range import constraints

S = {'f': 0, 'v': None, 'res': {}, 't0': None}

def pos(o):
    return [round(c, 2) for c in o.worldPosition]

def tick(cont):
    sc = Range.logic.getCurrentScene()
    ob = sc.objects
    r = S['res']
    t = Range.logic.getRealTime()
    if S['t0'] is None:
        S['t0'] = t
    dt = t - S['t0']
    S['f'] += 1
    ch = ob['Chassi']
    if S['f'] == 20:
        # atributos de destruicao: ler e gravar
        a = ob['Bomba']
        try:
            a.explosionRadius = 3.5
            r['explosionRadius'] = round(a.explosionRadius, 2)
            a.useChainReaction = True
            r['useChainReaction'] = bool(a.useChainReaction)
        except Exception as e:
            r['destruicao_erro'] = repr(e)
        flash = {}
        for n, val in (('useLightFlash', True), ('flashStrength', 2.0), ('flashDuration', 1.5)):
            if not hasattr(a, n):
                flash[n] = 'ausente'
                continue
            try:
                setattr(a, n, val)
                got = getattr(a, n)
                flash[n] = 'ok' if abs(float(got) - float(val)) < 1e-4 else 'valor %r' % (got,)
            except Exception as e:
                flash[n] = repr(e)
        r['flash_attrs'] = flash

    if S['v'] is None and S['f'] > 100:
        v = ch.getVehicle()
        r['veiculo_nativo'] = v is not None
        if v is None:
            v = constraints.createVehicle(ch.getPhysicsId())
        r['rodas'] = v.getNumWheels()
        r['chassi_ini'] = pos(ch)
        r['torre_ini'] = [pos(ob['Torre%d' % i]) for i in range(3)]
        S['v'] = v
    v = S['v']
    if v is not None and dt < 4.0:
        for i in range(4):
            v.applyEngineForce(1500.0, i)
        amostras = r.setdefault('amostras', [])
        if S['f'] % 30 == 0:
            amostras.append({'t': round(dt, 2), 'frame': S['f'], 'chassi': pos(ch), 'vel': [round(c, 2) for c in ch.worldLinearVelocity], 'contato': [v.getWheelState(i)['isInContact'] for i in range(4)]})
    if v is not None and dt >= 4.0 and 'chassi_fim' not in r:
        for i in range(4):
            v.applyEngineForce(0.0, i)
        r['chassi_fim'] = pos(ch)
    if dt > 6.2 and 'fim' not in r:
        r['fim'] = True
        bomba = ob.get('Bomba')
        r['bomba_viva'] = bool(bomba is not None and not bomba.invalid)
        r['torre_fim'] = [pos(ob['Torre%d' % i]) if 'Torre%d' % i in ob else None for i in range(3)]
        d = r['chassi_fim'][1] - r['chassi_ini'][1]
        r['veredito'] = {
            'rodas_4': r.get('rodas') == 4,
            'veiculo_andou_5m': abs(d) > 5.0,
            'sentido_do_veiculo': '-Y' if d < 0 else '+Y',
            'bomba_explodiu': not r['bomba_viva'],
            'torre_empurrada': any(abs(a[1] - b[1]) > 0.3 for a, b in zip(r['torre_ini'], r['torre_fim']) if b),
            'atributos_destruicao': 'destruicao_erro' not in r and r.get('explosionRadius') == 3.5,
        }
        with open(Range.logic.expandPath('//result_fisica_destruicao.json'), 'w') as f:
            json.dump(r, f, indent=2)
        Range.logic.endGame()
'''
txt = bpy.data.texts.new('fisdest.py')
txt.write(SCRIPT)
sc.objects.active = cam
bpy.ops.logic.sensor_add(type='ALWAYS', name='s', object=cam.name)
s = cam.game.sensors['s']
s.use_pulse_true_level = True
bpy.ops.logic.controller_add(type='PYTHON', name='c', object=cam.name)
c = cam.game.controllers['c']
c.mode = 'MODULE'
c.module = 'fisdest.tick'
s.link(c)
bpy.ops.wm.save_as_mainfile(filepath=out)
print('SAVED', out)
