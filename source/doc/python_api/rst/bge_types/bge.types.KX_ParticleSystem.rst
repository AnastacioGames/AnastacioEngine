KX_ParticleSystem(EXP_PyObjectPlus)
===================================

base class --- :class:`EXP_PyObjectPlus`

.. class:: KX_ParticleSystem(EXP_PyObjectPlus)

   GPU particle emitter of an object. Get it from :attr:`KX_GameObject.particles` (or :attr:`KX_GameObject.particlesMix`).
   It follows the object: when the object is freed, reading or writing any attribute raises ``SystemError``.

   .. method:: burst()

      Births the whole particle pool at once on the next frame. Only has an effect on emitters in burst mode (:attr:`emissionMode` ``'BURST'``).

   .. attribute:: enabled

      Turns the simulation and the drawing on or off, independent of the visibility of the owner object.

      :type: boolean

   .. attribute:: particleCount

      Size of the particle pool. Must be a positive integer; setting it resizes the pool (``RuntimeError`` if that fails).

      :type: integer

   .. attribute:: lifetime

      Life of each particle, in seconds.

      :type: float

   .. attribute:: gravity

      Acceleration applied to the particles.

      :type: :class:`mathutils.Vector` (3 values)

   .. attribute:: drag

      Velocity lost per second (the velocity is multiplied by ``exp(-drag * dt)``).

      :type: float

   .. attribute:: velocity

      Base velocity of a new particle.

      :type: :class:`mathutils.Vector` (3 values)

   .. attribute:: velocityRandomness

      Random variation around :attr:`velocity`. Used when :attr:`emissionAngle` is 180 or more.

      :type: float

   .. attribute:: emitterPosition

      Offset of the emission point from the owner object, in local space (it does not drift when the object moves).

      :type: :class:`mathutils.Vector` (3 values)

   .. attribute:: emitterRadius

      Radius of the emission area.

      :type: float

   .. attribute:: emissionDirection

      Axis of the emission cone.

      :type: :class:`mathutils.Vector` (3 values)

   .. attribute:: emissionAngle

      Half-angle of the emission cone, in degrees. 180 or more (default) keeps the plain emission around :attr:`velocity`.

      :type: float

   .. attribute:: emissionMode

      ``'CONTINUOUS'`` or ``'BURST'``. Same switch as :attr:`burstMode`.

      :type: string

   .. attribute:: burstMode

      True for burst emission: the pool starts dead and is born all at once after :meth:`burst`.

      :type: boolean

   .. attribute:: burstInterval

      Seconds between automatic bursts. 0 or less means only :meth:`burst` makes a burst.

      :type: float

   .. attribute:: size

      Size of the billboards at birth.

      :type: float

   .. attribute:: endSize

      Size at the end of the life. Equal to :attr:`size` until a script changes it, so there is no gradient by default.

      :type: float

   .. attribute:: color

      Color (RGBA) at birth.

      :type: :class:`mathutils.Vector` (4 values)

   .. attribute:: endColor

      Color at the end of the life. Equal to :attr:`color` until a script changes it.

      :type: :class:`mathutils.Vector` (4 values)

   .. attribute:: texture

      File path of the sprite texture. Empty string clears it (procedural round mask). Setting it loads the image (``ValueError`` if it cannot be loaded).

      :type: string

   .. attribute:: flipbook

      Sprite sheet as ``(columns, rows, cycles, random_start)``. Setting accepts ``(columns, rows)`` or the full tuple. ``(1, 1, ...)`` is a plain texture.

      :type: tuple (int, int, float, bool)

   .. attribute:: fragmentShaderPath

      Path of a ``.glsl`` file with the body of the fragment shader, replacing the default look. Empty string restores the default. The file is reloaded when it changes on disk. A file that does not compile raises ``ValueError``.

      :type: string

   .. attribute:: blendMode

      ``'ALPHA'`` or ``'ADDITIVE'``.

      :type: string

   .. attribute:: billboardMode

      ``'CAMERA_FACING'``, ``'VERTICAL'`` or ``'HORIZONTAL'``.

      :type: string

   .. attribute:: useBackfaceCulling

      Hides the quads seen from behind (useful with ``'VERTICAL'`` and ``'HORIZONTAL'`` billboards).

      :type: boolean

   .. attribute:: useObjectRotation

      Gravity, velocity, emission direction, emitter offset and the vortex axis follow the rotation of the owner object.

      :type: boolean

   .. attribute:: collisionMode

      0 - none, 1 - ground plane, 2 - screen space. Any other value raises ``ValueError``.

      :type: integer

   .. attribute:: collisionHeight

      Height of the ground plane used by :attr:`collisionMode` 1.

      :type: float

   .. attribute:: collisionBounce

      Bounce of the particles when they collide.

      :type: float

   .. attribute:: collisionFriction

      Friction of the particles when they collide.

      :type: float

   .. attribute:: useVortex

      Spins the particles around the Z axis of the emitter, as a funnel.

      :type: boolean

   .. attribute:: vortexHeight

      Height of the vortex funnel.

      :type: float

   .. attribute:: vortexRadiusTop

      Radius of the funnel at :attr:`vortexHeight`.

      :type: float

   .. attribute:: vortexRotationSpeed

      Turns per second around the axis.

      :type: float

   .. attribute:: useDebugUi

      Shows this emitter in the particle debug window.

      :type: boolean

   .. attribute:: debugUI

      Whether "Live Debug UI" was checked on the emitter when the scene was converted (read-only).

      :type: boolean

