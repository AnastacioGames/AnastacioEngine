KX_VRHeadSensor(SCA_ISensor)
============================

base class --- :class:`SCA_ISensor`

.. class:: KX_VRHeadSensor(SCA_ISensor)

   Detects head gestures through the orientation of the active camera of the scene (the VR headset when one drives it). Angles are in radians.

   .. attribute:: mode

      Gesture that makes the sensor positive. Range 0 to 5:

      * 0 - looking up (pitch >= :attr:`angle`);
      * 1 - looking down (pitch <= -:attr:`angle`);
      * 2 - head tilted to the left (roll >= :attr:`angle`);
      * 3 - head tilted to the right (roll <= -:attr:`angle`);
      * 4 - nod: the pitch moves away from the rest value by :attr:`angle` and comes back, inside :attr:`time`;
      * 5 - shake: the same with the yaw.

      :type: integer

   .. attribute:: angle

      Angle of the gesture, in radians. Range 0.0 to 1.6.

      :type: float

   .. attribute:: time

      Time allowed for the nod and shake gestures, in seconds. Range 0.05 to 10.0.

      :type: float

   .. attribute:: pitch

      Current pitch of the head in radians; positive looking up (read-only).

      :type: float

   .. attribute:: yaw

      Current yaw of the head in radians, unwrapped so it does not jump at +-180 degrees (read-only).

      :type: float

   .. attribute:: roll

      Current roll of the head in radians; positive when tilted to the left (read-only).

      :type: float

