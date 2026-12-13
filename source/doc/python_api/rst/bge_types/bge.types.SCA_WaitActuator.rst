SCA_WaitActuator(SCA_IActuator)
===============================

base class --- :class:`SCA_IActuator`

.. class:: SCA_WaitActuator(SCA_IActuator)

   Waits for ``duration`` seconds after a positive event and then ends. Negative pulses neither start nor stop the wait.

   .. attribute:: duration

      Time to wait, in seconds. Range 0.0 to 100000.0.

      :type: float

   .. attribute:: useRestart

      When True, a new positive event while waiting restarts the count.

      :type: boolean

   .. attribute:: waiting

      True while the wait is in progress (read-only).

      :type: boolean

   .. attribute:: elapsed

      Seconds since the wait started; 0.0 when not waiting (read-only).

      :type: float

