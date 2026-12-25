# Mapa de código — RNA dos editores (`rna_space.c`)

Índice de `rna_space.c`: propriedades Python e UI dos editores (`bpy.types.Space*`), incluindo o que é da engine
(opções e HUDs da 3D View, Asset Browser, Logic Bricks, Mind Map). Não descreve arquitetura.

**Linhas conferidas em 2026-12-25 (`HEAD` `18c31253`).** Os números envelhecem a cada edição: confirme com
`grep -n "nome" arquivo`. `python tools/check_docs.py --fix` corrige os números deste mapa.

O arquivo tem duas metades: callbacks `rna_*` (get, set, update, itemf) dentro de `#ifdef RNA_RUNTIME` e, depois,
enums e definições `rna_def_*` que declaram as propriedades.

## Receitas

**Opção nova na 3D View.** 1) Bit ou campo em `makesdna/DNA_view3d_types.h` (`View3D`: `flag2`,
`camera_hud_hide`). 2) `RNA_def_property` em `rna_def_space_view3d`, com `RNA_def_property_update`
(`NC_SPACE | ND_SPACE_VIEW3D`). 3) UI em `source/release/scripts/startup/bl_ui/space_view3d.py`. 4) Desenho em
`editors/space_view3d/` (HUDs em `view3d_draw.c`, ver [mapa do desenho](code-map-view3d-draw.md)).

**Opção visível por padrão.** Zero precisa significar "ligado": bit `*_HIDE_*`/`*_OFF` com
`RNA_def_property_boolean_negative_sdna` (modelos: `show_camera_hud`, `show_highlight_active`, `show_hints`).

**Opção nova em outro editor.** Campo no `Space*` de `makesdna/DNA_space_types.h`, propriedade na
`rna_def_space_<editor>`, UI em `bl_ui/space_<editor>.py`, desenho em `editors/space_<editor>/`.

**Editor novo.** `rna_enum_space_type_items` (topo), `case` em `rna_Space_refine`, `rna_def_space_<editor>` e
chamada em `RNA_def_space`.

## `source/source/blender/makesrna/intern/rna_space.c` (5.496 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Base: tipo do espaço, área/região, sync de View2D | `rna_Space_refine` 286, `rna_area_from_space` 332, `rna_area_region_from_regiondata` 358, `rna_Space_view2d_sync_set` 381 |
| **3D View (engine)**: Realtime Shading e controles no header | `rna_SpaceView3D_realtime_viewport_update` 425, `rna_SpaceView3D_split_legacy_header_controls` 436, `rna_SpaceView3D_game_controls_in_header_set` 449, `rna_SpaceView3D_tool_controls_in_header_set` 461, `rna_SpaceView3D_floating_controls_in_header_set` 474 |
| 3D View: câmera, camadas, cursor | `rna_SpaceView3D_camera_update` 416, `rna_SpaceView3D_lock_camera_and_layers_set` 481, `rna_View3D_CursorLocation_set` 522, `rna_SpaceView3D_layer_set` 545, `rna_SpaceView3D_layer_update` 561 |
| 3D View: shading, matcap, pivot, quad view | `rna_SpaceView3D_viewport_shade_update` 573, `rna_SpaceView3D_matcap_update` 592, `rna_SpaceView3D_pivot_update` 620, `rna_SpaceView3D_region_quadviews_begin` 660, `rna_RegionView3D_view_matrix_set` 734, `rna_SpaceView3D_viewport_shade_itemf` 817 |
| UV/Image Editor | `rna_SpaceImageEditor_mode_update` 859, `rna_SpaceImageEditor_image_set` 922, `rna_SpaceImageEditor_draw_channels_itemf` 938, `rna_SpaceImageEditor_scopes_update` 1046 |
| Text Editor e Properties (abas) | `rna_SpaceTextEditor_text_set` 1090, `rna_SpaceProperties_pin_id_set` 1110, `rna_SpaceProperties_context_set` 1160, `rna_SpaceProperties_context_itemf` 1168, `rna_SpaceProperties_texture_context_itemf` 1291 |
| Console, Dope Sheet, Graph, Sequencer | `rna_ConsoleLine_body_set` 1347, `rna_SpaceDopeSheetEditor_action_set` 1375, `rna_SpaceDopeSheetEditor_mode_update` 1483, `rna_SpaceGraphEditor_display_mode_update` 1520, `rna_Sequencer_view_type_update` 1542 |
| Imagens de fundo da 3D View | `rna_BackgroundImage_opacity_set` 1554, `rna_BackgroundImage_new` 1573, `rna_BackgroundImage_remove` 1582 |
| Node Editor e Clip Editor | `rna_SpaceNodeEditor_node_tree_set` 1603, `rna_SpaceNodeEditor_tree_type_set` 1628, `rna_SpaceNodeEditor_path_append` 1671, `rna_SpaceClipEditor_clip_set` 1698 |
| File Browser: parâmetros e bookmarks | `rna_FileSelectParams_recursion_level_itemf` 1743, `rna_FileBrowser_FSMenuEntry_path_get` 1777, `rna_FileBrowser_FSMenu_begin` 1842, `rna_FileBrowser_FSMenu_active_set` 1940 |
| **Asset Browser (engine)** | `rna_FileBrowser_FSMenuAssetLibrary_data_begin` 2040, `rna_FileBrowser_FSMenuAssetLibrary_active_set` 2064, `rna_SpaceFileBrowser_browse_mode_update` 2087, `rna_SpaceFileBrowser_asset_current_file_update` 2097, `rna_SpaceFileBrowser_browse_mode_editable` 2107 |
| **Mind Map (engine)**: filtro de textos `.mm` | `rna_SpaceMindMap_text_poll` 2118 |
| Definições: base, UV, Outliner | `rna_def_space` 2167, `rna_def_space_mask_info` 2191, `rna_def_space_image_uv` 2232, `rna_def_space_outliner` 2355 |
| Definições: 3D View | `rna_def_background_image` 2420, `rna_def_backgroundImages` 2580, **`rna_def_space_view3d`** 2608 (≈700 linhas, inclui `RegionView3D`) |
| Definições: Properties, Image, Sequencer, Text | `rna_def_space_buttons` 3409, `rna_def_space_image` 3477, `rna_def_space_sequencer` 3627, `rna_def_space_text` 3817 |
| Definições: animação e console | `rna_def_space_dopesheet` 3969, `rna_def_space_graph` 4066, `rna_def_space_nla` 4214, `rna_def_space_time` 4267, `rna_def_console_line` 4325, `rna_def_space_console` 4359 |
| Definições: arquivos, Info, Preferences | `rna_def_fileselect_params` 4401, `rna_def_filemenu_entry` 4630, `rna_def_space_filebrowser` 4666, `rna_def_space_info` 4791, `rna_def_space_userpref` 4837 |
| Definições: nodes, Mind Map, Logic, Clip | `rna_def_node_tree_path` 4864, `rna_def_space_node_path_api` 4879, `rna_def_space_node` 4918, `rna_def_space_mindmap` 5084, `rna_def_space_logic` 5106, `rna_def_space_clip` 5206 |
| Registro | `RNA_def_space` 5468 |

## Dentro das definições: o que é da engine

Linhas aproximadas dentro das funções (o `--fix` não as corrige; procure pelo nome da propriedade).

- 3D View, a partir de ~2809: `realtime_viewport_shading`, `use_header_controls_center`, `show_stats`,
  `show_*_controls_in_header`, `show_floating_debug_controls`.
- HUDs, ~2864 a ~2936: `show_camera_hud`, `show_light_hud`, `show_empty_hud` e os botões de cada barra
  (tabelas `hud_buttons`, `light_hud_buttons`, `empty_hud_buttons`).
- Logo depois, ~2938: `show_icon_components`, `show_transform_values`, `show_invisible_lods`.
- Abas do Properties: enum `buttons_context_items` no topo dos enums (World Sound, Cutscene, Export Game,
  Input...), filtrado em `rna_SpaceProperties_context_itemf`.
- Asset Browser: `browse_mode`, `asset_current_file`, `asset_libraries` no fim de `rna_def_space_filebrowser`.
- Logic Bricks (`SpaceLogicEditor`): `import_string` (componentes), filtros `show_sensors_*`,
  `show_controllers_*`, `show_actuators_*`, `show_highlight_active`, `show_menu_icons`.
- Mind Map (`SpaceMindMapEditor`): `text`, `show_hints`.
