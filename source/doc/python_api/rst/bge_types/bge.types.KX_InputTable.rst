KX_InputTable(EXP_Value)
========================

base class --- :class:`EXP_Value`

.. class:: KX_InputTable(EXP_Value)

   An action of an input map (for example "Jump" or "Move"), with its bindings. Get it from :attr:`KX_InputSystem.inputMaps`. The state is the result of all the bindings of the table (keyboard, mouse and joystick). While the debug UI is blocking the input events, every attribute reads as "no input" (False, or zeros for :attr:`values`).

   .. attribute:: activated

      True on the frame when any binding became active (read-only).

      :type: boolean

   .. attribute:: active

      True while any binding is active (read-only).

      :type: boolean

   .. attribute:: released

      True on the frame when any binding was released (read-only).

      :type: boolean

   .. attribute:: values

      Current value of the table (read-only), after the bindings and the processors (invert, scale, dead zone...) of the map. For a table of the value type it is a tuple with one number for each axis of the table (2 for a 2D control, 3 for a 3D control) or a single float for a 1D control. The mouse bindings give the movement of the mouse since the last frame times the sensitivity. For a table that is not of the value type it is False.

      :type: tuple of float, float or False

