# Mapa de código — RNA da cena (`rna_scene.c`)

Índice de `rna_scene.c`: propriedades Python e UI da Scene, incluindo as da engine (Game Settings, rede,
pós-processo/TAA, FX da 3D View, cutscene e takes). Não descreve arquitetura.

**Linhas conferidas em 2026-12-10 (`HEAD` `3717a213`).** Os números envelhecem a cada edição: confirme com
`grep -n "nome" arquivo`. `python tools/check_docs.py --fix` corrige os números deste mapa.

O arquivo tem duas metades: callbacks `rna_*` (get, set, update) antes do `#else` de `RNA_RUNTIME` e definições
`rna_def_*` depois dele, chamadas por `RNA_def_scene` (no fim). Uma propriedade nova costuma mexer nas duas.

## Receitas

**Game Setting novo (`scene.game_settings`).** 1) Campo em `GameData` (`DNA_scene_types.h`). 2) Default em
`BKE_scene_init` (`blenkernel/intern/scene.c`) e, se zero não servir em arquivo antigo,
`blenloader/intern/versioning_range.c` (arquivos da Range original contam como 1.6.101 e também passam por ele). 3)
`RNA_def_property` em `rna_def_scene_game_data`. 4) UI em
`source/release/scripts/startup/bl_ui/properties_game_*.py`. 5) Quem lê: Converter, `LA_Launcher.cpp` ou Ketsji.

**Efeito de tela da cena (`scene.scenefx_settings`, ex.: TAA, Grain).** 1) Campo em `SCENEFXSettings`
(`DNA_scene_types.h`). 2) `RNA_def_property` em `rna_def_scene_shaders_fx` (ou na `rna_def_scene_gpu_*_fx` do
efeito). 3) UI em `properties_game_render.py`. 4) Levar ao jogo em `gameengine/Ketsji/KX_Scene.cpp`.

**Toggle de prévia do jogo na 3D View.** `RNA_def_property` em `rna_def_gpu_fx` (struct `GPUFXSettings`, flags
`GPU_FX_FLAG_*`) e UI em `bl_ui/space_view3d.py`.

**Propriedade de render (`scene.render`).** Campo em `RenderData`, `RNA_def_property` em
`rna_def_scene_render_data`; se muda shader da viewport, update `rna_Scene_glsl_update`.

## `source/source/blender/makesrna/intern/rna_scene.c` (9.200 linhas)

Antes da linha 496: includes e listas de enums (`*_items`) usadas por várias propriedades.

### Callbacks

| Domínio | Funções (linha inicial) |
|---|---|
| Grease Pencil | `rna_GPencilInterpolateSettings_type_set` 501, `rna_GPencil_brush_new` 519, `rna_GPencilBrush_name_set` 607 |
| Takes, objetos e coleções da cena | `rna_Scene_motion_take_remove` 637, `rna_Scene_object_link` 671, `rna_Scene_object_unlink` 703, `rna_scene_collections_changed` 730, `rna_Scene_collections_new` 749, `rna_MotionTake_name_set` 1717 |
| Cena ativa, camadas e frames | `rna_Scene_active_object_set` 791, `rna_Scene_set_set` 800, `rna_Scene_layer_set` 845, `rna_Scene_fps_update` 876, `rna_Scene_frame_current_set` 902, `rna_Scene_start_frame_set` 933, `rna_Scene_frame_update` 1012 |
| Keying sets | `rna_Scene_active_keying_set_set` 1024, `rna_Scene_all_keyingsets_begin` 1055 |
| Formato de imagem e FFmpeg | `rna_ImageFormatSettings_file_format_set` 1193, `rna_ImageFormatSettings_color_mode_itemf` 1256, `rna_FFmpegSettings_codec_settings_update` 1442 |
| Render layers, views e engine | `rna_RenderLayer_new` 1489, `rna_RenderView_new` 1555, `rna_RenderSettings_engine_set` 1582, `rna_Scene_glsl_update` 1639, `rna_RenderSettings_use_game_engine_get` 1777, `rna_Scene_use_nodes_update` 1812 |
| Física, simplify, áudio e sync | `rna_Physics_update` 1820, `rna_Scene_use_simplify_update` 1890, `rna_Scene_use_audio_set` 1933, `rna_Scene_sync_mode_set` 1953 |
| **Game Settings** (callbacks) | `rna_GameSettings_auto_start_set` 1975, `rna_GameSettings_exit_key_set` 1983, `rna_GameSettings_python_key1_set` 1991, `rna_GameSettings_attachments_begin` 2039, `rna_RenderAttachment_attachment_set` 2063 |
| Markers, tool settings e paint | `rna_TimeLine_add` 2069, `rna_Scene_keying_set_new` 2107, `rna_UnifiedPaintSettings_update` 2124, `rna_EditMesh_update` 2167, `rna_SceneCamera_update` 2202 |
| Freestyle | `rna_FreestyleLineSet_linestyle_get` 2222, `rna_FreestyleSettings_lineset_add` 2239, `rna_FreestyleSettings_module_add` 2296 |
| **FX** (viewport e cena: updates) | `rna_GPUFXSettings_fx_update` 2342, `rna_GPUFXSettings_particles_update` 2349, `rna_SCENEFXSettings_fx_update` 2358, `rna_SCENEFXSettings_quality_preset_update` 2363, `rna_SCENEFXSettings_ssr_fx_update` 2373, `rna_GPUDOFSettings_update` 2405 |
| Orientações de transformação | `rna_Scene_transform_orientation_set` 2447, `rna_TransformOrientation_itemf` 2468 |

### Definições

| Domínio | Funções (linha inicial) |
|---|---|
| Grease Pencil e orientações | `rna_def_gpencil_interpolate` 2517, `rna_def_gpencil_brush` 2584, `rna_def_transform_orientation` 2782 |
| Tool settings e paint | **`rna_def_tool_settings`** 2800, `rna_def_unified_paint_settings` 3332, `rna_def_curve_paint_settings` 3424, `rna_def_statvis` 3522, `rna_def_unit_settings` 3627 |
| Render layer (comum) e Freestyle | `rna_def_render_layer_common` 3671, `rna_def_freestyle_linesets` 4076, `rna_def_freestyle_settings` 4117 |
| Navmesh (Recast), bake, attachments | `rna_def_scene_game_recast_data` 4487, `rna_def_bake_data` 4605, `rna_def_game_render_attachment` 4768 |
| **Rede** (`game_settings.network`) | `rna_def_scene_network` 4822 |
| **Game Settings** | **`rna_def_scene_game_data`** 4927 (≈720 linhas; seções abaixo) |
| **FX da 3D View** (DOF e prévias do jogo: TAA, SSGI, partículas, compositor) | `rna_def_gpu_dof_fx` 5654, `rna_def_gpu_fx` 5707 |
| **FX da cena** (um struct por efeito) | `rna_def_scene_gpu_bloom_fx` 5786, `rna_def_scene_gpu_tonemap_fx` 5817 (tonemap e color grading), `rna_def_scene_gpu_lightscatter_fx` 5916, `rna_def_scene_gpu_ssr_fx` 5946, `rna_def_scene_gpu_ssao_fx` 5976 |
| **`scene.scenefx_settings`** (liga/desliga, FXAA, TAA, grain, preset) | **`rna_def_scene_shaders_fx`** 6013 |
| Render layers, views e formato de saída | `rna_def_scene_render_layer` 6308, `rna_def_scene_render_view` 6383, `rna_def_image_format_stereo3d_format` 6461, `rna_def_scene_image_format_data` 6520, `rna_def_scene_ffmpeg_settings` 6700 |
| **`scene.render`** | **`rna_def_scene_render_data`** 6939 (≈980 linhas; seções abaixo) |
| Coleções da cena | `rna_def_scene_objects` 7920, `rna_def_scene_collection` 7959, `rna_def_scene_bases` 8028, `rna_def_timeline_markers` 8050, `rna_def_scene_keying_sets` 8083 |
| **Cutscene** | `rna_def_cutscene_events` 8153, `rna_def_cutscene_sequence` 8163, `rna_def_cutscene_event` 8196 (≈250 linhas), `rna_def_cutscene_settings` 8561 |
| **Motion takes** (REC) | `rna_def_motion_take_actor` 8482, `rna_def_motion_take` 8517, `rna_def_motion_takes` 8543 |
| Auxiliares | `rna_def_selected_uv_element` 8588, `rna_def_scene_layer_name` 8606, `rna_def_display_safe_areas` 8630 |
| Struct `Scene` e registro | **`RNA_def_scene`** 8680 (câmera, frames, áudio, ponteiros `render`/`game_settings`; chama as `rna_def_*` no fim) |

## Dentro das funções grandes

Linhas aproximadas (o `check_docs.py` não as corrige); busque pelo nome da propriedade entre aspas.

| Trecho | A partir de |
|---|---|
| Game Settings: janela, resolução dinâmica, attachments | linha 4995 |
| Game Settings: framing, estéreo, VR | linha 5119 |
| Game Settings: física, FPS, `shadows_on_off`, culling | linha 5203 |
| Game Settings: debug, cursor, console Python | linha 5350 |
| Game Settings: flags `use_glsl_*` | linha 5499 |
| Game Settings: obstáculos, Recast, LoD, batch, depth prepass, auto occlusion, FPS | linha 5557 |
| `scenefx_settings`: bloom, tonemap, scatter, SSR, SSAO | linha 6014 |
| `scenefx_settings`: FXAA / TAA e upscale / grain / `quality_preset` | linhas 6133 / 6180 / 6216 / 6249 |
| `render`: frames, recursos (sombras), motion blur, borda | linhas 7129 / 7226 / 7298 / 7324 |
| `render`: bake, stamp, layers, views, engine, simplify | linhas 7476 / 7579 / 7720 / 7734 / 7760 / 7789 |

SSGI: aqui só existe a prévia na 3D View (`use_game_ssgi`, em `rna_def_gpu_fx`); a montagem do SSGI nativo parte
de `bl_operators/anastacio_ssgi.py`.
