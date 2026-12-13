KX_InputSystem(EXP_PyObjectPlus)
================================

base class --- :class:`EXP_PyObjectPlus`

.. class:: KX_InputSystem(EXP_PyObjectPlus)

   The input maps of the game, available as :data:`bge.logic.inputSystem`. Each map is a JSON file of the ``KeyMapping`` folder, next to the game file, and holds input tables (actions) with their bindings.

   .. code-block:: python

      from bge import logic

      jump = logic.inputSystem.inputMaps["Player"]["Jump"]
      if jump.activated:
          print("jump")

   .. method:: reloadInputMaps()

      Loads the JSON files of the maps again, so the changes made with :meth:`changeKeyMap`, :meth:`changeSensitivity` and :meth:`changeJoystickIndex` take effect. It is slow (the engine logs a warning), so do not call it every frame.

   .. method:: changeKeyMap(inputMap, inputTable, name, keyType, value)

      Changes the key of a binding **in the JSON file** of the map (the file is rewritten). Logs an error and returns False when the map, the table, the binding or ``keyType`` is not found, or the file cannot be written.

      :arg inputMap: name of the map (the file name without ``.json``).
      :type inputMap: string
      :arg inputTable: name of the input table.
      :type inputTable: string
      :arg name: name of the binding.
      :type name: string
      :arg keyType: name of the field of the binding that holds the key.
      :type keyType: string
      :arg value: the new key code.
      :type value: integer
      :return: True when the file was saved.
      :rtype: boolean

   .. method:: changeSensitivity(inputMap, inputTable, name, value)

      Changes the sensitivity of a binding in the JSON file of the map. Same errors and return value as :meth:`changeKeyMap`.

      :type inputMap: string
      :type inputTable: string
      :type name: string
      :arg value: the new sensitivity.
      :type value: float
      :rtype: boolean

   .. method:: changeJoystickIndex(inputMap, inputTable, name, value)

      Changes the joystick index of a binding in the JSON file of the map. Same errors and return value as :meth:`changeKeyMap`.

      :type inputMap: string
      :type inputTable: string
      :type name: string
      :arg value: the new joystick index.
      :type value: integer
      :rtype: boolean

   .. attribute:: inputMaps

      The loaded maps (read-only). A dictionary of ``{map name: {table name: KX_InputTable}}``.

      :type: dict

