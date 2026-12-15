# Mapa de código — desenho da viewport 3D (`view3d_draw.c`)

Índice de `view3d_draw.c` e dos arquivos separados dele (`view3d_draw_shadows.c`, `view3d_draw_warmup.c`): grade, cursor, bordas de câmera, profundidade e seleção, sombras na viewport,
offscreen, overlays e o aquecimento de shaders. Não descreve arquitetura.

**Linhas conferidas em 2026-12-15 (`HEAD` `ef87170a`).** Os números envelhecem a cada edição: confirme com
`grep -n "nome" arquivo`. `python tools/check_docs.py --fix` corrige os números deste mapa.

Regra da casa: não mudar o shading dos meshes na viewport; ajustes visuais vão nos overlays.

## `source/source/blender/editors/space_view3d/view3d_draw.c` (6.027 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Clipping | `view3d_draw_clipping` 171, `ED_view3d_clipping_set` 199, `ED_view3d_clipping_test` 243 |
| Grade, chão e cursor | `drawgrid` 289, `ED_view3d_grid_scale` 485, `drawfloor_shader` 584, `drawfloor` 661, `drawcursor` 773 |
| Eixos e textos | `draw_view_axis` 875, `draw_rotation_guide` 977, `draw_viewport_name` 1173, `draw_selected_name` 1229 |
| Borda da câmera | `ED_view3d_calc_camera_border` 1386, `drawviewborder` 1464 |
| Backbuffer (seleção por cor) | `backdrawview3d` 1688, `ED_view3d_backbuf_sample` 1848, `ED_view3d_backbuf_read` 1869 |
| Imagens de fundo | `view3d_draw_bgpic` 2015 |
| Transparência e X-ray | `view3d_draw_transp` 2357, `view3d_draw_xray` 2375 |
| Dupli | `draw_dupli_objects_color` 2488, `draw_dupli_objects` 2665 |
| Profundidade e seleção | `ED_view3d_depth_update` 2736, `view3d_draw_depth_loop` 2809, `ED_view3d_draw_depth` 2891, `ED_view3d_draw_select_loop` 2941 |
| Matrizes e objetos | `ED_view3d_update_viewmat` 3040, **`view3d_draw_objects`** 3141, `view3d_main_region_setup_view` 3371, `view3d_main_region_clear` 3437 |
| Offscreen (render OpenGL, thumbnails) | `ED_view3d_draw_offscreen` 4343, `ED_view3d_draw_offscreen_imbuf` 4501 |
| FPS e engine de render | `ED_scene_draw_fps` 4744, `view3d_main_region_draw_engine` 4846 |
| Estéreo e LOD | `view3d_stereo3d_setup` 4983, `update_lods` 5051 |
| Região principal | `view3d_main_region_draw_objects` 5110, `draw_paint_hints` 5389 (dicas de pintura), `view3d_main_region_draw_info` 5456, `view3d_draw_floating_controls` 5555, **`view3d_main_region_draw`** 5882 (entrada) |
| Debug draw | `bl_debug_draw_quad_add` 5950, `bl_debug_draw` 5978 |

## `source/source/blender/editors/space_view3d/view3d_draw_shadows.c` (589 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Lâmpadas e sombras (CSM) | `gpu_render_lamp_update` 181, `view3d_compute_cascade_shadow_matrix` 239, `gpu_update_lamps_shadows_world` 368 |

## `source/source/blender/editors/space_view3d/view3d_draw_warmup.c` (716 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Perfil por camada | `view3d_layer_profile_begin` 130, `view3d_layer_prefetch_materials` 162, `view3d_layer_profile_draw_begin` 218, `view3d_layer_profile_draw_end` 224 |
| Aquecimento de shaders | `ED_view3d_shader_warmup_reset` 252, `warmup_job_start` 274, `view3d_warmup_step` 287 |
