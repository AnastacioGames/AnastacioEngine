# Mapa de código — compositor de efeitos da viewport (`gpu_compositing.c`)

Passes de tela cheia do **editor**: 3D View (efeitos de cena, Weather, previews do jogo, DOF), render OpenGL e
`GPUOffScreen.draw_view3d`; o sequencer também cria um `GPUFX`. O **jogo não usa** este arquivo: lá os filtros são
`gameengine/Rasterizer/RAS_OpenGLFilters/` via `KX_2DFilterManager.cpp`. Materiais: [code-map-gpu.md](code-map-gpu.md).

**Linhas conferidas em 2026-12-10 (`HEAD` `3717a213`).** Os números envelhecem a cada edição: confirme com
`grep -n "nome" arquivo`. `python tools/check_docs.py --fix` corrige os números deste mapa.

Arquivos vizinhos (nomes sem pasta: `source/source/blender/gpu/shaders/`):

- `gpu/GPU_compositing.h` (API) e `gpu/intern/gpu_shader.c`: `GPU_shader_get_builtin_fx_shader` liga cada
  `GPU_SHADER_FX_*` aos `.glsl` (a maioria usa `gpu_shader_fx_vert.glsl` e `gpu_shader_fx_lib.glsl`).
- `editors/space_view3d/view3d_draw.c` ([mapa](code-map-view3d-draw.md)): chama o compositor; as funções
  `view3d_fx_*` montam SSGI, lente, compositor de nós e os estágios de DOF, motion e TAA.

## Receitas

**Passe/efeito de cena novo.** 1) `.glsl` em `gpu/shaders/` e `data_to_c_simple` no `gpu/CMakeLists.txt`.
2) `GPU_SHADER_FX_*` em `GPU_shader.h` e o `case` em `gpu_shader.c`. 3) Bit `SCENE_FX_FLAG_*` em
`DNA_scene_types.h`. 4) Aqui: struct de interface e `case` em `GPU_fx_shader_init_interface`; ligar o bit em
`GPU_fx_compositor_initialize_passes`; **somar em `num_passes`**; bloco em `GPU_fx_do_composite_pass`, na ordem
desejada (copie o fim de um passe: bind do alvo, draw, detach, `SWAP`).

**Armadilha.** `initialize_passes` mascara `scenefx_flag` com os bits conhecidos de `SCENEFXSettings`: bit novo desse
grupo entra na máscara; os derivados do World, grain e previews são ligados depois dela.

**Preview de filtro do jogo na viewport.** Sem passe novo: montar um estágio em `view3d_draw.c` e entregar por
`GPU_fx_compositor_set_filter_stages`.

## `source/source/blender/gpu/intern/gpu_compositing.c` (3.855 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Amostras, criação e limpeza | `create_spiral_sample_texture` 420, `GPU_fx_compositor_create` 442, `cleanup_fx_dof_buffers` 456, `gpu_fx_ssgi_free_buffers` 493, `gpu_fx_ssgi_free_shaders` 521, `cleanup_fx_gl_data` 540, `GPU_fx_compositor_destroy` 895 |
| Estágios do compositor de nós e Custom Filters | `gpu_fx_node_free_gl` 611, `GPU_fx_compositor_set_node_stages` 639, `GPU_fx_compositor_set_filter_stages` 673, `gpu_fx_node_prepare` 712, `gpu_fx_filter_prepare` 734, `gpu_fx_stage_bind` 756, `gpu_fx_stage_unbind` 827, `gpu_fx_node_draw_caches` 847 |
| Lente e SSGI: ajustes e buffers | `GPU_fx_compositor_set_camera_lens` 907, `GPU_fx_compositor_set_ssgi` 921, `gpu_fx_ssgi_prepare` 947, `gpu_fx_ssgi_buffers` 984, `GPU_fx_compositor_ssgi_targets` 1014 |
| Preparação do quadro (flags, `num_passes`, texturas, FBO) | `GPU_fx_compositor_initialize_passes` 1038 |
| Ping-pong, histórico e filtros | `gpu_fx_bind_render_target` 1469, `gpu_fx_stage_history_keep` 1486, `GPU_fx_compositor_history_kept` 1520, `gpu_fx_filter_draw` 1526 |
| X-Ray (`gpu_shader_fx_depth_resolve.glsl`) | `GPU_fx_compositor_setup_XRay_pass` 1560, `GPU_fx_compositor_XRay_resolve` 1590 |
| Dados do Volumetric Fog | `gpu_vfog_glow_radius` 1648, `gpu_vfog_fill` 1661 |
| SSGI: desenho | `gpu_fx_ssgi_bind` 1927, `gpu_fx_ssgi_unbind` 1949, `gpu_fx_ssgi_hist_depth` 1961, `gpu_fx_ssgi_resolve` 1994, `gpu_fx_ssgi_draw` 2038 |
| Desenho de todos os passes | **`GPU_fx_do_composite_pass`** 2118 (≈1400 linhas, ver abaixo) |
| DOF padrão e interfaces de uniforms | `GPU_fx_compositor_init_dof_settings` 3542, `GPU_fx_shader_init_interface` 3551 |

No topo: structs `GPU*Interface` (a partir da linha 70), bits `GPU_SCENEFX_*` só de runtime (linha 185),
`struct GPUFX` (260) e o vertex shader em string `gpu_fx_node_vert` (698).

## Blocos dentro de `GPU_fx_do_composite_pass`, na ordem de execução

Linhas de blocos indentados: `--fix` **não** as corrige; procure pela flag.

| Passe (flag) | Linha | Shaders |
|---|---|---|
| SSGI (GPU_SCENEFX_SSGI) | 2193 | do jogo, via KX_SSGIPreviewShaders: `RAS_SSGI2DFilter.glsl`, `RAS_SSGIImage2DFilter.glsl`, `RAS_Temporal2DFilter.glsl` |
| SSAO | 2198 | `gpu_shader_fx_ssao_frag.glsl` |
| Bloom | 2267 | `gpu_shader_fx_bloom_frag.glsl` |
| Tonemap | 2310 | `gpu_shader_fx_tonemap_frag.glsl` + `gpu_shader_color_grade_lib.glsl` |
| Light scatter | 2357 | `gpu_shader_fx_light_scatter_frag.glsl` |
| SSR | 2415 | `gpu_shader_fx_ssr_frag.glsl` |
| FXAA | 2472 | `gpu_shader_fx_fxaa_frag.glsl` |
| Clouds e camadas de céu (histórico em 2634) | 2525 | `gpu_shader_fx_clouds_frag.glsl` (espelha `RAS_Clouds2DFilter.glsl`) |
| Lens flare | 2715 | `gpu_shader_fx_lensflare_frag.glsl` |
| Chuva (Wet Surfaces em 2871) | 2778 | `gpu_shader_fx_rain_frag.glsl` (espelha `RAS_Rain2DFilter.glsl`) |
| Volumetric Fog | 2913 | `gpu_shader_fx_vfog_frag.glsl` + `gpu_shader_vfog_lib.glsl` |
| Custom Filters antes da lente | 2985 | texto vindo do estágio |
| Lente da câmera e grain | 2990 | `gpu_shader_fx_camera_lens_frag.glsl` + `gpu_shader_camera_lens_lib.glsl` |
| Compositor de nós | 3051 | texto vindo do estágio |
| Custom Filters depois da lente | 3084 | texto vindo do estágio |
| DOF alta qualidade (3 passes) | 3109 | `gpu_shader_fx_dof_hq_vert.glsl`, `gpu_shader_fx_dof_hq_geo.glsl`, `gpu_shader_fx_dof_hq_frag.glsl` |
| DOF normal (5 passes) | 3304 | `gpu_shader_fx_dof_vert.glsl`, `gpu_shader_fx_dof_frag.glsl` |
