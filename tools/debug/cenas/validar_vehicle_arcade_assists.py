"""Gera a cena de teste dos assists arcade (drift, boost, estabilizacao).

Editor -b vehicle-arcade.range --python este.py -- pasta_saida
Depois: AnastacioRuntime pasta_saida/vehicle-assists.range, com
ANASTACIO_VEHICLE_TEST_RESULT apontando para o JSON de resultado.
"""
from pathlib import Path
import sys
import bpy

out = Path(sys.argv[sys.argv.index('--') + 1]).resolve()
out.mkdir(parents=True, exist_ok=True)
probe = bpy.data.texts['anastacio_vehicle_probe.py']
probe.clear()
probe.from_string('''import json, os, math, traceback
import Range, mathutils
state = {'frame': 0, 'checks': []}

def place(obj, z, rot=(0.0, 0.0, 0.0), velocity=(0.0, 0.0, 0.0)):
    obj.worldPosition = (state['origin'][0], state['origin'][1], z)
    obj.worldOrientation = mathutils.Euler(rot).to_matrix()
    obj.worldLinearVelocity = velocity
    obj.worldAngularVelocity = (0.0, 0.0, 0.0)

def ok(name):
    state['checks'].append(name)

def tick(cont):
    state['frame'] += 1
    f = state['frame']
    try:
        obj = cont.owner.scene.objects['SmartChassis']
        v = obj.getVehicle()
        c = obj.components['AnastacioVehicleArcade']
        up_index, fwd_index = v.getCoordinateSystem()[1:]
        up = obj.worldOrientation.col[up_index]
        fwd = obj.worldOrientation.col[fwd_index]
        if f == 60:
            state['origin'] = list(obj.worldPosition)
            c.set_commands(throttle=1.0)
        if f == 90:
            assert c._friction_applied is None and c._roll_applied is None
            assert c._power_multiplier() == 1.0 and obj['arcade_drifting'] is False or obj['arcade_drifting'] == 0
            ok('defaults leave wheels and force untouched')
            base = c._compute_engine_force(1.0)
            c.update_args({'Arcade Boost': True})
            assert c._compute_engine_force(1.0) == base
            c.set_boost(True)
            assert abs(c._compute_engine_force(1.0) - base * 1.4) < abs(base) * 0.02, (base, c._compute_engine_force(1.0))
            c.set_boost(False)
            c.set_commands(throttle=1.0, boost=True)
            assert c._power_multiplier() == c._args['Boost Power']
            c.set_commands(throttle=1.0)
            assert c._power_multiplier() == 1.0
            ok('boost opt-in and multiplier')
            c.update_args({'Arcade Roll Influence': True, 'Arcade Drift': True, 'Mini Turbo': True})
        if f == 180:
            assert c._roll_applied is not None
            state['kmh'] = v.getCurrentSpeedKmh()
            assert abs(state['kmh']) > 12, state['kmh']
            c.set_commands(throttle=1.0, steering=0.5, handbrake=True)
        if f == 190:
            assert c._drifting and obj['arcade_drifting']
            rear = [x for i, x in enumerate(c._friction_applied) if i not in c._steering_wheels]
            assert rear and all(abs(x - 10.5 * 0.35) < 1e-4 for x in rear)
            assert c._power_multiplier() >= c._args['Drift Power']
            ok('drift lowers grip and adds power')
        if f == 260:
            assert c._drift_time > 0.8, c._drift_time
            c.set_commands(throttle=1.0)
        if f == 263:
            assert not c._drifting and c._turbo_time > 0.8
            assert all(abs(x - 10.5) < 1e-4 for x in c._friction_applied)
            assert c._power_multiplier() == c._args['Mini Turbo Power']
            ok('release restores grip and grants mini turbo')
            c.reset_assists()
            assert c._turbo_time == 0
            c.update_args({'Arcade Drift': False, 'Arcade Roll Influence': False})
        if f == 266:
            assert c._roll_applied is None
            ok('disabling live restores')
            place(obj, state['origin'][2])
            c.set_commands(throttle=0.6)
        if f == 380:
            c.set_commands(throttle=0.6, steering=1.0)
        if f == 440:
            rate = obj.worldAngularVelocity.dot(up)
            product = v.getCurrentSpeedKmh() * c._engine_sign() * rate * c._args['Steering Sign']
            state['yaw'] = [v.getCurrentSpeedKmh(), rate]
            assert abs(rate) > 0.05 and product > 0, state['yaw']
            ok('yaw sign matches steering convention')
            c.update_args({'Yaw Assist': True})
            obj.worldAngularVelocity = up * 6.0
        if f == 442:
            assert abs(obj.worldAngularVelocity.dot(up)) < 3.4, obj.worldAngularVelocity.dot(up)
            ok('yaw assist clamps spin')
            c.update_args({'Yaw Assist': False})
            c.set_commands()
            place(obj, state['origin'][2] + 40.0, (0.0, 0.7, 0.0))
        if f == 444:
            state['tilt0'] = up.angle((0, 0, 1))
        if f == 500:
            state['tilt_off'] = up.angle((0, 0, 1))
            assert abs(state['tilt_off'] - state['tilt0']) < 0.05
            place(obj, state['origin'][2] + 40.0, (0.0, 0.7, 0.0))
            c.update_args({'Air Stabilization': 8.0})
        if f == 560:
            state['tilt_on'] = up.angle((0, 0, 1))
            assert state['tilt_on'] < 0.35, state['tilt_on']
            ok('air stabilization levels chassis')
            c.update_args({'Air Stabilization': 0.0})
            place(obj, state['origin'][2])
        if f == 680:
            state['z0'] = obj.worldPosition.z
            c.update_args({'Downforce': 200.0})
        if f > 680 and f <= 760:
            obj.worldLinearVelocity = fwd * 15.0 + mathutils.Vector((0, 0, obj.worldLinearVelocity.z))
        if f == 760:
            state['z1'] = obj.worldPosition.z
            assert state['z1'] < state['z0'] - 0.005, (state['z0'], state['z1'])
            ok('downforce compresses suspension')
            c.update_args({'Downforce': 0.0})
            place(obj, state['origin'][2])
        if f == 840:
            right = obj.worldOrientation.col[v.getCoordinateSystem()[0]]
            state['slide_v'] = fwd * 8.0 + right * 5.0
            obj.worldLinearVelocity = state['slide_v']
            obj.worldAngularVelocity = (0, 0, 0)
            c.update_args({'Slide Correction': 20.0})
            # Os pneus tambem giram o carro: confere o sentido, nao isola o ganho do assist.
            state['expected'] = list(fwd.cross(state['slide_v']))
        if f == 843:
            spin = obj.worldAngularVelocity
            state['slide_spin'] = list(spin)
            assert spin.dot(mathutils.Vector(state['expected'])) > 0, (list(spin), state['expected'])
            ok('slide correction turns toward velocity')
            c.update_args({'Slide Correction': 0.0})
            state['ok'] = True
            finish()
    except Exception:
        state['error'] = traceback.format_exc()
        state['ok'] = False
        finish()

def finish():
    with open(os.environ['ANASTACIO_VEHICLE_TEST_RESULT'], 'w') as handle:
        json.dump({k: v for k, v in state.items() if k != 'slide_v'}, handle, indent=2)
    Range.logic.endGame()
''')
bpy.ops.wm.save_as_mainfile(filepath=str(out / 'vehicle-assists.range'), copy=True)
# Mesma sonda com motor por torque e cambio.
chassis = bpy.data.objects['SmartChassis']
chassis.vehicle_max_torque = 175.0
chassis.vehicle_max_rpm = 6000.0
bpy.context.scene.objects.active = chassis
for ratio in (-3.2, 3.4, 2.2):
    bpy.ops.object.vehicle_gear_add()
    chassis.vehicle_gears[-1].ratio = ratio
bpy.ops.wm.save_as_mainfile(filepath=str(out / 'vehicle-assists-torque.range'), copy=True)
print('VEHICLE_ASSISTS_EDITOR_PASS')
