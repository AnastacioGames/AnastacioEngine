# Auditoria: referência Python × bindings C++

Conferência estática (sem binário) entre `source/doc/python_api/rst/bge_types/*.rst` e as tabelas
`Attributes[]` / `Methods[]` do C++ em `source/source/gameengine`. Ferramenta: `python tools/check_api_docs.py`
(2026-12-13).

## Resultado

- **Documentado e inexistente no C++: nada real.** Os avisos do script são falsos positivos:
  `BL_ArmatureChannel` usa outra forma de tabela (`EXP_PYATTRIBUTE_*_RO` sobre `bPoseChannel`) e
  `KX_PythonComponent` é Python puro (`args`, `start`, `update`, `dispose`).
- **Existe no C++ e falta no `.rst`: 242 itens em 25 classes** (lista abaixo). São recursos novos da
  Anastacio (câmera, soft body, veículo, cutscene, céu, filtros 2D) que só aparecem em outros docs
  (`camera-fx.md`, `rec-play-api.md`, changelog) ou em lugar nenhum.
- **Classes com tabela C++ e sem `.rst`:** ['EXP_BaseListValue', 'EXP_BaseListWrapper', 'KX_AddObjectActuator', 'KX_AnimationEvent', 'KX_AnimationEventManager', 'KX_ChangeColorActuator', 'KX_DynamicActuator', 'KX_InputSystem', 'KX_InputTable', 'KX_LightningActuator', 'KX_MeshBuilder', 'KX_MeshBuilderSlot', 'KX_MicrophoneSensor', 'KX_MovementSensor', 'KX_ParticleSystem', 'KX_PythonJoystick', 'KX_PythonKeyboard', 'KX_PythonMouse', 'KX_ReplaceMeshActuator', 'KX_Speaker', 'KX_VRHeadSensor', 'KX_VideoActuator', 'KX_VoiceActuator', 'SCA_WaitActuator', 'Texture']

## Atualização: classes já documentadas

> Resolvido depois: `useLightFlash`, `flashStrength` e `flashDuration` foram adicionados a `KX_GameObject::Attributes[]` (C++ ainda não compilado).

`KX_Camera` (48 itens), `KX_Scene` (16) e `KX_GameObject` (78) foram escritas a partir do C++ (limites, padrões,
docstrings). Achado no C++: `useLightFlash`, `flashStrength` e `flashDuration` estão na tabela
`destruction_attributes` de `KX_GameObject_Python.cpp`, mas faltam em `KX_GameObject::Attributes[]`, então não
existem em Python. Corrigir exige uma linha por atributo e compilar no Windows; não alterei. Além disso,
`linearVelocity`/`angularVelocity` leem o valor local e escrevem o valor de mundo (documentado como está).

Todas as outras classes com `.rst` também foram completadas (atuadores, sensores, `KX_WorldInfo`,
`KX_2DFilter`, `KX_2DFilterManager`, `KX_FontObject`, `KX_VehicleWrapper`, `BL_ArmatureObject` e as menores). O script
agora não aponta nenhum item em classe com `.rst`. Faltam só as 25 classes sem `.rst`. Falsos positivos descartados:
`KX_LibLoadStatus.onProgress` e `KX_FontObject.dpi` estão comentados no C++.

## Conferência no runtime Linux (0.7.3, 2026-12-13)

Rodado o `AnastacioRuntime` Linux da release 0.7.3 (`--server`, Mesa por software, `libegl1`/`libgl1-mesa-dri` do apt)
com `tools/autocomplete/despejar_api.py`, e comparados os nomes reais com os `.rst`:

- **Todo atributo e método documentado existe no runtime**, nas classes que existem. Os 242 itens novos escritos
  nesta rodada foram todos encontrados.
- **`useLightFlash`, `flashStrength` e `flashDuration` não existem em Python** (confirmado no binário): estão só na
  tabela interna de `KX_GameObject_Python.cpp`.
- **`KX_GameObject.net` existe e não tem doc.** O script estático não o vê (getter por função livre).
- **Páginas com nome antigo:** os `.rst` `KX_SCA_AddObjectActuator`, `KX_SCA_DynamicActuator`,
  `KX_SCA_EndObjectActuator`, `KX_SCA_ReplaceMeshActuator`, `SCA_PythonKeyboard`, `SCA_PythonMouse` e `SCA_PythonJoystick`
  descrevem classes que o runtime chama de `KX_AddObjectActuator`, `KX_DynamicActuator`, `KX_EndObjectActuator`,
  `KX_ReplaceMeshActuator`, `KX_PythonKeyboard`, `KX_PythonMouse` e `KX_PythonJoystick`. `EXP_PropValue` e `SCA_IActuator`
  também não existem como classe no Python (a herança pula essas duas). As páginas foram mantidas, porque
  30 páginas as usam como base, e agora dizem isso explicitamente (2026-12-13).
- Isso prova que os nomes existem, não o comportamento descrito.

## Conferência de comportamento no runtime Linux

`tools/check_api_runtime.py` (rodado no runtime 0.7.3 com uma cena de uma câmera, uma luz e dois objetos):

- **22 de 22 limites de `KX_Camera` batem** com a referência (valor fora da faixa é limitado ao máximo/mínimo escrito).
- Os padrões escritos batem, exceto `focusManualDistance` (a struct do C++ diz 10, o arquivo traz 0.0): corrigido na doc.
- `trackScreenOffset` devolve `list`, não `Vector`: corrigido na doc.
- `KX_Scene`: `setQualityPreset("XYZ")` levanta `ValueError`, e as cinco funções de cutscene levantam `RuntimeError` sem cutscene convertida, como descrito.
- `KX_GameObject`: atributos de destruição levantam `AttributeError` em objeto que não é destrutível/explosivo/deformável; `setSoftVolume(5.0)` e
  `setCcdMotionThreshold(500.0)` levantam `TypeError`; `strikeLightning()` em objeto sem raios levanta `TypeError` (acrescentado na doc).
- **Bug de mensagem corrigido em `KX_GameObject_Python.cpp`:** ler `angularVelocity`/`localAngularVelocity`/`worldAngularVelocity`
  sem física dizia "localLinearVelocity"/"worldLinearVelocity" (cópia e cola em `MATHUTILS_VEC_CB_ANGVEL_*`). Troca de duas
  strings, **não compilada** (só o Linux build do CI, em PR ou `workflow_dispatch`, confirma).
- Não testado: vetores com física, destruição ativa, veículo e cutscene reais (a cena de teste não tem).

## Por que não preenchi as classes sem `.rst`

Escrever a descrição de cada item sem rodar o motor seria chute, e a regra do skill `api-anastacio` é que
nome fora da referência "não existe" para quem consulta. Cada item precisa de tipo, unidade e padrão
conferidos no código. Fazer por classe, começando por `KX_Camera`, `KX_GameObject` e `KX_Scene`, que são as
mais usadas.

## Limites do script

Só enxerga tabelas no formato `Classe::Attributes[] = {...};` e `Classe::Methods[]`. Atributos criados por
`PyGetSetDef` ou em código Python não entram. Herança é seguida pela declaração `.. class:: X(Pai)`.

## Itens no C++ sem documentação, por classe

```
BL_ActionActuator ['layer', 'layerWeight']
BL_ArmatureObject ['clearBoneRotationOffset', 'setBoneRotationOffset']
KX_2DFilter ['activeUniforms', 'compileLog', 'recompile', 'setUniform', 'sourceName', 'sourcePath']
KX_2DFilterManager ['changeBloomValues', 'changeFxaaValues', 'changeGlobalIlluminationValues', 'changeGrainValues', 'changeLightScatterValues', 'changeSSAOValues', 'changeSSGIValues', 'changeSSRValues', 'changeTonemapValues', 'compositor', 'fxaaEdgeThreshold', 'fxaaEdgeThresholdMin', 'fxaaEnabled', 'fxaaSearchSteps', 'fxaaSubpix', 'grainEnabled', 'grainStrength', 'taaEnabled', 'taaSharpen', 'taaUpscale']
KX_BlenderMaterial ['passIndex']
KX_BoundingBox ['volume']
KX_Camera ['cameraSpeed', 'catEyeStrength', 'chromaticStrength', 'directionalBlurMax', 'directionalBlurStrength', 'dofBlur', 'dofQuality', 'droneAmplitude', 'droneFrequency', 'fisheyeStrength', 'focusDistance', 'focusManualDistance', 'focusMode', 'focusObject', 'focusPosition', 'focusProperty', 'focusRange', 'focusScreenPosition', 'focusSmooth', 'focusTarget', 'focusValid', 'gazeDirection', 'shake', 'shakeAmplitude', 'shakeDecay', 'shakeFrequency', 'shakeTrauma', 'speedBlurMaxSpeed', 'speedBlurStrength', 'speedOverride', 'trackBank', 'trackDeadzone', 'trackLimit', 'trackMode', 'trackOrientation', 'trackScreenOffset', 'trackSpeed', 'useBlurProtect', 'useCatEye', 'useChromatic', 'useChromaticSpeed', 'useDirectionalBlur', 'useDof', 'useShakeRoll', 'useSpeedBlur', 'useTrackUpLock', 'useVignette', 'vignetteRadius', 'vignetteStrength']
KX_FontObject ['atlas', 'characterCount', 'dpi', 'font', 'lines', 'page', 'pageCount', 'shadowColor', 'shadowOffset', 'textBox', 'translationKey', 'useLanguageFont', 'useShadows', 'visibleCharacters']
KX_GameActuator ['extensionName', 'saveLocation']
KX_GameObject ['activitycullingdistance', 'angularVelocity', 'animationEventManager', 'anisotropicFriction', 'anisotropicFrictionCoefficients', 'bendAngle', 'bendAxis', 'bendMaxAngle', 'burstSpeed', 'debrisLifetime', 'decal', 'decalLife', 'decalSize', 'dentImpulse', 'fragments', 'getCurvePoints', 'getTurnTo', 'getVehicle', 'getVehicleGearRatios', 'getVehicleGearboxType', 'getVehicleMaxRPM', 'getVehicleMaxTorque', 'getVehicleSteeringWheel', 'hiddenFromCamera', 'impactImpulse', 'isDeformable', 'is_playing_take', 'linearVelocity', 'lookAt', 'maxDecals', 'parentRecursive', 'particles', 'particlesMix', 'passIndex', 'play_take', 'resumeAnimations', 'setActionLayerSpeed', 'setActionLayerWeight', 'setCcdMotionThreshold', 'setCcdSweptSphereRadius', 'setHalfAnimations', 'setSoftAnchorsHardness', 'setSoftAngularStiffness', 'setSoftClusterSolverIterations', 'setSoftContactsHardness', 'setSoftDampingCoefficient', 'setSoftDragCoefficient', 'setSoftDriftSolverIterations', 'setSoftDynamicFrictionCoefficient', 'setSoftKineticContactsHardness', 'setSoftLiftCoefficient', 'setSoftLinearStiffness', 'setSoftPoseMatching', 'setSoftPoseMatchingCoefficient', 'setSoftPositionSolverIterations', 'setSoftPressureCoefficient', 'setSoftRigidContactsHardness', 'setSoftVelocitiesCorrectionFactor', 'setSoftVelocitySolverIterations', 'setSoftVolume', 'setSoftVolumeConversationCoefficient', 'setSoftVsKineticHardness', 'setSoftVsKineticImpulseSplitCluster', 'setSoftVsRigidHardness', 'setSoftVsRigidImpulseSplitCluster', 'setSoftVsSoftHardness', 'setSoftVsSoftImpulseSplitCluster', 'setVehicleGearRatios', 'setVehicleMaxRPM', 'setVehicleMaxTorque', 'stop_take', 'strikeLightning', 'suspendAnimations', 'useBreakOnCollision', 'useChainReaction', 'useDentOnCollision', 'useExplodeOnImpact', 'useInheritVelocity']
KX_LibLoadStatus ['onProgress']
KX_LightObject ['autoShadowUpdate']
KX_LodManager ['updatePhysics']
KX_Mesh ['destruct']
KX_PythonMotion ['headOrientation', 'recenter', 'recenterTime', 'smoothing']
KX_RaySensor ['gazeAngle', 'gazeProgress', 'gazeTime']
KX_Scene ['convertObject', 'getQualityPreset', 'play_cutscene', 'play_take', 'release_cutscene_trigger', 'restart_cutscene', 'setQualityPreset', 'skip_cutscene', 'speakers', 'stop_cutscene', 'takes', 'thread_logic_1', 'unconvertedObjects', 'visible', 'worldSun']
KX_SteeringActuator ['facingMode', 'lockZVelocity', 'steeringVec']
KX_VehicleWrapper ['constraint_id', 'constraint_type', 'getCoordinateSystem', 'getCurrentSpeedKmh', 'getCurrentSpeedMps', 'getForwardVector', 'getWheelConfig', 'getWheelState', 'loadPreset', 'rebuildPreset', 'resetSuspension', 'savePreset', 'setCoordinateSystem', 'setSuspensionRestLength', 'setWheelIsDriveWheel', 'setWheelRadius']
KX_WorldInfo ['atmosphereAltitude', 'atmosphereIntensity', 'atmosphereMieDensity', 'atmosphereMieDirection', 'atmosphereRayleighColor', 'atmosphereRayleighDensity', 'auroraColors', 'backgroundColor', 'getWeather', 'moonBrightness', 'moonSize', 'skyType', 'starStyle', 'sunSize', 'useSkyAurora', 'useSkyMoon', 'useSkyStars']
SCA_ActuatorSensor ['mode']
SCA_DelaySensor ['useDelta']
SCA_ILogicBrick ['fireCount']
SCA_ISensor ['useDeltaTime']
SCA_MouseSensor ['holdTime']
```

## Atualização: todas as classes têm página

As 17 classes que ainda não tinham `.rst` foram documentadas a partir do C++: `KX_Speaker`, `KX_ParticleSystem`,
`KX_MeshBuilder`, `KX_MeshBuilderSlot`, `KX_InputSystem`, `KX_InputTable`, `KX_AnimationEvent`,
`KX_AnimationEventManager`, `EXP_ListWrapper`, `KX_ChangeColorActuator`, `KX_LightningActuator`,
`KX_VoiceActuator`, `KX_VideoActuator`, `SCA_WaitActuator`, `KX_MicrophoneSensor`, `KX_MovementSensor` e
`KX_VRHeadSensor`. `EXP_BaseListValue` é a classe C++ que o runtime expõe como `EXP_ListValue` (já documentada) e
`Texture` está em `bge.texture.rst`; o `check_api_docs.py` passou a reconhecer os dois casos. O script agora lê
também vários nomes sob um mesmo `.. attribute::`.

Achado no C++, não alterado: `KX_MeshBuilderSlot.primitive` devolve `PyBool_FromLong(tipo)`, ou seja, um booleano
(False para triângulos, True para pontos e linhas) em vez do número do tipo. A página descreve o comportamento atual.
