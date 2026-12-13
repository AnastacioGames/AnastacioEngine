KX_MovementSensor(SCA_ISensor)
==============================

base class --- :class:`SCA_ISensor`

.. class:: KX_MovementSensor(SCA_ISensor)

   Detects when the owner object moves more than a threshold between two evaluations, along one axis or any axis. Positive when the movement starts, negative when it stops.

   .. attribute:: threshold

      Minimum position change between two evaluations that counts as movement. Range 0.001 to 10000.0.

      :type: float

   .. attribute:: axis

      Axis that is checked. Range 0 to 6:

      * 0, 1, 2 - movement toward +X, +Y or +Z;
      * 3, 4, 5 - movement toward -X, -Y or -Z;
      * 6 - movement in any direction on any axis.

      :type: integer

