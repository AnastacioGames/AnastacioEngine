KX_2DFilterManager(EXP_PyObjectPlus)
====================================

base class --- :class:`EXP_PyObjectPlus`

.. class:: KX_2DFilterManager(EXP_PyObjectPlus)

   2D filter manager used to add, remove and find filters in a scene.

   .. method:: addFilter(index, type, fragmentProgram="", owner=None, mipmap=False)

      Add a filter to the pass index :data:`index`, type :data:`type` and fragment program if custom filter.

      :arg index: The filter pass index.
      :type index: integer
      :arg type: The filter type, one of:

         * :data:`bge.logic.RAS_2DFILTER_BLUR`
         * :data:`bge.logic.RAS_2DFILTER_DILATION`
         * :data:`bge.logic.RAS_2DFILTER_EROSION`
         * :data:`bge.logic.RAS_2DFILTER_SHARPEN`
         * :data:`bge.logic.RAS_2DFILTER_LAPLACIAN`
         * :data:`bge.logic.RAS_2DFILTER_PREWITT`
         * :data:`bge.logic.RAS_2DFILTER_SOBEL`
         * :data:`bge.logic.RAS_2DFILTER_GRAYSCALE`
         * :data:`bge.logic.RAS_2DFILTER_SEPIA`
         * :data:`bge.logic.RAS_2DFILTER_OUTLINE`
         * :data:`bge.logic.RAS_2DFILTER_CUSTOMFILTER`

      :type type: integer
      :arg fragmentProgram: The filter shader fragment program.
          Used only if :data:`type` is :data:`bge.logic.RAS_2DFILTER_CUSTOMFILTER`, if empty or not specified the filter is created without shader, waiting call to :data:`BL_Shader.setSourceList`. (optional)
      :type fragmentProgram: string
      :arg owner: Object whose game properties feed the uniforms of the same name, like the Filter 2D actuator. (optional)
      :type owner: :class:`KX_GameObject`
      :arg mipmap: Generate mipmaps of the filter input. (optional)
      :type mipmap: boolean
      :return: The 2D Filter.
      :rtype: :class:`KX_2DFilter`

   .. method:: setBuiltinFilterEnabled(type, enabled=True)

      Turn a built-in filter on or off with its current values, like the Filter 2D actuator.

      :arg type: :data:`bge.logic.RAS_2DFILTER_FXAA`, ``RAS_2DFILTER_BLOOM``, ``RAS_2DFILTER_TONEMAP``, ``RAS_2DFILTER_SSAO``,
         ``RAS_2DFILTER_LIGHTSCATTER`` or ``RAS_2DFILTER_SSR``.
      :type type: integer
      :arg enabled: The new state.
      :type enabled: boolean
      :return: False when the filter is unavailable.
      :rtype: boolean

   .. method:: removeFilter(index)

      Remove filter to the pass index :data:`index`.

      :arg index: The filter pass index.
      :type index: integer

   .. method:: getFilter(index)

      Return filter to the pass index :data:`index`.

      :warning: If the 2D Filter is added with a :class:`SCA_2DFilterActuator`, the filter will
          be available only after the 2D Filter program is linked. The python script to get the filter
          has to be executed one frame later. A delay sensor can be used.

      :arg index: The filter pass index.
      :type index: integer
      :return: The filter in the specified pass index or None.
      :rtype: :class:`KX_2DFilter` or None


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

      Changes the light scattering. Parameters left out, or passed as -1, keep their current value.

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

      Changes the screen space reflections. Parameters left out, or passed as -1, keep their current value.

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

      Changes the screen space ambient occlusion. Parameters left out, or passed as -1, keep their current value.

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

   .. method:: isFXAAEnabled()

      True when this built-in filter was built and is enabled.

      :rtype: boolean

   .. method:: isTAAEnabled()

      True when this built-in filter was built and is enabled.

      :rtype: boolean

   .. method:: isBloomEnabled()

      True when this built-in filter was built and is enabled.

      :rtype: boolean

   .. method:: isLightScatterEnabled()

      True when this built-in filter was built and is enabled.

      :rtype: boolean

   .. method:: isSSREnabled()

      True when this built-in filter was built and is enabled.

      :rtype: boolean

   .. method:: isSSAOEnabled()

      True when this built-in filter was built and is enabled.

      :rtype: boolean

   .. method:: isColorGradingEnabled()

      True when this built-in filter was built and is enabled.

      :rtype: boolean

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
