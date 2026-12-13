KX_AnimationEvent(EXP_Value)
============================

base class --- :class:`EXP_Value`

.. class:: KX_AnimationEvent(EXP_Value)

   An animation event of an object: it fires at trigger frames of an action and can call a Python function (``module.function``). Get it from :attr:`KX_AnimationEventManager.events`.

   .. method:: getFireCount(index=-1)

      Number of times a trigger fired.

      :arg index: index of the trigger in :attr:`triggers`; -1 counts all the triggers together.
      :type index: integer
      :rtype: integer

   .. attribute:: triggers

      The frame of each trigger of the event (read-only).

      :type: list of integer

