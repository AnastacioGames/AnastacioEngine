

   .. method:: getCurrentSpeedKmh()

      Current speed in km/h.
      :rtype: float

   .. method:: getCurrentSpeedMps()

      Current speed in m/s.
      :rtype: float

   .. method:: getForwardVector()

      The forward direction of the vehicle.
      :rtype: :class:`mathutils.Vector`

   .. method:: getCoordinateSystem()

      The (right, up, forward) axis indices of the chassis.
      :rtype: tuple of 3 ints

   .. method:: setCoordinateSystem(rightIndex, upIndex, forwardIndex)

      Sets the chassis axes. The three indices must be a permutation of (0, 1, 2).

      :arg rightIndex: axis index
      :type rightIndex: int
      :arg upIndex: axis index
      :type upIndex: int
      :arg forwardIndex: axis index
      :type forwardIndex: int

      :raises ValueError: when they are not a permutation of (0, 1, 2)

   .. method:: resetSuspension()

      Resets the suspension of the vehicle.

   .. method:: getWheelConfig(wheelIndex)

      The configuration of a wheel.

      :arg wheelIndex: index of the wheel
      :type wheelIndex: int
      :rtype: dict

      :return: a dict with index, connectionPoint, downDirection, axleDirection, suspensionRestLength, wheelRadius, hasSteering and isDriveWheel

   .. method:: getWheelState(wheelIndex)

      The state of a wheel from the last physics tick.

      :arg wheelIndex: index of the wheel
      :type wheelIndex: int
      :rtype: dict

      :return: a dict with index, physicsTick, worldPosition, worldOrientation, rotation, isInContact, contactNormal, contactPoint, suspensionForce and hardPointWorld

   .. method:: setWheelIsDriveWheel(wheelIndex, isDriveWheel)

      Marks a wheel as a drive wheel or not.

      :arg wheelIndex: index of the wheel
      :type wheelIndex: int
      :arg isDriveWheel: True for a drive wheel
      :type isDriveWheel: boolean

   .. method:: setSuspensionRestLength(value, wheelIndex)

      Queues a new suspension rest length for a wheel. The value must be a positive number.

      :arg value: length
      :type value: float
      :arg wheelIndex: index of the wheel
      :type wheelIndex: int

   .. method:: setWheelRadius(value, wheelIndex)

      Queues a new radius for a wheel. The value must be a positive number.

      :arg value: radius
      :type value: float
      :arg wheelIndex: index of the wheel
      :type wheelIndex: int

   .. method:: savePreset(path)

      Saves the vehicle settings to a preset file.

      :arg path: file path
      :type path: string

   .. method:: loadPreset(path)

      Loads the vehicle settings from a preset file.

      :arg path: file path
      :type path: string

   .. method:: rebuildPreset(path, wheelObjects)

      Builds a replacement vehicle from a preset file. The preset and the wheel objects must have the same number of wheels, and the wheel objects must be different objects without an active physics or collision controller.

      :arg path: preset file path
      :type path: string
      :arg wheelObjects: one object per wheel
      :type wheelObjects: sequence of KX_GameObject

      :raises ValueError: when the preset or the wheel objects are not valid
      :raises RuntimeError: when the replacement vehicle cannot be created or validated

   .. attribute:: constraint_id

      Id of the vehicle constraint (read-only).

      :type: int (read only)

   .. attribute:: constraint_type

      Constraint type, always the vehicle constraint (read-only).

      :type: int (read only)
