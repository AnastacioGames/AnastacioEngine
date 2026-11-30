# Mapa de código — desenho da viewport 3D (`view3d_draw.c`)

Índice de `view3d_draw.c` e dos arquivos separados dele (`view3d_draw_shadows.c`, `view3d_draw_warmup.c`): grade, cursor, bordas de câmera, profundidade e seleção, sombras na viewport,
offscreen, overlays e o aquecimento de shaders. Não descreve arquitetura.

**Linhas conferidas em 2026-11-29 (`HEAD` `cdfd479e`).** Os números envelhecem a cada edição: confirme com
`grep -n "nome" arquivo`. `python tools/check_docs.py --fix` corrige os números deste mapa.

Regra da casa: não mudar o shading dos meshes na viewport; ajustes visuais vão nos overlays.

## `source/source/blender/editors/space_view3d/view3d_draw.c` (5.852 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Clipping | `view3d_draw_clipping` 170, `ED_view3d_clipping_set` 198, `ED_view3d_clipping_test` 242 |
| Grade, chão e cursor | `drawgrid` 288, `ED_view3d_grid_scale` 484, `drawfloor_shader` 583, `drawfloor` 660, `drawcursor` 772 |
| Eixos e textos | `draw_view_axis` 874, `draw_rotation_guide` 976, `draw_viewport_name` 1172, `draw_selected_name` 1228 |
| Borda da câmera | `ED_view3d_calc_camera_border` 1385, `drawviewborder` 1463 |
| Backbuffer (seleção por cor) | `backdrawview3d` 1687, `ED_view3d_backbuf_sample` 1847, `ED_view3d_backbuf_read` 1868 |
| Imagens de fundo | `view3d_draw_bgpic` 2014 |
| Transparência e X-ray | `view3d_draw_transp` 2337, `view3d_draw_xray` 2355 |
| Dupli | `draw_dupli_objects_color` 2468, `draw_dupli_objects` 2629 |
| Profundidade e seleção | `ED_view3d_depth_update` 2700, `view3d_draw_depth_loop` 2773, `ED_view3d_draw_depth` 2855, `ED_view3d_draw_select_loop` 2905 |
| Matrizes e objetos | `ED_view3d_update_viewmat` 3004, **`view3d_draw_objects`** 3087, `view3d_main_region_setup_view` 3300, `view3d_main_region_clear` 3364 |
| Offscreen (render OpenGL, thumbnails) | `ED_view3d_draw_offscreen` 4246, `ED_view3d_draw_offscreen_imbuf` 4400 |
| FPS e engine de render | `ED_scene_draw_fps` 4643, `view3d_main_region_draw_engine` 4745 |
| Estéreo e LOD | `view3d_stereo3d_setup` 4882, `update_lods` 4950 |
| Região principal | `view3d_main_region_draw_objects` 4976, `draw_paint_hints` 5243 (dicas de pintura), `view3d_main_region_draw_info` 5310, `view3d_draw_floating_controls` 5401, **`view3d_main_region_draw`** 5707 (entrada) |
| Debug draw | `bl_debug_draw_quad_add` 5775, `bl_debug_draw` 5803 |

## `source/source/blender/editors/space_view3d/view3d_draw_shadows.c` (588 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Lâmpadas e sombras (CSM) | `gpu_render_lamp_update` 180, `view3d_compute_cascade_shadow_matrix` 238, `gpu_update_lamps_shadows_world` 367 |

## `source/source/blender/editors/space_view3d/view3d_draw_warmup.c` (369 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Perfil por camada | `view3d_layer_profile_begin` 125, `view3d_layer_prefetch_materials` 162, `view3d_layer_profile_draw_begin` 198, `view3d_layer_profile_draw_end` 204 |
| Aquecimento de shaders | `ED_view3d_shader_warmup_reset` 236, `warmup_job_start` 258, `view3d_warmup_step` 271 |
