KX_VoiceActuator(SCA_IActuator)
===============================

base class --- :class:`SCA_IActuator`

.. class:: KX_VoiceActuator(SCA_IActuator)

   Records, plays back and saves the microphone voice, and plays it live. The constants for :attr:`mode` are not exposed in :mod:`bge.logic`; use the integer values listed there.

   .. attribute:: mode

      What the actuator does. Range 0 to 4:

      * 0 - record from the microphone (with :attr:`maxSeconds` 0 it records while the sensor is on, otherwise until that time is reached);
      * 1 - play the recording of :attr:`slot` (ends when the playback finishes);
      * 2 - play the microphone live, while the sensor is on;
      * 3 - stop the live voice;
      * 4 - save the recording of :attr:`slot` as ``<slot>.wav``.

      :type: integer

   .. attribute:: slot

      Name of the recording (1 to 64 characters).

      :type: string

   .. attribute:: effect

      Voice effect preset used when playing (1 to 32 characters, default ``NONE``).

      :type: string

   .. attribute:: amount

      Amount of the effect. Range 0.0 to 1.0.

      :type: float

   .. attribute:: volume

      Playback volume. Range 0.0 to 4.0.

      :type: float

   .. attribute:: maxSeconds

      Maximum recording time in seconds. Range 0.0 to 600.0; 0 means no limit (record while the sensor is on).

      :type: float

   .. attribute:: useReverb

      Applies reverb to the played voice.

      :type: boolean

