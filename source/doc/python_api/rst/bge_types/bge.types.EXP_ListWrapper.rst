EXP_ListWrapper(EXP_Value)
==========================

base class --- :class:`EXP_Value`

.. class:: EXP_ListWrapper(EXP_Value)

   A read-only list that wraps a sequence owned by an object, for example :attr:`KX_MeshBuilderSlot.vertices` or :attr:`KX_AnimationEventManager.events`. It supports the usual sequence operations (indexing, ``len()``, iteration); the items are created when they are read. Reading it after its owner was freed raises ``SystemError``.

   .. method:: get(key, default=None)

      Same as ``dict.get``: returns the item whose name is ``key``, or ``default`` when there is none. Only works for lists whose items have names; otherwise raises ``SystemError``.

      :arg key: name of the item.
      :type key: string
      :return: the item or ``default``.

