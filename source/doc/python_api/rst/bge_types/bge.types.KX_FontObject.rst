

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
