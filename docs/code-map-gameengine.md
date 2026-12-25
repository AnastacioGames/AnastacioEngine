# Mapa de código — arquivos grandes do gameengine

Guia de navegação para achar rápido onde fica cada responsabilidade nos maiores arquivos do gameengine,
sem lê-los inteiros. Não descreve arquitetura nem decisões; é só um índice. Para `KX_GameObject.cpp`, veja
[code-map-kx-gameobject.md](code-map-kx-gameobject.md).

**Linhas conferidas em 2026-12-25 (`HEAD` `18c31253`).** As linhas são aproximadas e envelhecem a cada edição: use-as
como ponto de partida e confirme com `grep -n "Classe::Metodo"`. O agrupamento por domínio foi feito pelo nome
dos métodos e por fronteiras confirmadas no código (marcadas onde houve conferência); leia o trecho antes de
mudar algo com base neste mapa.

Caminhos abaixo relativos a `source/source/gameengine/`.

---

## `Ketsji/KX_Scene.cpp` (5.370 linhas)

Cena em execução: dona dos objetos, listas de render, câmera ativa e bindings Python. Cutscene e Trace Rail ficam em
`Ketsji/KX_SceneCutscene.cpp` (mesma classe `KX_Scene`). O header é
`Ketsji/KX_Scene.h` (987 linhas).

| Domínio | Métodos (linha inicial) |
|---|---|
| Ciclo de vida da cena | funções `static` de réplica/destruição/atualização do SceneGraph 127–150, construtor 162, destrutor 334 |
| Acessores e listas | `GetName`/`SetName` 884–889, managers e listas (`GetObjectList`, `GetLightList`, `GetCameraList`, `GetRenderList`, `GetLogicManager`…) 944–1009, framing 515–520 |
| Mundo, sol e terremoto | `Set/GetWorldInfo` 525–530, `SetWorldSun`/`GetWorldSun`/`SetAutoWorldSun`/`UpdateAutoWorldSun` 1005–1026, `UpdateEarthquake` 1129 |
| Suspensão e culling (config) | `Suspend`/`Resume`/`IsSuspended` 1235–1250, `SetActivityCulling` 1230, `Set/GetDbvtCulling` e oclusão 719–734 |
| Objetos: criação/réplica/grupos | `AddNodeReplicaObject` 1311, `ReplicateLogic` 1539, `DupliGroupRecurse` 1625, `IsObjectInGroup` 1792, `FindInactiveObjectAcrossScenes` 1797, `AddReplicaObject` 1878 |
| Objetos: remoção | `RemoveNodeDestructObject` 1293, `RemoveObject` 1983, `RemoveDupliGroup` 1996, `DelayedRemoveObject` 2005, `RemoveEuthanasyObjects` 2012, `NewRemoveObject` 2032 |
| Câmera e estatísticas de culling | `Get/SetActiveCamera` 1450–1468, contadores `GetLast*` 1474–1504, `Get/SetOverrideCullingCamera` 1511–1516, `SetCameraOnTop` 2438 |
| Culling e listas visíveis | `PhysicsCullingCallback` 2475, `CalculateVisibleMeshes` 2494–2517, `UpdateObjectActivity` 3879; Automatic Occluders: `CountCullingCallback` 2466 e liga/desliga dentro de `CalculateVisibleMeshes` 2494 |
| Debug (desenho e ImGui) | `GetDebugDraw` 2739, `DrawDebug` 2744, `RenderDebugProperties` 2781, `RenderDebugPropertiesImGui` 2834, `FlushDebugDraw` 2984, `AddObjectDebugProperties` 1275 |
| Frame lógico | `LogicBeginFrame` 2999, `LogicUpdateFrame` 3338, `LogicEndFrame` 3364, `UpdateParents` 3387 |
| Animação | `AddAnimatedObject` 3016, `UpdateAnimPoseTask` 3104, `UpdateAnimDeformTask` 3134, `UpdateAnimations` 3102, `UpdateAnimationDeformers` 3329 |
| Render | `RenderBuckets` 3410, `RenderTextureRenderers` 3440, `Get2DFilterManager` 4226, `Render2DFilters` 4231 |
| LOD | `UpdateObjectLods` 3446, hysteresis 2185–2200 |
| Partículas GPU | `UpdateGpuParticleEmitters` 3567, listas de emissores/colisores 2219–2250 |
| Sombras (listas) | casters estáticos/dinâmicos e flag "dirty" 2255–2298 |
| Física e rede | `Get/SetPhysicsEnvironment` 2339–2344, gravidade 2353–2358, `Get/SetNetworkMessageScene` 2329–2334, `Get/SetSuspendedDelta` 2363–2368 |
| Merge de cenas | `MergeScene_LogicBrick` 3956, `MergeScene_GameObject` 3985, `MergeScene` 4060 |
| Iluminação (flag) | `Get/SetUseLightScatter` 2582–2587 |
| Cutscene e Trace Rail (em `Ketsji/KX_SceneCutscene.cpp`, 901 linhas) | `SetCutsceneManager` 153, `StopCutscene` 164, `RestartCutscene` 174, `UpdateCutscene` 185, `StartTraceRail` 241, `StartTraceRailOrigin` 295, `UpdateTraceRail` 361, `UpdateCutscenePaths` 467, `TakePendingCutsceneEvents` 518, `DispatchCutsceneEvents` 574 (~300 linhas), `ClearCutsceneSpawnedObjects` 877, `GetCutsceneManager` 893 |
| Busca e texto (`static`, em `KX_SceneCutscene.cpp`) | `FindObjectWithComponent` 526, `FindGameObject` 548, `GetLocalizedText` 566 |
| Callbacks de Python | `RunDrawingCallbacks` 4310, `RunOnRemoveCallbacks` 4327 |
| Bindings Python (3014–fim) | `Type` 3043, `Methods[]` 3068, `Attributes[]` 3441, `Map_*`/`Seq_Contains` (`static`) 3085–3186, `pyattr_*` 3225–3428, métodos (`addObject` 3466, `end`, `restart`, `replace`, `suspend`, `resume`, `play_cutscene`, `get`…) 3466–3692, `ConvertPythonToScene` 5314 |

Observações: `DispatchCutsceneEvents` e `AddReplicaObject` são as funções mais longas; a remoção de objetos tem
cinco caminhos (`RemoveObject`, `DelayedRemoveObject`, `RemoveEuthanasyObjects`, `NewRemoveObject`,
`RemoveDupliGroup`) e convém ler todos antes de mexer em um deles.

---

## `Ketsji/KX_PythonInit.cpp` (4.075 linhas)

Bootstrap do Python embutido e módulos `Range`/`bge`. O registro dos **tipos** (`KX_GameObject`, `KX_Scene`…)
não está aqui: fica em `Ketsji/KX_PythonInitTypes.cpp`. Há código específico de Web (`__EMSCRIPTEN__`) em 69,
3151 e 3243–3281.

| Domínio | Funções (linha inicial) |
|---|---|
| Utilitários do módulo `Range` (funções globais `gPy*`) | aleatório/gravidade/caminho 214–243, `gPyStartGame`/`EndGame`/`RestartGame` 261–289, `SaveGlobalDict`/`LoadGlobalDict` 300–318, `GetProfileInfo` 336, `SendMessage` 349, `GetSpectrum` 372 |
| Taxas e relógio | tic rate, render rate, animation rate, exit key, max frames, clock/time scale 384–602 |
| Lista de arquivos e cenas | `.blend`/`.range`/`.rasec` 607–660, `AddScene`/`GetCurrentScene`/`GetSceneList` 671–707 |
| Informação de sistema | `pyPrintStats` 976, GPU vendor/renderer 722–735, CPU 749–759, `pyPrintExt` 1058 |
| Bibliotecas externas | `gLibLoad` 1077, `gLibNew` 1311, `gLibFree` 1365, `gLibList` 1381, `gPyNextFrame` 1407 |
| Tabela `game_methods[]` | 997 |
| Janela, mouse, estéreo, screenshot | `gPyGetWindowHeight`… 1548–1742 |
| Render (GLSL, AA, filtro, vsync, `drawLine`) | motion blur 1273–1290, GLSL 1302–1398, anisotropia/AA/mipmap/vsync 1413–1577, `gPyDrawLine` 2075, janela/fullscreen 1507–1524 |
| Áudio e debug na tela | `MasterVolume` 1585–1597, `ShowFramerate`/`ShowProfile`/`ShowProperties`/`AutoDebugList` 1606–1650, `GetDisplayDimensions` 1660 |
| Tabela `rasterizer_methods[]` | 1679 |
| Módulo lógica (`GameLogic`) | `GameLogic_module_def` 1748, `initGameLogicPythonBinding` 2446 (~430 linhas, constantes de tipos/estados) |
| Ambiente `sys` e caminhos | `backupPySysObjects` 2889 … `restorePySysObjects` 2964, `appendPythonPath` 2992, `addImportMain`/`removeImportMain` 3003–3008 |
| Módulo `Range` e compatibilidade | `addSubModule` 3025, `initRANGE` 3033, `RANGE_module_def` 2310, `installLegacyCollectionsAliases` 3072, `installLegacyAudFactoryAlias` 3126 (alias `bge`/`aud`) |
| Init/saída do Python | `initPlayerPython` 3174, `exitPlayerPython` 3214, console 2528–2595, `initGamePython` 3305, `exitGamePython` 3402 |
| Console e joystick | `createPythonConsole` 3425, `getPythonJoystick` 3437, `updatePythonJoysticks` 3442 |
| Módulo `Rasterizer` | `initRasterizerPythonBinding` 3483 |
| Teclas | `gPyEventToString`/`ToCharacter` 2775–2812, `initGameKeysPythonBinding` 3617 (~190 linhas de constantes) |
| Módulo `Application` | `initApplicationPythonBinding` 3812 |
| Config persistente do jogo | `saveGamePythonConfig` 3874, `loadGamePythonConfig` 3953, `pathGamePythonConfig` 4039 (contém código Web/IDBFS) |

Observação: `initPlayerPython` (editor não usa) é o caminho do standalone; o editor entra por `BPY_python_start`.

---

## `Physics/Bullet/CcdPhysicsEnvironment.cpp` (4.433 linhas)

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
| Conversão de objeto | `ConvertObject` 3612 (~530 linhas), `SetupObjectConstraints` 4263 |
| Dados de colisão | `CcdCollData` 4350–4406 (contatos, atrito, restituição) |

Observação: ~520 linhas de `OcclusionBuffer` estão neste arquivo sem relação com o mundo Bullet; é o candidato
mais óbvio a viver em outro arquivo se um dia dividirem esse `.cpp`.

---

## `Physics/Bullet/CcdPhysicsController.cpp` (3.696 linhas)

Um corpo físico (rigid/soft/personagem) e seus motion states. O header é `CcdPhysicsController.h` (1.103 linhas).

| Domínio | Conteúdo (linha inicial) |
|---|---|
| Personagem | `CcdCharacter` 362–489 (pulo, caminhada, velocidade de queda, inclinação máxima) |
| Ciclo de vida | construtor 199, `PostProcessReplica` 1694, `SetPhysicsEnvironment` 1759, `GetReplica` 3042, `GetReplicaForSensors` 3049 |
| Constraints (referências) | `add/remove/getCcdConstraintRef` 236–254 |
| Motion state e transformação | `GetTransformFromMotionState` 1001, `SetCenterOfMassOffset` 1063, `SimulationTick` 1580, `SynchronizeMotionStates` 1617, `Write*ToDynamics/MotionState` 849–855, `SetTransform`, posição/orientação/escala 936–1185, `DefaultMotionState` 3152–3198 |
| Criação de corpos | `CreateSoftbody` 1106 (~200 linhas), `CreateCharacterController` 1359, `CreateRigidbody` 1390 |
| Shapes | `DeleteBulletShape` 1462, `DeleteControllerShape` 1478, `ReplaceControllerShape` 1499, `ReinstancePhysicsShape` 3100, `ReplacePhysicsShape` 3125, `CreateBulletShape` 3231 (~160 linhas), `AddShape` 3665, `UpdateMesh` 3234 (~170 linhas), `FindMesh` 3198 |
| Compound | `AddCompoundChild` 2911, `RemoveCompoundChild` 2988 |
| Suspensão | `SuspendPhysics`/`RestorePhysics` 1963–1968, `SuspendDynamics`/`RestoreDynamics` 2054–2077, `IsPhysicsSuspended` 3085 |
| Massa, atrito, forças, velocidades | 1185–1421 e 1791–1840 |
| Colisão | group/mask 1425–1440, `SetActive` 2425, `RefreshCollisions` 1938 |
| Damping e CCD | 1445–1495 |
| **Soft body (parâmetros)** | `SetSoft*` e coeficientes 1506–1776 (~270 linhas de setters quase idênticos) |
| Sleeping | `UpdateDeactivation` 2890, `WantsSleeping` 2898 |

---

## `Converter/BL_BlenderDataConversion.cpp` (4.918 linhas)

Conversão do `.blend` para objetos do runtime. O header é `BL_BlenderDataConversion.h` (111 linhas).

| Domínio | Funções (linha inicial) |
|---|---|
| Utilitários | `BL_ConvertKeyCode` 470, `BL_GetUvRgba` 475 |
| Materiais e malhas | `BL_ConvertMaterial` 515, `BL_ConvertMesh` 716, `BL_ComputeVertexBoneData` 916, `BL_ConvertDerivedMeshToArray` 1298 |
| Deformers e ações | `BL_ConvertDeformer` 1879, `BL_ConvertAction(s)` 834–843 |
| Física e gráfico | `BL_IsAutoOccluder` 2011 (Automatic Occluders), `BL_CreateGraphicObjectNew` 2057, `BL_CreatePhysicsObjectNew` 2085 |
| LOD, animação, culling | `BL_LodManagerFromBlenderObject` 2152, `BL_AnimationEventManagerFromBlenderObject` 2168, `activityCullingInfoFromBlenderObject` 2182 |
| Luz, câmera, speaker | `BL_GameLightFromBlenderLamp` 2215, `BL_GameCameraFromBlenderCamera` 2285, `BL_SpeakerFromBlenderSpeaker` 2366 |
| Objeto de jogo | `BL_GameObjectFromBlenderObject` 2498 (~180 linhas) |
| Pose, constraints, fundo | `BL_GetActivePoseChannel` 2729, `BL_GetActiveConstraint` 2744, `BL_SetBlenderSceneBackground` 2767 |
| Componentes e cutscene | `BL_ConvertComponentsObject` 2778, `BL_ConvertCutscene` 3001 |
| Conversão de objeto único | `bl_ConvertBlenderObject_Single` 2863 |
| **Passagem principal** | `BL_ConvertBlenderObjects` 3146–3845 (**uma função de ~700 linhas** que converte os objetos da cena) |
| Pós-conversão e cursor | `BL_PostConvertBlenderObjects` 4605, `BL_ConvertCustomMouseCursor` 4897 |

Observação: `BL_ConvertBlenderObjects` concentra a conversão numa só função; mudanças aqui exigem ler o
trecho inteiro, não só um método.

---

## `Ketsji/KX_KetsjiEngine.cpp` (1.962 linhas)

Laço do jogo: tempo, frames lógicos/físicos, cenas. O desenho em si fica em `KX_RenderPipeline.cpp` (abaixo).

| Domínio | Métodos (linha inicial) |
|---|---|
| Construção e serviços | `KX_KetsjiEngine` 198, `SetCanvas` 339, `SetRasterizer` 345, `SetConverter` 433, `StartEngine` 465, `StopEngine` 1398 |
| Frame | `BeginFrame` 523, `EndFrame` 552, `UpdateDynamicResolution` 656, **`NextFrame`** 789 (lógica, física, animação), `Render` 1227 |
| Tempo e espera | `ServerSleep` 1043, `SleepUnderRate` 921, `UpdateSleepTime` 1114, `ClockTiming` 1447, `FrameTiming` 1483, `AdvanceStepTime` 1496 |
| Animação e sombra | `UpdateAnimations` 1384, `IsStaticShadowSettled` 1393 |
| Cenas | `AddScene` 1441, `ConvertAndAddScene` 1543, `PreloadScene` 1548, `RemoveScene` 1553, `ReplaceScene` 1568, `SuspendScene` 1585, `ResumeScene` 1590 |
| Taxas e flags | `SetTicRate` 1616, `SetUseFixedTimestep` 1709, `SetShadowCulling` 1757, `SetDynamicResolution` 1762 |

## `Ketsji/KX_RenderPipeline.cpp` (1.726 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Névoa volumétrica | `KX_FillVolumetricFog` 338 |
| Frame | **`Render`** 725 (sombras, câmeras, filtros), `RenderCollisionDepthBuffer` 1016 |
| Câmeras e visibilidade | `GetCameraRenderData` 1059, `GetRenderData` 1105, `GetVisibleMeshes` 1203, `RenderCamera` 1219 |
| Pós-render | `PostRenderScene` 1432 (2D filters, offscreen final) |

## `Converter/BL_Converter.cpp` (2.406 linhas)

Conversão de cenas e LibLoad (síncrono e assíncrono). A conversão objeto a objeto fica em
`BL_BlenderDataConversion.cpp` (acima).

| Domínio | Métodos (linha inicial) |
|---|---|
| Cena | `ConvertScene` 782, `CompileSceneShaders` 833, `ConvertScene` 1044, `PostConvertScene` 1159, `RemoveScene` 1206 |
| Objetos sob demanda | `FindOrConvertMainObject` 281, `FindSceneObject` 383, `ConvertSceneObject` 395, `FreeUnconvertedData` 559 |
| LibLoad | `LinkBlendFileMemory` 1611, `LinkBlendFilePath` 1619, **`LinkBlendFile`** 1648, `FreeBlendFileData` 1815, `FreeBlendFile` 1947 |
| Merge e assíncrono | `StepMerge` 1331, `StepReloads` 1458, `ProcessScheduledLibraries` 1499, `FinalizeAsyncLoads` 1540, `AsyncConvertTask` 1571, `MergeSceneData` 2139, `MergeScene` 2153 |
| Shaders e malhas | `ReloadShaders` 2187, `ConvertMeshSpecial` 2298 |
