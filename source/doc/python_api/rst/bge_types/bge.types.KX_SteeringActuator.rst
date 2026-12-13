KX_SteeringActuator(SCA_IActuator)
==================================

base class --- :class:`SCA_IActuator`

.. class:: KX_SteeringActuator(SCA_IActuator)

   Steering Actuator for navigation.

   .. attribute:: behavior

      The steering behavior to use.

      :type: one of :ref:`these constants <logic-steering-actuator>`

   .. attribute:: velocity

      Velocity magnitude

      :type: float

   .. attribute:: acceleration

      Max acceleration

      :type: float

   .. attribute:: turnspeed

      Max turn speed

      :type: float

   .. attribute:: distance

      Relax distance

      :type: float

   .. attribute:: target

      Target object

      :type: :class:`KX_GameObject`

   .. attribute:: navmesh

      Navigation mesh

      :type: :class:`KX_GameObject`

   .. attribute:: selfterminated

      Terminate when target is reached

      :type: boolean

   .. attribute:: enableVisualization

      Enable debug visualization

      :type: boolean

   .. attribute:: pathUpdatePeriod

      Path update period

      :type: int
   .. attribute:: path

      Path point list.

      :type: list of :class:`mathutils.Vector`

   .. attribute:: facingMode

      How the actuator faces the object, clamped to 0 .. 6: 0 no facing (the object's own Y axis), 1 track X, 2 track Y, 3 track Z, 4 track -X, 5 track -Y, 6 track -Z (the Facing option of the actuator).

      :type: int

   .. attribute:: lockZVelocity

      Keep the Z velocity unchanged.

      :type: boolean

   .. attribute:: steeringVec

      The steering vector of the last update (read-only).

      :type: :class:`mathutils.Vector` (read only)
