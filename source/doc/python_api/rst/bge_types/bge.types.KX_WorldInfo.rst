

   .. attribute:: backgroundColor

      The background (horizon) color.

      :type: :class:`mathutils.Color`

   .. attribute:: sunSize

      Size of the sun, 0.0 .. 1.0.

      :type: float

   .. attribute:: skyType

      Sky type: 'FLAT', 'GRADIENT', 'PROCEDURAL' or 'ATMOSPHERIC'. Same as the World > Sky panel.

      :type: string

   .. attribute:: useSkyStars

      Draws stars in the atmospheric sky.

      :type: boolean

   .. attribute:: starStyle

      Star style: 'SIMPLE', 'REALISTIC' or 'CONSTELLATIONS'.

      :type: string

   .. attribute:: useSkyMoon

      Draws the moon.

      :type: boolean

   .. attribute:: moonSize

      Size of the moon, 0.001 .. 0.1.

      :type: float

   .. attribute:: moonBrightness

      Brightness of the moon, 0.0 .. 1.0.

      :type: float

   .. attribute:: useSkyAurora

      Draws the aurora.

      :type: boolean

   .. attribute:: auroraColors

      Aurora colors: 'GREEN', 'CLASSIC' or 'SHIFTING'.

      :type: string

   .. attribute:: atmosphereIntensity

      Intensity of the atmosphere, 0 .. 1000. Setting it rebuilds the world shader, one compile on the next frame.

      :type: float

   .. attribute:: atmosphereRayleighColor

      Rayleigh scattering color.

      :type: :class:`mathutils.Color`

   .. attribute:: atmosphereRayleighDensity

      Rayleigh density, 0 .. 20. Setting it rebuilds the world shader, one compile on the next frame.

      :type: float

   .. attribute:: atmosphereMieDensity

      Mie density, 0 .. 50. Setting it rebuilds the world shader, one compile on the next frame.

      :type: float

   .. attribute:: atmosphereMieDirection

      Mie scattering direction, 0 .. 0.99. Setting it rebuilds the world shader, one compile on the next frame.

      :type: float

   .. attribute:: atmosphereAltitude

      Altitude of the atmosphere in meters, 1 .. 60000. Setting it rebuilds the world shader, one compile on the next frame.

      :type: float

   .. method:: getWeather(name)

      Current value of a World weather setting.

      :arg name: name of the setting
      :type name: string
      :rtype: boolean or float

      :raises ValueError: when the setting is unknown
