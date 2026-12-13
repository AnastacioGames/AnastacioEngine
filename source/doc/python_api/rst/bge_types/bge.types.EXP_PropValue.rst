EXP_PropValue(EXP_Value)
========================

base class --- :class:`EXP_Value`

.. class:: EXP_PropValue(EXP_Value)

   Internal base class of :class:`EXP_ListValue`. It has no Python attributes or methods. In the running engine it is not a Python type of its own: ``EXP_ListValue`` derives directly from :class:`EXP_Value`, so ``isinstance(x, EXP_PropValue)`` is not available. It is kept here only to match the C++ class hierarchy.

