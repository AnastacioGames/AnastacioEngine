KX_CharacterWrapper(EXP_PyObjectPlus)
=====================================

base class --- :class:`EXP_PyObjectPlus`

.. class:: KX_CharacterWrapper(EXP_PyObjectPlus)

   A wrapper to expose character physics options.

   .. note::
      When the character's object is removed, every method and attribute of the wrapper raises
      ``ReferenceError``. Suspending physics keeps the character, so the wrapper still works.

   .. attribute:: onGround

      Whether or not the character is on the ground. (read-only)

      :type: boolean

   .. attribute:: gravity

      The gravity value used for the character.

      :type: float

   .. attribute:: fallSpeed

      The character falling speed.

      :type: float

   .. attribute:: maxJumps

      The maximum number of jumps a character can perform before having to touch the ground. By default this is set to 1. 2 allows for a double jump, etc.

      :type: int in [0, 255], default 1

   .. attribute:: jumpCount

      The current jump count. This can be used to have different logic for a single jump versus a double jump. For example, a different animation for the second jump.

      :type: int

   .. attribute:: jumpSpeed

      The character jumping speed.

      :type: float

   .. attribute:: maxSlope

      The maximum slope which the character can climb.

      :type: float

   .. attribute:: walkDirection

      The speed and direction the character is traveling in using world coordinates. This should be used instead of applyMovement() to properly move the character.

      :type: Vector((x, y, z))

      .. code-block:: python

         import bge
         from mathutils import Vector

         obj = bge.logic.getCurrentController().owner  # physics type Character
         character = bge.constraints.getCharacter(obj)
         inputs = bge.logic.keyboard.inputs

         # A distance per physics step, not per second. With 60 logic steps and 2 physics
         # substeps (the new file default), 0.05 is 6 units/s.
         # It keeps its value, so set it to zero to stop.
         step = 0.05 if inputs[bge.events.WKEY].active else 0.0
         character.walkDirection = obj.worldOrientation * Vector((0.0, step, 0.0))

   .. method:: jump()

      The character jumps based on it's jump speed.

      .. code-block:: python

         character = bge.constraints.getCharacter(obj)
         if bge.logic.keyboard.inputs[bge.events.SPACEKEY].activated:
             character.jump()  # does nothing once maxJumps is used up
      
   .. attribute:: jumpDirection

      The direction the character is jumping.

      :type: Vector((x, y, z))
      
   .. method:: setVelocity(velocity, time, local=False)

      Sets the character's linear velocity for a given period.

      This method sets character's velocity through it's center of mass during a period.

      :arg velocity: Linear velocity vector.
      :type velocity: 3D Vector
      :arg time: Period while applying linear velocity.
      :type time: float
      :arg local:
         * False: you get the "global" velocity ie: relative to world orientation.
         * True: you get the "local" velocity ie: relative to object orientation.
      :type local: boolean
      
   .. attribute:: smoothMovement

      Smooth movement caused by walking direction.

      :type: float (0.0 to 1.0)

   .. attribute:: posture

      Current posture (the collision shape in use). Setting it asks for a new posture;
      standing up waits until there is room above the character (see :data:`canStand`).

      :type: string, one of ``'STAND'``, ``'CROUCH'``, ``'CRAWL'``, ``'JUMP_TUCK'``

   .. attribute:: canStand

      True when there is room to stand up from the current posture.

      :type: boolean (read-only)

   .. attribute:: running

      Run mode: while True the character walks with the object's Run Speed factor.

      :type: boolean

   .. method:: reset()

      Resets the character velocity and walk direction.
