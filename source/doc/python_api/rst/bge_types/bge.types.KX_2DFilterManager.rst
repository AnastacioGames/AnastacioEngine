

   .. method:: changeFxaaValues(enabled)

      Enables or disables FXAA.

      :arg enabled: value
      :type enabled: boolean

   .. method:: changeTonemapValues(enabled, exposure, gamma)

      Changes the tonemap.

      :arg enabled: value
      :type enabled: boolean
      :arg exposure: optional
      :type exposure: float
      :arg gamma: optional
      :type gamma: float

   .. method:: changeGrainValues(enabled, strength)

      Changes the film grain.

      :arg enabled: value
      :type enabled: boolean
      :arg strength: value
      :type strength: float

   .. method:: changeBloomValues(enabled, intensity, threshold)

      Changes the bloom.

      :arg enabled: value
      :type enabled: boolean
      :arg intensity: value
      :type intensity: float
      :arg threshold: value
      :type threshold: float

   .. method:: changeLightScatterValues(enabled, step_max, step_size, threshold, intensity)

      Changes the light scattering.

      :arg enabled: value
      :type enabled: boolean
      :arg step_max: value
      :type step_max: int
      :arg step_size: value
      :type step_size: float
      :arg threshold: value
      :type threshold: float
      :arg intensity: value
      :type intensity: float

   .. method:: changeSSRValues(enabled, step_max, bias, max_distance)

      Changes the screen space reflections.

      :arg enabled: value
      :type enabled: boolean
      :arg step_max: value
      :type step_max: int
      :arg bias: value
      :type bias: float
      :arg max_distance: value
      :type max_distance: float

   .. method:: changeSSGIValues(enabled, radius=3.0, strength=1.0, rays=4, steps=8, thickness=0.1, divisor=0)

      Changes the screen space global illumination. A divisor of 1, 2 or 4 changes the trace resolution; 0 keeps it. SSGI must be enabled in the Scene before Play.

      :arg enabled: value
      :type enabled: boolean
      :arg radius: value
      :type radius: float
      :arg strength: value
      :type strength: float
      :arg rays: value
      :type rays: int
      :arg steps: value
      :type steps: int
      :arg thickness: value
      :type thickness: float
      :arg divisor: value
      :type divisor: int

   .. method:: changeGlobalIlluminationValues(enabled, lod=0, precision=0)

      Toggles the scene's Range probe bakes and SSGI.

      :arg enabled: value
      :type enabled: boolean
      :arg lod: value
      :type lod: int
      :arg precision: value
      :type precision: int

   .. method:: changeSSAOValues(enabled, samples, strength, distance, attenuation)

      Changes the screen space ambient occlusion.

      :arg enabled: value
      :type enabled: boolean
      :arg samples: value
      :type samples: int
      :arg strength: value
      :type strength: float
      :arg distance: value
      :type distance: float
      :arg attenuation: value
      :type attenuation: float

   .. attribute:: compositor

      The compositor filter pass, or None when there is none (read-only).

      :type: KX_2DFilter or None (read only)

   .. attribute:: fxaaEnabled

      FXAA on or off (Scene > Post-process).

      :type: boolean

   .. attribute:: fxaaEdgeThreshold

      FXAA edge threshold. Clamped to 0.0 .. 1.0, the range of the panel.

      :type: float

   .. attribute:: fxaaEdgeThresholdMin

      FXAA minimum edge threshold. Clamped to 0.0 .. 1.0, the range of the panel.

      :type: float

   .. attribute:: fxaaSubpix

      FXAA sub-pixel quality. Clamped to 0.0 .. 1.0, the range of the panel.

      :type: float

   .. attribute:: grainStrength

      Film grain strength. Clamped to 0.0 .. 1.0, the range of the panel.

      :type: float

   .. attribute:: taaSharpen

      TAA sharpening. Clamped to 0.0 .. 1.0, the range of the panel.

      :type: float

   .. attribute:: fxaaSearchSteps

      Number of FXAA search steps, from 2 up to the panel's maximum.

      :type: int

   .. attribute:: grainEnabled

      Film grain on or off.

      :type: boolean

   .. attribute:: taaEnabled

      Temporal anti-aliasing on or off.

      :type: boolean

   .. attribute:: taaUpscale

      TAA upscale mode: 0 Off, 1 Quality, 2 Balanced, 3 Performance.

      :type: int
