SCA_ActuatorSensor(SCA_ISensor)
===============================

base class --- :class:`SCA_ISensor`

.. class:: SCA_ActuatorSensor(SCA_ISensor)

   Actuator sensor detect change in actuator state of the parent object.
   It generates a positive pulse if the corresponding actuator is activated
   and a negative pulse if the actuator is deactivated.

   .. attribute:: actuator

      the name of the actuator that the sensor is monitoring.

      :type: string

   .. attribute:: mode

      What the sensor reports: 0 is positive while the actuator is active, 1 gives a one tick positive pulse after the actuator finished its job.

      :type: int
