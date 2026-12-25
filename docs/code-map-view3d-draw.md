# Mapa de código — desenho da viewport 3D (`view3d_draw.c`)

Índice de `view3d_draw.c` e dos arquivos separados dele (`view3d_draw_shadows.c`, `view3d_draw_warmup.c`): grade, cursor, bordas de câmera, profundidade e seleção, sombras na viewport,
offscreen, overlays e o aquecimento de shaders. Não descreve arquitetura.

**Linhas conferidas em 2026-12-25 (`HEAD` `18c31253`).** Os números envelhecem a cada edição: confirme com
`grep -n "nome" arquivo`. `python tools/check_docs.py --fix` corrige os números deste mapa.

Regra da casa: não mudar o shading dos meshes na viewport; ajustes visuais vão nos overlays.

## `source/source/blender/editors/space_view3d/view3d_draw.c` (6.113 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Clipping | `view3d_draw_clipping` 172, `ED_view3d_clipping_set` 200, `ED_view3d_clipping_test` 244 |
| Grade, chão e cursor | `drawgrid` 290, `ED_view3d_grid_scale` 486, `drawfloor_shader` 585, `drawfloor` 662, `drawcursor` 774 |
| Eixos e textos | `draw_view_axis` 876, `draw_rotation_guide` 978, `draw_viewport_name` 1174, `draw_selected_name` 1230 |
| Borda da câmera | `ED_view3d_calc_camera_border` 1387, `drawviewborder` 1465 |
| Backbuffer (seleção por cor) | `backdrawview3d` 1689, `ED_view3d_backbuf_sample` 1849, `ED_view3d_backbuf_read` 1870 |
| Imagens de fundo | `view3d_draw_bgpic` 2016 |
| Transparência e X-ray | `view3d_draw_transp` 2358, `view3d_draw_xray` 2376 |
| Dupli | `draw_dupli_objects_color` 2489, `draw_dupli_objects` 2666 |
| Profundidade e seleção | `ED_view3d_depth_update` 2737, `view3d_draw_depth_loop` 2810, `ED_view3d_draw_depth` 2892, `ED_view3d_draw_select_loop` 2942 |
| Matrizes e objetos | `ED_view3d_update_viewmat` 3041, **`view3d_draw_objects`** 3142, `view3d_main_region_setup_view` 3372, `view3d_main_region_clear` 3438 |
| Offscreen (render OpenGL, thumbnails) | `ED_view3d_draw_offscreen` 4417, `ED_view3d_draw_offscreen_imbuf` 4581 |
| FPS e engine de render | `ED_scene_draw_fps` 4824, `view3d_main_region_draw_engine` 4926 |
| Estéreo e LOD | `view3d_stereo3d_setup` 5063, `update_lods` 5131 |
| Região principal | `view3d_main_region_draw_objects` 5190, `draw_paint_hints` 5475 (dicas de pintura), `view3d_main_region_draw_info` 5542, `view3d_draw_floating_controls` 5641, **`view3d_main_region_draw`** 5968 (entrada) |
| Debug draw | `bl_debug_draw_quad_add` 6036, `bl_debug_draw` 6064 |

## `source/source/blender/editors/space_view3d/view3d_draw_shadows.c` (589 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Lâmpadas e sombras (CSM) | `gpu_render_lamp_update` 181, `view3d_compute_cascade_shadow_matrix` 239, `gpu_update_lamps_shadows_world` 368 |

## `source/source/blender/editors/space_view3d/view3d_draw_warmup.c` (716 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Perfil por camada | `view3d_layer_profile_begin` 130, `view3d_layer_prefetch_materials` 162, `view3d_layer_profile_draw_begin` 218, `view3d_layer_profile_draw_end` 224 |
| Aquecimento de shaders | `ED_view3d_shader_warmup_reset` 252, `warmup_job_start` 274, `view3d_warmup_step` 287 |
