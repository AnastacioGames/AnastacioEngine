KX_Speaker(KX_GameObject)
=========================

base class --- :class:`KX_GameObject`

.. class:: KX_Speaker(KX_GameObject)

   A speaker object that plays a sound in the scene. It has all the attributes and methods of :class:`KX_GameObject`.

   .. method:: Play()

      Starts the sound. If it is paused it resumes; if it is already playing nothing happens.

   .. method:: Restart()

      Goes back to the starting position when playing; resumes when paused; starts the sound otherwise.

   .. method:: Pause()

      Pauses the sound.

   .. method:: Stop()

      Stops the sound. A later :meth:`Play` starts it again.

   .. method:: SetSound(sound, cache=False)

      Changes the sound of the speaker and stops the one that was playing.

      :arg sound: the new sound.
      :type sound: ``aud.Sound``
      :arg cache: when True the sound is cached in memory.
      :type cache: boolean

   .. method:: SetEffect(effectType, filterType=0)

      Applies a sound effect (and optionally a filter) to the playing sound. From then on the script owns the effect and reverb areas no longer change this speaker.

      :arg effectType: effect type (the same numbers returned by :meth:`GetActiveEffect`).
      :type effectType: integer
      :arg filterType: filter type (the numbers returned by :meth:`GetActiveEffectFilter`).
      :type filterType: integer

   .. method:: RemoveEffect()

      Removes the effect and the filter. Has no effect before the sound has started.

   .. method:: GetActiveEffect()

      Returns the type of the active effect.

      :return: the type of the active effect (0 when there is none).
      :rtype: integer

   .. method:: GetActiveEffectFilter()

      Returns the type of the active filter.

      :return: the type of the active filter (0 when there is none).
      :rtype: integer

   .. attribute:: sound

      The sound of the speaker, or None.

      :type: ``aud.Sound`` or None

   .. attribute:: playbackManager

      The playback manager that plays this speaker, or None.

   .. attribute:: catkey

      Key of the playback category, or None when there is none.

      :type: integer or None

   .. attribute:: is3D

      True when the speaker has 3D positioning (read-only).

      :type: boolean

   .. attribute:: mode

      What happens when the sound ends. Range 1 to 3: 1 - play once, 2 - loop, 3 - loop back and forth.

      :type: integer

   .. attribute:: volume

      Volume of the speaker.

      :type: float

   .. attribute:: pitch

      Pitch of the speaker.

      :type: float

   .. attribute:: time

      Playback position in seconds. 0.0 when the sound is not playing.

      :type: float

   .. attribute:: volume_maximum

      Maximum volume (3D sound).

      :type: float

   .. attribute:: volume_minimum

      Minimum volume (3D sound).

      :type: float

   .. attribute:: distance_reference

      Distance at which the volume is the full volume (3D sound).

      :type: float

   .. attribute:: distance_maximum

      Distance after which the volume no longer falls (3D sound).

      :type: float

   .. attribute:: attenuation

      How fast the volume falls with the distance (3D sound).

      :type: float

   .. attribute:: cone_angle_inner

      Inner angle of the sound cone (3D sound).

      :type: float

   .. attribute:: cone_angle_outer

      Outer angle of the sound cone (3D sound).

      :type: float

   .. attribute:: cone_volume_outer

      Volume outside the outer cone (3D sound).

      :type: float

   .. attribute:: use_reverb_area

      When True the speaker takes the reverb of the reverb area it is in.

      :type: boolean

   .. attribute:: reverb_density

      Parameter of the reverb effect of the speaker (the usual reverb parameter of the audio library).

      :type: float

   .. attribute:: reverb_diffusion

      Parameter of the reverb effect of the speaker (the usual reverb parameter of the audio library).

      :type: float

   .. attribute:: reverb_gain

      Parameter of the reverb effect of the speaker (the usual reverb parameter of the audio library).

      :type: float

   .. attribute:: reverb_gain_hf

      Parameter of the reverb effect of the speaker (the usual reverb parameter of the audio library).

      :type: float

   .. attribute:: reverb_decay_time

      Parameter of the reverb effect of the speaker (the usual reverb parameter of the audio library).

      :type: float

   .. attribute:: reverb_decay_hf_ratio

      Parameter of the reverb effect of the speaker (the usual reverb parameter of the audio library).

      :type: float

   .. attribute:: reverb_reflections_gain

      Parameter of the reverb effect of the speaker (the usual reverb parameter of the audio library).

      :type: float

   .. attribute:: reverb_reflections_delay

      Parameter of the reverb effect of the speaker (the usual reverb parameter of the audio library).

      :type: float

   .. attribute:: reverb_late_reverb_gain

      Parameter of the reverb effect of the speaker (the usual reverb parameter of the audio library).

      :type: float

   .. attribute:: reverb_late_reverb_delay

      Parameter of the reverb effect of the speaker (the usual reverb parameter of the audio library).

      :type: float

   .. attribute:: reverb_air_absorption_gain_hf

      Parameter of the reverb effect of the speaker (the usual reverb parameter of the audio library).

      :type: float

   .. attribute:: reverb_room_rolloff_factor

      Parameter of the reverb effect of the speaker (the usual reverb parameter of the audio library).

      :type: float

   .. attribute:: reverb_decay_limit_hf

      Parameter of the reverb effect of the speaker (the usual reverb parameter of the audio library).

      :type: float

   .. attribute:: filter_gain

      Overall gain of the filter of the speaker.

      :type: float

   .. attribute:: filter_gainlf

      Gain of the filter of the speaker for low frequencies.

      :type: float

   .. attribute:: filter_gainhf

      Gain of the filter of the speaker for high frequencies.

      :type: float

