BL_ArmatureObject(KX_GameObject)
================================

base class --- :class:`KX_GameObject`

.. class:: BL_ArmatureObject(KX_GameObject)

   An armature object.

   .. attribute:: constraints

      The list of armature constraint defined on this armature.
      Elements of the list can be accessed by index or string.
      The key format for string access is '<bone_name>:<constraint_name>'.

      :type: list of :class:`BL_ArmatureConstraint`

   .. attribute:: channels

      The list of armature channels.
      Elements of the list can be accessed by index or name the bone.

      :type: list of :class:`BL_ArmatureChannel`

   .. method:: update()

      Ensures that the armature will be updated on next graphic frame.

      This action is unecessary if a KX_ArmatureActuator with mode run is active
      or if an action is playing. Use this function in other cases. It must be called
      on each frame to ensure that the armature is updated continously.
   .. method:: draw()

      Draw lines that represent armature to view it in real time.


   .. method:: setBoneRotationOffset(bone, rotation)

      Extra rotation for a bone on top of the playing actions, in the bone's local space. It stays until :meth:`clearBoneRotationOffset`.

      :arg bone: name of the bone
      :type bone: string
      :arg rotation: euler XYZ (3 floats, radians) or quaternion (4 floats, w x y z)
      :type rotation: sequence of floats

      :raises ValueError: when the bone is not found or the rotation has another size

   .. method:: clearBoneRotationOffset(bone=None)

      Removes the extra rotation of one bone, or of all bones.

      :arg bone: name of the bone, None for all bones
      :type bone: string or None
