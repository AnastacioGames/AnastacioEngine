

   .. attribute:: compileLog

      Compiler messages of the last compile (read-only).

      :type: string (read only)

   .. attribute:: sourceName

      Name of the shader source (read-only).

      :type: string (read only)

   .. attribute:: sourcePath

      Path of the external shader file, empty when the source is inline (read-only).

      :type: string (read only)

   .. attribute:: activeUniforms

      The uniforms the driver kept, as (name, type, size) tuples (read-only). The driver removes unused uniforms.

      :type: list of tuples (read only)

   .. method:: recompile(fragmentProgram=None)

      Compiles a new fragment source. Without an argument it reads the external text file again, or recompiles the current source when there is none.

      :arg fragmentProgram: new GLSL fragment source
      :type fragmentProgram: string or None
      :rtype: boolean
      :return: True on success, otherwise see :data:`compileLog`

   .. method:: setUniform(name, value)

      Sets a uniform by name. The type comes from the shader (float, vec2-4, int, ivec2-4, bool, mat3, mat4 or arrays of them). The value is kept after a recompile.

      :arg name: uniform name
      :type name: string
      :arg value: new value
      :type value: number, sequence or matrix

      :raises KeyError: when there is no active uniform with that name
