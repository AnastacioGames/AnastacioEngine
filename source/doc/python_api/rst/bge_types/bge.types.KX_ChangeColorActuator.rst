KX_ChangeColorActuator(SCA_IActuator)
=====================================

base class --- :class:`SCA_IActuator`

.. class:: KX_ChangeColorActuator(SCA_IActuator)

   Changes the color of the object that owns the actuator. Negative events do nothing.

   .. attribute:: color

      The color applied to the object (RGBA).

      :type: :class:`mathutils.Vector` (4 values)

   .. attribute:: useLerp

      When True the object color moves toward :attr:`color` by :attr:`lerp` each time the actuator runs, instead of jumping to it.

      :type: boolean

   .. attribute:: lerp

      Interpolation factor used when :attr:`useLerp` is True. Range 0.1 to 1.0.

      :type: float

