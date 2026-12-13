KX_Camera(KX_GameObject)
========================

base class --- :class:`KX_GameObject`

.. class:: KX_Camera(KX_GameObject)

   A Camera object.

   .. code-block:: python

      # Pick the object under the mouse.
      import bge

      scene = bge.logic.getCurrentScene()
      x, y = bge.logic.mouse.position

      hit = scene.active_camera.getScreenRay(x, y, 100.0)

      if hit is not None:
          print(hit.name)

   .. code-block:: python

      # Check whether an object is inside the view of the camera.
      import bge

      scene = bge.logic.getCurrentScene()
      cam = scene.active_camera
      enemy = scene.objects["Enemy"]

      if cam.sphereInsideFrustum(enemy.worldPosition, 1.0) != cam.OUTSIDE:
          print("Enemy on screen")

   .. code-block:: python

      # Shake the camera for half a second, as in an explosion.
      import bge

      cam = bge.logic.getCurrentScene().active_camera
      cam.shake(0.8, 0.5)

   .. code-block:: python

      # Zoom in by closing the field of view.
      import bge

      cam = bge.logic.getCurrentScene().active_camera
      cam.fov = 30.0

   .. code-block:: python

      # Split screen: this camera takes the left half of the window.
      import bge

      cam = bge.logic.getCurrentController().owner
      width = bge.render.getWindowWidth()
      height = bge.render.getWindowHeight()

      cam.useViewport = True
      cam.setViewport(0, 0, width // 2, height)

   .. data:: INSIDE

      See :data:`sphereInsideFrustum` and :data:`boxInsideFrustum`

   .. data:: INTERSECT

      See :data:`sphereInsideFrustum` and :data:`boxInsideFrustum`

   .. data:: OUTSIDE

      See :data:`sphereInsideFrustum` and :data:`boxInsideFrustum`

   .. attribute:: lens

      The camera's lens value.

      :type: float

   .. attribute:: lodDistanceFactor

      The factor to multiply distance to camera to adjust levels of detail.
      A float < 1.0f will make the distance to camera used to compute
      levels of detail decrease.

      :type: float

   .. attribute:: focusMode

      Where the camera focuses: 0 Manual, 1 Object, 2 Property, 3 Auto (the object under the aim point, found by a physics ray). Clamped to 0..3. Default 0.

      :type: int

   .. attribute:: focusObject

      Target of focus mode Object (the same object as the camera's ``dof_object``).

      :type: :class:`KX_GameObject` or None

   .. attribute:: focusProperty

      Name of the game property used by focus mode Property: the nearest object whose property is true (a bool true or a number other than 0) is the target. At most 63 characters.

      :type: string

   .. attribute:: focusTarget

      The object that is in focus this frame, or None.

      :type: :class:`KX_GameObject` or None (read only)

   .. attribute:: focusPosition

      World position of the focus point.

      :type: :class:`mathutils.Vector` (read only)

   .. attribute:: focusDistance

      Smoothed focus distance in meters, measured along the camera axis.

      :type: float (read only)

   .. attribute:: focusScreenPosition

      Focus point on screen, 0..1 with Y from the top (like :meth:`getScreenPosition`).

      :type: :class:`mathutils.Vector` (read only)

   .. attribute:: focusValid

      True when there is a real focus target or point, False when the camera falls back to :data:`focusManualDistance`.

      :type: bool (read only)

   .. attribute:: focusManualDistance

      Focus distance in meters used by focus mode Manual and as fallback when there is no target. Minimum 0. It starts from the camera's own Focus Distance setting.

      :type: float

   .. attribute:: focusRange

      Depth in meters that stays sharp around the focus point. Minimum 0, default 2.

      :type: float

   .. attribute:: focusSmooth

      Seconds the focus distance takes to reach a new value. Range 0..10, default 0.2.

      :type: float

   .. attribute:: trackMode

      Camera tracking: 0 Off, 1 Look At (the camera only rotates toward the target, smoothed), 2 Drone (Look At plus hover and banking in turns). Needs focus mode Object or Property. Clamped to 0..2, default 0.

      :type: int

   .. attribute:: trackSpeed

      Seconds (time constant) the rotation takes to follow the target; the same speed at any frame rate. Range 0..10, default 0.25.

      :type: float

   .. attribute:: trackLimit

      Maximum angle in radians from the camera's own orientation. 0 means no limit. Range 0..3.1416.

      :type: float

   .. attribute:: trackDeadzone

      Fraction of the screen around the center inside which the camera does not rotate. Range 0..0.5, default 0.

      :type: float

   .. attribute:: trackScreenOffset

      Where the target sits on screen, (0, 0) being the center; a negative Y puts the target lower. Each value in -0.5..0.5.

      :type: list of 2 floats

   .. attribute:: droneAmplitude

      Strength of the hover motion in Drone mode. Range 0..20, default 1.

      :type: float

   .. attribute:: droneFrequency

      Frequency of the hover motion in Drone mode. Range 0..20, default 1.

      :type: float

   .. attribute:: trackBank

      How much the camera rolls in turns in Drone mode. Range 0..5, default 0.3.

      :type: float

   .. attribute:: trackOrientation

      The orientation that is drawn: the base orientation plus tracking plus the shake roll. ``worldOrientation`` is not changed by tracking.

      :type: :class:`mathutils.Matrix` (read only)

   .. attribute:: gazeDirection

      World direction the camera looks at, including head tracking and tracking. Use it with :meth:`getScreenRay`-style ray casts for gaze aiming.

      :type: :class:`mathutils.Vector` (read only)

   .. attribute:: useDof

      Enables the Depth of Field effect (bokeh).

      :type: bool

   .. attribute:: useSpeedBlur

      Enables the radial Speed Blur, which grows with the camera speed.

      :type: bool

   .. attribute:: useDirectionalBlur

      Enables the blur in the direction in which the camera turns.

      :type: bool

   .. attribute:: useBlurProtect

      Keeps the focus band (for example the car) out of Speed Blur and Directional Blur.

      :type: bool

   .. attribute:: useCatEye

      Turns the bokeh disc into a cat's eye shape near the screen edges (needs :data:`useDof`).

      :type: bool

   .. attribute:: useChromatic

      Enables the chromatic aberration (color fringes at the edges).

      :type: bool

   .. attribute:: useChromaticSpeed

      Makes the chromatic aberration grow with the camera speed.

      :type: bool

   .. attribute:: useVignette

      Enables the vignette (dark corners) and the fisheye distortion.

      :type: bool

   .. attribute:: useShakeRoll

      Makes the shake also roll the camera a little.

      :type: bool

   .. attribute:: useTrackUpLock

      Keep Horizon: tracking does not roll the camera.

      :type: bool

   .. attribute:: dofQuality

      Depth of Field quality: 0 Low (2 rings), 1 Medium (3 rings), 2 High (5 rings). Clamped to 0..2, default 1.

      :type: int

   .. attribute:: dofBlur

      Maximum Depth of Field blur radius in pixels. Range 0..32, default 6.

      :type: float

   .. attribute:: speedBlurStrength

      Strength of the Speed Blur. Range 0..2, default 0.5.

      :type: float

   .. attribute:: speedBlurMaxSpeed

      Camera speed in m/s at which the Speed Blur reaches full strength. Range 0.1..1000, default 40.

      :type: float

   .. attribute:: speedOverride

      A value of 0 or more replaces :data:`cameraSpeed` in the Speed Blur and in the chromatic aberration; -1 goes back to the automatic speed.

      :type: float

   .. attribute:: cameraSpeed

      Speed in m/s of the drawn camera, smoothed.

      :type: float (read only)

   .. attribute:: directionalBlurStrength

      Strength of the Directional Blur. Range 0..2, default 0.5.

      :type: float

   .. attribute:: directionalBlurMax

      Maximum length of the Directional Blur. Range 0..0.2, default 0.05.

      :type: float

   .. attribute:: catEyeStrength

      Strength of the cat's eye bokeh. Range 0..1, default 0.5.

      :type: float

   .. attribute:: chromaticStrength

      Strength of the chromatic aberration. Range 0..5, default 0.5.

      :type: float

   .. attribute:: vignetteStrength

      Strength of the vignette. Range 0..1, default 0.4.

      :type: float

   .. attribute:: vignetteRadius

      Radius of the vignette. Range 0..2, default 0.75.

      :type: float

   .. attribute:: fisheyeStrength

      Fisheye distortion: positive is barrel, negative is pincushion. Range -1..1, default 0.

      :type: float

   .. attribute:: shakeAmplitude

      Shake displacement: the lens shift is trauma squared times this amplitude. Range 0..0.5, default 0.02.

      :type: float

   .. attribute:: shakeFrequency

      Frequency of the shake noise. Range 0..60, default 15.

      :type: float

   .. attribute:: shakeDecay

      Trauma that is lost per second when :meth:`shake` was called without a duration. Range 0..20, default 1.5.

      :type: float

   .. attribute:: shakeTrauma

      Current shake trauma, 0..1. It sums with the World earthquake.

      :type: float (read only)

   .. attribute:: fov

      The camera's field of view value.

      :type: float

   .. attribute:: ortho_scale

      The camera's view scale when in orthographic mode.

      :type: float

   .. attribute:: near

      The camera's near clip distance.

      :type: float

   .. attribute:: far

      The camera's far clip distance.

      :type: float

   .. attribute:: shift_x

      The camera's horizontal shift.

      :type: float

   .. attribute:: shift_y

      The camera's vertical shift.

      :type: float

   .. attribute:: perspective

      True if this camera has a perspective transform, False for an orthographic projection.

      :type: boolean

   .. attribute:: frustum_culling

      True if this camera is frustum culling.

      :type: boolean

   .. attribute:: activityCulling

      True if this camera is used to compute object distance for object activity culling.

      :type: boolean

   .. attribute:: projection_matrix

      This camera's 4x4 projection matrix.

      .. note::

         This is the identity matrix prior to rendering the first frame (any Python done on frame 1).

      :type: 4x4 Matrix [[float]]

   .. attribute:: projectionMatrixLeft

      This camera's 4x4 left eye projection matrix.

      .. note::
      
         This is the identity matrix prior to rendering the first frame (any Python done on frame 1). 

      :type: 4x4 Matrix [[float]]

   .. attribute:: projectionMatrixRight

      This camera's 4x4 right eye projection matrix.

      .. note::
      
         This is the identity matrix prior to rendering the first frame (any Python done on frame 1). 

      :type: 4x4 Matrix [[float]]

   .. attribute:: modelview_matrix

      This camera's 4x4 model view matrix. (read-only).

      :type: 4x4 Matrix [[float]]

      .. note::

         This matrix is regenerated every frame from the camera's position and orientation. Also, this is the identity matrix prior to rendering the first frame (any Python done on frame 1).

   .. attribute:: camera_to_world

      This camera's camera to world transform. (read-only).

      :type: 4x4 Matrix [[float]]

      .. note::

         This matrix is regenerated every frame from the camera's position and orientation.

   .. attribute:: world_to_camera

      This camera's world to camera transform. (read-only).

      :type: 4x4 Matrix [[float]]

      .. note::

         Regenerated every frame from the camera's position and orientation.

      .. note::

         This is camera_to_world inverted.

   .. attribute:: useViewport

      True when the camera is used as a viewport, set True to enable a viewport for this camera.

      :type: boolean

   .. attribute:: viewport

      The viewport rectangle used for the last render of this camera, in pixels (read-only).
      Ratios set in the editor are already resolved against the window.

      :type: list [left, bottom, right, top]

   .. method:: sphereInsideFrustum(centre, radius)

      Tests the given sphere against the view frustum.

      :arg centre: The centre of the sphere (in world coordinates.)
      :type centre: list [x, y, z]
      :arg radius: the radius of the sphere
      :type radius: float
      :return: :data:`~bge.types.KX_Camera.INSIDE`, :data:`~bge.types.KX_Camera.OUTSIDE` or :data:`~bge.types.KX_Camera.INTERSECT`
      :rtype: integer

      .. note::

         When the camera is first initialized the result will be invalid because the projection matrix has not been set.

      .. code-block:: python

         from bge import logic
         cont = logic.getCurrentController()
         cam = cont.owner

         # A sphere of radius 4.0 located at [x, y, z] = [1.0, 1.0, 1.0]
         if (cam.sphereInsideFrustum([1.0, 1.0, 1.0], 4) != cam.OUTSIDE):
             # Sphere is inside frustum !
             # Do something useful !
         else:
             # Sphere is outside frustum

   .. method:: boxInsideFrustum(box)

      Tests the given box against the view frustum.

      :arg box: Eight (8) corner points of the box (in world coordinates), or a
         :class:`~bge.types.KX_GameObject` to test its world bounding box.
      :type box: list of lists or :class:`~bge.types.KX_GameObject`
      :return: :data:`~bge.types.KX_Camera.INSIDE`, :data:`~bge.types.KX_Camera.OUTSIDE` or :data:`~bge.types.KX_Camera.INTERSECT`

      .. note::

         When the camera is first initialized the result will be invalid because the projection matrix has not been set.

      .. code-block:: python

         from bge import logic
         cont = logic.getCurrentController()
         cam = cont.owner

         # Box to test...
         box = []
         box.append([-1.0, -1.0, -1.0])
         box.append([-1.0, -1.0,  1.0])
         box.append([-1.0,  1.0, -1.0])
         box.append([-1.0,  1.0,  1.0])
         box.append([ 1.0, -1.0, -1.0])
         box.append([ 1.0, -1.0,  1.0])
         box.append([ 1.0,  1.0, -1.0])
         box.append([ 1.0,  1.0,  1.0])

         if (cam.boxInsideFrustum(box) != cam.OUTSIDE):
           # Box is inside/intersects frustum !
           # Do something useful !
         else:
           # Box is outside the frustum !

      To test a game object, pass the object itself. It is the same as passing its world corners
      from :meth:`~bge.types.KX_GameObject.getBoundBoxCorners`:

      .. code-block:: python

         if cam.boxInsideFrustum(obj) != cam.OUTSIDE:
             print(obj.name, "is visible (at least partly)")

         # same result:
         cam.boxInsideFrustum(obj.getBoundBoxCorners('WORLD'))

   .. method:: pointInsideFrustum(point)

      Tests the given point against the view frustum.

      :arg point: The point to test (in world coordinates.)
      :type point: 3D Vector
      :return: True if the given point is inside this camera's viewing frustum.
      :rtype: boolean

      .. note::

         When the camera is first initialized the result will be invalid because the projection matrix has not been set.

      .. code-block:: python

         from bge import logic
         cont = logic.getCurrentController()
         cam = cont.owner

         # Test point [0.0, 0.0, 0.0]
         if (cam.pointInsideFrustum([0.0, 0.0, 0.0])):
           # Point is inside frustum !
           # Do something useful !
         else:
           # Box is outside the frustum !

   .. method:: getCameraToWorld()

      Returns the camera-to-world transform.

      :return: the camera-to-world transform matrix.
      :rtype: matrix (4x4 list)

   .. method:: getWorldToCamera()

      Returns the world-to-camera transform.

      This returns the inverse matrix of getCameraToWorld().

      :return: the world-to-camera transform matrix.
      :rtype: matrix (4x4 list)

   .. method:: setOnTop()

      Set this cameras viewport ontop of all other viewport.

   .. method:: setViewport(left, bottom, right, top)

      Sets the region of this viewport on the screen in pixels.

      Use :data:`bge.render.getWindowHeight` and :data:`bge.render.getWindowWidth` to calculate values relative to the entire display.

      :arg left: left pixel coordinate of this viewport
      :type left: integer
      :arg bottom: bottom pixel coordinate of this viewport
      :type bottom: integer
      :arg right: right pixel coordinate of this viewport
      :type right: integer
      :arg top: top pixel coordinate of this viewport
      :type top: integer

   .. method:: getScreenPosition(object)

      Gets the position of an object projected on screen space.

      .. code-block:: python

         # For an object in the middle of the screen, coord = [0.5, 0.5]
         coord = camera.getScreenPosition(object)

      :arg object: object name or list [x, y, z]
      :type object: :class:`KX_GameObject` or 3D Vector
      :return: the object's position in screen coordinates.
      :rtype: list [x, y]

   .. method:: getScreenVect(x, y)

      Gets the vector from the camera position in the screen coordinate direction.

      :arg x: X Axis
      :type x: float
      :arg y: Y Axis
      :type y: float
      :rtype: 3D Vector
      :return: The vector from screen coordinate.

      .. code-block:: python

         # Gets the vector of the camera front direction:
         m_vect = camera.getScreenVect(0.5, 0.5)

   .. method:: getScreenRay(x, y, dist, property="", xray=False, mask=0xFFFF)

      Look towards a screen coordinate (x, y) and find first object hit within dist that matches prop.
      The ray is similar to KX_GameObject->rayCastTo.

      :arg x: X Axis
      :type x: float
      :arg y: Y Axis
      :type y: float
      :arg dist: max distance to look (can be negative => look behind); 0 or omitted => detect up to other
      :type dist: float
      :arg property: property name that object must have; can be omitted => detect any object
      :type property: string
      :arg xray: the ray goes through objects without the property, like the X-Ray option of the Mouse sensor
      :type xray: boolean
      :arg mask: collision mask, only objects of these collision groups are hit
      :type mask: bitfield
      :rtype: :class:`KX_GameObject`
      :return: the first object hit or None if no object or object does not match prop

      .. code-block:: python

         # Gets an object with a property "wall" in front of the camera within a distance of 100:
         target = camera.getScreenRay(0.5, 0.5, 100, "wall")

   .. method:: shake(trauma, duration=0.0)

      Adds camera shake, summed with the World earthquake.
      With a duration the shake fades out over that time, otherwise it fades at :data:`shakeDecay` per second.

      :arg trauma: amount of shake to add, 0..1
      :type trauma: float
      :arg duration: seconds until the shake is gone, 0 to use :data:`shakeDecay`
      :type duration: float
