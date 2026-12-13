SCA_IActuator(SCA_ILogicBrick)
==============================

base class --- :class:`SCA_ILogicBrick`

.. class:: SCA_IActuator(SCA_ILogicBrick)

   Base class for all actuator logic bricks. It has no Python attributes or methods of its own. In the running engine it is not a Python type: each actuator class derives directly from :class:`SCA_ILogicBrick`, so ``isinstance(x, SCA_IActuator)`` is not available. It is kept here only to match the C++ class hierarchy. To test for an actuator, use the concrete class (for example ``KX_SoundActuator``) or the object's ``actuators`` list.
