# ##### BEGIN GPL LICENSE BLOCK #####
#
#  This program is free software; you can redistribute it and/or
#  modify it under the terms of the GNU General Public License
#  as published by the Free Software Foundation; either version 2
#  of the License, or (at your option) any later version.
#
#  This program is distributed in the hope that it will be useful,
#  but WITHOUT ANY WARRANTY; without even the implied warranty of
#  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#  GNU General Public License for more details.
#
#  You should have received a copy of the GNU General Public License
#  along with this program; if not, write to the Free Software Foundation,
#  Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
#
# ##### END GPL LICENSE BLOCK #####

# <pep8 compliant>

# Converte os logic bricks do objeto ativo num KX_PythonComponent.
# Cada controller vira um bloco no update(); bricks sem tradutor ficam
# ativos e aparecem como TODO no codigo gerado.

import ast
import re
from collections import OrderedDict

import bpy
from bpy.app.translations import pgettext_tip as tip_
from bpy.types import Operator
from bpy.props import BoolProperty, EnumProperty, StringProperty


# Nomes das constantes do modulo events do runtime (KX_PythonInit.cpp).
_RUNTIME_EVENTS = set((
    "ZEROKEY ONEKEY TWOKEY THREEKEY FOURKEY FIVEKEY SIXKEY SEVENKEY EIGHTKEY NINEKEY "
    "CAPSLOCKKEY LEFTCTRLKEY LEFTALTKEY RIGHTALTKEY RIGHTCTRLKEY RIGHTSHIFTKEY LEFTSHIFTKEY "
    "ESCKEY TABKEY RETKEY ENTERKEY SPACEKEY LINEFEEDKEY BACKSPACEKEY DELKEY SEMICOLONKEY "
    "PERIODKEY COMMAKEY QUOTEKEY ACCENTGRAVEKEY MINUSKEY SLASHKEY BACKSLASHKEY EQUALKEY "
    "LEFTBRACKETKEY RIGHTBRACKETKEY LEFTARROWKEY DOWNARROWKEY RIGHTARROWKEY UPARROWKEY "
    "PAD0 PAD1 PAD2 PAD3 PAD4 PAD5 PAD6 PAD7 PAD8 PAD9 PADPERIOD PADSLASHKEY PADASTERKEY "
    "PADMINUS PADENTER PADPLUSKEY OSKEY PAUSEKEY INSERTKEY HOMEKEY PAGEUPKEY PAGEDOWNKEY ENDKEY"
).split())
_RUNTIME_EVENTS.update("%sKEY" % chr(c) for c in range(ord("A"), ord("Z") + 1))
_RUNTIME_EVENTS.update("F%dKEY" % i for i in range(1, 20))

_KEY_EXCEPTIONS = {
    "NUMPAD_ASTERIX": "PADASTERKEY",
    "NUMPAD_SLASH": "PADSLASHKEY",
    "NUMPAD_PLUS": "PADPLUSKEY",
}

_MOUSE_BUTTONS = {
    "LEFTCLICK": "LEFTMOUSE",
    "MIDDLECLICK": "MIDDLEMOUSE",
    "RIGHTCLICK": "RIGHTMOUSE",
    "LEFTTHUMBMOUSECLICK": "LEFTTHUMBMOUSE",
    "RIGHTTHUMBMOUSECLICK": "RIGHTTHUMBMOUSE",
    "BUTTON6CLICK": "BUTTON6MOUSE",
    "BUTTON7CLICK": "BUTTON7MOUSE",
    "WHEELUP": "WHEELUPMOUSE",
    "WHEELDOWN": "WHEELDOWNMOUSE",
}


class Unsupported(Exception):
    def __init__(self, msg, args=None):
        msg = tip_(msg)
        super().__init__(msg if args is None else msg % args)


def _key_event(rna_key):
    """Identificador de tecla do RNA ('A', 'LEFT_ARROW', 'NUMPAD_1') -> 'events.XKEY'."""
    if rna_key in _KEY_EXCEPTIONS:
        name = _KEY_EXCEPTIONS[rna_key]
    elif rna_key.startswith("NUMPAD_"):
        name = "PAD" + rna_key[len("NUMPAD_"):].replace("_", "")
    else:
        name = rna_key.replace("_", "")
        if name not in _RUNTIME_EVENTS:
            name += "KEY"
    if name not in _RUNTIME_EVENTS:
        raise Unsupported("unknown key %s", rna_key)
    return "events." + name


def _ident(name, prefix):
    s = re.sub(r"\W", "_", name).strip("_").lower() or "brick"
    if s[0].isdigit():
        s = "_" + s
    return "%s_%s" % (prefix, s)


def _owns(collection, item):
    # Comparacao por ponteiro: nomes de bricks so sao unicos dentro de um objeto.
    return any(x == item for x in collection)


def _game_prop_type(ob, name):
    prop = ob.game.properties.get(name)
    return prop.type if prop else None


def _literal(ob, prop_name, text, assign=False):
    """Valor de sensor/actuator (sempre string no RNA) convertido para o tipo da game property."""
    ptype = _game_prop_type(ob, prop_name)
    if ptype == 'STRING' and assign:
        # O Property actuator avalia o valor como expressao e grava o texto do resultado:
        # "abc" (com aspas) vira abc, um inteiro vira o proprio texto, um nome vira o valor da propriedade.
        word = text.strip()
        try:
            value = ast.literal_eval(word)
        except (ValueError, SyntaxError):
            value = None
        if isinstance(value, str) or (isinstance(value, int) and not isinstance(value, bool)):
            return repr(str(value))
        if word and ob.game.properties.get(word):
            return "str(ob[%r])" % word
        raise Unsupported("value '%s' of text property %s (use quotes)", (text, prop_name))
    if ptype == 'STRING':
        return repr(text)
    if ptype == 'BOOL':
        return repr(text.strip().lower() in {"true", "1"})
    try:
        value = ast.literal_eval(text.strip())
    except (ValueError, SyntaxError):
        value = None
    if isinstance(value, (bool, int, float, str)):
        if ptype == 'INT' and isinstance(value, float):
            value = int(value)
        return repr(value)
    # Expressao de logic brick: so aceitamos o nome de outra game property.
    word = text.strip()
    if word and ob.game.properties.get(word):
        return "ob[%r]" % word
    raise Unsupported("value '%s' of property %s", (text, prop_name))


def _axis(rna_axis):
    """Eixo local do sensor ('NEGYAXIS') -> vetor em coordenadas de mundo."""
    neg = rna_axis.startswith("NEG")
    col = "XYZ".index(rna_axis[3 if neg else 0])
    return "%sob.worldOrientation.col[%d]" % ("-" if neg else "", col)


def _vec(v):
    return "(%s)" % ", ".join("%g" % x for x in v)


def _nonzero(v):
    return any(abs(x) > 1e-9 for x in v)


# ---------------------------------------------------------------------------
# Sensores: retornam uma expressao booleana (estado do sensor no frame).

# Valores dos bricks viram args do componente: (nome, codigo do padrao, tipo).
# Preenchido durante convert_object; o codigo gerado le self._a[i].
_ARGS = []
_ACT_LABEL = [""]  # nome do actuator em traducao (com dono, se for de outro objeto)
_GROUP = [""]  # cabecalho (C_Header) do brick em traducao, agrupa os args no painel
_GROUP_ICON = {}  # cabecalho -> icone
_SENSOR_ICONS = {
    'COLLISION': 'MOD_PHYSICS', 'DELAY': 'TIME', 'MESSAGE': 'FILE_TEXT',
    'MOUSE': 'RESTRICT_SELECT_OFF', 'NEAR': 'META_PLANE', 'PROPERTY': 'UI',
    'RADAR': 'OUTLINER_OB_FORCE_FIELD', 'RANDOM': 'RNDCURVE', 'RAY': 'IPO_LINEAR',
    'ACTUATOR': 'LOGIC', 'ANIMATIONEVENT': 'ACTION',
}

# Joystick (SDL GameController): eixos 0/1 stick esquerdo, 2/3 direito, 4/5 gatilhos.
_JOY_BUTTONS = ['BUTTON_A', 'BUTTON_B', 'BUTTON_X', 'BUTTON_Y', 'BUTTON_BACK', 'BUTTON_GUIDE',
                'BUTTON_START', 'BUTTON_STICK_LEFT', 'BUTTON_STICK_RIGHT', 'BUTTON_SHOULDER_LEFT',
                'BUTTON_SHOULDER_RIGHT', 'BUTTON_DPAD_UP', 'BUTTON_DPAD_DOWN', 'BUTTON_DPAD_LEFT',
                'BUTTON_DPAD_RIGHT']
_JOY_SINGLE = {'LEFT_STICK_HORIZONTAL': 0, 'LEFT_STICK_VERTICAL': 1,
               'RIGHT_STICK_HORIZONTAL': 2, 'RIGHT_STICK_VERTICAL': 3}
_DIR_AXES = {'DIRPX': (0, False), 'DIRPY': (1, False), 'DIRPZ': (2, False),
             'DIRNX': (0, True), 'DIRNY': (1, True), 'DIRNZ': (2, True)}
_DYNAMIC = {'DYNAMIC', 'RIGID_BODY', 'SOFT_BODY'}
_ACT_STATE = [None]  # expressao "actuator ativo" do tradutor atual (None = padrao)
_ACT_DONE = [None]  # expressao "actuator terminou neste frame" (sensor Actuator no modo Concluido)
_LIVE = "%LIVE%"  # trocado por "controller no estado ativo" (sair do estado cancela Wait/Video)
_FIRE = "%FIRE%"  # trocado pela variavel de pulso do controller na saida
_ON = "%ON%"  # trocado pela variavel do controller (actuator que roda todo frame)
_ACT_ALWAYS = [False]  # actuator roda todo frame, fora do "if controller" (usa _ON)
# Runtime API dos bricks Property (sensor e actuator) que tem equivalente direto no objeto.
_RUNTIME_PROPS = {'LOCAL_POSITION', 'LOCAL_SCALE', 'VISIBLE', 'MASS', 'LINEAR_VELOCITY', 'ANGULAR_VELOCITY',
                  'GRAVITY'}
_MOVE_AXES = {'XAXIS': (0, 1), 'YAXIS': (1, 1), 'ZAXIS': (2, 1),
              'NEGXAXIS': (0, -1), 'NEGYAXIS': (1, -1), 'NEGZAXIS': (2, -1), 'ALLAXIS': (-1, 0)}


def _arg(name, value, kind=None):
    """Registra um arg e retorna a expressao que le o valor no componente."""
    # Mesmo brick traduzido de novo (ligado a varios controllers) reusa o arg.
    name = name[:63]
    if isinstance(value, (bool, int, str)):
        src = repr(value)
    elif isinstance(value, float):
        src = repr(float("%g" % value))
    else:
        src = "(%s)" % ", ".join(repr(float("%g" % x)) for x in value)
    # Sensor e actuator de mesmo nome e campo nao podem dividir o arg.
    base, n = name, 2
    while True:
        same = [i for i, a in enumerate(_ARGS) if a[0] == name]
        if not same:
            break
        if _ARGS[same[0]][3] == _GROUP[0]:
            return "self._a[%d]" % same[0]
        name = ("%s %d" % (base[:60], n))
        n += 1
    _ARGS.append((name, src, kind, _GROUP[0]))
    return "self._a[%d]" % (len(_ARGS) - 1)


def _key_arg(name, rna_key):
    """Tecla vira arg ("<sensor> Key": "D"); retorna a expressao do evento."""
    event = _key_event(rna_key)[len("events."):]
    default = event[:-3] if event.endswith("KEY") and len(event) > 3 else event
    return _arg(name, default, "key")


def _lit_arg(ob, prop_name, text, name, assign=False):
    """Como _literal, mas constante vira arg (referencia a outra propriedade fica fixa)."""
    lit = _literal(ob, prop_name, text, assign)
    if lit.startswith(("ob[", "str(ob[")):
        return lit
    return _arg(name, ast.literal_eval(lit))


def _act_arg(field, value):
    return _arg("%s %s" % (_ACT_LABEL[0], field), value)


def _sensor_expr(ob, sens, key=None):
    key = key or sens.name
    _GROUP[0] = "Sensor " + key
    if sens.type in _SENSOR_ICONS:
        _GROUP_ICON[_GROUP[0]] = _SENSOR_ICONS[sens.type]
    A =lambda field, value: _arg("%s %s" % (key, field), value)
    t = sens.type
    if t == 'ALWAYS':
        expr = "True"
    elif t == 'KEYBOARD':
        state = "activated" if sens.use_tap else "active"
        if sens.use_all_keys:
            expr = "any(e.%s for e in kb.values())" % state
        else:
            if sens.key == 'NONE':
                raise Unsupported("Keyboard sensor without a key")
            parts = ["kb[%s].%s" % (_key_arg(key + " Key", sens.key), state)]
            for i, mod in enumerate((sens.modifier_key_1, sens.modifier_key_2), 1):
                if mod != 'NONE':
                    parts.append("kb[%s].active" % _key_arg("%s Modifier %d" % (key, i), mod))
            expr = " and ".join(parts)
    elif t == 'MOUSE':
        ev = sens.mouse_event
        if ev in _MOUSE_BUTTONS and sens.hold:
            # Long press: positivo depois de Hold ms com o botao (ou toque) segurado.
            expr = "self._hold(%r, ms[events.%s].active, %s)" % (key, _MOUSE_BUTTONS[ev],
                                                                 A("Hold", sens.hold / 1000.0))
        elif ev in _MOUSE_BUTTONS:
            state = "activated" if (sens.use_tap or ev.startswith("WHEEL")) else "active"
            expr = "ms[events.%s].%s" % (_MOUSE_BUTTONS[ev], state)
        elif ev == 'MOVEMENT':
            expr = "self._changed(%r, tuple(logic.mouse.position))" % key
        elif ev in {'MOUSEOVER', 'MOUSEOVERANY'}:
            mask = sum(1 << i for i, on in enumerate(sens.mask) if on)
            mat = sens.use_material == 'MATERIAL'  # enum Property/Material, nao bool
            if sens.use_x_ray or mat or mask != 0xFFFF:
                # Mesmo filtro de KX_MouseFocusSensor: material ou propriedade, x-ray e grupos de colisao.
                name = A("Material", sens.material) if mat else A("Property", sens.property)
                hit = "self._mouse_hit(%s, %s, %s, %d)" % (name, mat, sens.use_x_ray, mask)
            else:
                hit = "self._mouse_hit(%s)" % A("Property", sens.property)
            if _focus_pulse(sens):
                # Pulse: guarda o objeto sob o cursor para o evento de troca (ver convert_object).
                hit = "self._over(%r, %s)" % (key, hit)
            expr =("%s is ob" if ev == 'MOUSEOVER' else "%s is not None") % hit
        else:
            raise Unsupported("mouse event %s", ev)
    elif t == 'PROPERTY':
        ev = sens.evaluation_type
        if sens.use_runtime_property:
            # Runtime API: le o objeto (ou o Target) em vez de uma game property.
            rp = sens.runtime_property
            if rp not in _RUNTIME_PROPS:
                raise Unsupported("Property sensor, runtime property %s", rp)
            tgt = "ob" if sens.runtime_target is None else "scene.objects.get(%r)" % sens.runtime_target.name
            if rp == 'VISIBLE':
                value, vmax = A("Value", sens.runtime_bool_value), "0.0"
            elif rp == 'MASS':
                value, vmax = A("Value", sens.runtime_value[0]), A("Max", sens.runtime_value_max[0])
            else:
                value, vmax = A("Value", tuple(sens.runtime_value)), "0.0"
            expr = "self._rt_test(%s, %r, %r, %s, %s)" % (tgt, rp, ev, value, vmax)
            if sens.invert:
                expr = "not (%s)" % expr
            return "%s and (%s)" % (A("Enabled", True), expr)
        p = sens.property
        cur = "ob.get(%s)" % A("Property", p)
        val = lambda text, field="Value": _lit_arg(ob, p, text, "%s %s" % (key, field))
        if ev == 'PROPEQUAL':
            expr = "%s == %s" % (cur, val(sens.value))
        elif ev == 'PROPNEQUAL':
            expr = "%s != %s" % (cur, val(sens.value))
        elif ev == 'PROPINTERVAL':
            expr = "%s <= %s <= %s" % (val(sens.value_min, "Min"), cur, val(sens.value_max, "Max"))
        elif ev == 'PROPLESSTHAN':
            expr = "%s < %s" % (cur, val(sens.value))
        elif ev == 'PROPGREATERTHAN':
            expr = "%s > %s" % (cur, val(sens.value))
        elif ev == 'PROPCHANGED':
            expr = "self._changed(%r, %s)" % (key, cur)
        else:
            raise Unsupported("Property sensor, mode %s", ev)
    elif t == 'COLLISION':
        if sens.use_material and sens.material:
            expr = "any(self._has_mat(o, %s) for o in hits)" % A("Material", sens.material)
        elif not sens.use_material and sens.property:
            expr = "any(%s in o for o in hits)" % A("Property", sens.property)
        else:
            expr = "bool(hits)"
    elif t == 'NEAR':
        dist = A("Distance", sens.distance)
        expr = "self._near(ob, %r, %s, %s, max(%s, %s))" % (key, A("Property", sens.property), dist, dist,
                                                            A("Reset", sens.reset_distance))
    elif t == 'RADAR':
        expr = "self._radar(ob, %s, %s, %s, %s / 2.0)" % (_axis(sens.axis), A("Property", sens.property),
                                                          A("Distance", sens.distance), A("Angle", sens.angle))
    elif t == 'VR_HEAD':
        expr = "self._vr_head(%r, %r, %s, %s)" % (key, sens.mode, A("Angle", sens.angle), A("Time", sens.time))
    elif t == 'MICROPHONE':
        expr = "self._microphone(%r, %r, %s, %s, %r, own=ob)" % (key, sens.mode, A("Threshold", sens.threshold),
                                                              A("Hold", sens.hold), sens.property)
    elif t == 'RAY' and sens.axis == 'GAZE':
        mask = sum(1 << i for i, on in enumerate(sens.mask) if on)
        mat = sens.ray_type != 'PROPERTY' and bool(sens.material)
        prop = A("Material", sens.material) if mat else (
            A("Property", sens.property) if sens.ray_type == 'PROPERTY' else "''")
        expr = "self._gaze(%r, %s, %s, %s, %s, %d, %s, %s, %s, %s, %s)" % (
            key, A("Self", sens.use_gaze_self), prop, mat, sens.use_x_ray, mask, A("Range", sens.range),
            A("Gaze Time", sens.gaze_time / 1000.0), A("Gaze Angle", sens.gaze_angle),
            A("Reticle", sens.use_gaze_reticle), A("Highlight", sens.use_gaze_highlight))
    elif t == 'RAY':
        mask = sum(1 << i for i, on in enumerate(sens.mask) if on)
        if sens.ray_type != 'PROPERTY' and sens.material and sens.use_x_ray:
            # X-ray: a engine pula (enxerga atraves de) quem nao tem o material, e o rayCast so
            # filtra por propriedade; _mat_mark marca os objetos com o material numa propriedade privada.
            rng = A("Range", sens.range)
            expr = ("ob.rayCast(ob.worldPosition + %s * %s, ob, %s, self._mat_mark(%s), 0, 1, 0, %d)[0] is not None" %
                    (_axis(sens.axis), rng, rng, A("Material", sens.material), mask))
        elif sens.ray_type != 'PROPERTY' and sens.material:
            # Primeiro objeto atingido precisa ter o material (como KX_RaySensor sem x-ray).
            rng = A("Range", sens.range)
            expr = ("self._has_mat(ob.rayCast(ob.worldPosition + %s * %s, ob, %s, '', 0, 0, 0, %d)[0], %s)" %
                    (_axis(sens.axis), rng, rng, mask, A("Material", sens.material)))
        else:
            rng = A("Range", sens.range)
            prop = A("Property", sens.property) if sens.ray_type == 'PROPERTY' else "''"
            expr = ("ob.rayCast(ob.worldPosition + %s * %s, ob, %s, %s, 0, %d, 0, %d)[0] is not None" %
                    (_axis(sens.axis), rng, rng, prop, sens.use_x_ray, mask))
    elif t == 'DELAY':
        expr = "self._delay(%r, %s, %s, %s, %s, %s)" % (key, A("Delay", sens.delay_time if sens.use_deltatime else sens.delay),
                                                       A("Duration", sens.duration),
                                                       A("Repeat", sens.use_repeat),
                                                       A("Repeat Times", sens.repeat_times), sens.use_deltatime)
    elif t == 'RANDOM':
        # Mesma cadencia (um sorteio a cada tick_skip + 1 frames), sequencia do random do Python.
        # Com Delta Time a engine compara a mesma contagem de frames com tick_skip_dt (BL_ConvertSensors).
        skip = repr(round(sens.tick_skip_dt, 6)) if sens.use_dt else "%d" % sens.tick_skip
        expr = "self._random(%r, %s, %s)" % (key, A("Seed", sens.seed), skip)
    elif t == 'MOVEMENT':
        axis, sign = _MOVE_AXES[sens.axis]
        expr = "self._moved(%r, %s, %d, %d, %s, own=ob)" % (key, sens.use_local, axis, sign,
                                                           A("Threshold", sens.threshold))
    elif t == 'JOYSTICK':
        expr = _joystick_expr(sens, A)
    elif t == 'ACTUATOR':
        # Actuator ativo no frame anterior (actuators rodam depois dos sensores).
        if not sens.actuator:
            raise Unsupported("Actuator sensor without an actuator")
        if getattr(sens, "mode", 'ACTIVE') == 'FINISHED':
            # Modo Concluido (Bricks 2.0): pulso de um tic depois que o actuator terminou o trabalho.
            target = next((a for a in ob.game.actuators if a.name == sens.actuator), None)
            if target is None or not _finishes(target):
                raise Unsupported("Actuator sensor in Finished mode watching %s",
                                  (target.type if target else tip_("missing actuator")))
            expr = "self._act_done.get(%r, False)" % sens.actuator
        else:
            expr = "self._act_on.get(%r, False)" % sens.actuator
    elif t == 'ANIMATIONEVENT':
        trigger = -1 if sens.trigger_all else sens.trigger_index - 1
        expr = "self._anim_event(%r, %d, %d, own=ob)" % (key, sens.event_index - 1, trigger)
    elif t == 'ARMATURE':
        # Estado da constraint do bone (KX_ArmatureSensor); sem a constraint, sempre falso.
        expr = "self._arm_test(ob, %s, %s, %r, %s, %s)" % (A("Bone", sens.bone), A("Constraint", sens.constraint),
                                                           sens.test_type, A("Value", sens.value), sens.invert)
    elif t == 'MESSAGE':
        # Mensagens enviadas no frame anterior para este objeto (ou sem destino), como o sensor.
        expr = "bool(logic.getMessages(ob.name, %s))" % A("Subject", sens.subject)
    else:
        raise Unsupported("unsupported sensor %s", t)
    if sens.invert and t != 'ARMATURE':
        expr = "not (%s)" % expr
    # Liga/desliga do sensor pelos args (desligado = sensor falso).
    return "%s and (%s)" % (A("Enabled", True), expr)


def _focus_pulse(sens):
    """Mouse Over Any com Pulse: trocar de objeto sob o cursor gera evento (KX_MouseFocusSensor::Evaluate).
    No Mouse Over simples o objeto e sempre o dono, entao o Pulse nao muda nada."""
    return sens.type == 'MOUSE' and sens.mouse_event == 'MOUSEOVERANY' and getattr(sens, "use_pulse", False)


def _collision_count(sens, key, hits):
    """Quantos objetos diferentes o Collision sensor enxerga no frame (mesmo filtro do valor do sensor)."""
    _GROUP[0] = "Sensor " + key
    if sens.use_material and sens.material:
        cond = " if self._has_mat(o, %s)" % _arg("%s Material" % key, sens.material)
    elif not sens.use_material and sens.property:
        cond = " if %s in o" % _arg("%s Property" % key, sens.property)
    else:
        cond = ""
    return "len({id(o) for o in %s%s})" % (hits, cond)


def _key_logs(sens):
    """Keyboard sensor que grava o texto digitado (Log Toggle e Target preenchidos)."""
    return sens.type == 'KEYBOARD' and bool(getattr(sens, "log", "")) and bool(getattr(sens, "target", ""))


def _joystick_expr(sens, A):
    # Mesmo teste de SCA_JoystickSensor: positivo enquanto a condicao vale (threshold em -32768..32767).
    idx = A("Index", sens.joystick_index)
    thr = "%s / 32768.0" % A("Threshold", sens.axis_threshold)
    ev = sens.event_type
    if ev == 'BUTTONS':
        buttons = "self._joy(%s)[1]" % idx
        if sens.use_all_events:
            return "bool(%s)" % buttons
        return "%d in %s" % (_JOY_BUTTONS.index(sens.button_number), buttons)
    axes = "self._joy(%s)[0]" % idx
    if ev == 'STICK_DIRECTIONS':
        base = 0 if sens.axis_number == 'LEFT_STICK' else 2
        if sens.use_all_events:
            return "max(abs(%s[%d]), abs(%s[%d])) > %s" % (axes, base, axes, base + 1, thr)
        i, cmp = {'RIGHTAXIS': (0, "> "), 'LEFTAXIS': (0, "< -"),
                  'DOWNAXIS': (1, "> "), 'UPAXIS': (1, "< -")}[sens.axis_direction]
        return "%s[%d] %s%s" % (axes, base + i, cmp, thr)
    if ev == 'STICK_AXIS':
        i = _JOY_SINGLE[sens.single_axis_number]
    else:
        i = 4 if sens.axis_trigger_number == 'LEFT_SHOULDER_TRIGGER' else 5
    return "abs(%s[%d]) > %s" % (axes, i, thr)


# ---------------------------------------------------------------------------
# Controllers: combinam as variaveis dos sensores.

def _controller_expr(ob, cont, sensor_vars):
    t = cont.type
    names = list(sensor_vars.values())
    if not names:
        return "False"
    if t == 'LOGIC_AND':
        return " and ".join(names)
    if t == 'LOGIC_OR':
        return " or ".join(names)
    if t == 'LOGIC_NAND':
        return "not (%s)" % " and ".join(names)
    if t == 'LOGIC_NOR':
        return "not (%s)" % " or ".join(names)
    if t == 'LOGIC_XOR':
        return "(%s) == 1" % " + ".join(names)
    if t == 'LOGIC_XNOR':
        return "(%s) != 1" % " + ".join(names)
    if t == 'EXPRESSION':
        return _expression(ob, cont, sensor_vars)
    if t == 'PYTHON':
        # O script usa getCurrentController() e os bricks ligados; fica como esta.
        raise Unsupported("Python controller (already code; stays as a brick)")
    raise Unsupported("unsupported controller %s", t)


_EXPR_TOKEN = re.compile(r'\s+|"[^"]*"|\d+\.?\d*|[A-Za-z_][A-Za-z0-9_]*|<>|[<>!=]=|[()<>=+\-*/]')


def _expression(ob, cont, sensor_vars):
    """Expression controller -> Python. Nomes viram sensor ligado ou game property."""
    text = cont.expression
    out = []
    pos = 0
    while pos < len(text):
        m = _EXPR_TOKEN.match(text, pos)
        if not m:
            raise Unsupported("invalid expression '%s'", text)
        tok = m.group()
        pos = m.end()
        low = tok.lower()
        if tok.isspace():
            continue
        if low in {"and", "or", "not"}:
            out.append(low)
        elif low in {"true", "false"}:
            out.append(low.capitalize())
        elif tok == "=":
            out.append("==")
        elif tok == "<>":
            out.append("!=")
        elif tok[0].isalpha() or tok[0] == "_":
            if tok in sensor_vars:
                out.append(sensor_vars[tok])
            elif ob.game.properties.get(tok):
                out.append("ob[%r]" % tok)
            else:
                raise Unsupported("unknown name '%s' in the expression", tok)
        else:
            out.append(tok)
    if not out:
        raise Unsupported("empty expression")
    return "bool(%s)" % " ".join(out)


# ---------------------------------------------------------------------------
# Actuators: retornam (linhas, continuo). Continuo roda todo frame com o
# controller positivo; os demais so no pulso positivo.

# Categoria do Property actuator em Weather Effects -> propriedade RNA do efeito.
_WEATHER_EFFECT_PROPS = {
    'RAIN': "weather_effect",
    'CLOUDS': "cloud_effect",
    'LENS_FLARE': "lens_flare_effect",
    'MIST': "mist_effect",
    'SPLASH': "splash_effect",
    'AURA': "aura_effect",
    'LIGHTNING': "lightning_effect",
    'EARTHQUAKE': "earthquake_effect",
    'VOLUMETRIC_FOG': "vfog_effect",
    'VOLUMETRIC_CLOUDS': "vcloud_effect",
}

# Efeitos liga/desliga (os demais sao Float); nome = setWeather() de KX_WorldInfo.
_WEATHER_BOOLS = {"rain", "ripples", "droplets", "clouds", "lens_flare", "mist",
                  "splash", "aura", "lightning", "earthquake", "use_sky_layers",
                  "vfog", "vfog_use_lamps", "vfog_use_shafts", "vfog_use_sun_shafts", "vfog_volumes_only",
                  "vfog_use_wind", "vfog_use_time_of_day", "vfog_use_layer", "vfog_use_reach_clouds",
                  "use_volumetric_clouds", "vcloud_shadow_enable"}


def _weather_code(act):
    """Weather Effects: a engine so faz Assign, igual aqui via world.setWeather()."""
    ident = getattr(act, _WEATHER_EFFECT_PROPS[act.weather_category])
    name = ident[len("WEATHER_"):].lower()
    if name in _WEATHER_BOOLS:
        value = _act_arg(name.replace("_", " ").title(), act.runtime_bool_value)
    else:
        value = _act_arg(name.replace("_", " ").title(), round(act.runtime_value[0], 6))
    return ["scene.world.setWeather(%r, %s)" % (name, value)]


def _world_literal(name, text, label):
    """Valor do actuator convertido para o tipo da World Property."""
    world = bpy.context.scene.world
    prop = world.properties.get(name) if world else None
    ptype = prop.type if prop else None
    if ptype == 'STRING':
        # O actuator avalia o valor como expressao: "abc" (com aspas) grava abc e um inteiro grava o texto dele.
        try:
            value = ast.literal_eval(text.strip())
        except (ValueError, SyntaxError):
            value = None
        if isinstance(value, str) or (isinstance(value, int) and not isinstance(value, bool)):
            return _arg(label, str(value))
        raise Unsupported("value '%s' of text World Property %s (use quotes)", (text, name))
    if ptype == 'BOOL':
        return _arg(label, text.strip().lower() in {"true", "1"})
    try:
        value = ast.literal_eval(text.strip())
    except (ValueError, SyntaxError):
        raise Unsupported("value '%s' of World Property %s", (text, name))
    if not isinstance(value, (bool, int, float, str)):
        raise Unsupported("value '%s' of World Property %s", (text, name))
    if ptype == 'INT' and isinstance(value, float):
        value = int(value)
    return _arg(label, value)


def _world_property_code(act):
    p = act.property
    pa = _act_arg("Property", p)
    m = act.mode
    w = "scene.world[%s]" % pa
    if m == 'ASSIGN':
        return ["%s = %s" % (w, _world_literal(p, act.value, _ACT_LABEL[0] + " Value"))]
    if m == 'ADD':
        return ["%s = %s + %s" % (w, w, _world_literal(p, act.value, _ACT_LABEL[0] + " Value"))]
    if m == 'TOGGLE':
        world = bpy.context.scene.world
        prop = world.properties.get(p) if world else None
        if prop and prop.type == 'BOOL':
            return ["%s = not %s" % (w, w)]
        return ["%s = 0 if %s else 1" % (w, w)]
    raise Unsupported("World Property actuator, mode %s", m)


# Helpers do componente que agem sobre o objeto passado em own= (atuador de outro objeto).
# Estado (self._ticks) e chaves por 'dono/atuador'; o resto de self.* continua sendo brick.
_OWN_CALLS = (r"self\._(follow|mouse_look|cst\w*|steer|track_parent|track_tgt|snd_play|snd_stop|ramp|servo|char_move|vibrate|"
              r"filter2d|arm_con|action|rt_set|wait|video)\(|self\._ticks\.pop\(")


def _actuator_code(ob, act):
    t = act.type
    if t == 'MOTION':
        if act.mode == 'OBJECT_SERVO':
            return _servo_code(act)
        if act.mode == 'OBJECT_CHARACTER':
            return _character_code(act)
        if act.mode not in {'OBJECT_NORMAL', 'OBJECT_NORMAL_SET'}:
            raise Unsupported("Motion actuator, mode %s", act.mode)
        lines = []
        vr = []
        off = []
        # Loc e Rot sao por tic de 60 Hz: a engine escala por 60 * deltaTime (KX_ObjectActuator).
        step = "(60.0 * logic.deltaTime())"
        if act.mode == 'OBJECT_NORMAL_SET':
            # Set Position: Loc e a posicao de mundo.
            if _nonzero(act.offset_location):
                lines.append("ob.worldPosition = %s" % _act_arg("Loc", act.offset_location))
        elif act.use_vr_gaze and _nonzero(act.offset_location):
            # Roda todo frame (_ON = controller): acelera/freia pelo Damping, teleporte 1x por toque.
            if act.use_vr_teleport:
                vr.append("if self._rise(%r, %s):" % ("tp:" + act.name, _ON))
                vr.append("    self._vr_teleport(%s)" % _act_arg("Teleport Distance", act.offset_location[1]))
            else:
                vr.append("self._vr_walk(%r, %s, %s, %s)" % (act.name, _ON, _act_arg("Loc", act.offset_location),
                                                           _act_arg("Damping", act.damping)))
        elif _nonzero(act.offset_location):
            lines.append("ob.applyMovement(Vector(%s) * %s, %s)" % (_act_arg("Loc", act.offset_location), step,
                                                                    act.use_local_location))
        if _nonzero(act.offset_rotation):
            lines.append("ob.applyRotation(Vector(%s) * %s, %s)" % (_act_arg("Rot", act.offset_rotation), step,
                                                                    act.use_local_rotation))
        if _nonzero(act.force):
            lines.append("ob.applyForce(%s, %s)" % (_act_arg("Force", act.force), act.use_local_force))
        if _nonzero(act.torque):
            lines.append("ob.applyTorque(%s, %s)" % (_act_arg("Torque", act.torque), act.use_local_torque))
        if _nonzero(act.linear_velocity):
            local = act.use_local_linear_velocity
            vel = _act_arg("Linear Velocity", act.linear_velocity)
            if act.use_add_linear_velocity:
                lines.append("ob.setLinearVelocity(ob.getLinearVelocity(%s) + Vector(%s), %s)" %
                             (local, vel, local))
            elif act.damping > 0:
                # Damping: chega na velocidade em Damping frames (o pulso negativo recomeca a rampa).
                key = "lin:" + _ACT_LABEL[0]
                lines.append("ob.setLinearVelocity(self._ramp(%r, ob.getLinearVelocity(%s), %s, %s), %s)" %
                             (key, local, vel, _act_arg("Damping", act.damping), local))
                off.append("self._ticks.pop(%r, None)" % key)
            else:
                lines.append("ob.setLinearVelocity(%s, %s)" % (vel, local))
        if _nonzero(act.angular_velocity):
            local = act.use_local_angular_velocity
            vel = _act_arg("Angular Velocity", act.angular_velocity)
            if act.damping > 0:
                key = "ang:" + _ACT_LABEL[0]
                lines.append("ob.setAngularVelocity(self._ramp(%r, ob.getAngularVelocity(%s), %s, %s), %s)" %
                             (key, local, vel, _act_arg("Damping", act.damping), local))
                off.append("self._ticks.pop(%r, None)" % key)
            else:
                lines.append("ob.setAngularVelocity(%s, %s)" % (vel, local))
        if vr:
            _ACT_ALWAYS[0] = True
            return vr + (["if %s:" % _ON] + ["    " + line for line in lines] if lines else []), True
        return lines or ["pass"], True, off
    if t == 'PROPERTY':
        if act.actuator_mode == 'WEATHER_EFFECTS':
            return _weather_code(act), False
        if act.actuator_mode == 'RUNTIME_API':
            return _runtime_property_code(act), False
        world = act.actuator_mode == 'GLOBAL_PROPERTY' or (act.actuator_mode == 'NONE' and act.use_world_property)
        if act.mode == 'LEVEL' and act.actuator_mode in {'NONE', 'GLOBAL_PROPERTY'}:
            # Level: True enquanto o controller esta positivo, False no pulso negativo.
            target = "%s[%s]" % ("scene.world" if world else "ob", _act_arg("Property", act.property))
            return ["%s = True" % target], False, ["%s = False" % target]
        if world:
            return _world_property_code(act), False
        if act.actuator_mode != 'NONE':
            raise Unsupported("Property actuator, mode %s", act.actuator_mode)
        p = act.property
        m = act.mode
        pa = _act_arg("Property", p)
        if m == 'ASSIGN':
            return ["ob[%s] = %s" % (pa, _lit_arg(ob, p, act.value, _ACT_LABEL[0] + " Value", True))], False
        if m == 'ADD':
            return ["ob[%s] = ob.get(%s, 0) + %s" % (pa, pa, _lit_arg(ob, p, act.value,
                                                                    _ACT_LABEL[0] + " Value"))], False
        if m == 'TOGGLE':
            if _game_prop_type(ob, p) == 'BOOL':
                return ["ob[%s] = not ob.get(%s, False)" % (pa, pa)], False
            return ["ob[%s] = 0 if ob.get(%s, 0) else 1" % (pa, pa)], False
        if m == 'COPY':
            if act.object is None:
                raise Unsupported("Property Copy without an object")
            return ["ob[%s] = scene.objects[%r][%r]" % (pa, act.object.name, act.object_property)], False
        raise Unsupported("Property actuator, mode %s", m)
    if t == 'STATE':
        mask = sum(1 << i for i, on in enumerate(act.states) if on)
        op = {
            'SET': "ob.state = %d",
            'ADD': "ob.state |= %d",
            'REMOVE': "ob.state &= ~%d",
            'CHANGE': "ob.state ^= %d",
        }[act.operation]
        return [op % mask], False
    if t == 'MESSAGE':
        if act.body_type == 'PROPERTY':
            body = "str(ob.get(%r, ''))" % act.body_property
        else:
            body = _act_arg("Body", act.body_message)
        return ["logic.sendMessage(%s, %s, %s)" % (_act_arg("Subject", act.subject), body,
                                                   _act_arg("To", act.to_property))], False
    if t == 'EDIT_OBJECT':
        if act.mode == 'TRACKTO':
            # Track To roda todo frame com o controller positivo (como a engine).
            return _track_to_code(ob, act), True
        return _edit_object_code(act), False
    if t == 'SOUND':
        return _sound_code(act)
    if t == 'SCENE':
        return _scene_code(act), False
    if t == 'GAME':
        if act.mode == 'QUIT':
            return ["logic.endGame()"], False
        if act.mode == 'RESTART':
            return ["logic.restartGame()"], False
        if act.mode in {'START', 'LOAD'}:
            return ["logic.startGame(%s)" % _act_arg("File", act.filename)], False
        if act.mode in {'SAVECFG', 'LOADCFG'}:
            # globalDict em <pasta do jogo>/<Save Location>.<Extension>, como o actuator.
            call = "saveGlobalDict" if act.mode == 'SAVECFG' else "loadGlobalDict"
            # Campo vazio nao vai na chamada: a engine usa o padrao (<jogo>.save), como o actuator.
            return ["logic.%s(*((%s, %s) if %s else (%s,) if %s else ()))" % (
                call, _act_arg("Save Location", act.saveloc), _act_arg("Extension", act.extension_name),
                _act_arg("Extension", act.extension_name), _act_arg("Save Location", act.saveloc),
                _act_arg("Save Location", act.saveloc))], False
        if act.mode == 'SCREENSHOT':
            return ["render.makeScreenshot(%s)" % _act_arg("File", act.filename)], False
        raise Unsupported("Game actuator, mode %s", act.mode)
    if t == 'CAMERA':
        if act.object is None:
            raise Unsupported("Camera actuator without an object")
        axis, neg = {'POS_X': (0, False), 'POS_Y': (1, False),
                     'NEG_X': (0, True), 'NEG_Y': (1, True)}[act.axis]
        # A engine atualiza todo frame com o controller positivo.
        return ["self._follow(%s, %s, %s, %s, %s, %d, %s, own=ob)" %
                (_act_arg("Object", act.object.name), _act_arg("Height", act.height),
                 _act_arg("Min", act.min), _act_arg("Max", act.max),
                 _act_arg("Damping", act.damping), axis, neg)], True
    if t == 'VISIBILITY':
        return ["ob.setVisible(%s, %s)" % (_act_arg("Visible", act.use_visible), act.apply_to_children),
                "ob.setOcclusion(%s, %s)" % (_act_arg("Occlusion", act.use_occlusion),
                                             act.apply_to_children)], False
    if t == 'PARENT':
        if act.mode == 'REMOVEPARENT':
            return ["ob.removeParent()"], False
        if act.object is None:
            raise Unsupported("Parent actuator without an object")
        return ["_p = scene.objects.get(%s)" % _act_arg("Object", act.object.name),
                "if _p is not None:",
                "    ob.setParent(_p, %s, %s)" % (_act_arg("Compound", act.use_compound),
                                                  _act_arg("Ghost", act.use_ghost))], False
    if t == 'RANDOM':
        return _random_act_code(act), False
    if t == 'MOUSE':
        if act.mode == 'VISIBILITY':
            return ["logic.mouse.visible = %s" % _act_arg("Visible", act.visible)], False
        axes = {'OBJECT_AXIS_X': 0, 'OBJECT_AXIS_Y': 1, 'OBJECT_AXIS_Z': 2}
        cfg = []
        for c in "xy":
            C = c.upper()
            cfg.append("(%s, %s, %s, %s, %d, %s, %s, %s)" % (
                _act_arg("Use " + C, getattr(act, "use_axis_" + c)),
                _act_arg("Reset " + C, getattr(act, "reset_" + c)),
                _act_arg("Local " + C, getattr(act, "local_" + c)),
                _act_arg("Threshold " + C, getattr(act, "threshold_" + c)),
                axes[getattr(act, "object_axis_" + c)],
                _act_arg("Sensitivity " + C, getattr(act, "sensitivity_" + c)),
                _act_arg("Min " + C, getattr(act, "min_" + c)),
                _act_arg("Max " + C, getattr(act, "max_" + c))))
        # Continuo com o controller positivo; o pulso negativo refaz o salto inicial.
        return (["self._mouse_look(%r, (%s), own=ob)" % (_ACT_LABEL[0], ", ".join(cfg))], True,
                ["self._ticks.pop(%r, None)" % ("mlk:" + _ACT_LABEL[0])])
    if t == 'CONSTRAINT':
        return _constraint_code(ob, act)
    if t == 'STEERING':
        return _steering_code(ob, act)
    if t == 'ACTION':
        return _action_code(act)
    if t == 'ARMATURE':
        return _armature_code(act)
    if t == 'FILTER_2D':
        return _filter2d_code(act), False
    if t == 'WAIT':
        return _wait_code(act)
    if t == 'VIDEO':
        return _video_code(act)
    if t == 'VOICE':
        return _voice_code(act)
    if t == 'VIBRATION':
        return ["self._vibrate(%s, %s, %s, %s, %s)" % (
            _act_arg("Joystick", act.joy_index), act.mode == 'PLAY', _act_arg("Strength Left", act.joy_strength_left),
            _act_arg("Strength Right", act.joy_strength_right), _act_arg("Duration", act.joy_duration))], False
    raise Unsupported("unsupported actuator %s", t)


def _finishes(act):
    """Actuators cujo termino o conversor sabe reproduzir (sensor Actuator no modo Concluido)."""
    return act.type in {'WAIT', 'VIDEO'} or (act.type == 'VOICE' and act.mode in {'PLAY', 'RECORD'})


def _wait_code(act):
    # SCA_WaitActuator: conta o tempo de logica a partir do pulso positivo e termina.
    key = "wt:" + _ACT_LABEL[0]
    _ACT_ALWAYS[0] = True
    _ACT_STATE[0] = "%r in self._ticks" % key
    _ACT_DONE[0] = "self._ticks.pop(%r, False)" % ("done:" + key)
    return ["self._wait(%r, %s, %s, %s, %s)" % (key, _FIRE, _LIVE, _act_arg("Duration", act.duration),
                                                _act_arg("Restart", act.use_restart))], False


_VIDEO_MODES = {'PLAY': 0, 'PAUSE': 1, 'TOGGLE': 2, 'STOP': 3, 'RESTART': 4, 'SEEK': 5}


def _video_code(act):
    # KX_VideoActuator: comanda o componente anastacio_video; Play/Restart terminam no fim do video.
    key = "vid:" + _ACT_LABEL[0]
    _ACT_ALWAYS[0] = True
    _ACT_STATE[0] = "%r in self._ticks" % key
    _ACT_DONE[0] = "self._ticks.pop(%r, False)" % ("done:" + key)
    return ["self._video(%r, %s, %s, %s, %d, %s, %s, own=ob)" % (
        key, _FIRE, _LIVE, _act_arg("Object", act.object.name if act.object else ""), _VIDEO_MODES[act.mode],
        _act_arg("Seconds", act.seconds), _act_arg("Relative", act.use_relative))], False


_VOICE_MODES = {'RECORD': 0, 'PLAY': 1, 'LIVE': 2, 'STOP': 3, 'SAVE': 4}


def _voice_code(act):
    # KX_VoiceActuator: grava/toca/ao vivo pelo Range.audio; Play e Record terminam (Concluido).
    key = "voi:" + _ACT_LABEL[0]
    _ACT_ALWAYS[0] = True
    _ACT_STATE[0] = "%r in self._ticks" % key
    _ACT_DONE[0] = "self._ticks.pop(%r, False)" % ("done:" + key)
    A = _act_arg
    return ["self._voice(%r, %s, %s, %d, %s, %s, %s, %s, %s, %s)" % (
        key, _ON, _LIVE, _VOICE_MODES[act.mode], A("Recording", act.slot), A("Effect", act.effect),
        A("Amount", act.amount), A("Volume", act.volume), A("Max Seconds", act.max_seconds),
        A("Area Reverb", act.use_reverb))], False


def _runtime_property_code(act):
    # Property actuator com Runtime API (SCA_PropertyActuator): so Assign e Add.
    rp = act.runtime_property
    if rp not in _RUNTIME_PROPS:
        raise Unsupported("Property actuator, unsupported runtime option %s", rp)
    if act.mode not in {'ASSIGN', 'ADD'}:
        raise Unsupported("Property actuator, unsupported runtime option %s", act.mode)
    if rp == 'VISIBLE':
        if act.mode == 'ADD':
            raise Unsupported("Property actuator: Add does not apply to Visible")
        value = _act_arg("Value", act.runtime_bool_value)
    elif rp == 'MASS':
        value = _act_arg("Value", act.runtime_value[0])
    else:
        value = _act_arg("Value", tuple(act.runtime_value))
    tgt = "ob" if act.object is None else "scene.objects.get(%r)" % act.object.name
    return ["self._rt_set(%s, %r, %s, %s)" % (tgt, rp, act.mode == 'ADD', value)]


def _servo_code(act):
    # Servo Control: PID sobre a velocidade (linear ou angular), com limite de forca por eixo.
    A = _act_arg
    ang = act.servo_mode == 'SERVO_ANGULAR'
    key = "srv:" + _ACT_LABEL[0]
    call = "self._servo(%r, %s, (%s, %s, %s), %s, %s, %r, %s, %s, %s, own=ob)" % (
        key, A("Angular Velocity", act.angular_velocity) if ang else A("Linear Velocity", act.linear_velocity),
        A("Proportional", act.proportional_coefficient), A("Integral", act.integral_coefficient),
        A("Derivate", act.derivate_coefficient), ang,
        act.use_local_angular_velocity if ang else act.use_local_linear_velocity,
        (act.use_servo_limit_x, act.use_servo_limit_y, act.use_servo_limit_z),
        A("Force Max", (act.force_max_x, act.force_max_y, act.force_max_z)),
        A("Force Min", (act.force_min_x, act.force_min_y, act.force_min_z)),
        A("Reference", act.reference_object.name if act.reference_object else ""))
    return [call], True, ["self._ticks.pop(%r, None)" % key]


def _character_code(act):
    # Character Motion: direcao de andar do personagem; o pulso negativo para (roda todo frame).
    A = _act_arg
    substeps = max(bpy.context.scene.game_settings.physics_step_sub, 1)
    _ACT_ALWAYS[0] = True
    # VR Gaze: Loc segue o olhar da camera ativa no chao (vr_gaze_offset), no lugar do eixo local.
    return ["self._char_move(%r, %s, %s, %s, %s, %s, %s, %s, %d%s, own=ob)" % (
        "chr:" + _ACT_LABEL[0], _ON, A("Loc", act.offset_location), act.use_local_location,
        act.use_add_character_location, A("Rot", act.offset_rotation), act.use_local_rotation,
        A("Jump", act.use_character_jump), substeps,
        (", gaze=True" if act.use_vr_gaze else "") +
        (", posture=%r" % act.character_posture if act.character_posture != 'NONE' else "") +
        (", run=True" if act.use_character_run else ""))], True


_ACTION_MODES = {'PLAY': 0, 'PINGPONG': 1, 'FLIPPER': 2, 'LOOPSTOP': 3, 'LOOPEND': 4, 'PROPERTY': 6}


def _action_code(act):
    # Mesmo fluxo de BL_ActionActuator::Update, por cima de playAction/stopAction (roda todo frame).
    if act.action is None:
        raise Unsupported("Action actuator without an action")
    if act.play_mode not in _ACTION_MODES:
        raise Unsupported("Action actuator, mode %s", act.play_mode)
    A = _act_arg
    name = act.action.name
    if act.action.library is not None:
        name += " [%s]" % act.action.library.name
    key = _ACT_LABEL[0]
    ipo = (1 if act.use_force else 0) | (2 if act.use_local else 0) | (4 if act.use_additive else 0)
    _ACT_ALWAYS[0] = True
    _ACT_STATE[0] = "self._action_on(%r)" % key
    # Child: cada filho toca a propria acao (self._child_actions, montado no start) nos mesmos quadros.
    return ["self._action(%r, %s, %s, %s, %s, %s, %d, %d, %s, %s, %s, %s, %d, %s, %s, %s%s, own=ob)" % (
        key, _FIRE, _ON, A("Action", name), A("Start", act.frame_start), A("End", act.frame_end),
        _ACTION_MODES[act.play_mode], act.blend_mode == 'ADD', A("Blendin", act.frame_blend_in),
        A("Priority", act.priority), A("Layer", act.layer), A("Layer Weight", act.layer_weight), ipo,
        act.use_continue_last_frame, A("Property", act.property), A("Frame Property", act.frame_property),
        ", child=True" if act.use_children else "")], False


def _armature_code(act):
    # BL_ArmatureActuator: Run atualiza a pose todo frame; os demais mexem na constraint do bone.
    A = _act_arg
    m = act.mode
    if m == 'RUN':
        return ["ob.update()"], True
    lines = ["_c = self._arm_con(ob, %s, %s)" % (A("Bone", act.bone), A("Constraint", act.constraint)),
             "if _c is not None:"]
    if m in {'ENABLE', 'DISABLE'}:
        lines.append("    _c.active = %s" % (m == 'ENABLE'))
    elif m == 'SETTARGET':
        for attr, tgt in (("target", act.target), ("subtarget", act.secondary_target)):
            lines.append("    _c.%s = %s" % (attr, "scene.objects.get(%r)" % tgt.name if tgt else "None"))
    elif m == 'SETWEIGHT':
        lines.append("    _c.ik_weight = %s" % A("Weight", act.weight))
    elif m == 'SETINFLUENCE':
        lines.append("    _c.enforce = %s" % A("Influence", act.influence))
    else:
        raise Unsupported("Armature actuator, mode %s", m)
    return lines, False


_FILTER_BUILTIN = {'FXAA', 'BLOOM', 'TONEMAP', 'SSAO', 'LIGHTSCATTER', 'SSR'}


def _filter2d_code(act):
    # SCA_2DFilterActuator: so age no pulso positivo.
    A = _act_arg
    m = act.mode
    fm = "scene.filterManager"
    if m == 'MOTIONBLUR':
        if act.use_motion_blur:
            return ["render.enableMotionBlur(%s)" % A("Factor", act.motion_blur_factor)]
        return ["render.disableMotionBlur()"]
    if m in _FILTER_BUILTIN:
        return ["%s.setBuiltinFilterEnabled(logic.RAS_2DFILTER_%s, True)" % (fm, m)]
    index = A("Pass", act.filter_pass)
    if m in {'ENABLE', 'DISABLE'}:
        return ["_f = %s.getFilter(%s)" % (fm, index),
                "if _f is not None:",
                "    _f.enabled = %s" % (m == 'ENABLE')]
    if m == 'REMOVE':
        return ["%s.removeFilter(%s)" % (fm, index)]
    text = ""
    if m == 'CUSTOMFILTER':
        if act.glsl_shader is None:
            raise Unsupported("custom 2D Filter without a shader")
        text = act.glsl_shader.as_string()
    # O dono entra como owner: as game properties dele alimentam os uniforms de mesmo nome.
    return ["if %s.getFilter(%s) is None:" % (fm, index),
            "    %s.addFilter(%s, logic.RAS_2DFILTER_%s, %r, ob, %s)" % (fm, index, m, text, act.use_mipmap)]


def _constraint_code(ob, act):
    # KX_ConstraintActuator: continuo ate falhar (raio sem acerto) ou esgotar Time frames.
    A = _act_arg
    m = act.mode
    if m == 'LOC':
        if act.limit == 'NONE':
            raise Unsupported("Location constraint without an axis")
        call = "self._cst_loc(%d, %s, %s, %s, own=ob)" % ({'LOCX': 0, 'LOCY': 1, 'LOCZ': 2}[act.limit],
                                                A("Min", act.limit_min), A("Max", act.limit_max),
                                                A("Damping", act.damping))
    elif m == 'ORI':
        if act.direction_axis_pos == 'NONE':
            raise Unsupported("Orientation constraint without an axis")
        if not _nonzero(act.rotation_max):
            raise Unsupported("Orientation constraint without a reference direction")
        call = "self._cst_ori(%d, %s, %s, %s, %s, own=ob)" % (_DIR_AXES[act.direction_axis_pos][0],
                                                    A("Reference", act.rotation_max),
                                                    A("Min Angle", act.angle_min), A("Max Angle", act.angle_max),
                                                    A("Damping", act.damping))
    elif m in {'DIST', 'FH'}:
        mode = act.direction if m == 'DIST' else act.direction_axis
        if mode == 'NONE':
            raise Unsupported("%s constraint without an axis", m.lower())
        axis, neg = _DIR_AXES[mode]
        mat = act.use_material_detect
        prop = A("Material", act.material) if mat else A("Property", act.property)
        dyn = ob.game.physics_type in _DYNAMIC
        if m == 'DIST':
            call = "self._cst_dist(%d, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, own=ob)" % (
                axis, neg, A("Local", act.use_local), A("Normal", act.use_normal),
                A("Force Distance", act.use_force_distance), A("Persistent", act.use_persistent),
                mat, prop, A("Distance", act.distance), A("Range", act.range), A("Damping", act.damping),
                A("Rot Damping", act.damping_rotation), dyn)
        else:
            if not dyn:
                raise Unsupported("Force Field constraint on a non-dynamic object")
            call = "self._cst_fh(%d, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %r, own=ob)" % (
                axis, neg, A("Height", act.fh_height), A("Force", act.fh_force), A("Fh Damping", act.fh_damping),
                A("Rot Fh Damping", act.rotation_max[1]), A("Normal", act.use_fh_normal),
                A("Rot Fh", act.use_fh_paralel_axis), A("Persistent", act.use_persistent), mat, prop,
                ob.game.radius)
    else:
        raise Unsupported("unsupported constraint %s", m)
    key = "cst:" + _ACT_LABEL[0]
    _ACT_STATE[0] = "%r in self._ticks" % key
    return (["self._cst(%r, %s, %s, lambda: %s)" % (key, _FIRE, A("Time", act.time), call)], True,
            ["self._ticks.pop(%r, None)" % key])


def _steering_code(ob, act):
    # KX_SteeringActuator sem simulacao de obstaculos (nao exposta em Python).
    A = _act_arg
    if act.target is None:
        raise Unsupported("Steering actuator without a target")
    if act.normal_up:
        raise Unsupported("Steering with Normal Up is not supported")
    if ob.game.use_obstacle_create and any(sc.game_settings.obstacle_simulation != 'NONE'
                                           for sc in ob.users_scene):
        raise Unsupported("Steering with obstacle simulation is not supported")
    mode = ['SEEK', 'FLEE', 'PATHFOLLOWING'].index(act.mode)
    navmesh = act.navmesh.name if act.navmesh and act.navmesh.game.physics_type == 'NAVMESH' else None
    if mode == 2 and navmesh is None:
        raise Unsupported("Steering Path Following without a navmesh")
    facing = ['X', 'Y', 'Z', 'NEG_X', 'NEG_Y', 'NEG_Z'].index(act.facing_axis) + 1 if act.facing else 0
    plm = ""
    if facing and ob.parent is not None:
        # m_parentlocalmat: orientacao local do pai quando a cena e convertida (BKE_object_rot_to_mat3,
        # sem delta), e nao a do instante em que o actuator liga.
        par = ob.parent
        if par.rotation_mode == 'QUATERNION':
            rot = par.rotation_quaternion.normalized().to_matrix()
        elif par.rotation_mode == 'AXIS_ANGLE':
            from mathutils import Quaternion
            rot = Quaternion(par.rotation_axis_angle[1:], par.rotation_axis_angle[0]).to_matrix()
        else:
            rot = par.rotation_euler.to_matrix()
        plm = ", plm=%r" % (tuple(tuple(round(x, 6) for x in row) for row in rot),)
    key = "str:" + _ACT_LABEL[0]
    _ACT_STATE[0] = "%r in self._ticks" % key
    call = ("self._steer(%r, %s, %d, %s, %s, %s, %s, %s, %s, %d, %s, %s, %s, own=ob" + plm + ")") % (
        key, _FIRE, mode, A("Target", act.target.name), A("Navmesh", navmesh) if navmesh else None,
        A("Distance", act.distance), A("Velocity", act.velocity), A("Update Period", act.update_period),
        A("Self Terminated", act.self_terminated), facing, ob.game.physics_type in _DYNAMIC,
        A("Lock Z Velocity", act.lock_z_velocity), A("Visualize", act.show_visualization))
    # Pulso negativo: esquece tambem o estado guardado depois do auto termino (m_isActive = false).
    return [call], True, ["self._ticks.pop(%r, None)" % key, "self._ticks.pop(%r, None)" % (key + ":idle")]


def _random_act_code(act):
    # Mesmas distribuicoes de SCA_RandomActuator, com o gerador do Python (sequencia diferente).
    if not act.property:
        raise Unsupported("Random actuator without a property")
    d = act.distribution
    A = _act_arg
    gen = "self._rng(%r, %s)" % (act.name, A("Seed", act.seed))
    if d == 'BOOL_CONSTANT':
        val = A("Value", act.use_always_true)
    elif d == 'BOOL_UNIFORM':
        val = "%s.random() < 0.5" % gen
    elif d == 'BOOL_BERNOUILLI':
        val = "%s.random() < %s" % (gen, A("Chance", act.chance))
    elif d == 'INT_CONSTANT':
        val = A("Value", act.int_value)
    elif d == 'INT_UNIFORM':
        val = "%s.randint(%s, %s)" % (gen, A("Min", act.int_min), A("Max", act.int_max))
    elif d == 'INT_POISSON':
        val = "self._poisson(%s, %s)" % (gen, A("Mean", act.int_mean))
    elif d == 'FLOAT_CONSTANT':
        val = A("Value", act.float_value)
    elif d == 'FLOAT_UNIFORM':
        val = "%s.uniform(%s, %s)" % (gen, A("Min", act.float_min), A("Max", act.float_max))
    elif d == 'FLOAT_NORMAL':
        # Seed 0 devolve a media, como na engine.
        mean = A("Mean", act.float_mean)
        val = "(%s.gauss(%s, %s) if %s else %s)" % (gen, mean, A("Deviation", act.standard_derivation),
                                                   A("Seed", act.seed), mean)
    elif d == 'FLOAT_NEGATIVE_EXPONENTIAL':
        val = "%s * -math.log(1.0 - %s.random())" % (A("Half Life", act.half_life_time), gen)
    else:
        raise Unsupported("Random actuator, distribution %s", d)
    return ["ob[%s] = %s" % (A("Property", act.property), val)]


_DYNAMICS = {
    'RESTOREDYN': "ob.restoreDynamics()",
    'SUSPENDDYN': "ob.suspendDynamics()",
    'ENABLERIGIDBODY': "ob.enableRigidBody()",
    'DISABLERIGIDBODY': "ob.disableRigidBody()",
    'RESTOREPHY': "ob.restorePhysics()",
    'SUSPENDPHY': "ob.suspendPhysics()",
}


def _edit_object_code(act):
    m = act.mode
    if m == 'ADDOBJECT':
        from_prop = act.use_object_from_property and bool(act.object_property)
        if act.object is None and not from_prop:
            raise Unsupported("Add Object without a fixed object")
        vel = []
        if _nonzero(act.linear_velocity):
            # A engine aplica o campo Linear Velocity como forca (KX_AddObjectActuator::InstantAddObject).
            vel.append("new.applyForce(%s, %s)" % (_act_arg("Linear Velocity", act.linear_velocity),
                                                   act.use_local_linear_velocity))
        if _nonzero(act.angular_velocity):
            vel.append("new.setAngularVelocity(%s, %s)" % (_act_arg("Angular Velocity", act.angular_velocity),
                                                           act.use_local_angular_velocity))
        if not from_prop:
            if any(layer and shown for sc in act.object.users_scene
                   for layer, shown in zip(act.object.layers, sc.layers)):
                # O actuator copia tambem um objeto de camada ativa; scene.addObject so aceita camada inativa.
                raise Unsupported("Add Object of '%s', which is on an active layer (move it to an inactive layer)"
, act.object.name)
            return ["new = scene.addObject(%s, ob, %s)" % (_act_arg("Object", act.object.name),
                                                           _act_arg("Time", act.time))] + vel
        # From Property (KX_AddObjectActuator::ResolveOriginalObject): o nome vem de uma propriedade do
        # objeto ou do World, lida a cada disparo; vazio ou sem objeto inativo com esse nome nao adiciona.
        pa = _act_arg("Object Property", act.object_property)
        add = "new = scene.addObject(_n, ob, %s)" % _act_arg("Time", act.time)
        if act.use_global_object_property:
            lines = ["try:", "    _n = str(scene.world[%s])" % pa, "except KeyError:", "    _n = ''"]
        else:
            lines = ["_n = str(ob.get(%s, ''))" % pa]
        lines += ["new = None",
                  "if _n:",
                  "    try:",
                  "        " + add,
                  "    except ValueError:",
                  "        try:",
                  "            # Load Mode On Demand: converte o objeto na hora, como o actuator.",
                  "            scene.convertObject(_n)",
                  "            " + add,
                  "        except ValueError:",
                  "            print(\"Add Object: nenhum objeto inativo chamado '%s'\" % _n)"]
        if vel:
            lines += ["if new is not None:"] + ["    " + line for line in vel]
        return lines
    if m == 'ENDOBJECT':
        return ["ob.endObject()"]
    if m == 'REPLACEMESH':
        if act.mesh is None:
            raise Unsupported("Replace Mesh without a mesh")
        return ["ob.replaceMesh(%s, %s, %s)" % (_act_arg("Mesh", act.mesh.name), act.use_replace_display_mesh,
                                               act.use_replace_physics_mesh)]
    if m == 'DYNAMICS':
        op = act.dynamic_operation
        if op == 'SETMASS':
            return ["ob.mass = %s" % _act_arg("Mass", act.mass)]
        return [_DYNAMICS[op]]
    if m == 'CHANGECOLOR':
        col = _act_arg("Color", tuple(act.change_col))
        if act.use_lerp_col:
            return ["ob.color = [a + (b - a) * %s for a, b in zip(ob.color, %s)]" % (_act_arg("Lerp", act.lerp_col), col)]
        return ["ob.color = %s" % col]
    if m == 'LIGHTNINGSTRIKE':
        # O dono precisa ser um Empty com Lightning ligado (senão TypeError, como o actuator recusa).
        return ["ob.strikeLightning(%s)" % (not act.use_lightning_flash_only)]
    raise Unsupported("Edit Object actuator, mode %s", m)


def _scene_code(act):
    m = act.mode
    name = act.scene.name if act.scene else None
    if m == 'RESTART':
        return ["scene.restart()"]
    if m == 'CAMERA':
        if act.camera is None:
            raise Unsupported("Scene actuator (Set Camera) without a camera")
        return ["scene.active_camera = scene.objects[%r]" % act.camera.name]
    if name is None:
        raise Unsupported("Scene actuator (%s) without a scene", m)
    name = _act_arg("Scene", name)
    if getattr(act, "use_preload", False) and m in {'SET', 'ADDFRONT', 'ADDBACK'}:
        # awake() roda antes do start(): le o arg direto de args (self._a ainda nao existe).
        arg_name, arg_src = _ARGS[int(name[len("self._a["):-1])][:2]
        call = "logic.preloadScene(args.get(%r, %s))" % (arg_name, arg_src)
        if call not in _PRELOAD:
            _PRELOAD.append(call)
    if m == 'SET':
        transition = getattr(act, "transition", 'NONE')
        if transition == 'CUSTOM':
            text = act.transition_text
            transition = text.name if text else 'NONE'
            builtin = act.bl_rna.properties['transition'].enum_items.keys()
            if text and text.name in builtin:
                raise Unsupported("custom scene transition: rename the text %r, it is the name of a built-in effect", text.name)
        if transition != 'NONE':
            return ["logic.transitionScene(%s, effect=%r, duration=%r, color=%r)" % (
                name, transition, round(act.transition_duration, 6),
                tuple(round(c, 6) for c in act.transition_color))]
        return ["scene.replace(%s)" % name]
    if m in {'ADDFRONT', 'ADDBACK'}:
        return ["logic.addScene(%s, %d)" % (name, m == 'ADDFRONT')]
    call = {'REMOVE': "end()", 'SUSPEND': "suspend()", 'RESUME': "resume()"}[m]
    if m == 'REMOVE' and getattr(act, "use_keep", False):
        call = "end(keep=True)"
    return ["for sc in logic.getSceneList():",
            "    if sc.name == %s:" % name,
            "        sc.%s" % call]


_TRACK_AXES = {
    'TRACKAXISX': (0, ""), 'TRACKAXISY': (1, ""), 'TRACKAXISZ': (2, ""),
    'TRACKAXISNEGX': (0, "-"), 'TRACKAXISNEGY': (1, "-"), 'TRACKAXISNEGZ': (2, "-"),
}


def _track_to_code(ob, act):
    # From Property so vale com o nome da propriedade preenchido (BL_ConvertActuators: SetObjectProperty
    # com nome vazio deixa m_objectProperty vazio e a engine segue o objeto fixo).
    from_prop = getattr(act, "use_object_from_property", False) and bool(act.object_property)
    if act.object is None and not from_prop:
        raise Unsupported("Track To without a fixed object")
    if from_prop:
        # KX_TrackToActuator::Update: a cada frame positivo le o nome numa propriedade do objeto ou do
        # World; o objeto fixo so e o alvo inicial e nao volta depois (ver _track_tgt).
        target = "tgt = self._track_tgt(%r, %s, %s, %r, own=ob)" % (
            "trk:" + _ACT_LABEL[0], _act_arg("Object Property", act.object_property),
            act.use_global_object_property, act.object.name if act.object is not None else None)
    else:
        target = "tgt = scene.objects.get(%s)" % _act_arg("Object", act.object.name)
    axis, sign = _TRACK_AXES[act.track_axis]
    up = {'UPAXISX': 0, 'UPAXISY': 1, 'UPAXISZ': 2}[act.up_axis]
    if axis == up:
        raise Unsupported("Track To with the same track and up axis")
    if ob.parent is not None and ob.parent_type in {'VERTEX', 'VERTEX_3'}:
        # A engine ignora o pai de vertice e grava a orientacao de mundo como local.
        raise Unsupported("Track To with a vertex parent (the engine stores world orientation as local)")
    # Conta do KX_TrackToActuator portada inteira (_track_parent), com ou sem pai: com pai a engine corrige
    # pela orientacao inicial dele (m_parentlocalmat); com Time > 0 interpola os angulos de euler
    # (matrix3x3_interpol); e o up sai sempre do Z do mundo. alignAxisToVect nao reproduz nada disso (mistura
    # vetores e usa o X antigo do objeto como pivo: 3D ou Time > 0 davam orientacao diferente dos bricks).
    plm = ""
    if ob.parent is not None:
        # m_parentlocalmat: orientacao local do pai quando a cena e convertida (BKE_object_rot_to_mat3, sem
        # delta), como no Steering. Lida no start() ela ja viria girada se o pai se mexe no 1o frame.
        par = ob.parent
        rmode = getattr(par, "rotation_mode", None)  # None: sem dados de rotacao, fica a leitura do start()
        if rmode == 'QUATERNION':
            rot = par.rotation_quaternion.normalized().to_matrix()
        elif rmode == 'AXIS_ANGLE':
            from mathutils import Quaternion
            rot = Quaternion(par.rotation_axis_angle[1:], par.rotation_axis_angle[0]).to_matrix()
        elif rmode is not None:
            rot = par.rotation_euler.to_matrix()
        if rmode is not None:
            plm = ", %r" % (tuple(tuple(round(x, 6) for x in row) for row in rot),)
    return [target,
            "if tgt is not None:",
            "    self._track_parent(tgt, %d, %d, %s, %s%s, own=ob)" % (axis + (3 if sign else 0), up,
                                                                     _act_arg("Time", act.time),
                                                                     act.use_3d_tracking, plm)]


_PRELOAD = []  # cenas de actuators Scene com Preload (viram logic.preloadScene no start)
_SND3D = [False]  # algum Sound 3D no objeto convertido (gera self._snd_update() no fim dos actuators)


def _sound_code(act):
    # Mesmo fluxo de KX_SoundActuator: o pulso positivo toca se nao estiver tocando; o negativo para
    # (modos *STOP) ou deixa a volta atual terminar (LOOPEND); depois de um pulso negativo o proximo positivo
    # recomeca o som mesmo que a volta anterior ainda esteja tocando (flag m_isplaying da engine).
    if act.mode not in {'PLAYSTOP', 'PLAYEND', 'LOOPSTOP', 'LOOPEND', 'LOOPBIDIRECTIONAL',
                        'LOOPBIDIRECTIONALSTOP'}:
        raise Unsupported("Sound actuator, mode %s", act.mode)
    if act.sound is None:
        raise Unsupported("Sound actuator without a sound")
    if act.sound.packed_file is not None:
        raise Unsupported("packed sound is not supported")
    key = _ACT_LABEL[0]
    d3 = "None"
    if act.use_sound_3d:
        _SND3D[0] = True
        d3 = repr((act.gain_3d_min, act.gain_3d_max, act.distance_3d_reference, act.distance_3d_max,
                   act.rolloff_factor_3d, act.cone_inner_angle_3d, act.cone_outer_angle_3d,
                   act.cone_outer_gain_3d))
    on = ["self._snd_play(%r, %r, %s, %s, %s, %s, %s, own=ob)" % (
        key, act.sound.filepath, _act_arg("Volume", act.volume), _act_arg("Pitch", act.pitch),
        act.mode.startswith('LOOP'), act.mode.startswith('LOOPBIDIRECTIONAL'), d3)]
    off = []
    if act.mode != 'PLAYEND':
        # *END deixa a volta atual terminar; *STOP corta na hora.
        off = ["self._snd_stop(%r, %r)" % (key, 'end' if act.mode in {'LOOPEND', 'LOOPBIDIRECTIONAL'} else 'stop')]
    else:
        off = ["self._snd_stop(%r, 'none')" % key]
    return on, False, off


# ---------------------------------------------------------------------------

_HEADER = '''\
# Gerado por "Logic Bricks -> Python Component" a partir do objeto %(obname)r.
# Cada bloco corresponde a um controller; o comentario traz o nome original.

from Range import logic, events, types, render
from mathutils import Matrix, Vector
from collections import OrderedDict
import math
import random


class %(classname)s(%(base)s):
    args = OrderedDict([
%(args)s    ])

%(awake)s    def start(self, args):
%(args_start)s        self._prev = {}
        self._dbg = {}
        self._ticks = {}
        self._hits = []
        self._act_on = {}
        self._act_done = {}
%(start_extra)s%(first_update)s%(extra)s
    def _rise(self, key, value):
        """Pulso positivo: True so no frame em que value passa a True."""
        prev = self._prev.get(key, False)
        self._prev[key] = value
        return value and not prev

    def _fall(self, key, value):
        """Pulso negativo: True so no frame em que value volta a False."""
        key = "fall:" + key
        prev = self._prev.get(key, False)
        self._prev[key] = value
        return prev and not value

    def _changed(self, key, value):
        key = "chg:" + key
        changed = key in self._prev and self._prev[key] != value
        self._prev[key] = value
        return changed

    def _on_hit(self, other, *_args):
        # O Collision sensor ignora objetos de fisica Sensor (KX_CollisionSensor::NewHandleCollision, isActor()).
        if other.name not in self._sensor_objs:
            self._hits.append(other)

    def _take(self, o):
        """Colisoes de outro objeto desde a ultima leitura (registra o callback na primeira vez)."""
        if o is None:
            return []
        reg = self.__dict__.setdefault("_fhits", {})
        for dead in [k for k in reg if k.invalid]:
            del reg[dead]
        if o not in reg:
            lst = reg[o] = []
            o.collisionCallbacks.append(lambda other, *_a: other.name not in self._sensor_objs and lst.append(other))
        hits, reg[o][:] = list(reg[o]), []
        return hits

    def _near(self, ob, key, prop, dist, reset):
        """Near sensor com histerese: depois de detectar, so solta alem de reset."""
        key = "near:" + key
        limit = reset if self._prev.get(key) else dist
        found = any(o is not ob and self._actor(o) and (not prop or prop in o)
                    and ob.getDistanceTo(o) <= limit + self._actors[o.name] for o in ob.scene.objects)
        self._prev[key] = found
        return found

    def _actor(self, o):
        """Near/Radar so enxergam objetos Actor com fisica (a lista vem do carregamento: nomes com Actor ligado)."""
        return o.name in self._actors and o.getPhysicsId() != 0

    def _radar(self, ob, axis, prop, dist, half_angle):
        for o in ob.scene.objects:
            if o is ob or not self._actor(o) or (prop and prop not in o):
                continue
            d, vec, _local = ob.getVectTo(o)
            if 0 < d <= dist and axis.angle(vec) <= half_angle:
                return True
        return False

    def _mat_mark(self, name):
        """Propriedade privada nos objetos da cena que usam o material (Ray x-ray com material)."""
        key = "__lcmat_" + name
        for o in self.object.scene.objects:
            has = self._has_mat(o, name)
            if has and key not in o:
                o[key] = True
            elif not has and key in o:
                del o[key]
        return key

    def _has_mat(self, o, name):
        """Mesmo teste de RAS_Mesh::FindMaterialName (nome sem o prefixo MA)."""
        return o is not None and any(m.getMaterialName(i)[2:] == name
                                     for m in o.meshes for i in range(m.numMaterials))

    def _mouse_hit(self, prop, material=False, xray=False, mask=0xFFFF):
        """Objeto sob o cursor (KX_MouseFocusSensor): filtra por propriedade ou material; x-ray atravessa os outros."""
        cam = self.object.scene.active_camera
        if cam is None:
            return None
        x, y = logic.mouse.position
        if not material:
            return cam.getScreenRay(x, y, 10000.0, prop, xray, mask)
        hit = cam.getScreenRay(x, y, 10000.0, self._mat_mark(prop) if xray and prop else "", xray, mask)
        return hit if not prop or self._has_mat(hit, prop) else None

    def _delay(self, key, delay, duration, repeat, times, seconds=False):
        """Mesma contagem de SCA_DelaySensor (frames; com seconds o atraso conta deltaTime e a duracao, frames)."""
        key = "dly:" + key
        n, left = self._ticks.get(key, (0, times))
        if n < delay:
            n += logic.deltaTime() if seconds else 1
            on = False
        elif duration > 0 and n < delay + duration:
            n += 1
            on = True
        else:
            on = duration == 0
            if repeat or left > 1:
                n = 0
                if left > 1:
                    left -= 1
        self._ticks[key] = (n, left)
        return on

    def _random(self, key, seed, skip):
        """Random sensor: sorteia um bool quando a contagem de frames passa de skip (o 1o sorteio tambem
        espera, como SCA_RandomSensor) e mantem entre sorteios; skip pode ser fracionario (Delta Time)."""
        key = "rnd:" + key
        gen, n, value = self._ticks.get(key) or (random.Random(seed or None), 0, False)
        n += 1
        if n > skip:
            n = 0
            value = gen.random() < 0.5
        self._ticks[key] = (gen, n, value)
        return value

    def _moved(self, key, local, axis, sign, threshold, own=None):
        """Movement sensor: compara com a posicao do frame anterior (KX_MovementSensor)."""
        ob = own or self.object
        if local:
            pos = ob.localOrientation.inverted() * ob.localPosition
        else:
            pos = ob.worldPosition.copy()
        key = "mov:" + key
        prev = self._prev.get(key, pos)
        self._prev[key] = pos
        d = pos - prev
        if axis < 0:
            return any(abs(v) > threshold for v in d)
        return d[axis] * sign > threshold

    def _joy(self, index):
        """(eixos -1..1, botoes apertados) do joystick; sem joystick, tudo solto."""
        js = logic.joysticks[index] if 0 <= index < len(logic.joysticks) else None
        if js is None:
            return [0.0] * 6, []
        return list(js.axisValues) + [0.0] * 6, js.activeButtons

    def _rng(self, key, seed):
        key = "rng:" + key
        gen = self._ticks.get(key)
        if gen is None:
            gen = self._ticks[key] = random.Random(seed)
        return gen

    @staticmethod
    def _poisson(gen, mean):
        a = max(math.exp(-mean), 1e-38)
        b, n = gen.random(), 0
        while b >= a:
            b *= gen.random()
            n += 1
        return n

    def _mouse_look(self, key, axes, own=None):
        """Mouse actuator Look (KX_MouseActuator): gira o objeto e recentraliza o cursor."""
        from Range import render
        ob = own or self.object
        pos = list(logic.mouse.position)
        center = [0.5, 0.5]
        for i, size in enumerate((render.getWindowWidth(), render.getWindowHeight())):
            if size %% 2 == 0 and size > 1:
                center[i] = float((size - 1) // 2) / (size - 1)
        key = "mlk:" + key
        st = self._ticks.get(key)
        if st is None:
            # Primeiro frame: so posiciona o cursor (evita o salto inicial).
            old = [center[i] if axes[i][1] else pos[i] for i in range(2)]
            self._ticks[key] = {"old": old, "angle": [0.0, 0.0]}
            logic.mouse.position = tuple(old)
            return
        setpos = [0.0, 0.0]
        for i, (use, reset, local, thr, obaxis, sens, lo, hi) in enumerate(axes):
            if not use:
                setpos[i] = center[i]
                continue
            setpos[i] = center[i] if reset else pos[i]
            move = -(pos[i] - (center[i] if reset else st["old"][i]))
            if abs(move) > thr / 10.0:
                move *= sens
                ang = st["angle"][i]
                if lo != 0.0 and ang + move <= lo:
                    move = lo - ang
                if hi != 0.0 and ang + move >= hi:
                    move = hi - ang
                st["angle"][i] = ang + move
                rot = [0.0, 0.0, 0.0]
                rot[obaxis] = move
                ob.applyRotation(rot, local)
        if st["old"] != pos:
            logic.mouse.position = tuple(setpos)
        st["old"] = pos

    def _follow(self, target, height, dmin, dmax, damping, axis, neg, own=None):
        """Mesma conta de KX_CameraActuator: fica atras do alvo e olha para ele."""
        ob = own or self.object
        tgt = ob.scene.objects.get(target)
        if tgt is None:
            return
        pos = ob.worldPosition.copy()
        look = tgt.worldPosition
        pos.z = (15.0 * pos.z + look.z + height) / 16.0
        fp1 = tgt.worldOrientation.col[axis] * (-1.0 if neg else 1.0)
        fp2 = ob.worldOrientation.col[axis]
        inp = fp1.dot(fp2)
        fac = (inp - 1.0) * damping
        pos += fac * fp1
        if inp < 0.0:
            cross = fp1.x * fp2.y - fp1.y * fp2.x
            if cross > 0.01:
                pos.x -= fac * fp1.y
                pos.y += fac * fp1.x
            elif cross < -0.01:
                pos.x += fac * fp1.y
                pos.y -= fac * fp1.x
        rc = look - pos
        dist = rc.length_squared
        if dist > dmax * dmax:
            pos += 0.15 * (dist - dmax * dmax) / dist * rc
        elif dist < dmin * dmin:
            pos -= 0.15 * (dmin * dmin - dist) / (dmin * dmin) * rc
        # Eixo -Z aponta para o alvo, Y para cima (Kx_VecUpMat3 com axis 3).
        z = pos - look
        z = z.normalized() if z.length > 0.0 else Vector((1.0, 0.0, 0.0))
        y = Vector((-z.z * z.x, -z.z * z.y, 1.0 - z.z * z.z))
        y = y.normalized() if y.length > 0.0 else Vector((0.0, 1.0, 0.0))
        ob.localPosition = pos
        ob.localOrientation = Matrix((y.cross(z), y, z)).transposed()

    def _debug(self, name, value):
        """Com o arg Debug ligado, imprime quando sensor/controller muda de valor."""
        if self._dbg.get(name) != value:
            self._dbg[name] = value
            print("[%%s] %%s = %%s" %% (self.object.name, name, value))

    @staticmethod
    def _event(name, default):
        """Nome de tecla dos args ('D', 'SPACE', 'LEFTARROW') -> constante de events."""
        name = str(name).strip().upper().replace(" ", "")
        for n in (name, name + "KEY", default, default + "KEY"):
            if hasattr(events, n):
                return getattr(events, n)
        raise ValueError("tecla invalida: %%r" %% name)

    def _trig(self, key, value, prev=False):
        """Evento do sensor: True no frame em que o valor muda (prev = valor antes do primeiro frame)."""
        changed = self._prev.get(key, prev) != value
        self._prev[key] = value
        return changed

    def _tick(self, key, skip, value, changed, dt=False):
        """Pulso repetido do sensor: a contagem zera quando ele muda e dispara ao passar de skip, se value."""
        n = 0 if changed else self._ticks.get(key, 0) + (logic.deltaTime() if dt else 1)
        fire = n > skip
        self._ticks[key] = 0 if fire else n
        return fire and value

    def _latch(self, key, active, value, trig):
        """Resultado do controller: so e reavaliado quando algum sensor dele gera evento, como na engine."""
        key = "lt:" + key
        if not active:
            self._prev.pop(key, None)
            return False
        if trig:
            self._prev[key] = value
        return self._prev.get(key, False)

    def update(self):
        ob = self.object
        scene = ob.scene
        kb = logic.keyboard.inputs
        ms = logic.mouse.inputs
        # Troca de estado so vale no proximo frame, como nos logic bricks.
        state = ob.state
'''


_EXTRA = OrderedDict()
_EXTRA["_over"] = '''
    def _over(self, key, hit):
        """Mouse Over Any com Pulse: anota se o objeto sob o cursor trocou sem o cursor sair de cima de um."""
        last = self._prev.get("mo:" + key)
        self._prev["mo:" + key] = hit
        self._prev["mop:" + key] = hit is not None and last is not None and hit is not last
        return hit
'''
_EXTRA["_key_log"] = '''
    def _key_log(self, ob, toggle, target):
        """Log do Keyboard sensor (SCA_KeyboardSensor::LogKeystrokes): com a propriedade toggle diferente de
        zero, o texto digitado no frame vai para o fim da propriedade target (que passa a ser texto)."""
        on = ob.get(toggle)
        # Como (int)GetNumber() da engine: propriedade de texto vale -1 (ligado), float trunca.
        if not (isinstance(on, str) or (isinstance(on, (int, float)) and int(on) != 0)) or target not in ob:
            return
        typed = logic.keyboard.text
        text = ob[target]
        if isinstance(text, str):
            if not typed:
                return
        else:
            # A engine troca a propriedade por uma de texto mesmo sem tecla; atribuir texto a uma
            # propriedade numerica manteria o tipo dela, por isso ela e recriada.
            if isinstance(text, bool):
                text = "TRUE" if text else "FALSE"
            elif isinstance(text, float):
                text = "%f" % text
            else:
                text = str(text)
            del ob[target]
        for ch in typed:
            if ch in (chr(8), chr(127)):
                # Backspace e Delete apagam o ultimo caractere.
                text = text[:-1]
            else:
                text += chr(10) if ch == chr(13) else ch
        ob[target] = text
'''
_EXTRA["_anim_event"] = '''
    def _anim_event(self, key, index, trigger, own=None):
        """Animation Event sensor: positivo no frame em que o gatilho disparou (-1 = qualquer)."""
        mgr = (own or self.object).animationEventManager
        evs = mgr.events if mgr is not None else []
        if not 0 <= index < len(evs):
            return False
        n = evs[index].getFireCount(trigger)
        key = "aev:" + key
        fired = key in self._prev and self._prev[key] != n
        self._prev[key] = n
        return fired
'''
_EXTRA["_cst"] = '''
    def _cst(self, key, fire, time, apply):
        """Constraint actuator: roda ate apply() falhar ou passar de time frames (0 = sem limite)."""
        if fire and key not in self._ticks:
            self._ticks[key] = 0
        n = self._ticks.get(key)
        if n is None:
            return
        ok = apply()
        if ok and time > 0:
            n += 1
            ok = n < time
        if ok:
            self._ticks[key] = n
        else:
            self._ticks.pop(key, None)

    def _cst_loc(self, axis, lo, hi, damp, own=None):
        ob = own or self.object
        pos = ob.localPosition.copy()
        new = pos.copy()
        new[axis] = lo if new[axis] < lo else (hi if new[axis] > hi else new[axis])
        if damp:
            f = damp / (1.0 + damp)
            new = f * pos + (1.0 - f) * new
        ob.localPosition = new
        return True

    def _cst_ori(self, axis, ref, amin, amax, damp, own=None):
        ob = own or self.object
        ref = Vector(ref).normalized()
        cmin, cmax = math.cos(amin), math.cos(amax)
        f = damp / (1.0 + damp) if damp else 0.0
        direction = ob.worldOrientation.col[axis].copy()
        eps = 1.1920929e-07
        if cmax < 1.0 - eps or cmin < 1.0 - eps:
            c = direction.dot(ref)
            if cmax - eps <= c <= cmin + eps:
                return True
            z = ref.cross(direction)
            if z.length_squared < 1e-12:
                z = ref.cross(Vector((1.0, 0.0, 0.0)) if direction[0] < 0.9999 else Vector((0.0, 1.0, 0.0)))
            y = z.cross(ref).normalized()
            if c > cmin:
                ref = cmin * ref + math.sin(amin) * y
            else:
                ref = cmax * ref + math.sin(amax) * y
        ob.alignAxisToVect(f * direction + (1.0 - f) * ref, axis, 1.0)
        return True

    def _cst_ray(self, to, prop, material, own=None):
        """Primeiro objeto no raio; precisa ter a propriedade/material (sem x-ray)."""
        ob = own or self.object
        hit, point, normal = ob.rayCast(to, ob.worldPosition, 0, "" if material else prop, 1, 0, 0)
        if hit is not None and material and prop and not self._has_mat(hit, prop):
            hit = None
        return hit, point, normal

    def _cst_dist(self, axis, neg, local, use_normal, use_dist, persistent, material, prop,
                  dmin, dmax, damp, rotdamp, dyn, own=None):
        ob = own or self.object
        pos = ob.worldPosition.copy()
        normal = ob.worldOrientation.col[axis].normalized() * (-1.0 if neg else 1.0)
        if local:
            direction = normal.copy()
        else:
            direction = Vector((0.0, 0.0, 0.0))
            direction[axis] = -1.0 if neg else 1.0
        f = damp / (1.0 + damp) if damp else 0.0
        hit, point, hitnormal = self._cst_ray(pos + dmax * direction, prop, material, own)
        if hit is None:
            return persistent
        if not (use_normal or use_dist):
            return True
        if use_normal:
            rf = rotdamp / (1.0 + rotdamp) if rotdamp else f
            nn = rf * normal - (1.0 - rf) * Vector(hitnormal)
            ob.alignAxisToVect(-nn if neg else nn, axis, 1.0)
            if local:
                direction = nn.normalized()
        point = Vector(point)
        if use_dist:
            dist = f * (pos - point).length + (1.0 - f) * dmin if damp else dmin
            if dyn:
                # Cancela a velocidade na direcao do raio, ja que a posicao e fixada nela.
                vel = ob.worldLinearVelocity
                fall = vel.dot(direction)
                if abs(fall) > 1e-6:
                    ob.worldLinearVelocity = vel - fall * direction
        else:
            dist = (pos - point).length
        ob.worldPosition = point - dist * direction
        return True

    def _cst_fh(self, axis, neg, height, force, damp, rotdamp, use_normal, use_rot, persistent,
                material, prop, radius, own=None):
        ob = own or self.object
        pos = ob.worldPosition.copy()
        sign = -1.0 if neg else 1.0
        normal = -sign * ob.worldOrientation.col[axis].normalized()
        direction = Vector((0.0, 0.0, 0.0))
        direction[axis] = sign
        hit, point, hitnormal = self._cst_ray(pos + (height + radius) * direction, prop, material, own)
        if hit is None:
            return persistent
        point, hitnormal = Vector(point), Vector(hitnormal)
        dist = (point - pos).length - radius
        vel = ob.worldLinearVelocity
        rel = vel - hit.getVelocity(point - hit.worldPosition)
        spring = (1.0 - dist / height) * force
        push = spring + direction.dot(rel) * damp
        vel = vel - push * direction
        if use_normal:
            vel += push * (hitnormal - hitnormal.dot(direction) * direction)
        ob.worldLinearVelocity = vel
        if use_rot:
            ang = ob.worldAngularVelocity
            flat = ang - ang.dot(hitnormal) * hitnormal
            rd = damp if abs(rotdamp) < 1e-6 else rotdamp
            ob.worldAngularVelocity = ang + (normal.cross(hitnormal) * force - flat * rd)
        return True
'''
_EXTRA["_steer"] = '''
    def _steer(self, key, fire, mode, target, navmesh, dist, speed, period, self_term, facing, dyn,
               lock_z, show, own=None, plm=None):
        """Steering actuator (KX_SteeringActuator): 0 seek, 1 flee, 2 path following."""
        now = logic.getFrameTime()
        st = self._ticks.get(key)
        if st is None:
            if not fire:
                return
            # Depois do auto termino a engine deixa m_isActive ligado: o proximo pulso positivo continua
            # de onde parou (delta desde o ultimo update, mesmo caminho) em vez de comecar de novo.
            st = self._ticks.pop(key + ":idle", None)
            if st is None:
                # Ativacao: so marca o tempo; o movimento comeca no proximo frame.
                self._ticks[key] = {"t": now, "pt": -1.0, "path": [], "wp": -1,
                                    "plm": Matrix(plm) if plm else None}
                return
            self._ticks[key] = st
        delta = now - st["t"]
        st["t"] = now
        if not delta:
            return
        ob = own or self.object
        tgt = ob.scene.objects.get(target)
        if tgt is None:
            self._ticks[key + ":idle"] = self._ticks.pop(key)
            return
        # IsDynamic() da engine e falso enquanto a dinamica esta suspensa.
        dyn = dyn and not ob.isSuspendDynamics
        pos = ob.worldPosition.copy()
        to = tgt.worldPosition - pos
        steer = None
        done = True
        if mode == 0 and to.xy.length_squared > dist * dist:
            done, steer = False, to.normalized()
        elif mode == 1 and to.xy.length_squared < dist * dist:
            done, steer = False, -to.normalized()
        elif mode == 2:
            nm = ob.scene.objects.get(navmesh)
            if nm is not None and to.length_squared > dist * dist:
                done = False
                if st["pt"] < 0 or (period >= 0 and now - st["pt"] > period / 1000.0):
                    st["pt"] = now
                    st["path"] = [Vector(p) for p in nm.findPath(pos, tgt.worldPosition)]
                    st["wp"] = 1 if len(st["path"]) > 1 else -1
                path, wp = st["path"], st["wp"]
                if wp > 0:
                    point = path[wp]
                    if (point - pos).length_squared < 0.25 * 0.25:
                        wp += 1
                        if wp >= len(path):
                            wp, done = -1, True
                        else:
                            point = path[wp]
                    st["wp"] = wp
                    steer = point - pos
                    if show:
                        from Range import render
                        for a, b in zip(path, path[1:]):
                            render.drawLine(a, b, (1.0, 0.0, 0.0))
        if steer is not None:
            if dyn or mode == 2:
                steer.z = 0.0
            if steer.length > 1e-6:
                steer.normalize()
            vel = speed * steer
            if facing:
                self._steer_face(st, facing, vel, ob)
            if dyn:
                vel.z = 0.0 if lock_z else ob.worldLinearVelocity.z
                ob.worldLinearVelocity = vel
            else:
                ob.applyMovement(delta * vel, False)
        if done and self_term:
            self._ticks[key + ":idle"] = self._ticks.pop(key)

    def _steer_face(self, st, facing, vel, own=None):
        """Aponta o eixo escolhido (1 X, 2 Y, 3 Z, 4-6 negativos) na direcao do movimento."""
        if vel.length < 1e-6:
            return
        safe = lambda v: v.normalized() if v.length > 1e-6 else Vector((1.0, 0.0, 0.0))
        d = vel.normalized()
        up = Vector((0.0, 0.0, 1.0))
        if facing == 1:
            left = d
            d = -safe(left.cross(up))
        elif facing == 2:
            left = safe(d.cross(up))
        elif facing == 3:
            left, up = up, d
            d = left
            left = safe(d.cross(up))
        elif facing == 4:
            left = -d
            d = -safe(left.cross(up))
        elif facing == 5:
            left = safe(-d.cross(up))
            d = -d
        else:
            left, up = up, -d
            d = left
            left = safe(d.cross(up))
        mat = Matrix((left, d, up)).transposed()
        ob = own or self.object
        if ob.parent is not None:
            pos = ob.localPosition.copy()
            mat = ob.parent.worldOrientation.inverted() * mat
            # Sem pai na conversao da cena a engine usa a identidade.
            ob.localOrientation = st["plm"] * mat if st["plm"] is not None else mat
            ob.localPosition = pos
        else:
            ob.localOrientation = mat
'''


_EXTRA["_track_parent"] = '''
    @staticmethod
    def _track_vectomat(d, axis, up, use3d):
        """vectomat() de KX_TrackToActuator: eixo (0-5; 3-5 = negativo) aponta para o alvo, up para cima."""
        z = Vector((0.0, 0.0, 1.0))
        safe = lambda v, fallback: v.normalized() if v.length > 1e-6 else fallback.copy()
        vec = safe(d, z)
        if not use3d:
            vec.z = 0.0
            vec = safe(vec, z)
        if axis > 2:
            axis -= 3
        else:
            vec = -vec
        proj = safe(z - vec * (z.dot(vec) / vec.dot(vec)), Vector((0.0, 1.0, 0.0)))
        if axis == up:
            return Matrix.Identity(3)
        right = proj.cross(vec).normalized() * {1: 1.0, -2: 1.0, -1: -1.0, 2: -1.0}.get(axis - up, 0.0)
        cols = [None, None, None]
        cols[3 - axis - up], cols[up], cols[axis] = right, proj, vec
        return Matrix(cols).transposed()

    @staticmethod
    def _track_eul(m):
        """Mat3ToEulOld da engine."""
        cy = math.sqrt(m[0][0] * m[0][0] + m[1][0] * m[1][0])
        if cy > 16.0 * 1.1920929e-07:
            return [math.atan2(m[2][1], m[2][2]), math.atan2(-m[2][0], cy), math.atan2(m[1][0], m[0][0])]
        return [math.atan2(-m[1][2], m[1][1]), math.atan2(-m[2][0], cy), 0.0]

    @staticmethod
    def _track_mat(e):
        """EulToMat3 da engine."""
        ci, cj, ch = math.cos(e[0]), math.cos(e[1]), math.cos(e[2])
        si, sj, sh = math.sin(e[0]), math.sin(e[1]), math.sin(e[2])
        cc, cs, sc, ss = ci * ch, ci * sh, si * ch, si * sh
        return Matrix(((cj * ch, sj * sc - cs, sj * cc + ss),
                       (cj * sh, sj * ss + cc, sj * cs - sc),
                       (-sj, cj * si, cj * ci)))

    def _plm_init(self, o):
        """Pai e orientacao local inicial dele para o Track To de o (a engine guarda no carregamento)."""
        if o is not None:
            p = o.parent
            self.__dict__.setdefault("_plm", {})[o.name] = (p, p.localOrientation.copy() if p is not None else None)

    def _track_parent(self, tgt, axis, up, time, use3d, plm0=None, own=None):
        """Track To (com ou sem pai): mesma conta do KX_TrackToActuator (vectomat, interpolacao em
        euler com 'time', correcao pela orientacao inicial do pai, posicao local mantida).
        plm0 = orientacao local do pai na conversao da cena."""
        ob = own or self.object
        mat = self._track_vectomat(ob.worldPosition - tgt.worldPosition, axis, up, use3d)
        old, new = self._track_eul(ob.worldOrientation), self._track_eul(mat)
        for i in range(3):
            d = new[i] - old[i]
            if abs(d) > math.pi:
                new[i] += -2.0 * math.pi if d > 0.0 else 2.0 * math.pi
            new[i] = (time * old[i] + new[i]) / (1.0 + time)
        mat = self._track_mat(new)
        parent, plm = self.__dict__.get("_plm", {}).get(ob.name, (None, None))
        if plm0 is not None:
            plm = Matrix(plm0)
        if parent is not None and not parent.invalid:
            pos = ob.localPosition.copy()
            ob.localOrientation = plm * (parent.worldOrientation.inverted() * mat)
            ob.localPosition = pos
        else:
            ob.localOrientation = mat
'''
_EXTRA["_track_tgt"] = '''
    def _track_tgt(self, key, prop, world, fixed, own=None):
        """Alvo do Track To com From Property, como KX_TrackToActuator::Update: o nome vem de uma
        propriedade do objeto (ou do World), lida a cada frame positivo. O alvo atual fica enquanto tiver
        esse nome; se nao, procura nos objetos ativos da cena. Propriedade ausente, vazia ou nome sem
        objeto = sem alvo (nao volta para o objeto fixo, que so e o alvo inicial)."""
        ob = own or self.object
        scene = ob.scene
        cache = self.__dict__.setdefault("_trk", {})
        if key in cache:
            tgt = cache[key]
        else:
            # Objeto fixo do actuator (pode estar numa camada inativa), como a engine guarda ao carregar.
            tgt = (scene.objects.get(fixed) or scene.objectsInactive.get(fixed)) if fixed else None
        if tgt is not None and tgt.invalid:
            tgt = None
        try:
            name = str((scene.world if world else ob)[prop])
        except (KeyError, TypeError):
            name = ""
        if tgt is None or tgt.name != name:
            tgt = scene.objects.get(name) if name else None
        cache[key] = tgt
        return tgt
'''
_EXTRA["_wait"] = '''
    def _wait(self, key, fire, live, duration, restart):
        """Wait actuator (SCA_WaitActuator): conta o tempo desde o pulso positivo e termina."""
        now = logic.getFrameTime()
        start = self._ticks.get(key)
        if start is not None and not live:
            # Saiu do estado: cancela (nao conta como concluido).
            del self._ticks[key]
            return
        if start is None:
            if not fire:
                return
            start = now
        elif fire and restart:
            start = now
        if now - start >= duration - 1e-6:
            self._ticks.pop(key, None)
            self._ticks["done:" + key] = True
        else:
            self._ticks[key] = start
'''
_EXTRA["_video"] = '''
    def _video(self, key, fire, live, target, mode, seconds, relative, own=None):
        """Video actuator (KX_VideoActuator): 0 play, 1 pause, 2 play/pause, 3 stop, 4 restart, 5 seek."""
        st = self._ticks.get(key)
        if st is not None and not live:
            # Saiu do estado: o video continua, o actuator para de acompanhar.
            del self._ticks[key]
            return
        if fire:
            st = "pend"
        if st is None:
            return
        ob = own or self.object
        o = ob.scene.objects.get(target) if target else ob
        player = next((c for c in o.components if getattr(c, "anastacio_video", False)), None) if o else None
        if player is None:
            print("Video actuator: %s has no Video Player" % (target or ob.name))
            self._ticks.pop(key, None)
            return
        if st == "pend":
            if not hasattr(player, "finished"):
                # O start() do componente ainda nao rodou: o comando espera um tic.
                self._ticks[key] = st
                return
            watch = mode in (0, 4) or (mode == 2 and not player.playing)
            if mode == 1 or (mode == 2 and player.playing):
                player.pause()
            elif mode == 3:
                player.stop()
            elif mode == 4:
                player.seek(0.0)
                player.play()
            elif mode == 5:
                t = seconds + (player.time if relative else 0.0)
                player.seek(max(0.0, min(t, player.duration) if player.duration > 0.0 else t))
            else:
                player.play()
            if not watch:
                self._ticks.pop(key, None)
                self._ticks["done:" + key] = True
                return
        if player.finished:
            self._ticks.pop(key, None)
            self._ticks["done:" + key] = True
        elif not player.playing:
            # Pausado ou parado por outro, ou o video nao abriu: cancelado.
            self._ticks.pop(key, None)
        else:
            self._ticks[key] = "watch"
'''
_EXTRA["_snd_play"] = '''
    def _snd_play(self, key, path, volume, pitch, loop, pingpong, d3, own=None):
        """Sound actuator: toca se nao estava tocando (KX_SoundActuator::play); d3 = ajustes 3D ou None."""
        import aud
        st = self.__dict__.setdefault("_snd", {})
        old = st.get(key)
        if old is not None and old[1] and old[0] is not None and old[0].status == aud.STATUS_PLAYING:
            return
        if old is not None and old[0] is not None:
            old[0].stop()
        st[key] = [None, True, None]
        # Sem dispositivo de audio o handle falha ao ajustar volume/pitch: a engine ignora, aqui tambem.
        try:
            snd = aud.Sound.file(logic.expandPath(path))
            h = aud.Device().play(snd.pingpong() if pingpong else snd)
            if d3 is not None:
                h.relative = True
                (h.volume_minimum, h.volume_maximum, h.distance_reference, h.distance_maximum, h.attenuation,
                 h.cone_angle_inner, h.cone_angle_outer, h.cone_volume_outer) = d3
            if loop:
                h.loop_count = -1
            h.pitch = pitch
            h.volume = volume
            st[key] = [h, True, own if d3 is not None else None]
        except aud.error:
            st[key][1] = False

    def _snd_stop(self, key, how):
        """Pulso negativo: stop corta, end deixa terminar a volta atual, none so libera o proximo play."""
        import aud
        st = self.__dict__.get("_snd", {}).get(key)
        if st is None:
            return
        h = st[0]
        if st[1] and h is not None and h.status == aud.STATUS_PLAYING:
            if how == "stop":
                h.stop()
                st[0] = None
            elif how == "end":
                h.loop_count = 0
        st[1] = False

    def _snd_update(self):
        """Sound 3D: posicao/velocidade/orientacao relativas a camera ativa, todo frame enquanto toca."""
        import aud
        for h, _on, own in self.__dict__.get("_snd", {}).values():
            if h is None or own is None or own.invalid or h.status != aud.STATUS_PLAYING:
                continue
            cam = own.scene.active_camera
            if cam is None:
                continue
            mo = cam.worldOrientation.inverted()
            h.location = mo * (own.worldPosition - cam.worldPosition)
            h.velocity = mo * (own.getLinearVelocity() - cam.getLinearVelocity())
            q = (mo * own.worldOrientation).to_quaternion()
            h.orientation = (q.w, q.x, q.y, q.z)
'''
_EXTRA["_hold"] = '''
    def _hold(self, key, active, time):
        """Mouse com Hold: positivo depois de time segundos com o botao segurado (long press)."""
        key = "hold:" + key
        t = self._prev.get(key, 0.0) + 1.0 / max(logic.getLogicTicRate(), 1.0) if active else 0.0
        self._prev[key] = t
        return active and t + 1e-4 >= time
'''
_EXTRA["_microphone"] = '''
    def _microphone(self, key, mode, threshold, hold, prop, own=None):
        """Sensor Microphone (KX_MicrophoneSensor): falando, pico (palma/grito) ou silencio."""
        from Range import audio
        mics = self.__dict__.setdefault("_mic", {})
        st = mics.get(key)
        if st is None:
            # Liga o microfone uma vez (na Web so depois de um clique/toque).
            audio.microphoneStart()
            st = mics[key] = {"quiet": 0.0, "armed": True, "on": False}
        level, peak = audio.microphoneLevel(), audio.microphonePeak()
        ob = own or self.object
        if prop and prop in ob:
            ob[prop] = level
        if level > threshold:
            st["quiet"] = 0.0
        else:
            st["quiet"] += 1.0 / max(logic.getLogicTicRate(), 1.0)
        if mode == 'TALKING':
            st["on"] = level > threshold or (st["on"] and st["quiet"] < hold)
        elif mode == 'PEAK':
            st["on"] = st["armed"] and peak > threshold
            if st["on"]:
                st["armed"] = False
            elif peak < threshold * 0.7:
                st["armed"] = True
        else:
            st["on"] = st["quiet"] >= hold
        return st["on"]
'''
_EXTRA["_voice"] = '''
    def _voice(self, key, on, live, mode, slot, effect, amount, volume, max_seconds, reverb):
        """Voice actuator (KX_VoiceActuator): 0 grava, 1 toca, 2 ao vivo, 3 para, 4 salva WAV."""
        from Range import audio
        was = self._ticks.get("on:" + key, False)
        self._ticks["on:" + key] = on
        fire, off = on and not was, was and not on
        st = self._ticks.get(key)
        if st is not None and not live:
            # Saiu do estado: a gravacao fica guardada, o ao vivo para.
            if mode == 0:
                audio.microphoneRecordStop(slot)
            elif mode == 2:
                audio.stopLive()
            del self._ticks[key]
            return
        if mode == 0:
            if fire and st is None and audio.microphoneRecordStart():
                self._ticks[key] = st = True
            if st is None:
                return
            sec = audio.microphoneRecordingSeconds()
            if (max_seconds > 0.0 and sec >= max_seconds) or (max_seconds <= 0.0 and off)                     or not audio.microphoneIsRecording():
                audio.microphoneRecordStop(slot)
                del self._ticks[key]
                self._ticks["done:" + key] = True
        elif mode == 1:
            if fire:
                snd = audio.recording(slot)
                st = None
                if snd is not None:
                    st = (audio.voiceFx(snd, effect, amount), logic.getRealTime())
                    audio.playVoice(snd, effect, amount, volume, reverb)
                self._ticks.pop(key, None)
                if st is not None:
                    self._ticks[key] = st
            if st is None:
                return
            fx, t0 = st
            import aud
            length = aud.duration(fx) if fx is not None else 0.0
            if length >= 0.0 and logic.getRealTime() - t0 >= length:
                del self._ticks[key]
                self._ticks["done:" + key] = True
        elif mode == 2:
            if fire and audio.playLive(effect, amount, volume, reverb):
                self._ticks[key] = True
            elif off and st is not None:
                audio.stopLive()
                del self._ticks[key]
        elif mode == 3:
            if fire:
                audio.stopLive()
        elif mode == 4:
            if fire and not audio.microphoneSave(slot, slot + ".wav"):
                print("Voice actuator: could not save the recording %r" % slot)
'''
_EXTRA["_vr_head"] = '''
    def _vr_head(self, key, mode, angle, time):
        """Sensor VR Head (KX_VRHeadSensor): pitch/roll da cabeca e gestos de sim/nao em zigue-zague."""
        cam = self.object.scene.active_camera
        if cam is None:
            return False
        rot = cam.trackOrientation
        fwd = rot * Vector((0.0, 0.0, -1.0))
        right = rot * Vector((1.0, 0.0, 0.0))
        pitch = math.asin(max(-1.0, min(1.0, fwd.z)))
        roll = math.asin(max(-1.0, min(1.0, right.z)))
        yaw = math.atan2(fwd.y, fwd.x)
        heads = self.__dict__.setdefault("_vrh", {})
        st = heads.get(key)
        if st is None:
            st = heads[key] = {"yaw": yaw, "anchor": yaw if mode == 'SHAKE' else pitch,
                               "dir": 0, "ext": 0.0, "swings": 0, "t": 0.0}
        else:
            # Yaw sem salto ao cruzar +-180 graus.
            delta = yaw - math.atan2(math.sin(st["yaw"]), math.cos(st["yaw"]))
            if delta > math.pi:
                delta -= 2.0 * math.pi
            elif delta < -math.pi:
                delta += 2.0 * math.pi
            st["yaw"] += delta
        if mode == 'LOOK_UP':
            return pitch >= angle
        if mode == 'LOOK_DOWN':
            return pitch <= -angle
        if mode == 'TILT_LEFT':
            return roll >= angle
        if mode == 'TILT_RIGHT':
            return roll <= -angle
        # Nod/Shake: sai do repouso pelo angulo e volta pelo angulo dentro do tempo.
        value = st["yaw"] if mode == 'SHAKE' else pitch
        st["t"] += 1.0 / max(logic.getLogicTicRate(), 1.0)
        if st["dir"] == 0:
            d = value - st["anchor"]
            if abs(d) >= angle:
                st.update(dir=1 if d > 0 else -1, ext=value, swings=1, t=0.0)
            elif st["t"] > time:
                st.update(anchor=value, t=0.0)
            return False
        if (value - st["ext"]) * st["dir"] > 0:
            st["ext"] = value
        elif abs(value - st["ext"]) >= angle:
            st.update(swings=st["swings"] + 1, dir=-st["dir"], ext=value)
        done = st["swings"] >= 2
        if done or st["t"] > time:
            st.update(anchor=value, dir=0, swings=0, t=0.0)
        return done
'''
_EXTRA["_gaze"] = '''
    def _gaze(self, key, self_only, prop, mat, xray, mask, rng, time, cone, reticle, highlight):
        """Ray com eixo VR Gaze (KX_RaySensor): olhar da camera, cone, tempo de olhar, mira e destaque."""
        ob = self.object
        # Self: botao VR, usa o olhar da camera ativa e so vale acertando o dono (ou filhos).
        self_only = self_only and not isinstance(ob, types.KX_Camera)
        src = ob.scene.active_camera if self_only else ob
        if src is None:
            return False
        frm = src.worldPosition.copy()
        d = (src.gazeDirection if isinstance(src, types.KX_Camera) else -src.worldOrientation.col[2]).normalized()
        # Sem fisica propria (camera presa no corpo), o raio ignora o pai, como o sensor.
        caster = src.parent if src.getPhysicsId() == 0 and src.parent is not None else src
        st = self.__dict__.setdefault("_gz", {}).setdefault(key, [None, 0.0, None, None])
        gazed = st[0] if st[0] is not None and not st[0].invalid else None

        def cast(to):
            hit, point = caster.rayCast(to, frm, rng, (self._mat_mark(prop) if xray else "") if mat else prop,
                                        0, xray, 0, mask)[:2]
            if mat and not self._has_mat(hit, prop):
                return None, None
            return hit, point

        hit, point = cast(frm + d * rng)
        if hit is None and cone > 0:
            # Cone: alvo visivel mais perto do centro da vista; o ja olhado ganha cone 1.5x.
            best, best_angle = None, cone
            for o in ob.scene.objects:
                if o is src or not o.visible or not (o.collisionGroup & mask):
                    continue
                if self_only and not self._is_self(o):
                    continue
                if not self_only and prop and not (self._has_mat(o, prop) if mat else prop in o):
                    continue
                to = o.worldPosition - frm
                if not 1e-4 <= to.length <= rng:
                    continue
                a = d.angle(to)
                if a <= (cone * 1.5 if o is gazed else cone) and (best is None or a < best_angle):
                    best, best_angle = o, a
            if best is not None:
                # Linha de visada: o raio ate o alvo precisa acerta-lo primeiro.
                hit, point = cast(frm + (best.worldPosition - frm).normalized() * rng)
                if hit is not best:
                    hit, point = None, None
        if self_only and hit is not None and not self._is_self(hit):
            hit, point = None, None
        # So conta depois de time segundos no mesmo objeto.
        if hit is not None and hit is gazed:
            st[1] += 1.0 / max(logic.getLogicTicRate(), 1.0)
        else:
            st[0], st[1] = hit, 0.0
        if highlight:
            self._highlight(st, None if hit is None else (ob if self_only else hit))
        if reticle:
            self._reticle(frm, d, rng, point, 0.0 if hit is None else (min(st[1] / time, 1.0) if time > 0 else 1.0))
        return hit is not None and st[1] >= time

    def _is_self(self, o):
        while o is not None:
            if o is self.object:
                return True
            o = o.parent
        return False

    @staticmethod
    def _highlight(st, o):
        """Escala o objeto olhado x1.1 e devolve a escala do anterior."""
        if o is st[2]:
            return
        if st[2] is not None and not st[2].invalid:
            st[2].localScale = st[3]
        st[2] = o
        if o is not None:
            st[3] = o.localScale.copy()
            o.localScale = st[3] * 1.1

    @staticmethod
    def _reticle(frm, d, rng, point, progress):
        """Anel virado para o olho no ponto olhado (2 m a frente sem acerto), enche com o tempo."""
        from Range import render
        if point is None:
            point = frm + d * min(2.0, rng)
        dist = max((point - frm).length, 0.05)
        center = frm + d * (dist * 0.98)
        u = d.cross(Vector((0.0, 0.0, 1.0)) if abs(d.z) < 0.99 else Vector((1.0, 0.0, 0.0))).normalized()
        v = u.cross(d)
        color = (0.2, 1.0, 0.3) if progress >= 1.0 else (1.0, 1.0, 1.0)
        for r in (dist * 0.009, dist * 0.009 * progress):
            if r <= 0:
                continue
            pts = [center + (u * math.cos(a) + v * math.sin(a)) * r
                   for a in (i * 2.0 * math.pi / 20 for i in range(21))]
            for p0, p1 in zip(pts, pts[1:]):
                render.drawLine(p0, p1, color)
'''
_EXTRA["_vr_walk"] = '''
    def _vr_walk(self, key, on, loc, damping):
        """Motion com VR Gaze: anda para onde a cabeca olha, acelerando/freando em damping frames."""
        key = "walk:" + key
        f = self._prev.get(key, 0.0)
        if on:
            f = min(f + 1.0 / damping, 1.0) if damping > 0 else 1.0
        else:
            f = max(f - 1.0 / damping, 0.0) if damping > 0 else 0.0
        self._prev[key] = f
        if f > 0:
            self.object.applyMovement(self._vr_offset(Vector(loc) * (60.0 * f * logic.deltaTime())), False)
'''
_EXTRA["_vr_offset"] = '''
    def _vr_offset(self, v, own=None):
        """x = direita, y = frente do olhar projetado no chao, z = cima do mundo."""
        ob = own or self.object
        fwd = ob.worldOrientation.col[1].copy()
        cam = ob.scene.active_camera
        if cam is not None:
            g = cam.gazeDirection
            if g.x * g.x + g.y * g.y > 1e-4:
                fwd = g.copy()
        fwd.z = 0.0
        if fwd.length < 1e-6:
            return Vector((0.0, 0.0, v.z))
        fwd.normalize()
        return Vector((fwd.y, -fwd.x, 0.0)) * v.x + fwd * v.y + Vector((0.0, 0.0, v.z))
'''
_EXTRA["_vr_teleport"] = '''
    def _vr_teleport(self, dist):
        """Motion com Teleport: pula para o ponto do chao olhado (ate dist), mantendo a altura do corpo."""
        ob = self.object
        cam = ob.scene.active_camera
        if cam is None or dist <= 0:
            return
        frm = cam.worldPosition.copy()
        hit, point = ob.rayCast(frm + cam.gazeDirection * dist, frm, dist)[:2]
        if hit is None:
            return
        pos = ob.worldPosition.copy()
        down, ground = ob.rayCast(pos - Vector((0.0, 0.0, 100.0)), pos, 100.0)[:2]
        height = max(pos.z - ground.z, 0.0) if down is not None else 0.0
        ob.worldPosition = point + Vector((0.0, 0.0, height + 0.02))
'''


_EXTRA["_rt_get"] = '''
    @staticmethod
    def _rt_get(o, name):
        """Runtime API dos bricks Property: valor atual (None se o objeto nao tem fisica para a propriedade)."""
        if name == 'VISIBLE':
            return o.visible
        if name == 'LOCAL_POSITION':
            return o.localPosition.copy()
        if name == 'LOCAL_SCALE':
            return o.localScale.copy()
        if o.getPhysicsId() == 0:
            return None
        if name == 'MASS':
            return o.mass
        if name == 'LINEAR_VELOCITY':
            return o.getLinearVelocity(False)
        if name == 'ANGULAR_VELOCITY':
            return o.getAngularVelocity(False)
        return o.gravity
'''
_EXTRA["_rt_test"] = '''
    def _rt_test(self, o, name, test, value, vmax):
        """Property sensor com Runtime API (SCA_PropertySensor): tolerancia de 0.0001 nas igualdades."""
        cur = self._rt_get(o, name) if o is not None else None
        if cur is None:
            return False
        if isinstance(cur, bool):
            res = cur == bool(value)
        elif isinstance(cur, (int, float)):
            if test in ('PROPEQUAL', 'PROPNEQUAL'):
                res = abs(cur - value) <= 0.0001
            elif test == 'PROPGREATERTHAN':
                res = cur > value
            elif test == 'PROPLESSTHAN':
                res = cur < value
            else:
                res = test == 'PROPINTERVAL' and value <= cur <= vmax
        else:
            res = all(abs(a - b) <= 0.0001 for a, b in zip(cur, value))
        return not res if test == 'PROPNEQUAL' else res
'''
_EXTRA["_rt_set"] = '''
    def _rt_set(self, o, name, add, value):
        """Property actuator com Runtime API: Assign ou Add no objeto (ignora o que a engine recusa)."""
        if o is None:
            return
        if add:
            cur = self._rt_get(o, name)
            if cur is None:
                return
            value = cur + value if name == 'MASS' else Vector(cur) + Vector(value)
        if name == 'VISIBLE':
            o.setVisible(bool(value), False)
        elif name == 'LOCAL_POSITION':
            o.localPosition = value
        elif name == 'LOCAL_SCALE':
            o.localScale = value
        elif o.getPhysicsId() == 0:
            return
        elif name == 'MASS':
            if o.mass != 0.0 and value > 0.0:
                o.mass = value
        elif name == 'LINEAR_VELOCITY':
            o.setLinearVelocity(value, False)
        elif name == 'ANGULAR_VELOCITY':
            o.setAngularVelocity(value, False)
        else:
            o.gravity = value
'''
_EXTRA["_ramp"] = '''
    def _ramp(self, key, cur, target, damping):
        """Motion com Damping: parte da projecao da velocidade atual e chega no alvo em damping frames."""
        target = Vector(target)
        f = self._ticks.get(key)
        if f is None:
            f = cur.dot(target) / target.length_squared
        if f < 1.0:
            f += 1.0 / damping
        f = min(f, 1.0)
        self._ticks[key] = f
        return f * target
'''
_EXTRA["_servo"] = '''
    def _servo(self, key, target, pid, angular, local, limits, fmax, fmin, ref, own=None):
        """Motion Servo Control (KX_ObjectActuator): forca = P*erro + I*soma + D*variacao, limitada por eixo."""
        ob = own or self.object
        mass = ob.mass
        if abs(mass) < 1e-6:
            return
        v = ob.getAngularVelocity(local) if angular else ob.getLinearVelocity(local)
        r = ob.scene.objects.get(ref) if ref else None
        if r is not None:
            if angular:
                v = v - r.getAngularVelocity(local)
            else:
                vel = r.getVelocity(ob.worldPosition - r.worldPosition)
                v = v - (ob.worldOrientation.transposed() * vel if local else vel)
        e = Vector(target) - v
        prev, acc = self._ticks.get(key) or (Vector((0.0, 0.0, 0.0)), Vector((0.0, 0.0, 0.0)))
        total = acc + e
        f = pid[0] * e + pid[1] * total + pid[2] * (e - prev)
        scale = ob.localInertia if angular else (mass, mass, mass)
        for i in range(3):
            f[i] *= scale[i]
            if limits[i]:
                if f[i] > fmax[i]:
                    f[i], total[i] = fmax[i], acc[i]
                elif f[i] < fmin[i]:
                    f[i], total[i] = fmin[i], acc[i]
        self._ticks[key] = (e, total)
        if angular:
            ob.applyTorque(f, local)
        else:
            ob.applyForce(f, local)
'''
_EXTRA["_char_move"] = '''
    def _char_move(self, key, on, loc, local, add, rot, rot_local, jump, substeps, gaze=False, own=None,
                   posture=None, run=False):
        """Motion Character (KX_ObjectActuator): anda com o personagem; ao soltar, para.
        posture ('CROUCH'/'CRAWL'): abaixa/deita enquanto ativo e levanta ao soltar (se couber)."""
        from Range import constraints
        ob = own or self.object
        ch = constraints.getCharacter(ob)
        if ch is None:
            return
        walks = not (posture or run) or any(loc)  # brick so de postura/corrida nao mexe na caminhada
        if not on:
            if self._ticks.pop(key, None) is not None:
                if walks:
                    ch.walkDirection = (0.0, 0.0, 0.0)
                if posture:
                    ch.posture = 'STAND'
                if run:
                    ch.running = False
            return
        if posture:
            ch.posture = posture
        if run:
            ch.running = True
        step = 60.0 * logic.deltaTime()
        d = Vector(loc) * step
        if gaze:
            d = self._vr_offset(d, ob)
        elif local:
            d = ob.worldOrientation * d
        if add:
            old = Vector(ch.walkDirection)
            if old.length > 1e-6:
                d = d + old * step
                if d.length > 1e-6:
                    d = d.normalized() * old.length
        if walks:
            ch.walkDirection = d / substeps
        if any(rot):
            ob.applyRotation(Vector(rot) * step, rot_local)
        jumping = self._ticks.get(key, False)
        if jump:
            if not jumping:
                ch.jump()
                jumping = True
            elif ch.onGround:
                jumping = False
        self._ticks[key] = jumping
'''
_EXTRA["_vibrate"] = '''
    @staticmethod
    def _vibrate(index, play, left, right, duration):
        """Vibration actuator: liga (forcas e duracao em ms) ou para a vibracao do joystick."""
        js = logic.joysticks[index] if 0 <= index < len(logic.joysticks) else None
        if js is None:
            return
        if play:
            js.strengthLeft, js.strengthRight, js.duration = left, right, duration
            js.startVibration()
        else:
            js.stopVibration()
'''
_EXTRA["_arm_con"] = '''
    @staticmethod
    def _arm_con(o, bone, name):
        """Constraint 'bone:nome' da armature (None se o objeto nao e armature ou ela nao existe)."""
        try:
            return o.constraints["%s:%s" % (bone, name)]
        except (AttributeError, KeyError, TypeError):
            return None
'''
_EXTRA["_arm_test"] = '''
    def _arm_test(self, o, bone, name, test, value, invert=False):
        """Armature sensor (KX_ArmatureSensor): estado ou erro da constraint."""
        c = self._arm_con(o, bone, name)
        if c is None:
            # Sem a constraint o sensor nunca dispara, nem com Invert.
            return False
        if invert:
            return not self._arm_test(o, bone, name, test, value)
        if test == 'STATECHG':
            return bool(c.active)
        err = c.lin_error if test.startswith('LIN') else c.rot_error
        return err < value if test.endswith('BELOW') else err > value
'''
_EXTRA["_action"] = '''
    def _action_on(self, key):
        return self.__dict__.get("_actn", {}).get(key, {}).get("on", False)

    def _action(self, key, fire, on, name, start, end, mode, add, blendin, priority, layer, weight, ipo,
                cont, prop, frame_prop, child=False, own=None):
        """Action actuator (BL_ActionActuator): modo 0 play, 1 ping pong, 2 flipper, 3 loop stop,
        4 loop end, 6 property. Roda todo frame para acompanhar o fim da acao e o pulso negativo."""
        ob = own or self.object
        acts = self.__dict__.setdefault("_actn", {})
        st = acts.get(key)
        if st is None:
            st = acts[key] = {"active": False, "end": False, "pending": False, "t": start,
                              "se": (start, end), "lvl": False, "on": False}
        neg = st["lvl"] and not on
        st["lvl"] = on
        # Loop Stop barrado por uma acao de prioridade maior tenta de novo enquanto o pulso segue positivo.
        pos = fire or (st["pending"] and not neg)
        st["pending"] = False

        def play(s, e, loop):
            # playAction nao diz se tocou: repete as recusas de BL_Action::Play (camada ocupada por uma
            # prioridade maior, ou pela mesma acao com os mesmos quadros e prioridade).
            lays = self.__dict__.setdefault("_actl", {})
            lay = lays.get((id(ob), layer))
            if lay and ob.isPlayingAction(layer) and ob.getActionName(layer) == lay[0]:
                if priority > lay[3]:
                    return False
                if lay[:3] == (name, s, e):
                    # A engine grava a prioridade nova antes de recusar a acao repetida.
                    lays[(id(ob), layer)] = (name, s, e, priority)
                    return False
                # Ja decidido aqui: libera a camada para a engine nao recusar pelo estado real dela.
                ob.stopAction(layer)
            ob.playAction(name, s, e, layer, priority, blendin, 1 if loop else 0, weight, ipo, 1.0, 1 if add else 0)
            if ob.getActionName(layer) != name:
                return False
            lays[(id(ob), layer)] = (name, s, e, priority)
            if child:
                # Child: os filhos tocam a acao deles nos mesmos quadros (no Ping Pong ficam indo e voltando).
                cmode = 2 if mode == 1 else (1 if loop else 0)
                for c in ob.childrenRecursive:
                    cname = self._child_actions.get(c.name)
                    if cname:
                        c.playAction(cname, s, e, layer, priority, blendin, cmode, weight, ipo, 1.0, 1 if add else 0)
            return True

        def begin(loop):
            s, e = st["se"]
            if not play(s, e, loop):
                return False
            st["active"] = True
            st["bt"], st["le"] = logic.getFrameTime(), False
            if cont:
                ob.setActionFrame(st["t"], layer)
            return True

        if st["active"]:
            st["t"] = ob.getActionFrame(layer)
            if frame_prop:
                ob[frame_prop] = st["t"]
        done = not ob.isPlayingAction(layer)
        if st["end"] and st["active"] and done:
            st["active"] = st["end"] = st["on"] = False
            return
        if not done and ob.getActionName(layer) != name:
            # Outra acao tomou a camada.
            if st["active"] and mode == 3 and not neg:
                st["pending"] = True
            st["active"] = False
        s, e = st["se"]
        if pos:
            if mode == 0:
                if not st["active"]:
                    st["t"] = s
                    st["end"] = True
                    begin(False)
            elif mode == 4:
                if not st["active"]:
                    begin(True)
            elif mode == 3:
                if not st["active"] and not begin(True):
                    st["pending"] = True
            elif mode == 1:
                # Ping Pong: cada pulso toca uma vez e inverte inicio e fim.
                if not st["active"] and begin(False):
                    st["end"] = True
                    st["se"] = (e, s)
            elif mode == 6:
                frame = ob.get(prop)
                if frame is not None and play(float(frame), float(frame), False):
                    st["active"] = True
            elif mode == 2:
                if (not st["active"] or st["end"]) and begin(False):
                    st["end"] = False
        elif st["active"] and neg:
            st["t"] = ob.getActionFrame(layer)
            cur = ob.getActionName(layer)
            if cur and cur != name:
                st["active"] = False
            elif mode in (3, 6):
                ob.stopAction(layer)
                if child:
                    for c in ob.childrenRecursive:
                        c.stopAction(layer)
                st["active"] = False
            elif mode == 4:
                # Loop End: termina a volta atual (mesma acao em modo Play a partir do quadro atual).
                # A engine so troca o modo da acao em curso (sem equivalente em Python): ver "le" abaixo.
                st["le"] = True
                st["end"] = True
            elif mode == 2:
                # Flipper: volta ate o inicio.
                play(st["t"] if cur else e, s, False)
                st["end"] = True
        if st.get("le"):
            if not st["active"] or not ob.isPlayingAction(layer) or ob.getActionName(layer) != name:
                st["le"] = False
            else:
                # Loop End a terminar: para e toca de novo em modo Play ate o fim da faixa em curso. Tocar
                # de novo recomeca o Blendin, entao espera ele acabar (ou a volta chegar ao fim).
                lay = self.__dict__.get("_actl", {}).get((id(ob), layer))
                le, lp = (lay[2], lay[3]) if lay and lay[0] == name else (e, priority)
                t, rate = ob.getActionFrame(layer), logic.getAnimationRate()
                left = blendin - (logic.getFrameTime() - st.get("bt", 0.0)) * rate if blendin else 0.0
                if left <= 0.0 or abs(le - t) < 1.5 * rate / max(logic.getLogicTicRate(), 1.0):
                    st["le"] = False
                    ob.stopAction(layer)
                    ob.playAction(name, t, le, layer, lp, max(left, 0.0), 0, weight, ipo, 1.0, 1 if add else 0)
        st["on"] = st["active"] or st["pending"]
'''


_RUNNER = '''

# Modo controller: um sensor Always (pulso continuo) liga um controller Python
# "LC_state_<n>" por estado usado. So o de menor estado ativo roda no frame.
_inst = {}


def main(cont):
    ob = cont.owner
    bit = 1 << (int(cont.name.rsplit("_", 1)[1]) - 1)
    if ob.state & (bit - 1) & %(mask)d:
        return
    inst = _inst.get(ob)
    if inst is None:
        for dead in [o for o in _inst if o.invalid]:
            del _inst[dead]
        inst = _inst[ob] = %(classname)s()
        inst.object = ob
        inst.start({})
    inst.update()
'''


def _args_source():
    # Um cabecalho C_Header por brick (bool que abre/fecha a secao no painel).
    groups = []
    for a in _ARGS:
        if a[3] not in groups:
            groups.append(a[3])
    lines = ["        ('C_Header/Logic/LOGIC', True),\n", "        ('Debug', False),\n"]
    for g in groups:
        if g:
            header = "C_Header/%s" % g.replace("/", "-")
            if g in _GROUP_ICON:
                header += "/" + _GROUP_ICON[g]
            lines.append("        (%r, True),\n" % header[:63])
        lines += ["        (%r, %s),\n" % (a[0], a[1]) for a in _ARGS if a[3] == g]
    return "".join(lines)


def _args_start():
    lines = ["        self._debug_on = args.get('Debug', False)\n", "        self._a = [\n"]
    for name, src, kind, _group in _ARGS:
        get = "args.get(%r, %s)" % (name, src)
        if kind == "key":
            get = "self._event(%s, %s)" % (get, src)
        lines.append("            %s,\n" % get)
    lines.append("        ]\n")
    return "".join(lines)


def convert_object(ob, classname, component=True, _skip=frozenset()):
    """Retorna (codigo, controllers convertidos, lista de pendencias)."""
    converted = []
    act_refs = {}  # controller -> actuators lidos por sensores Actuator
    watched = {s.actuator for s in ob.game.sensors if s.type == 'ACTUATOR'}
    watched_done = {s.actuator for s in ob.game.sensors
                    if s.type == 'ACTUATOR' and getattr(s, "mode", 'ACTIVE') == 'FINISHED'}
    todos = []
    sensor_exprs = {}  # nome da variavel -> (expressao, nome original); cada sensor avaliado uma vez
    sensor_masks = {}
    sensor_trigs = {}  # nome da variavel -> expressao do gatilho do sensor
    sensor_logs = {}  # nome da variavel -> (sensor Keyboard que grava o texto digitado, dono)
    _GROUP[0] = ""
    _GROUP_ICON.clear()
    _SND3D[0] = False
    del _PRELOAD[:]
    del _ARGS[:]  # nome da variavel -> estados dos controllers ligados
    plans = []

    foreign = {}  # objeto de outro dono -> variavel local no update()
    foreign_hits = set()  # donos de sensores Collision ligados (colisoes lidas por _take)

    def on(owner, lines_or_expr):
        """Reescreve 'ob' para o objeto dono do brick (links entre objetos)."""
        if owner == ob:
            return lines_or_expr
        var = foreign.setdefault(owner.name, _ident(owner.name, "o"))
        sub = lambda text: re.sub(r"\bob\b", var, text)
        if isinstance(lines_or_expr, str):
            return sub(lines_or_expr)
        return [sub(line) for line in lines_or_expr]

    for cont in ob.game.controllers:
        if not cont.active:
            # Controller desativado nao e criado pela engine.
            continue
        if cont.name in _skip:
            todos.append("%s: %s" % (cont.name, tip_("Actuator sensor reads an actuator that was not converted")))
            continue
        try:
            sensors = [(o, s) for o in bpy.data.objects for s in o.game.sensors
                       if s.active and _owns(s.controllers, cont)]
            if not sensors:
                # Sem sensor ativo ligado o controller nunca roda.
                continue
            trigs = {}
            logs = {}
            exprs = {}
            sensor_vars = {}
            pulse = []
            for owner, s in sensors:
                if owner == ob:
                    var, key = _ident(s.name, "s"), s.name
                    expr = _sensor_expr(ob, s)
                    if s.type == 'ACTUATOR':
                        act_refs.setdefault(cont.name, []).append(s.actuator)
                else:
                    var, key = _ident(owner.name + "_" + s.name, "s"), owner.name + "/" + s.name
                    expr = _sensor_expr(owner, s, key)
                    # Helpers que leem o estado do proprio objeto (self.object) nao valem para outro dono.
                    if re.search(r"self\._(act_on|gaze|vr_head)\b", expr):
                        raise Unsupported("linked %s sensor from %s is not supported", (s.type, owner.name))
                    expr = on(owner, expr)
                    if s.type == 'COLLISION':
                        # Colisoes do dono do sensor: lista propria, lida uma vez por frame (_take).
                        foreign_hits.add(owner.name)
                        expr = re.sub(r"\bhits\b", "hits_" + foreign[owner.name], expr)
                    expr = "%s is not None and (%s)" % (foreign[owner.name], expr)
                exprs[var] = (expr, s.name if owner == ob else "%s/%s" % (owner.name, s.name))
                sensor_vars[s.name] = var
                # Gatilho do sensor, como SCA_ISensor::Activate: mudou de valor, ou pulso repetido.
                # Todo gatilho faz o controller reenviar o resultado dele aos actuators.
                # Tap generico (Keyboard/Mouse ja usam "activated"): positivo so nos frames com evento.
                tap = s.use_tap and ".activated" not in expr
                raw = var + "_r" if tap else var
                # Antes do 1o frame a engine considera o sensor negativo; Delay e Always invertidos ja
                # comecam positivos sem gerar evento.
                init = ", True" if s.invert and s.type in {'DELAY', 'ALWAYS'} else ""
                lines = ["%s_c = self._trig(%r, %s%s)" % (var, "s:" + key, raw, init)]
                # Eventos proprios do tipo do sensor (contam como mudanca: tambem zeram o pulso repetido).
                more = []
                if s.type == 'COLLISION' and getattr(s, "use_pulse", False):
                    # Pulse: mudou a quantidade de objetos encostados (KX_CollisionSensor::Evaluate).
                    more.append("self._trig(%r, %s, 0)" % ("cp:" + key, _collision_count(
                        s, key, "hits" if owner == ob else "hits_" + foreign[owner.name])))
                if _focus_pulse(s):
                    # Pulse: o cursor passou para outro objeto (anotado por _over).
                    more.append("self._prev.pop(%r, False)" % ("mop:" + key))
                if more:
                    lines.append("%s_c = %s_c | %s" % (var, var, " | ".join(more)))
                if _key_logs(s):
                    logs[var] = (s, owner)

                def tick(tkey, value, s=s, var=var):
                    return "self._tick(%r, %s, %s, %s_c%s)" % (
                        tkey, repr(round(s.tick_skip_dt, 6)) if s.use_dt else s.tick_skip, value, var,
                        ", True" if s.use_dt else "")

                if tap:
                    event = "%s_c" % var
                    if s.use_pulse_true_level:
                        event = "(%s | %s)" % (event, tick(key, raw))
                    lines.append("%s = %s & %s" % (var, raw, event))
                    # Positivo dispara em todo frame com evento; no frame seguinte sai o pulso negativo.
                    lines.append("%s_t = %s | self._trig(%r, %s)" % (var, var, "tap:" + key, var))
                else:
                    trig = [var + "_c"]
                    if s.use_pulse_true_level:
                        trig.append(tick(key, var))
                    if s.use_pulse_false_level:
                        trig.append(tick(key + ":neg", "not " + var))
                    if s.type == 'MESSAGE' or (s.type == 'JOYSTICK' and s.use_all_events):
                        # A engine dispara todo frame enquanto positivo (mensagem nova; All Events do joystick).
                        trig.append(var)
                    lines.append("%s_t = %s" % (var, " | ".join(trig)))
                # Contagens internas que a engine zera quando o sensor volta a ser usado (SCA_ISensor::Init).
                resets = {'DELAY': ["dly:" + key], 'RANDOM': ["rnd:" + key]}.get(s.type, [])
                trigs[var] = (raw, lines, resets)
                pulse.append(var + "_t")
                if s.use_level and not any(p.startswith("self._rise(") for p in pulse):
                    # Level: o sensor tambem dispara o controller que acabou de entrar no estado ativo.
                    pulse.append("self._rise(%r, bool(state & %d))" % ("lv:" + cont.name, 1 << (cont.states - 1)))
            cont_expr = _controller_expr(ob, cont, sensor_vars)
            actuators = []
            for a in cont.actuators:
                if not a.active:
                    continue
                owner = ob if _owns(ob.game.actuators, a) else next(
                    o for o in bpy.data.objects if _owns(o.game.actuators, a))
                _ACT_LABEL[0] = a.name if owner == ob else "%s/%s" % (owner.name, a.name)
                _GROUP[0] = "Actuator " + _ACT_LABEL[0]
                if a.type == 'MESSAGE':
                    _GROUP_ICON[_GROUP[0]] = 'FILE_TEXT'
                _ACT_STATE[0] = None
                _ACT_ALWAYS[0] = False
                _ACT_DONE[0] = None
                code = _actuator_code(owner, a)
                code = code + ((),) * (3 - len(code)) + (_ACT_STATE[0], _ACT_ALWAYS[0], _ACT_DONE[0])
                if owner != ob:
                    if any(re.search(r"self\.(?!_a\[)", re.sub(_OWN_CALLS, "", line))
                           for part in code[:1] + code[2:3] for line in part):
                        raise Unsupported("linked %s actuator from %s is not supported", (a.type, owner.name))
                    code = (on(owner, code[0]), code[1], on(owner, code[2])) + code[3:]
                actuators.append((a, owner, code))
        except Unsupported as ex:
            todos.append("%s: %s" % (cont.name, ex))
            continue
        sensor_exprs.update(exprs)
        sensor_trigs.update(trigs)
        sensor_logs.update(logs)
        for sname in exprs:
            sensor_masks[sname] = sensor_masks.get(sname, 0) | (1 << (cont.states - 1))
        plans.append((cont, cont_expr, pulse, actuators))
        converted.append(cont)

    # Sensor Actuator so funciona se o actuator lido tambem foi convertido.
    done_acts = {act.name for _c, _e, _p, acts in plans for act, owner, _code in acts if owner == ob}
    bad = {c for c, refs in act_refs.items() if any(r not in done_acts for r in refs)}
    if bad - _skip:
        return convert_object(ob, classname, component, _skip | bad)

    # Mesma ordem da engine: sensores, depois controllers, depois actuators.
    # Assim nenhum sensor enxerga uma mudanca feita por actuator no mesmo frame.
    uses_hits = any(re.search(r"\bhits\b", expr) for expr, _orig in sensor_exprs.values())
    start_extra = "        self.object.collisionCallbacks.append(self._on_hit)\n" if uses_hits else ""
    out = []
    for name, var in sorted(foreign.items()):
        # Bricks ligados de outro objeto: some se o objeto for removido.
        out.append("        %s = scene.objects.get(%r)" % (var, name))
        if name in foreign_hits:
            out.append("        hits_%s = self._take(%s)" % (var, var))
            # Registra o callback ja no start (a engine escuta colisoes desde o primeiro frame).
            start_extra += "        self._take(self.object.scene.objects.get(%r))\n" % name
    out.append("        # Sensores")
    if uses_hits:
        # Colisoes do passo de fisica anterior, como o Collision sensor.
        out.append("        hits, self._hits = self._hits, []")
    one_shot = {cont.name: not all(code[1] and not any(_FIRE in line for line in code[0])
                                   for _act, _owner, code in actuators)
                for cont, _expr, _pulse, actuators in plans}
    all_states = 0
    for cont, _expr, _pulse, _acts in plans:
        all_states |= 1 << (cont.states - 1)
    for sname, (expr, orig) in sensor_exprs.items():
        # Sensor so e avaliado com algum controller dele no estado ativo (Delay/Near contam certo).
        raw, lines, resets = sensor_trigs[sname]
        if resets and sensor_masks[sname] != all_states:
            # Fora do estado o sensor e desligado; ao voltar ele recomeca do zero, como na engine.
            out.append("        if not state & %d:" % sensor_masks[sname])
            out += ["            self._ticks.pop(%r, None)" % k for k in resets]
        log_s, log_owner = sensor_logs.get(sname, (None, None))
        if log_s is not None and all(_owns(converted, c) for c in log_s.controllers if c.active):
            # Log de teclas: a engine grava sempre que o sensor roda, antes de avalia-lo. Se algum
            # controller ativo do sensor nao foi convertido, o brick continua rodando e ele mesmo grava.
            cond = "state & %d" % sensor_masks[sname]
            if log_owner != ob:
                cond += " and %s is not None" % foreign[log_owner.name]
            out.append("        if %s:  # log de teclas do sensor '%s'" % (cond, orig))
            out.append("            " + on(log_owner, "self._key_log(ob, %r, %r)" % (log_s.log, log_s.target)))
        out.append("        %s = bool(state & %d) and (%s)  # sensor '%s'" %
                   (raw, sensor_masks[sname], expr, orig))
        # Evento do sensor (sem curto-circuito: a contagem de cada sensor anda todo frame, como na engine).
        out += ["        " + line for line in lines]

    out.append("\n        # Controllers (so rodam no estado deles)")
    for cont, cont_expr, pulse, actuators in plans:
        cname = _ident(cont.name, "c")
        out.append("        # controller '%s' (%s, estado %d)" % (cont.name, cont.type, cont.states))
        trig = pulse[0]
        if len(pulse) > 1:
            trig = cname + "_t"
            out.append("        %s = %s" % (trig, " | ".join(pulse)))
        out.append("        %s = self._latch(%r, bool(state & %d), %s, %s)" % (
            cname, cont.name, 1 << (cont.states - 1), cont_expr, trig))
        if one_shot[cont.name]:
            # Todo evento de sensor faz o controller reenviar o resultado aos actuators.
            out.append("        %s_fire = %s & %s" % (cname, cname, trig))
        if any(code[2] for _act, _owner, code in actuators):
            out.append("        %s_off = self._fall(%r, %s)" % (cname, cont.name, cname))

    out.append("\n        if self._debug_on:")
    for sname, (_expr, orig) in sensor_exprs.items():
        out.append("            self._debug(%r, %s)" % ("sensor " + orig, sname))
    for cont, _expr, _pulse, _acts in plans:
        out.append("            self._debug(%r, %s)" % ("controller " + cont.name, _ident(cont.name, "c")))
    if not sensor_exprs and not plans:
        out.append("            pass")

    out.append("\n        # Actuators")
    if watched:
        out.append("        self._act_on = {}")
    if watched_done:
        out.append("        self._act_done = {}")
    # A engine roda os actuators de um objeto na ordem da pilha de actuators dele, nao na dos controllers.
    stack = {a.name: i for i, a in enumerate(ob.game.actuators)}
    flat = [(cont, act, owner, code) for cont, _expr, _pulse, actuators in plans for act, owner, code in actuators]
    flat.sort(key=lambda item: (item[2] != ob, stack.get(item[1].name, 0) if item[2] == ob else 0))
    for cont, act, owner, code in flat:
        cname = _ident(cont.name, "c")
        lines, continuous = code[:2]
        cond = cname if continuous else cname + "_fire"
        if owner != ob:
            cond += " and %s is not None" % foreign[owner.name]
        if code[4]:
            # Roda todo frame: _ON e o nivel do controller e _FIRE o pulso positivo dele.
            out.append("        # actuator '%s' <- controller '%s' (todo frame)" % (act.name, cont.name))
            pad = "        "
            if owner != ob:
                out.append("        if %s is not None:" % foreign[owner.name])
                pad += "    "
            live = "bool(state & %d)" % (1 << (cont.states - 1))
            out += [pad + line.replace(_ON, cname).replace(_FIRE, cname + "_fire").replace(_LIVE, live)
                    for line in lines]
        else:
            out.append("        if %s:  # actuator '%s' <- controller '%s'" % (cond, act.name, cont.name))
            out += ["            " + line.replace(_FIRE, cname + "_fire") for line in lines]
        if code[2]:
            off = cname + "_off"
            if owner != ob:
                off += " and %s is not None" % foreign[owner.name]
            out.append("        if %s:  # pulso negativo de '%s'" % (off, act.name))
            out += ["            " + line for line in code[2]]
        if owner == ob and act.name in watched:
            # Estado lido pelos sensores Actuator no proximo frame.
            out.append("        if %s:" % (code[3] or cond))
            out.append("            self._act_on[%r] = True" % act.name)
        if owner == ob and act.name in watched_done and code[5]:
            # Pulso de concluido lido pelos sensores Actuator (modo Concluido) no proximo frame.
            out.append("        if %s:" % code[5])
            out.append("            self._act_done[%r] = True" % act.name)

    if _SND3D[0] and any("self._snd_play(" in line for line in out):
        out.append("        self._snd_update()")

    for todo in todos:
        out.append("        # TODO: controller %s (nao convertido, brick continua ativo)" % todo)

    if not component:
        mask = 0
        for cont in converted:
            mask |= 1 << (cont.states - 1)
        out.append(_RUNNER % {"classname": classname, "mask": mask})
    body = "\n".join(out)
    if uses_hits or "self._take(" in body:
        sensor_objs = sorted(o.name for o in bpy.data.objects if o.game.physics_type == 'SENSOR')
        start_extra += "        self._sensor_objs = frozenset(%r)\n" % (sensor_objs,)
    if "self._near(" in body or "self._radar(" in body:
        # Nome -> raio da esfera de colisao (0 para as outras formas): o Near da engine e uma esfera fisica
        # e dispara quando ela toca a forma do outro objeto, nao o centro dele.
        actors = {o.name: _sphere_radius(o) for o in bpy.data.objects if o.game.use_actor}
        actors = dict(sorted(actors.items()))
        start_extra += "        self._actors = %r\n" % (actors,)
    if "child=True" in body:
        # Action com Child: acao propria de cada objeto (o que a engine le do objeto Blender do filho).
        child_actions = {o.name: o.animation_data.action.name + (
            " [%s]" % o.animation_data.action.library.name if o.animation_data.action.library else "")
            for o in bpy.data.objects if o.animation_data and o.animation_data.action}
        start_extra += "        self._child_actions = %r\n" % (child_actions,)
    if "self._track_parent(" in body:
        # Pai e orientacao local inicial dele (a engine guarda no carregamento), por dono do actuator.
        for own in sorted(set(re.findall(r"self\._track_parent\([^\n]*own=(\w+)\)", body))):
            start_extra += "        self._plm_init(%s)\n" % (
                "self.object" if own == "ob" else "self.object.scene.objects.get(%r)" % next(
                    n for n, v in foreign.items() if v == own))
    awake = ""
    if _PRELOAD:
        # Scene com Preload: a cena comeca a ser preparada um quadro antes do start().
        awake = "    def awake(self, args):\n" + "".join("        %s\n" % call for call in _PRELOAD) + "\n"
    # Helpers usados no update(), mais os que esses helpers chamam.
    used = [name for name in _EXTRA if "self.%s(" % name in body]
    for name in used:
        used += [n for n in _EXTRA if n not in used and "self.%s(" % n in _EXTRA[name]]
    extra = "".join(text for name, text in _EXTRA.items() if name in used)
    header = _HEADER % {"obname": ob.name, "classname": classname, "start_extra": start_extra, "awake": awake,
                        "base": "types.KX_PythonComponent" if component else "object",
                        "args": _args_source(), "args_start": _args_start(),
                        # A engine roda o start() no 1o quadro e o update() so a partir do 2o; os bricks
                        # ja agem no 1o. Chamar o update() no fim do start() mantem o mesmo quadro.
                        "first_update": "        self.update()\n" if component else "",
                        "extra": extra}
    return header + "\n" + body + "\n", converted, todos


# Propriedade do objeto com os bricks que a conversao desativou: {objeto convertido: {tipo: [nomes]}}.
_OFF_PROP = "logic_to_python_off"


def _reactivate(ob):
    """Reativa os bricks que uma conversao anterior de ob desativou, para converter de novo."""
    found = False
    for o in bpy.data.objects:
        record = o.get(_OFF_PROP)
        if record is None or ob.name not in record:
            continue
        found = True
        record = record.to_dict()
        names = record.pop(ob.name)
        for kind, bricks in (("s", o.game.sensors), ("c", o.game.controllers), ("a", o.game.actuators)):
            for b in bricks:
                if b.name in names.get(kind, ()):
                    b.active = True
        if record:
            o[_OFF_PROP] = record
        else:
            del o[_OFF_PROP]
    conts = [c for c in ob.game.controllers if not c.name.startswith("LC_state_")]
    if not found and conts and not any(c.active for c in conts):
        # Convertido antes de existir o registro: todos os controllers estao desativados.
        for c in conts:
            c.active = True
            for a in c.actuators:
                a.active = True
        for s in (s for o in bpy.data.objects for s in o.game.sensors):
            if any(_owns(conts, c) for c in s.controllers):
                s.active = True


def _sphere_radius(o):
    """Raio da esfera de colisao do objeto no jogo, ou 0 se a forma nao e esfera."""
    game = o.game
    if game.use_collision_bounds:
        sphere = game.collision_bounds_type == 'SPHERE'
    else:
        # Sem Collision Bounds a engine usa esfera nos objetos dinamicos e malha nos demais.
        sphere = game.physics_type in {'DYNAMIC', 'RIGID_BODY', 'CHARACTER'}
    return round(game.radius * abs(o.matrix_world.to_scale().x), 4) if sphere else 0.0


def _class_name(obname):
    words = re.findall(r"[A-Za-z0-9]+", obname)
    name = "".join(w[:1].upper() + w[1:] for w in words) or "Object"
    if name[0].isdigit():
        name = "Ob" + name
    return name + "Logic"


class LOGIC_OT_convert_to_component(Operator):
    """Converte os logic bricks do objeto ativo num Python Component """ \
        """(bricks convertidos sao desativados, nao apagados)"""
    bl_idname = "logic.convert_to_component"
    bl_label = "Convert Logic Bricks to Python Component"
    bl_options = {'REGISTER', 'UNDO'}

    disable_originals: BoolProperty(
        name="Disable Converted Bricks",
        description="Disables the converted bricks so they do not run alongside the component",
        default=True,
    )
    mode: EnumProperty(
        name="Mode",
        items=(
            ('COMPONENT', "Python Component", "Registers a KX_PythonComponent on the object"),
            ('MODULE', "Always + Python (Module)",
             "Always sensor linked to a Python controller in module mode (module.main)"),
            ('SCRIPT', "Always + Python (Script)",
             "Always sensor linked to a Python controller with a script text that calls the module"),
        ),
        default='COMPONENT',
    )
    module_name: StringProperty(
        name="Module",
        description="Name of the generated .py text (empty = <object>_logic)",
    )

    @classmethod
    def poll(cls, context):
        ob = context.active_object
        return ob is not None and len(ob.game.controllers) > 0

    def execute(self, context):
        ob = context.active_object
        module = self.module_name or re.sub(r"\W", "_", ob.name).lower() + "_logic"
        classname = _class_name(ob.name)

        component = self.mode == 'COMPONENT'
        _reactivate(ob)
        code, converted, todos = convert_object(ob, classname, component)
        if not converted:
            self.report({'WARNING'}, "%s: %s" % (tip_("Nothing converted"), "; ".join(todos)) if todos else
                        tip_("Nothing converted: no active controller with a linked sensor"))
            return {'CANCELLED'}

        filename = module + ".py"
        text = bpy.data.texts.get(filename) or bpy.data.texts.new(filename)
        text.from_string(code)

        if not component:
            self._add_runner(ob, module, converted)

        import_name = "%s.%s" % (module, classname)
        already = any(c.module == module and c.name == classname for c in ob.game.components)
        if component and not already:
            ret = bpy.ops.logic.python_component_register(component_name=import_name)
            if 'FINISHED' not in ret:
                self.report({'ERROR'}, tip_("Code generated in %s, but registering the component failed") % filename)
                return {'CANCELLED'}

        if self.disable_originals:
            was_on = {(o.name, kind, b.name) for o in bpy.data.objects for kind, bricks in (
                ("s", o.game.sensors), ("c", o.game.controllers), ("a", o.game.actuators)) for b in bricks if b.active}
            for cont in converted:
                cont.active = False
            # Sensor/actuator so e desativado se todos os controllers ligados foram convertidos;
            # os soltos do proprio objeto (sem controller) nao fazem nada e tambem saem.
            for s in (s for o in bpy.data.objects for s in o.game.sensors):
                links = list(s.controllers)
                if not links and _key_logs(s):
                    # Keyboard sem controller que grava o texto digitado: a engine roda esse sensor
                    # mesmo solto (BL_ConvertSensors), entao ele fica ativo como brick.
                    continue
                if (links and all(_owns(converted, c) for c in links)) or (not links and _owns(ob.game.sensors, s)):
                    s.active = False
            all_conts = [c for o in bpy.data.objects for c in o.game.controllers]
            for a in (a for o in bpy.data.objects for a in o.game.actuators):
                links = [c for c in all_conts if _owns(c.actuators, a)]
                if (links and all(_owns(converted, c) for c in links)) or (not links and _owns(ob.game.actuators, a)):
                    a.active = False
            # Guarda o que esta conversao desativou: converter de novo reativa so esses bricks.
            for o in bpy.data.objects:
                off = {kind: [b.name for b in bricks if not b.active and (o.name, kind, b.name) in was_on]
                       for kind, bricks in (("s", o.game.sensors), ("c", o.game.controllers),
                                            ("a", o.game.actuators))}
                if any(off.values()):
                    record = o.get(_OFF_PROP)
                    record = record.to_dict() if record is not None else {}
                    record[ob.name] = {kind: names for kind, names in off.items() if names}
                    o[_OFF_PROP] = record

        msg = tip_("%d controller(s) converted into %s") % (len(converted), filename)
        if todos:
            msg += tip_("; %d pending (see TODO in the text)") % len(todos)
            for t in todos:
                print("logic.convert_to_component: pendente -", t)
        self.report({'WARNING'} if todos else {'INFO'}, msg)
        return {'FINISHED'}

    def _add_runner(self, ob, module, converted):
        """Always (pulso continuo) + um controller Python LC_state_<n> por estado usado."""
        game = ob.game
        sens = next((s for s in game.sensors if s.name == "LC_always"), None)
        if sens is None:
            bpy.ops.logic.sensor_add(type='ALWAYS', name="LC_always", object=ob.name)
            sens = game.sensors[-1]
        sens.use_pulse_true_level = True
        sens.tick_skip = 0
        sens.active = True
        if self.mode == 'SCRIPT':
            name = module + "_run.py"
            runner = bpy.data.texts.get(name) or bpy.data.texts.new(name)
            runner.from_string("from Range import logic\nimport %s\n\n%s.main(logic.getCurrentController())\n"
                               % (module, module))
        for state in sorted(set(c.states for c in converted)):
            cname = "LC_state_%d" % state
            cont = next((c for c in game.controllers if c.name == cname), None)
            if cont is None:
                bpy.ops.logic.controller_add(type='PYTHON', name=cname, object=ob.name)
                cont = game.controllers[-1]
            cont.states = state
            cont.use_priority = True
            if self.mode == 'SCRIPT':
                cont.mode = 'SCRIPT'
                cont.text = runner
            else:
                cont.mode = 'MODULE'
                cont.module = module + ".main"
            cont.active = True
            sens.link(cont)


classes = (
    LOGIC_OT_convert_to_component,
)
