KX_MicrophoneSensor(SCA_ISensor)
================================

base class --- :class:`SCA_ISensor`

.. class:: KX_MicrophoneSensor(SCA_ISensor)

   Reacts to the level of the microphone. The first evaluation turns the microphone on; it is released when the sensor is deleted. Levels are in the range 0.0 to 1.0.

   .. attribute:: mode

      What makes the sensor positive. Range 0 to 2:

      * 0 - talking: the level is above :attr:`threshold` (and stays positive for :attr:`hold` seconds after it drops);
      * 1 - peak: a single pulse when the peak passes :attr:`threshold` (a clap or a blow); it arms again when the peak falls under 70% of the threshold;
      * 2 - silence: the level stayed under :attr:`threshold` for :attr:`hold` seconds.

      :type: integer

   .. attribute:: threshold

      Level that separates sound from silence. Range 0.0 to 1.0.

      :type: float

   .. attribute:: hold

      Time in seconds used by the talking and silence modes. Range 0.0 to 60.0.

      :type: float

   .. attribute:: propName

      Name of a float property of the owner object that receives the current :attr:`level` every evaluation. Empty to disable (up to 64 characters).

      :type: string

   .. attribute:: level

      Current microphone level, 0.0 to 1.0 (read-only).

      :type: float

   .. attribute:: peak

      Current microphone peak, 0.0 to 1.0 (read-only).

      :type: float

