# Mapa de código — arquivos grandes do gameengine

Guia de navegação para achar rápido onde fica cada responsabilidade nos maiores arquivos do gameengine,
sem lê-los inteiros. Não descreve arquitetura nem decisões; é só um índice. Para `KX_GameObject.cpp`, veja
[code-map-kx-gameobject.md](code-map-kx-gameobject.md).

**Linhas conferidas em 2026-12-05 (`HEAD` `f3b52b23`).** As linhas são aproximadas e envelhecem a cada edição: use-as
como ponto de partida e confirme com `grep -n "Classe::Metodo"`. O agrupamento por domínio foi feito pelo nome
dos métodos e por fronteiras confirmadas no código (marcadas onde houve conferência); leia o trecho antes de
mudar algo com base neste mapa.

Caminhos abaixo relativos a `source/source/gameengine/`.

---

## `Ketsji/KX_Scene.cpp` (5.220 linhas)

Cena em execução: dona dos objetos, listas de render, câmera ativa e bindings Python. Cutscene e Trace Rail ficam em
`Ketsji/KX_SceneCutscene.cpp` (mesma classe `KX_Scene`). O header é
`Ketsji/KX_Scene.h` (963 linhas).

| Domínio | Métodos (linha inicial) |
|---|---|
| Ciclo de vida da cena | funções `static` de réplica/destruição/atualização do SceneGraph 127–150, construtor 162, destrutor 334 |
| Acessores e listas | `GetName`/`SetName` 838–843, managers e listas (`GetObjectList`, `GetLightList`, `GetCameraList`, `GetRenderList`, `GetLogicManager`…) 898–963, framing 515–520 |
| Mundo, sol e terremoto | `Set/GetWorldInfo` 525–530, `SetWorldSun`/`GetWorldSun`/`SetAutoWorldSun`/`UpdateAutoWorldSun` 959–980, `UpdateEarthquake` 1083 |
| Suspensão e culling (config) | `Suspend`/`Resume`/`IsSuspended` 1189–1204, `SetActivityCulling` 1184, `Set/GetDbvtCulling` e oclusão 719–734 |
| Objetos: criação/réplica/grupos | `AddNodeReplicaObject` 1257, `ReplicateLogic` 1462, `DupliGroupRecurse` 1548, `IsObjectInGroup` 1690, `FindInactiveObjectAcrossScenes` 1695, `AddReplicaObject` 1768 |
| Objetos: remoção | `RemoveNodeDestructObject` 1247, `RemoveObject` 1866, `RemoveDupliGroup` 1879, `DelayedRemoveObject` 1888, `RemoveEuthanasyObjects` 1895, `NewRemoveObject` 1915 |
| Câmera e estatísticas de culling | `Get/SetActiveCamera` 1450–1468, contadores `GetLast*` 1474–1504, `Get/SetOverrideCullingCamera` 1511–1516, `SetCameraOnTop` 2318 |
| Culling e listas visíveis | `PhysicsCullingCallback` 2355, `CalculateVisibleMeshes` 2374–2397, `UpdateObjectActivity` 3737; Automatic Occluders: `CountCullingCallback` 2346 e liga/desliga dentro de `CalculateVisibleMeshes` 2481 |
| Debug (desenho e ImGui) | `GetDebugDraw` 2617, `DrawDebug` 2622, `RenderDebugProperties` 2659, `RenderDebugPropertiesImGui` 2712, `FlushDebugDraw` 2862, `AddObjectDebugProperties` 1229 |
| Frame lógico | `LogicBeginFrame` 2867, `LogicUpdateFrame` 3197, `LogicEndFrame` 3223, `UpdateParents` 3246 |
| Animação | `AddAnimatedObject` 2884, `UpdateAnimPoseTask` 2972, `UpdateAnimDeformTask` 3002, `UpdateAnimations` 2970, `UpdateAnimationDeformers` 3188 |
| Render | `RenderBuckets` 3269, `RenderTextureRenderers` 3298, `Get2DFilterManager` 4083, `Render2DFilters` 4088 |
| LOD | `UpdateObjectLods` 3304, hysteresis 2185–2200 |
| Partículas GPU | `UpdateGpuParticleEmitters` 3425, listas de emissores/colisores 2219–2250 |
| Sombras (listas) | casters estáticos/dinâmicos e flag "dirty" 2255–2298 |
| Física e rede | `Get/SetPhysicsEnvironment` 2339–2344, gravidade 2353–2358, `Get/SetNetworkMessageScene` 2329–2334, `Get/SetSuspendedDelta` 2363–2368 |
| Merge de cenas | `MergeScene_LogicBrick` 3814, `MergeScene_GameObject` 3843, `MergeScene` 3918 |
| Iluminação (flag) | `Get/SetUseLightScatter` 2582–2587 |
| Cutscene e Trace Rail (em `Ketsji/KX_SceneCutscene.cpp`, 901 linhas) | `SetCutsceneManager` 153, `StopCutscene` 164, `RestartCutscene` 174, `UpdateCutscene` 185, `StartTraceRail` 241, `StartTraceRailOrigin` 295, `UpdateTraceRail` 361, `UpdateCutscenePaths` 467, `TakePendingCutsceneEvents` 518, `DispatchCutsceneEvents` 574 (~300 linhas), `ClearCutsceneSpawnedObjects` 877, `GetCutsceneManager` 893 |
| Busca e texto (`static`, em `KX_SceneCutscene.cpp`) | `FindObjectWithComponent` 526, `FindGameObject` 548, `GetLocalizedText` 566 |
| Callbacks de Python | `RunDrawingCallbacks` 4161, `RunOnRemoveCallbacks` 4178 |
| Bindings Python (3014–fim) | `Type` 3043, `Methods[]` 3068, `Attributes[]` 3441, `Map_*`/`Seq_Contains` (`static`) 3085–3186, `pyattr_*` 3225–3428, métodos (`addObject` 3466, `end`, `restart`, `replace`, `suspend`, `resume`, `play_cutscene`, `get`…) 3466–3692, `ConvertPythonToScene` 5164 |

Observações: `DispatchCutsceneEvents` e `AddReplicaObject` são as funções mais longas; a remoção de objetos tem
cinco caminhos (`RemoveObject`, `DelayedRemoveObject`, `RemoveEuthanasyObjects`, `NewRemoveObject`,
`RemoveDupliGroup`) e convém ler todos antes de mexer em um deles.

---

## `Ketsji/KX_PythonInit.cpp` (4.062 linhas)

Bootstrap do Python embutido e módulos `Range`/`bge`. O registro dos **tipos** (`KX_GameObject`, `KX_Scene`…)
não está aqui: fica em `Ketsji/KX_PythonInitTypes.cpp`. Há código específico de Web (`__EMSCRIPTEN__`) em 69,
3151 e 3243–3281.

| Domínio | Funções (linha inicial) |
|---|---|
| Utilitários do módulo `Range` (funções globais `gPy*`) | aleatório/gravidade/caminho 214–243, `gPyStartGame`/`EndGame`/`RestartGame` 261–289, `SaveGlobalDict`/`LoadGlobalDict` 300–318, `GetProfileInfo` 336, `SendMessage` 349, `GetSpectrum` 372 |
| Taxas e relógio | tic rate, render rate, animation rate, exit key, max frames, clock/time scale 384–602 |
| Lista de arquivos e cenas | `.blend`/`.range`/`.rasec` 607–660, `AddScene`/`GetCurrentScene`/`GetSceneList` 671–707 |
| Informação de sistema | `pyPrintStats` 976, GPU vendor/renderer 722–735, CPU 749–759, `pyPrintExt` 1058 |
| Bibliotecas externas | `gLibLoad` 1077, `gLibNew` 1307, `gLibFree` 1361, `gLibList` 1377, `gPyNextFrame` 1403 |
| Tabela `game_methods[]` | 997 |
| Janela, mouse, estéreo, screenshot | `gPyGetWindowHeight`… 1544–1738 |
| Render (GLSL, AA, filtro, vsync, `drawLine`) | motion blur 1273–1290, GLSL 1302–1398, anisotropia/AA/mipmap/vsync 1413–1577, `gPyDrawLine` 2073, janela/fullscreen 1507–1524 |
| Áudio e debug na tela | `MasterVolume` 1585–1597, `ShowFramerate`/`ShowProfile`/`ShowProperties`/`AutoDebugList` 1606–1650, `GetDisplayDimensions` 1660 |
| Tabela `rasterizer_methods[]` | 1679 |
| Módulo lógica (`GameLogic`) | `GameLogic_module_def` 1748, `initGameLogicPythonBinding` 2444 (~430 linhas, constantes de tipos/estados) |
| Ambiente `sys` e caminhos | `backupPySysObjects` 2887 … `restorePySysObjects` 2962, `appendPythonPath` 2990, `addImportMain`/`removeImportMain` 3001–3006 |
| Módulo `Range` e compatibilidade | `addSubModule` 3023, `initRANGE` 3031, `RANGE_module_def` 2310, `installLegacyCollectionsAliases` 3070, `installLegacyAudFactoryAlias` 3124 (alias `bge`/`aud`) |
| Init/saída do Python | `initPlayerPython` 3172, `exitPlayerPython` 3212, console 2528–2595, `initGamePython` 3303, `exitGamePython` 3400 |
| Console e joystick | `createPythonConsole` 3423, `getPythonJoystick` 3435, `updatePythonJoysticks` 3440 |
| Módulo `Rasterizer` | `initRasterizerPythonBinding` 3481 |
| Teclas | `gPyEventToString`/`ToCharacter` 2775–2812, `initGameKeysPythonBinding` 3615 (~190 linhas de constantes) |
| Módulo `Application` | `initApplicationPythonBinding` 3810 |
| Config persistente do jogo | `saveGamePythonConfig` 3872, `loadGamePythonConfig` 3951, `pathGamePythonConfig` 4028 (contém código Web/IDBFS) |

Observação: `initPlayerPython` (editor não usa) é o caminho do standalone; o editor entra por `BPY_python_start`.

---

## `Physics/Bullet/CcdPhysicsEnvironment.cpp` (4.438 linhas)

Ambiente físico Bullet. O header é `CcdPhysicsEnvironment.h` (401 linhas). `m_dynamicsWorld` é membro do
ambiente; o callback de subtick é registrado no construtor com `this`.

| Domínio | Conteúdo (linha inicial) |
|---|---|
| Classes auxiliares de veículo | `VehicleClosestRayResultCallback` 100, `BlenderVehicleRaycaster` 146, `WrapperVehicle` 198 |
| Filtro de broadphase | `CcdOverlapFilterCallBack` 621 |
| Ciclo de vida do ambiente | `SetDebugDrawer` 703, construtor 646, `MergeEnvironment` 2818 |
| Controllers e constraints (add/remove) | `AddCcdPhysicsController` 761, `RemoveConstraint` 818, `RemoveVehicle` 851–860, `RestoreConstraint` 893, `RemoveCcdPhysicsController` 927, `Update/RefreshCcdPhysicsController` 882–915, graphic controllers 931–952, `UpdateCcdPhysicsControllerShape` 1058 |
| Simulação (passo) | `DebugDrawWorld` 1070, subticks 980–987, `ProceedDeltaTime` 1367, `ProceedDeltaTimeCar` 1447, `ProcessFhSprings` 1534 |
| Parâmetros do mundo | `SetDebugMode`… `SetSolverType` 1816–1966 (iterações, erp/cfm, sleeping, slop, ccd), `Get/SetGravity` 1447–1452, `WakeAllBodies` 1864 |
| Constraints (consulta) | `RemoveConstraintById` 1877, `GetConstraintById` 2885 |
| Raycast e consulta de esfera | `GetHitTriangle` 1949, `RayTest` 1990, `SphereQuery` 2702 (broadphase `aabbTest`, usado pelo `scene.explode()`) |
| **Oclusão em software (não é física)** | `struct OcclusionBuffer` 1740 (~520 linhas, rasterizador de oclusão), `DbvtCullingCallback` 2262, `CullingTest` 2771 |
| Contatos e broadphase | `GetNumContactPoints` 2799, `GetBroadphase`/`GetDispatcher` 2813–2818 |
| Sensores e callbacks de colisão | `AddSensor` 2903, `Add/RemoveCollisionCallback` 2460–2471, `CallbackTriggers` 2932, `CheckCollision` 2988, `needBroadphaseCollision` 3028 |
| Veículos e personagem | `GetVehicleConstraint`/`GetNumVehicles`/`GetVehicleFromIndex` 3091–3111, `GetCharacterController` 3099, `CreateVehicle` 3442, `DestroyVehicle` 3467 |
| Criação de shapes | `CreateSphereController` 3106, `CreateConeController` 3476, `Ccd_FindClosestNode` 3133 |
| Constraints (criação) | `CreateConstraint` 3150 (~290 linhas) |
| Exportação e fábrica | `getAppliedImpulse` 3106, `ExportFile` 3523, `Create` 3587 |
| Conversão de objeto | `ConvertObject` 3612 (~530 linhas), `SetupObjectConstraints` 4268 |
| Dados de colisão | `CcdCollData` 4355–4411 (contatos, atrito, restituição) |

Observação: ~520 linhas de `OcclusionBuffer` estão neste arquivo sem relação com o mundo Bullet; é o candidato
mais óbvio a viver em outro arquivo se um dia dividirem esse `.cpp`.

---

## `Physics/Bullet/CcdPhysicsController.cpp` (3.695 linhas)

Um corpo físico (rigid/soft/personagem) e seus motion states. O header é `CcdPhysicsController.h` (1.103 linhas).

| Domínio | Conteúdo (linha inicial) |
|---|---|
| Personagem | `CcdCharacter` 362–489 (pulo, caminhada, velocidade de queda, inclinação máxima) |
| Ciclo de vida | construtor 199, `PostProcessReplica` 1694, `SetPhysicsEnvironment` 1759, `GetReplica` 3042, `GetReplicaForSensors` 3049 |
| Constraints (referências) | `add/remove/getCcdConstraintRef` 236–254 |
| Motion state e transformação | `GetTransformFromMotionState` 1001, `SetCenterOfMassOffset` 1063, `SimulationTick` 1580, `SynchronizeMotionStates` 1617, `Write*ToDynamics/MotionState` 849–855, `SetTransform`, posição/orientação/escala 936–1185, `DefaultMotionState` 3152–3198 |
| Criação de corpos | `CreateSoftbody` 1106 (~200 linhas), `CreateCharacterController` 1359, `CreateRigidbody` 1390 |
| Shapes | `DeleteBulletShape` 1462, `DeleteControllerShape` 1478, `ReplaceControllerShape` 1499, `ReinstancePhysicsShape` 3100, `ReplacePhysicsShape` 3125, `CreateBulletShape` 3231 (~160 linhas), `AddShape` 3664, `UpdateMesh` 3234 (~170 linhas), `FindMesh` 3198 |
| Compound | `AddCompoundChild` 2911, `RemoveCompoundChild` 2988 |
| Suspensão | `SuspendPhysics`/`RestorePhysics` 1963–1968, `SuspendDynamics`/`RestoreDynamics` 2054–2077, `IsPhysicsSuspended` 3085 |
| Massa, atrito, forças, velocidades | 1185–1421 e 1791–1840 |
| Colisão | group/mask 1425–1440, `SetActive` 2425, `RefreshCollisions` 1938 |
| Damping e CCD | 1445–1495 |
| **Soft body (parâmetros)** | `SetSoft*` e coeficientes 1506–1776 (~270 linhas de setters quase idênticos) |
| Sleeping | `UpdateDeactivation` 2890, `WantsSleeping` 2898 |

---

## `Converter/BL_BlenderDataConversion.cpp` (4.322 linhas)

Conversão do `.blend` para objetos do runtime. O header é `BL_BlenderDataConversion.h` (101 linhas).

| Domínio | Funções (linha inicial) |
|---|---|
| Utilitários | `BL_ConvertKeyCode` 461, `BL_GetUvRgba` 466 |
| Materiais e malhas | `BL_ConvertMaterial` 506, `BL_ConvertMesh` 704, `BL_ComputeVertexBoneData` 867, `BL_ConvertDerivedMeshToArray` 1238 |
| Deformers e ações | `BL_ConvertDeformer` 1808, `BL_ConvertAction(s)` 834–843 |
| Física e gráfico | `BL_IsAutoOccluder` 1940 (Automatic Occluders), `BL_CreateGraphicObjectNew` 1986, `BL_CreatePhysicsObjectNew` 2014 |
| LOD, animação, culling | `BL_LodManagerFromBlenderObject` 2081, `BL_AnimationEventManagerFromBlenderObject` 2097, `activityCullingInfoFromBlenderObject` 2111 |
| Luz, câmera, speaker | `BL_GameLightFromBlenderLamp` 2144, `BL_GameCameraFromBlenderCamera` 2214, `BL_SpeakerFromBlenderSpeaker` 2295 |
| Objeto de jogo | `BL_GameObjectFromBlenderObject` 2392 (~180 linhas) |
| Pose, constraints, fundo | `BL_GetActivePoseChannel` 2623, `BL_GetActiveConstraint` 2638, `BL_SetBlenderSceneBackground` 2661 |
| Componentes e cutscene | `BL_ConvertComponentsObject` 2672, `BL_ConvertCutscene` 2895 |
| Conversão de objeto único | `bl_ConvertBlenderObject_Single` 2757 |
| **Passagem principal** | `BL_ConvertBlenderObjects` 2972–3671 (**uma função de ~700 linhas** que converte os objetos da cena) |
| Pós-conversão e cursor | `BL_PostConvertBlenderObjects` 4040, `BL_ConvertCustomMouseCursor` 4301 |

Observação: `BL_ConvertBlenderObjects` concentra a conversão numa só função; mudanças aqui exigem ler o
trecho inteiro, não só um método.

---

## `Ketsji/KX_KetsjiEngine.cpp` (1.880 linhas)

Laço do jogo: tempo, frames lógicos/físicos, cenas. O desenho em si fica em `KX_RenderPipeline.cpp` (abaixo).

| Domínio | Métodos (linha inicial) |
|---|---|
| Construção e serviços | `KX_KetsjiEngine` 197, `SetCanvas` 338, `SetRasterizer` 344, `SetConverter` 432, `StartEngine` 464, `StopEngine` 1337 |
| Frame | `BeginFrame` 511, `EndFrame` 540, `UpdateDynamicResolution` 629, **`NextFrame`** 762 (lógica, física, animação), `Render` 1166 |
| Tempo e espera | `ServerSleep` 1000, `SleepUnderRate` 921, `UpdateSleepTime` 1071, `ClockTiming` 1386, `FrameTiming` 1422, `AdvanceStepTime` 1435 |
| Animação e sombra | `UpdateAnimations` 1323, `IsStaticShadowSettled` 1332 |
| Cenas | `AddScene` 1380, `ConvertAndAddScene` 1482, `PreloadScene` 1487, `RemoveScene` 1492, `ReplaceScene` 1507, `SuspendScene` 1524, `ResumeScene` 1529 |
| Taxas e flags | `SetTicRate` 1555, `SetUseFixedTimestep` 1648, `SetShadowCulling` 1675, `SetDynamicResolution` 1680 |

## `Ketsji/KX_RenderPipeline.cpp` (1.469 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Névoa volumétrica | `KX_FillVolumetricFog` 227 |
| Frame | **`Render`** 477 (sombras, câmeras, filtros), `RenderCollisionDepthBuffer` 756 |
| Câmeras e visibilidade | `GetCameraRenderData` 799, `GetRenderData` 845, `GetVisibleMeshes` 943, `RenderCamera` 988 |
| Pós-render | `PostRenderScene` 1196 (2D filters, offscreen final) |

## `Converter/BL_Converter.cpp` (2.201 linhas)

Conversão de cenas e LibLoad (síncrono e assíncrono). A conversão objeto a objeto fica em
`BL_BlenderDataConversion.cpp` (acima).

| Domínio | Métodos (linha inicial) |
|---|---|
| Cena | `ConvertScene` 715, `CompileSceneShaders` 766, `ConvertScene` 977, `PostConvertScene` 1084, `RemoveScene` 1089 |
| Objetos sob demanda | `FindOrConvertMainObject` 276, `FindSceneObject` 321, `ConvertSceneObject` 333, `FreeUnconvertedData` 493 |
| LibLoad | `LinkBlendFileMemory` 1487, `LinkBlendFilePath` 1495, **`LinkBlendFile`** 1524, `FreeBlendFileData` 1691, `FreeBlendFile` 1823 |
| Merge e assíncrono | `StepMerge` 1207, `StepReloads` 1334, `ProcessScheduledLibraries` 1375, `FinalizeAsyncLoads` 1416, `AsyncConvertTask` 1447, `MergeSceneData` 2002, `MergeScene` 2016 |
| Shaders e malhas | `ReloadShaders` 2050, `ConvertMeshSpecial` 2093 |
