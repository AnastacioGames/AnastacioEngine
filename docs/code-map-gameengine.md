# Mapa de código — arquivos grandes do gameengine

Guia de navegação para achar rápido onde fica cada responsabilidade nos maiores arquivos do gameengine,
sem lê-los inteiros. Não descreve arquitetura nem decisões; é só um índice. Para `KX_GameObject.cpp`, veja
[code-map-kx-gameobject.md](code-map-kx-gameobject.md).

**Linhas conferidas em 2026-12-03 (`HEAD` `b027ac3b`).** As linhas são aproximadas e envelhecem a cada edição: use-as
como ponto de partida e confirme com `grep -n "Classe::Metodo"`. O agrupamento por domínio foi feito pelo nome
dos métodos e por fronteiras confirmadas no código (marcadas onde houve conferência); leia o trecho antes de
mudar algo com base neste mapa.

Caminhos abaixo relativos a `source/source/gameengine/`.

---

## `Ketsji/KX_Scene.cpp` (5.213 linhas)

Cena em execução: dona dos objetos, listas de render, câmera ativa e bindings Python. Cutscene e Trace Rail ficam em
`Ketsji/KX_SceneCutscene.cpp` (mesma classe `KX_Scene`). O header é
`Ketsji/KX_Scene.h` (960 linhas).

| Domínio | Métodos (linha inicial) |
|---|---|
| Ciclo de vida da cena | funções `static` de réplica/destruição/atualização do SceneGraph 127–150, construtor 162, destrutor 334 |
| Acessores e listas | `GetName`/`SetName` 838–843, managers e listas (`GetObjectList`, `GetLightList`, `GetCameraList`, `GetRenderList`, `GetLogicManager`…) 898–963, framing 515–520 |
| Mundo, sol e terremoto | `Set/GetWorldInfo` 525–530, `SetWorldSun`/`GetWorldSun`/`SetAutoWorldSun`/`UpdateAutoWorldSun` 959–980, `UpdateEarthquake` 1083 |
| Suspensão e culling (config) | `Suspend`/`Resume`/`IsSuspended` 1189–1204, `SetActivityCulling` 1184, `Set/GetDbvtCulling` e oclusão 719–734 |
| Objetos: criação/réplica/grupos | `AddNodeReplicaObject` 1257, `ReplicateLogic` 1460, `DupliGroupRecurse` 1546, `IsObjectInGroup` 1688, `FindInactiveObjectAcrossScenes` 1693, `AddReplicaObject` 1766 |
| Objetos: remoção | `RemoveNodeDestructObject` 1247, `RemoveObject` 1864, `RemoveDupliGroup` 1877, `DelayedRemoveObject` 1886, `RemoveEuthanasyObjects` 1893, `NewRemoveObject` 1913 |
| Câmera e estatísticas de culling | `Get/SetActiveCamera` 1450–1468, contadores `GetLast*` 1474–1504, `Get/SetOverrideCullingCamera` 1511–1516, `SetCameraOnTop` 2316 |
| Culling e listas visíveis | `PhysicsCullingCallback` 2353, `CalculateVisibleMeshes` 2372–2395, `UpdateObjectActivity` 3730; Automatic Occluders: `CountCullingCallback` 2344 e liga/desliga dentro de `CalculateVisibleMeshes` 2479 |
| Debug (desenho e ImGui) | `GetDebugDraw` 2615, `DrawDebug` 2620, `RenderDebugProperties` 2657, `RenderDebugPropertiesImGui` 2710, `FlushDebugDraw` 2860, `AddObjectDebugProperties` 1229 |
| Frame lógico | `LogicBeginFrame` 2865, `LogicUpdateFrame` 3190, `LogicEndFrame` 3216, `UpdateParents` 3239 |
| Animação | `AddAnimatedObject` 2882, `UpdateAnimPoseTask` 2970, `UpdateAnimDeformTask` 3000, `UpdateAnimations` 2968, `UpdateAnimationDeformers` 3181 |
| Render | `RenderBuckets` 3262, `RenderTextureRenderers` 3291, `Get2DFilterManager` 4076, `Render2DFilters` 4081 |
| LOD | `UpdateObjectLods` 3297, hysteresis 2185–2200 |
| Partículas GPU | `UpdateGpuParticleEmitters` 3418, listas de emissores/colisores 2219–2250 |
| Sombras (listas) | casters estáticos/dinâmicos e flag "dirty" 2255–2298 |
| Física e rede | `Get/SetPhysicsEnvironment` 2339–2344, gravidade 2353–2358, `Get/SetNetworkMessageScene` 2329–2334, `Get/SetSuspendedDelta` 2363–2368 |
| Merge de cenas | `MergeScene_LogicBrick` 3807, `MergeScene_GameObject` 3836, `MergeScene` 3911 |
| Iluminação (flag) | `Get/SetUseLightScatter` 2582–2587 |
| Cutscene e Trace Rail (em `Ketsji/KX_SceneCutscene.cpp`, 901 linhas) | `SetCutsceneManager` 153, `StopCutscene` 164, `RestartCutscene` 174, `UpdateCutscene` 185, `StartTraceRail` 241, `StartTraceRailOrigin` 295, `UpdateTraceRail` 361, `UpdateCutscenePaths` 467, `TakePendingCutsceneEvents` 518, `DispatchCutsceneEvents` 574 (~300 linhas), `ClearCutsceneSpawnedObjects` 877, `GetCutsceneManager` 893 |
| Busca e texto (`static`, em `KX_SceneCutscene.cpp`) | `FindObjectWithComponent` 526, `FindGameObject` 548, `GetLocalizedText` 566 |
| Callbacks de Python | `RunDrawingCallbacks` 4154, `RunOnRemoveCallbacks` 4171 |
| Bindings Python (3014–fim) | `Type` 3043, `Methods[]` 3068, `Attributes[]` 3441, `Map_*`/`Seq_Contains` (`static`) 3085–3186, `pyattr_*` 3225–3428, métodos (`addObject` 3466, `end`, `restart`, `replace`, `suspend`, `resume`, `play_cutscene`, `get`…) 3466–3692, `ConvertPythonToScene` 5157 |

Observações: `DispatchCutsceneEvents` e `AddReplicaObject` são as funções mais longas; a remoção de objetos tem
cinco caminhos (`RemoveObject`, `DelayedRemoveObject`, `RemoveEuthanasyObjects`, `NewRemoveObject`,
`RemoveDupliGroup`) e convém ler todos antes de mexer em um deles.

---

## `Ketsji/KX_PythonInit.cpp` (4.002 linhas)

Bootstrap do Python embutido e módulos `Range`/`bge`. O registro dos **tipos** (`KX_GameObject`, `KX_Scene`…)
não está aqui: fica em `Ketsji/KX_PythonInitTypes.cpp`. Há código específico de Web (`__EMSCRIPTEN__`) em 69,
3151 e 3243–3281.

| Domínio | Funções (linha inicial) |
|---|---|
| Utilitários do módulo `Range` (funções globais `gPy*`) | aleatório/gravidade/caminho 214–243, `gPyStartGame`/`EndGame`/`RestartGame` 261–289, `SaveGlobalDict`/`LoadGlobalDict` 300–318, `GetProfileInfo` 336, `SendMessage` 349, `GetSpectrum` 372 |
| Taxas e relógio | tic rate, render rate, animation rate, exit key, max frames, clock/time scale 384–602 |
| Lista de arquivos e cenas | `.blend`/`.range`/`.rasec` 607–660, `AddScene`/`GetCurrentScene`/`GetSceneList` 671–707 |
| Informação de sistema | `pyPrintStats` 943, GPU vendor/renderer 722–735, CPU 749–759, `pyPrintExt` 1025 |
| Bibliotecas externas | `gLibLoad` 1044, `gLibNew` 1274, `gLibFree` 1328, `gLibList` 1344, `gPyNextFrame` 1370 |
| Tabela `game_methods[]` | 997 |
| Janela, mouse, estéreo, screenshot | `gPyGetWindowHeight`… 1510–1704 |
| Render (GLSL, AA, filtro, vsync, `drawLine`) | motion blur 1273–1290, GLSL 1302–1398, anisotropia/AA/mipmap/vsync 1413–1577, `gPyDrawLine` 2015, janela/fullscreen 1507–1524 |
| Áudio e debug na tela | `MasterVolume` 1585–1597, `ShowFramerate`/`ShowProfile`/`ShowProperties`/`AutoDebugList` 1606–1650, `GetDisplayDimensions` 1660 |
| Tabela `rasterizer_methods[]` | 1679 |
| Módulo lógica (`GameLogic`) | `GameLogic_module_def` 1748, `initGameLogicPythonBinding` 2384 (~430 linhas, constantes de tipos/estados) |
| Ambiente `sys` e caminhos | `backupPySysObjects` 2827 … `restorePySysObjects` 2902, `appendPythonPath` 2930, `addImportMain`/`removeImportMain` 2941–2946 |
| Módulo `Range` e compatibilidade | `addSubModule` 2963, `initRANGE` 2971, `RANGE_module_def` 2310, `installLegacyCollectionsAliases` 3010, `installLegacyAudFactoryAlias` 3064 (alias `bge`/`aud`) |
| Init/saída do Python | `initPlayerPython` 3112, `exitPlayerPython` 3152, console 2528–2595, `initGamePython` 3243, `exitGamePython` 3340 |
| Console e joystick | `createPythonConsole` 3363, `getPythonJoystick` 3375, `updatePythonJoysticks` 3380 |
| Módulo `Rasterizer` | `initRasterizerPythonBinding` 3421 |
| Teclas | `gPyEventToString`/`ToCharacter` 2775–2812, `initGameKeysPythonBinding` 3555 (~190 linhas de constantes) |
| Módulo `Application` | `initApplicationPythonBinding` 3750 |
| Config persistente do jogo | `saveGamePythonConfig` 3812, `loadGamePythonConfig` 3891, `pathGamePythonConfig` 3968 (contém código Web/IDBFS) |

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

## `Converter/BL_BlenderDataConversion.cpp` (4.303 linhas)

Conversão do `.blend` para objetos do runtime. O header é `BL_BlenderDataConversion.h` (101 linhas).

| Domínio | Funções (linha inicial) |
|---|---|
| Utilitários | `BL_ConvertKeyCode` 460, `BL_GetUvRgba` 465 |
| Materiais e malhas | `BL_ConvertMaterial` 505, `BL_ConvertMesh` 703, `BL_ComputeVertexBoneData` 865, `BL_ConvertDerivedMeshToArray` 1228 |
| Deformers e ações | `BL_ConvertDeformer` 1789, `BL_ConvertAction(s)` 834–843 |
| Física e gráfico | `BL_IsAutoOccluder` 1921 (Automatic Occluders), `BL_CreateGraphicObjectNew` 1967, `BL_CreatePhysicsObjectNew` 1995 |
| LOD, animação, culling | `BL_LodManagerFromBlenderObject` 2062, `BL_AnimationEventManagerFromBlenderObject` 2078, `activityCullingInfoFromBlenderObject` 2092 |
| Luz, câmera, speaker | `BL_GameLightFromBlenderLamp` 2125, `BL_GameCameraFromBlenderCamera` 2195, `BL_SpeakerFromBlenderSpeaker` 2276 |
| Objeto de jogo | `BL_GameObjectFromBlenderObject` 2373 (~180 linhas) |
| Pose, constraints, fundo | `BL_GetActivePoseChannel` 2604, `BL_GetActiveConstraint` 2619, `BL_SetBlenderSceneBackground` 2642 |
| Componentes e cutscene | `BL_ConvertComponentsObject` 2653, `BL_ConvertCutscene` 2876 |
| Conversão de objeto único | `bl_ConvertBlenderObject_Single` 2738 |
| **Passagem principal** | `BL_ConvertBlenderObjects` 2953–3652 (**uma função de ~700 linhas** que converte os objetos da cena) |
| Pós-conversão e cursor | `BL_PostConvertBlenderObjects` 4021, `BL_ConvertCustomMouseCursor` 4282 |

Observação: `BL_ConvertBlenderObjects` concentra a conversão numa só função; mudanças aqui exigem ler o
trecho inteiro, não só um método.

---

## `Ketsji/KX_KetsjiEngine.cpp` (1.864 linhas)

Laço do jogo: tempo, frames lógicos/físicos, cenas. O desenho em si fica em `KX_RenderPipeline.cpp` (abaixo).

| Domínio | Métodos (linha inicial) |
|---|---|
| Construção e serviços | `KX_KetsjiEngine` 196, `SetCanvas` 336, `SetRasterizer` 342, `SetConverter` 430, `StartEngine` 462, `StopEngine` 1334 |
| Frame | `BeginFrame` 509, `EndFrame` 538, `UpdateDynamicResolution` 627, **`NextFrame`** 760 (lógica, física, animação), `Render` 1163 |
| Tempo e espera | `ServerSleep` 997, `SleepUnderRate` 921, `UpdateSleepTime` 1068, `ClockTiming` 1382, `FrameTiming` 1418, `AdvanceStepTime` 1431 |
| Animação e sombra | `UpdateAnimations` 1320, `IsStaticShadowSettled` 1329 |
| Cenas | `AddScene` 1376, `ConvertAndAddScene` 1478, `PreloadScene` 1483, `RemoveScene` 1488, `ReplaceScene` 1503, `SuspendScene` 1508, `ResumeScene` 1513 |
| Taxas e flags | `SetTicRate` 1539, `SetUseFixedTimestep` 1632, `SetShadowCulling` 1659, `SetDynamicResolution` 1664 |

## `Ketsji/KX_RenderPipeline.cpp` (1.466 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Névoa volumétrica | `KX_FillVolumetricFog` 226 |
| Frame | **`Render`** 476 (sombras, câmeras, filtros), `RenderCollisionDepthBuffer` 753 |
| Câmeras e visibilidade | `GetCameraRenderData` 796, `GetRenderData` 842, `GetVisibleMeshes` 940, `RenderCamera` 985 |
| Pós-render | `PostRenderScene` 1193 (2D filters, offscreen final) |

## `Converter/BL_Converter.cpp` (2.182 linhas)

Conversão de cenas e LibLoad (síncrono e assíncrono). A conversão objeto a objeto fica em
`BL_BlenderDataConversion.cpp` (acima).

| Domínio | Métodos (linha inicial) |
|---|---|
| Cena | `ConvertScene` 696, `CompileSceneShaders` 747, `ConvertScene` 958, `PostConvertScene` 1065, `RemoveScene` 1070 |
| Objetos sob demanda | `FindOrConvertMainObject` 257, `FindSceneObject` 302, `ConvertSceneObject` 314, `FreeUnconvertedData` 474 |
| LibLoad | `LinkBlendFileMemory` 1468, `LinkBlendFilePath` 1476, **`LinkBlendFile`** 1505, `FreeBlendFileData` 1672, `FreeBlendFile` 1804 |
| Merge e assíncrono | `StepMerge` 1188, `StepReloads` 1315, `ProcessScheduledLibraries` 1356, `FinalizeAsyncLoads` 1397, `AsyncConvertTask` 1428, `MergeSceneData` 1983, `MergeScene` 1997 |
| Shaders e malhas | `ReloadShaders` 2031, `ConvertMeshSpecial` 2074 |
