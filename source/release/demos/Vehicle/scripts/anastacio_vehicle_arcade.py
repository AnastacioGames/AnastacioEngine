# -*- coding: utf-8 -*-
"""Controle arcade nativo. Anexe em lugar de VehiclePlayerComponent.

Requer vehicle_player_component.py na mesma pasta/textos do projeto.
Extraído do RolimaRacer: direção e roll influence por velocidade (km/h),
drift, mini-turbo/boost, downforce e estabilização. Tudo além da curva de
direção vem desligado. Motor, freios e montagem continuam no controlador
nativo; não cria veículo. Pontuação, HUD e regras de corrida ficam no jogo:
leia as propriedades arcade_drifting e arcade_boost do chassi.
"""
from collections import OrderedDict
import math
import Range
from Range.args import Bool, Float, Text
from vehicle_player_component import VehiclePlayerComponent


class AnastacioVehicleArcade(VehiclePlayerComponent):
    args = OrderedDict(VehiclePlayerComponent.args)
    args.update([
        ('C_Header /Arcade/AUTO', True),
        ('Arcade Steering Reduction', Float(0.7, min=0, max=1,
            tip='Redução máxima da direção; usa a curva do RolimaRacer entre 20 e 120 km/h.')),
        ('C_Header /Arcade Roll/MOD_PHYSICS', False),
        ('Arcade Roll Influence', Bool(False, tip='Varia o roll influence das rodas entre 20 e 120 km/h.')),
        ('Roll Influence Low', Float(0.1, min=0, show_if='Arcade Roll Influence', tip='Valor até 20 km/h; use o mesmo das rodas no painel Vehicle.')),
        ('Roll Influence High', Float(0.05, min=0, show_if='Arcade Roll Influence', tip='Valor a partir de 120 km/h.')),
        ('C_Header /Arcade Drift/FORCE_VORTEX', False),
        ('Arcade Drift', Bool(False, tip='Com o freio de mão acima de 10 km/h, reduz o atrito dos pneus. Acelerando acima de 15 km/h não freia as rodas.')),
        ('Auto Drift', Bool(False, show_if='Arcade Drift', tip='Inicia o drift em curva fechada acima de 35 km/h.')),
        ('Front Tyre Friction', Float(10.5, min=0, show_if='Arcade Drift', tip='Atrito normal das rodas de direção; use o do painel Vehicle (10,5 se vazio).')),
        ('Rear Tyre Friction', Float(10.5, min=0, show_if='Arcade Drift', tip='Atrito normal das demais rodas.')),
        ('Drift Front Grip', Float(0.95, min=0, show_if='Arcade Drift', tip='Multiplicador do atrito dianteiro durante o drift.')),
        ('Drift Rear Grip', Float(0.35, min=0, show_if='Arcade Drift', tip='Multiplicador do atrito traseiro durante o drift.')),
        ('Drift Power', Float(1.2, min=1, show_if='Arcade Drift', tip='Multiplicador da força do motor durante o drift.')),
        ('Mini Turbo', Bool(False, show_if='Arcade Drift', tip='Soltar um drift de mais de 0,8 s dá impulso pelo mesmo tempo (até 3,5 s).')),
        ('Mini Turbo Power', Float(1.8, min=1, show_if='Arcade Drift', tip='Multiplicador da força do motor no mini-turbo.')),
        ('C_Header /Arcade Boost/FORCE_FORCE', False),
        ('Arcade Boost', Bool(False, tip='Libera o boost pela tecla, por set_boost() ou set_commands(boost=True).')),
        ('Boost Power', Float(1.4, min=1, show_if='Arcade Boost', tip='Multiplicador da força do motor no boost.')),
        ('Boost Key', Text('LEFTCTRLKEY', show_if='Arcade Boost', tip='Nome da tecla Range.events; ignorada enquanto houver comandos externos.')),
        ('C_Header /Arcade Stability/MOD_PHYSICS', False),
        ('Downforce', Float(0.0, min=0, tip='Força para baixo (N por m/s de velocidade) com rodas no chão. Zero desliga; o RolimaRacer usa 8.')),
        ('Air Stabilization', Float(0.0, min=0, tip='Torque que nivela o chassi com todas as rodas no ar, escalado pela massa. Zero desliga.')),
        ('Slide Correction', Float(0.0, min=0, tip='Torque que alinha o carro à direção do movimento quando desliza de lado, fora do drift. Zero desliga.')),
        ('Yaw Assist', Bool(False, tip='Limita o giro (2,5 rad/s; 3,5 no drift) e amortece o giro contrário ao contraesterço.')),
    ])

    def start(self, args):
        self._arcade_signature = None
        self._commands = None
        self._boost = False
        self._roll_applied = None
        self._friction_applied = None
        self._steer_input = 0.0
        self._throttle_input = 0.0
        self._handbrake_input = 0.0
        self._clear_drift_state()
        super().start(args)
        if self._vehicle is not None:
            self._refresh_arcade_curves()

    def _clear_drift_state(self):
        self._drifting = False
        self._drift_time = 0.0
        self._turbo_time = 0.0

    def reset_assists(self):
        """Respawn/pausa de corrida: encerra drift, mini-turbo e boost externo."""
        self._clear_drift_state()
        self._boost = False
        if self._vehicle is not None and self._friction_applied is not None:
            self._apply_friction()

    def set_boost(self, active):
        """Liga/desliga o boost (exige Arcade Boost). Persiste até a próxima chamada."""
        self._boost = bool(active)

    def _refresh_arcade_curves(self):
        reduction = min(1.0, max(0.0, float(self._args['Arcade Steering Reduction'])))
        low = max(0.0, float(self._args.get('Roll Influence Low', 0.1)))
        high = max(0.0, float(self._args.get('Roll Influence High', 0.05)))
        signature = (reduction, low, high)
        if signature == self._arcade_signature:
            return
        factors = [min(1.0, max(0.0, (speed - 20.0) / 100.0))
                   for speed in range(250)]
        self._arcade_steer_lut = [1.0 - factor * reduction for factor in factors]
        self._arcade_roll_lut = [low + (high - low) * factor for factor in factors]
        self._arcade_signature = signature

    def update_args(self, args):
        super().update_args(args)
        if self._vehicle is not None:
            self._refresh_arcade_curves()
            # Atritos base ou ajuste do drift podem ter mudado: reenvia no próximo quadro.
            if self._friction_applied is not None:
                self._apply_friction()

    def _arcade_speed_index(self):
        return min(249, int(abs(self._vehicle.getCurrentSpeedKmh())))

    def _speed_steering_factor(self):
        return self._arcade_steer_lut[self._arcade_speed_index()]

    def set_commands(self, throttle=0.0, steering=0.0, brake=0.0, handbrake=False, boost=False):
        """Comandos normalizados para IA/input por jogador; throttle negativo = ré.

        Persistem até a próxima chamada. clear_commands devolve ao teclado/gamepad.
        Sinal da direção segue o básico: +1 esquerda, -1 direita.
        Freio 0..1 multiplica Brake Force; freio de mão usa Handbrake Force.
        """
        values = [float(throttle), float(steering), float(brake)]
        if not all(math.isfinite(value) for value in values):
            raise ValueError('Comandos devem ser finitos.')
        self._commands = (max(-1.0, min(1.0, values[0])),
                          max(-1.0, min(1.0, values[1])),
                          max(0.0, min(1.0, values[2])), bool(handbrake))
        self._boost = bool(boost)

    def clear_commands(self):
        self._commands = None
        self._boost = False

    def _read_input(self):
        if self._commands is None:
            values = super()._read_input()
        else:
            throttle, steering, brake, handbrake = self._commands
            values = (throttle, steering, brake * float(self._args['Brake Force']),
                      float(self._args['Handbrake Force']) if handbrake else 0.0)
        self._throttle_input, self._steer_input = values[0], values[1]
        self._handbrake_input = values[3]
        return values

    def _gas_input(self):
        if self._commands is not None:
            return max(0.0, self._commands[0])
        return super()._gas_input()

    def _back_input(self):
        if self._commands is not None:
            return max(0.0, -self._commands[0])
        return super()._back_input()

    # -- Boost -----------------------------------------------------------------
    def _power_multiplier(self):
        power = 1.0
        if self._args.get('Arcade Boost', False):
            active = self._boost
            if not active and self._commands is None:
                active = self._held(self._key_arg('Boost Key', 'LEFTCTRLKEY'))
            if active:
                power = float(self._args['Boost Power'])
        if self._drifting:
            power = max(power, float(self._args['Drift Power']))
        if self._turbo_time > 0.0:
            power = max(power, float(self._args['Mini Turbo Power']))
        return power

    def _compute_engine_force(self, throttle):
        force = super()._compute_engine_force(throttle)
        # Sem acelerador a força é o freio motor: não multiplicar.
        power = self._power_multiplier() if throttle != 0.0 else 1.0
        self.object['arcade_boost'] = power > 1.0
        return force * power

    # -- Drift -----------------------------------------------------------------
    def _update_drift(self, handbrake):
        dt = Range.logic.deltaTime()
        self._turbo_time = max(0.0, self._turbo_time - dt)
        if not self._args.get('Arcade Drift', False):
            self._clear_drift_state()
            return
        speed = abs(self._vehicle.getCurrentSpeedKmh())
        wanted = handbrake > 0.0
        if not wanted and self._args.get('Auto Drift', False):
            steer = abs(self._steer_input)
            wanted = (steer > 0.65 and speed > 35.0) or (self._drifting and steer > 0.1 and speed > 25.0)
        drifting = wanted and speed > 10.0
        if drifting:
            self._drift_time += dt
        else:
            if self._drifting and self._drift_time > 0.8:
                self._turbo_time = min(self._drift_time, 3.5)
            self._drift_time = 0.0
        if not self._args.get('Mini Turbo', False):
            self._turbo_time = 0.0
        self._drifting = drifting

    def _apply_friction(self):
        front = float(self._args['Front Tyre Friction'])
        rear = float(self._args['Rear Tyre Friction'])
        if self._drifting:
            front *= float(self._args['Drift Front Grip'])
            rear *= float(self._args['Drift Rear Grip'])
        wanted = tuple(front if i in self._steering_wheels else rear for i in range(self._num_wheels))
        if wanted != self._friction_applied:
            for index, friction in enumerate(wanted):
                self._vehicle.setTyreFriction(friction, index)
            self._friction_applied = wanted

    def _apply_roll_influence(self):
        if self._args.get('Arcade Roll Influence', False):
            value = self._arcade_roll_lut[self._arcade_speed_index()]
        elif self._roll_applied is not None:
            value = self._arcade_roll_lut[0]
        else:
            return
        if self._roll_applied is None or abs(value - self._roll_applied) > 1e-4:
            for index in range(self._num_wheels):
                self._vehicle.setRollInfluence(value, index)
            self._roll_applied = value
        if not self._args.get('Arcade Roll Influence', False):
            self._roll_applied = None

    def _apply_braking(self, brake_force, handbrake_force):
        self._update_drift(handbrake_force)
        # Só toca no atrito se o drift for usado; desligado ao vivo, restaura o normal.
        if self._args.get('Arcade Drift', False) or self._friction_applied is not None:
            self._apply_friction()
        if self._drifting and self._throttle_input != 0.0 and abs(self._vehicle.getCurrentSpeedKmh()) >= 15.0:
            handbrake_force = 0.0
        super()._apply_braking(brake_force, handbrake_force)
        self._apply_roll_influence()
        self.object['arcade_drifting'] = self._drifting

    # -- Estabilidade ----------------------------------------------------------
    def _apply_balance(self, steering):
        super()._apply_balance(steering)
        downforce = float(self._args.get('Downforce', 0.0))
        air = float(self._args.get('Air Stabilization', 0.0))
        slide = float(self._args.get('Slide Correction', 0.0))
        yaw_assist = self._args.get('Yaw Assist', False)
        if not (downforce or air or slide or yaw_assist):
            return
        grounded = any(self._vehicle.getWheelState(i)['isInContact'] for i in range(self._num_wheels))
        right_index, up_index, forward_index = self._vehicle.getCoordinateSystem()
        orientation = self.object.worldOrientation
        up = orientation.col[up_index]
        forward = orientation.col[forward_index]
        velocity = self.object.worldLinearVelocity

        if not grounded:
            if air:
                # Mola até o "para cima" do mundo, com amortecimento fora do eixo vertical.
                level = up.cross((0.0, 0.0, 1.0))
                spin = self.object.worldAngularVelocity.copy()
                spin -= up * spin.dot(up)
                self.object.applyTorque((level - spin * 0.25) * air * self.object.mass, False)
            return

        speed = velocity.length
        if downforce and speed > 1.0:
            self.object.applyForce(up * (-speed * downforce), False)
        along = velocity.dot(forward)
        if slide and not self._drifting and self._handbrake_input == 0.0:
            planar = velocity - up * velocity.dot(up)
            axis = forward if along >= 0.0 else -forward
            if abs(along) > 2.0 and abs(velocity.dot(orientation.col[right_index])) > 1.0:
                self.object.applyTorque(axis.cross(planar) * slide * self.object.mass * 0.2, False)
        if yaw_assist:
            angular = self.object.worldAngularVelocity.copy()
            rate = angular.dot(up)
            limit = 3.5 if self._drifting else 2.5
            new_rate = min(limit, max(-limit, rate))
            # Direção positiva = esquerda = giro positivo em torno de "up" andando para frente.
            turn = steering * float(self._args['Steering Sign'])
            travel = math.copysign(1.0, self._vehicle.getCurrentSpeedKmh()) * self._engine_sign()
            if travel * turn * new_rate < -0.1:
                new_rate *= 1.0 - min(8.0 * Range.logic.deltaTime(), 1.0)
            if new_rate != rate:
                self.object.worldAngularVelocity = angular + up * (new_rate - rate)

    class Editor(VehiclePlayerComponent.Editor):
        def warnings(self, obj, comp):
            for warning in super().warnings(obj, comp):
                yield warning
            for other in obj.game.components:
                if other.as_pointer() != comp.as_pointer() and other.name == 'AnastacioVehicleArcade':
                    yield 'Use apenas um controlador arcade por chassi.'
