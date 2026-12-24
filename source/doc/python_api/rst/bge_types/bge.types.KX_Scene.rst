KX_Scene(EXP_PyObjectPlus)
==========================

base class --- :class:`EXP_PyObjectPlus`

.. class:: KX_Scene(EXP_PyObjectPlus)

   An active scene that gives access to objects, cameras, lights and scene attributes.

   The activity culling stuff is supposed to disable logic bricks when their owner gets too far
   from the active camera.  It was taken from some code lurking at the back of KX_Scene - who knows
   what it does!

   .. code-block:: python

      from bge import logic

      # get the scene
      scene = logic.getCurrentScene()

      # print all the objects in the scene
      for object in scene.objects:
         print(object.name)

      # get an object named 'Cube'
      object = scene.objects["Cube"]

      # get the first object in the scene.
      object = scene.objects[0]

   .. code-block:: python

      # Get the depth of an object in the camera view.
      from bge import logic

      object = logic.getCurrentController().owner
      cam = logic.getCurrentScene().active_camera

      # Depth is negative and decreasing further from the camera
      depth = object.position[0]*cam.world_to_camera[2][0] + object.position[1]*cam.world_to_camera[2][1] + object.position[2]*cam.world_to_camera[2][2] + cam.world_to_camera[2][3]

   @bug: All attributes are read only at the moment.

   .. code-block:: python

      # Add a bullet at the gun. It disappears after 120 frames.
      import bge

      scene = bge.logic.getCurrentScene()
      gun = bge.logic.getCurrentController().owner

      bullet = scene.addObject("Bullet", gun, 120)
      bullet.worldLinearVelocity = gun.getAxisVect((0, 30, 0))

   .. code-block:: python

      # Switch to another camera.
      import bge

      scene = bge.logic.getCurrentScene()
      scene.active_camera = scene.cameras["CameraBack"]

   .. code-block:: python

      # Pause or resume another scene, like the level behind a pause menu.
      import bge

      level = bge.logic.getSceneList()["Level"]

      if level.suspended:
          level.resume()
      else:
          level.suspend()

   .. code-block:: python

      # Find objects by property and go to the next level.
      import bge

      scene = bge.logic.getCurrentScene()
      coins = [obj for obj in scene.objects if "coin" in obj]

      if not coins:
          scene.replace("Level2")

   .. code-block:: python

      # Run a function right before each frame is drawn.
      import bge

      def before_draw():
          print("Drawing")

      scene = bge.logic.getCurrentScene()
      scene.pre_draw.append(before_draw)

   .. attribute:: name

      The scene's name, (read-only).

      :type: string

   .. attribute:: objects

      A list of objects in the scene, (read-only).

      :type: :class:`EXP_ListValue` of :class:`KX_GameObject`

   .. attribute:: objectsInactive

      A list of objects on background layers (used for the addObject actuator), (read-only).

      :type: :class:`EXP_ListValue` of :class:`KX_GameObject`

   .. attribute:: lights

      A list of lights in the scene, (read-only).

      :type: :class:`EXP_ListValue` of :class:`KX_LightObject`

   .. attribute:: cameras

      A list of cameras in the scene, (read-only).

      :type: :class:`EXP_ListValue` of :class:`KX_Camera`

   .. attribute:: texts

      A list of texts in the scene, (read-only).

      :type: :class:`EXP_ListValue` of :class:`KX_FontObject`

   .. attribute:: active_camera

      The current active camera.

      :type: :class:`KX_Camera`

      .. note::

         This can be set directly from python to avoid using the :class:`KX_SceneActuator`.

   .. attribute:: overrideCullingCamera

      The override camera used for scene culling, if set to None the culling is proceeded with the camera used to render.

      :type: :class:`KX_Camera` or None

   .. attribute:: world

      The current active world, (read-only).

      :type: :class:`KX_WorldInfo`

   .. attribute:: filterManager

      The scene's 2D filter manager, (read-only).

      :type: :class:`KX_2DFilterManager`

   .. attribute:: unconvertedObjects

      Names of the objects of this scene that were left out at load by their Convert flag and can still be
      created with :meth:`convertObject` (read-only).

      :type: list of strings

   .. attribute:: speakers

      A list of the scene's speakers (read-only).

      :type: :class:`EXP_ListValue` of speaker objects

   .. attribute:: takes

      Names of the Rec Play takes recorded in this scene (read-only). See :meth:`play_take`.

      :type: list of strings

   .. attribute:: worldSun

      The light that acts as the World sun, or None when there is none (read-only).

      :type: :class:`KX_LightObject` or None

   .. attribute:: visible

      When False the scene is not drawn. It keeps running its logic unless it is also suspended.

      :type: boolean

   .. attribute:: thread_logic_1

      A list of callables run every logic frame, after the logic update and while the scene is not suspended.
      The callbacks receive no argument.

      :type: list

   .. attribute:: suspended

      True if the scene is suspended, (read-only).

      :type: boolean

   .. attribute:: activityCulling

      True if the scene allow object activity culling.

      :type: boolean

   .. attribute:: dbvt_culling

      True when Dynamic Bounding box Volume Tree is set (read-only).

      :type: boolean

   .. attribute:: pre_draw

      A list of callables to be run before the render step. The callbacks can take as argument the rendered camera.

      :type: list

   .. attribute:: post_draw

      A list of callables to be run after the render step.

      :type: list

   .. attribute:: pre_draw_setup

      A list of callables to be run before the drawing setup (i.e., before the model view and projection matrices are computed).
      The callbacks can take as argument the rendered camera, the camera could be temporary in case of stereo rendering.

      :type: list

   .. attribute:: onRemove

      A list of callables to run when the scene is destroyed.

         .. code-block:: python

            @scene.onRemove.append
            def callback(scene):
                  print('exiting %s...' % scene.name)

      :type: list

   .. attribute:: gravity

      The scene gravity using the world x, y and z axis.

      :type: Vector((gx, gy, gz))

   .. attribute:: maxDebris

      The number of fragments of broken objects kept alive in the scene; past it the oldest are removed.
      Starts with Scene > Game Physics > Max Debris. 0 means no limit. Lowering it removes the extra pieces at once.

      :type: integer in [0, 100000]

   .. method:: explode(position, radius=5.0, force=20.0, upBias=0.3, occlusion=True, mask=0xFFFF, ignore=None)

      Radial impulse on the dynamic objects around position, falling to zero at radius
      (`force * (1 - distance / radius)`). Destructible objects hit above their :attr:`KX_GameObject.breakImpulse`
      break and their pieces are pushed, sharing the impulse by mass. Explosive objects hit above their Impact
      Impulse (with Chain Reaction on) detonate on the next frame.

      :arg position: The center of the blast.
      :type position: 3D Vector
      :arg radius: The distance the blast reaches.
      :type radius: float
      :arg force: The impulse at the center.
      :type force: float
      :arg upBias: How much the push is tilted upwards, 0.0 is straight away from the center.
      :type upBias: float
      :arg occlusion: If True, static geometry between the center and an object shields it.
      :type occlusion: boolean
      :arg mask: The collision groups reached.
      :type mask: bitfield
      :arg ignore: An object or a list of objects left out.
      :type ignore: :class:`KX_GameObject` or list
      :return: The objects reached (not the new pieces).
      :rtype: list of :class:`KX_GameObject`

   .. method:: addObject(object, reference, time=0.0)

      Adds an object to the scene like the Add Object Actuator would.

      :arg object: The (name of the) object to add.
      :type object: :class:`KX_GameObject` or string
      :arg reference: The (name of the) object which position, orientation, and scale to copy (optional), if the object to add is a light and there is not reference the light's layer will be the same that the active layer in the blender scene.
      :type reference: :class:`KX_GameObject` or string
      :arg time: The lifetime of the added object, in frames (assumes one frame is 1/50 second). A time of 0.0 means the object will last forever (optional).
      :type time: float
      :return: The newly added object.
      :rtype: :class:`KX_GameObject`

      .. code-block:: python

         import bge

         cont = bge.logic.getCurrentController()
         scene = bge.logic.getCurrentScene()

         # "Bullet" is an object in a hidden (inactive) layer. The copy appears at the
         # position and orientation of the owner and is removed after 100 / 50 = 2 seconds.
         bullet = scene.addObject("Bullet", cont.owner, 100)
         bullet.setLinearVelocity((0.0, 20.0, 0.0), True)  # "Bullet" is a dynamic object

   .. method:: end()

      Removes the scene from the game.

   .. method:: restart()

      Restarts the scene.

   .. method:: replace(scene)

      Replaces this scene with another one.

      :arg scene: The name of the scene to replace this scene with.
      :type scene: string
      :return: True if the scene exists and was scheduled for addition, False otherwise.
      :rtype: boolean

   .. method:: suspend()

      Suspends this scene.

   .. method:: resume()

      Resume this scene.

   .. method:: get(key, default=None)

      Return the value matching key, or the default value if its not found.
      :return: The key value or a default.

   .. method:: drawObstacleSimulation()

      Draw debug visualization of obstacle simulation.

   .. method:: convertObject(name, children=True)

      Converts an object of this scene that was left out at load by its Convert flag, and its unconverted
      children. The object lands in :data:`objects` when it is on an active layer, otherwise in
      :data:`objectsInactive` (ready for :meth:`addObject`). An object that is already converted is returned as is.

      :arg name: name of the object, see :data:`unconvertedObjects`
      :type name: string
      :arg children: also convert the unconverted children
      :type children: boolean
      :rtype: :class:`KX_GameObject`
      :raises ValueError: when the object cannot be converted

   .. method:: setQualityPreset(name)

      Sets the global quality preset. Steps and samples (SSAO, SSGI, SSR, Light Scattering, clouds,
      Volumetric Fog) change now; resolutions, shadows, DOF and sky apply on the next :meth:`restart` or load.

      :arg name: one of 'CUSTOM', 'VERY_LOW', 'LOW', 'MEDIUM', 'HIGH', 'ULTRA' or 'AUTO'
      :type name: string
      :raises ValueError: when the name is not a preset

   .. method:: getQualityPreset()

      Returns the name of the global quality preset ('CUSTOM', 'VERY_LOW', ..., 'AUTO').

      :rtype: string

   .. method:: play_take(name)

      Plays a Rec Play take on all its actors.

      :arg name: name of the take, see :data:`takes`
      :type name: string
      :return: True when the take exists
      :rtype: boolean

   .. method:: play_cutscene(sequence=0)

      Starts the converted native Cutscene sequence.

      :arg sequence: index of the sequence
      :type sequence: integer
      :return: True on success
      :rtype: boolean
      :raises RuntimeError: when the scene has no converted Cutscene, or the sequence index is out of range

   .. method:: stop_cutscene()

      Stops the native Cutscene and removes the objects it spawned.

      :raises RuntimeError: when the scene has no converted Cutscene

   .. method:: skip_cutscene()

      Jumps to the end of the playing Cutscene: dialogs, waits, camera paths and fades are dropped, the other
      remaining events run (camera restore, unlock, scene change). Tab or the gamepad Start button do the same
      unless ``range.logic.globalDict['cutscene_skip']`` is False.

      :return: False when nothing was playing
      :rtype: boolean
      :raises RuntimeError: when the scene has no converted Cutscene

   .. method:: restart_cutscene()

      Restarts the active native Cutscene and removes the objects it spawned.

      :raises RuntimeError: when the scene has no active converted Cutscene

   .. method:: release_cutscene_trigger(name)

      Releases a Cutscene Wait Trigger event that is waiting for ``name``. If the Cutscene is not waiting for it
      yet, the trigger is kept and satisfies the next Wait Trigger with the same name. A message whose subject is
      ``name`` does the same.

      :arg name: name of the trigger
      :type name: string
      :return: True if the Cutscene was waiting for it now
      :rtype: boolean
      :raises RuntimeError: when the scene has no converted Cutscene
