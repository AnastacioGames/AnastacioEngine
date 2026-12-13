KX_FontObject(KX_GameObject)
============================

base class --- :class:`KX_GameObject`

.. class:: KX_FontObject(KX_GameObject)

   A Font object.

   .. code-block:: python

      # Display a message about the exit key using a Font object.
      import bge

      co = bge.logic.getCurrentController()
      font = co.owner

      exit_key = bge.events.EventToString(bge.logic.getExitKey())

      if exit_key.endswith("KEY"):
          exit_key = exit_key[:-3]

      font.text = "Press key '%s' to quit the game." % exit_key

   .. code-block:: python

      # Show the score stored in a game property.
      import bge

      font = bge.logic.getCurrentController().owner
      font.text = "Score: %d" % font["score"]

   .. code-block:: python

      # Center the text on the X axis, using its current width.
      import bge

      font = bge.logic.getCurrentController().owner
      font.text = "Game Over"
      font.localPosition.x = -font.dimensions.x / 2

   .. code-block:: python

      # Reveal the text one letter at a time. Run it every frame (Always sensor with True Pulse).
      import bge

      font = bge.logic.getCurrentController().owner

      if font.visibleCharacters < font.characterCount:
          font.visibleCharacters += 1

   .. code-block:: python

      # Add a dark shadow behind the text.
      import bge

      font = bge.logic.getCurrentController().owner
      font.useShadows = True
      font.shadowColor = [0.0, 0.0, 0.0, 0.8]
      font.shadowOffset = [0.02, -0.02]

   .. attribute:: text

      The text displayed by this Font object.

      :type: string
   .. attribute:: resolution

      The resolution of the font police.

      .. warning::

         High resolution can use a lot of memory and may crash.

      :type: float (0.1 to 50.0)

   .. attribute:: size

      The size (scale factor) of the font object, scaled from font object origin (affects text resolution).

      .. warning::

         High size can use a lot of memory and may crash.

      :type: float (0.0001 to 40.0)

   .. attribute:: dimensions

      The size (width and height) of the current text in Blender Units.

      :type: :class:`mathutils.Vector`


   .. attribute:: useShadows

      Draws a shadow behind the text.

      :type: boolean

   .. attribute:: shadowOffset

      Offset of the shadow.

      :type: tuple of 2 floats

   .. attribute:: shadowColor

      RGBA color of the shadow.

      :type: tuple of 4 floats

   .. attribute:: font

      Name of the font in the game file. Setting an unknown name raises ValueError.

      :type: string or None

   .. attribute:: atlas

      Name of the text data that holds a bitmap atlas. An empty name uses the object's own text data. Setting an unknown name raises ValueError.

      :type: string or None

   .. attribute:: translationKey

      Translation key; the text is translated again at the next draw.

      :type: string

   .. attribute:: useLanguageFont

      Use the font of the current language.

      :type: boolean

   .. attribute:: textBox

      Size of the text box. Negative values count as 0.

      :type: tuple of 2 floats

   .. attribute:: page

      Current page of the text in the box.

      :type: int

   .. attribute:: visibleCharacters

      Number of characters shown, -1 for all.

      :type: int

   .. attribute:: lines

      The lines of the text after wrapping (read-only).

      :type: list of strings (read only)

   .. attribute:: pageCount

      Number of pages (read-only).

      :type: int (read only)

   .. attribute:: characterCount

      Number of characters on the current page (read-only).

      :type: int (read only)
