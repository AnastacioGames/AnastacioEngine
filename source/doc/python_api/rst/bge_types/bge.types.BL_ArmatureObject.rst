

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
