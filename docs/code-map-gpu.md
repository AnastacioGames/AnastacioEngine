# Mapa de código — materiais e shaders da GPU

Guia de navegação para os arquivos de material e shader da GPU, que mais mudam junto com o visual da
engine (sombra, céu, Filmic, SSGI, nós de shader, sondas, lightmap). Não descreve arquitetura; é só um
índice para achar a função certa sem ler 7 mil linhas.

**Linhas conferidas em 2026-12-05 (`HEAD` `1a66e6b5`).** Os números envelhecem a cada edição: use-os como
ponto de partida e confirme com `grep -n "nome_da_funcao" arquivo`. `python tools/check_docs.py --fix`
corrige os números deste mapa.

Arquivos vizinhos:

- [`GPU_material.h`](../source/source/blender/gpu/GPU_material.h) (687 linhas): API pública. Enums
  `GPUBuiltin` e `GPUDynamicType` (uniforms dinâmicos), `GPUShadeInput`/`GPUShadeResult`.
- [`gpu_codegen.c`](../source/source/blender/gpu/intern/gpu_codegen.c) (4.292 linhas): monta o GLSL final
  a partir do grafo de nós; cola `gpu_shader_material.glsl` inteiro como biblioteca de funções.
- Nós de shader do editor: `source/source/blender/nodes/shader/nodes/node_shader_*.c`. Cada um chama
  `GPU_stack_link(mat, "nome_glsl", in, out)`, que é o nome da função em `gpu_shader_material.glsl`.

## Receitas

**Novo nó de shader (ou mudar um existente).** 1) Função GLSL em `gpu_shader_material.glsl`, perto das irmãs
(tabela abaixo). 2) `node_shader_<nome>.c`: sockets e `GPU_stack_link` com o mesmo nome. 3) Nó novo: registrar
em `nodes/NOD_static_types.h`, `NOD_shader.h`, `blenkernel/intern/node.c` e no menu Python. 4) Rebuild do
alvo `bf_gpu` (o GLSL vira C pelo `data_to_c_simple`, só recompila se o alvo rodar).

**Novo uniform de mundo/cena (céu, névoa, exposição).** Valor global em `gpu_material.c` (seção "Mundo, céu e
névoa"), `GPUDynamicType` novo em `GPU_material.h`, ligação em `GPU_material_bind_uniforms` e uso no GLSL.

**Sombra.** Buffers e cascatas em `gpu_material.c` ("Lâmpadas e sombras"); amostragem no GLSL ("Sombras").
Sombra colorida = `GPU_lamp_shadow_color_*` + `shadow_color_*`/`csm_shadow_color_tint`.

## `source/source/blender/gpu/intern/gpu_material.c` (7.210 linhas)

Structs `GPUMaterial`/`GPULamp` ficam em `gpu_material_intern.h`, compartilhado com os arquivos abaixo.

| Domínio | Funções (linha inicial) |
|---|---|
| Construção do material | `GPU_material_builtin` 177, `GPU_material_construct_begin` 238, `gpu_material_construct_end` 385 (compila e cria o pass), `GPU_material_free` 763, `gpu_material_add_node` 1638 |
| Instancing e skinning | `GPU_material_use_instancing` 800, `GPU_material_bind_instancing_attrib` 805, `GPU_material_use_skinning` 872, `GPU_material_bind_bone_matrices` 883 |
| Bind por desenho | `GPU_material_update_lamps` 920, `GPU_material_bind` 1011, `GPU_material_bind_uniforms` 1189 (uniforms por objeto), `GPU_material_unbind` 1329, `GPU_material_load_images` 1356, `GPU_material_set_foliage_reference_position` 1378 |
| SSGI | `GPU_material_ssgi_slot` 1413, `GPU_material_ssgi_disabled_reason` 1464, `GPU_material_ssgi_approximate` 1477, `gpu_ssgi_closure` 1555, `GPU_material_ssgi_outputs` 1612 |
| Passe de sombra (lado material) | `GPU_shadow_depth_pass_set` 1488, `GPU_material_shadow_color_link` 1509, `gpu_material_link_shadow_color` 1522 |
| Alpha e efeitos de geometria | `GPU_material_alpha_blend` 1630, `GPU_material_vertex_offset` 1644, `GPU_material_shells` 1654, `GPU_material_outline` 1675, `GPU_material_strands` 1683, `GPU_material_explode` 1694, `GPU_material_planar_reflection` 1710 |
| GLSL Script e erros de nó | `gpu_material_add_script` 1722, `GPU_material_has_error` 1789, `gpu_material_add_script_uniform` 1813, `GPU_material_script_uniform_set` 1826, `GPU_material_node_error` 1882 |
| Color management (Filmic) | `gpu_view_transform_contrast` 2149, `gpu_material_link_display_transform` 2166, `GPU_material_do_color_management` 2180 |
| Shading legado (Blender Internal) | `lamp_get_visibility` 2204, `ramp_diffuse_result` 2367, `shade_light_textures` 2514, `shade_one_light` 2633 (≈460 linhas), `material_lights` 3105, `do_material_tex` 3244 (≈790 linhas, texturas mtex), `GPU_shadeinput_set` 4079, `GPU_shaderesult_set` 4187 |
| Mundo, céu e névoa | `GPU_mist_update_values` 4114, `GPU_horizon_update_color` 4126, `GPU_update_exposure_range` 4148, `GPU_sky_texture_slot` 4157, `GPU_sky_texture_follow_sun` 4171, `do_world_tex` 4675, `gpu_material_old_world` 4821, `GPU_material_world` 4969, `GPU_material_world_prefetch` 5011, `GPU_material_world_env` 5036 |
| Entrada principal e cache | `GPU_blender_material` 4595, `GPU_material_matcap` 4632, **`GPU_material_from_blender`** 5141, `GPU_material_prefetch` 5250, `GPU_material_moves_vertices` 5323, `GPU_materials_free_text` 5347, `GPU_materials_free` 5363 |
| Lâmpadas | `GPU_lamp_update` 5412, `GPU_lamp_update_colors` 5465, `gpu_lamp_from_blender` 5506, `GPU_lamp_from_blender` 5855, `GPU_lamp_free` 6006, `GPU_lamp_get_data` 7030 |
| Lâmpadas e sombras | `gpu_lamp_shadow_color_create` 5653, `gpu_lamp_create_shadow_buffer` 5678, `gpu_lamp_create_cascade` 5760 (CSM), `gpu_lamp_create_point_shadow_buffer` 5808, `GPU_lamp_shadow_set_size` 6064, `gpu_lamp_csm_auto_bias` 6143, `GPU_lamp_shadow_buffer_bind` 6205, `GPU_lamp_shadow_buffer_unbind` 5949, `GPU_lamp_shadow_color_begin` 6304, `GPU_lamp_shadow_static_ensure` 6388 (sombra estática), `GPU_lamp_shadow_static_matches` 6438 |
| Bind de lâmpadas, sondas e dano | `GPU_material_bind_shadow_lamps` 6529, `GPU_material_bind_probe` 6702, `GPU_material_bind_probe2` 6753, `GPU_material_bind_planar` 6856, `GPU_material_bind_damage` 6936, `GPU_material_bind_scene_lights` 6529 |

## `source/source/blender/gpu/intern/gpu_material_export.c` (332 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Exportação e OpenSubdiv | `GPU_shader_export` 78, `GPU_material_update_fvar_offset` 284 |

## `source/source/blender/gpu/intern/gpu_material_ies.c` (376 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| IES | `ies_parse` 182, `GPU_lamp_ies_slot` 320, `gpu_ies_atlas` 357 |

## `source/source/blender/gpu/intern/gpu_material_intern.h` (297 linhas)

Definições internas de `struct GPUMaterial` e `struct GPULamp` e o protótipo de `gpu_ies_atlas` (usado pelo bind de luzes da cena).

## `source/source/blender/gpu/shaders/gpu_shader_material.glsl` (8.100 linhas)

Funções GLSL chamadas pelos nós via `GPU_stack_link`/`GPU_link`. Nomes com o mesmo prefixo ficam juntos.

| Domínio | Funções (linha inicial) |
|---|---|
| Cor e Filmic | `rgb_to_hsv` 85, `srgb_to_linearrgb` 156, `game_filmic_curve` 192, `game_view_transform` 202, `game_view_untransform` 236 |
| Atributos, coordenadas e mapping | `vcol_attribute` 297, `uv_attribute` 302, `particle_info` 324, `mapping_point` 484, `texco_uv` 1324, `texco_object` 1348 |
| Math, mix e conversores | `math_add` 522 … `math_sqrt` 677, `vec_math_add` 690, `curves_rgb` 779, `mix_blend` 862 … `mix_linear` 1117, `hue_sat` 1155, `separate_rgb` 1170 |
| Texturas legadas (mtex) | `mtex_rgb_blend` 1392 … `mtex_value_blend` 1575, `mtex_cube_map` 1784, `mtex_bump_init_objspace` 2008, `mtex_nspace_tangent` 2274 |
| Lâmpada legada | `lamp_visibility_sun` 2297, `lamp_falloff_invlinear` 2325, `shade_diffuse_oren_nayar` 3207, `shade_phong_spec` 3383, `shade_toon_spec` 3461 |
| Mundo, estrelas e céu | `world_paper_view` 2477, `world_stars` 2491, `sky_atmosphere` 2727, `sky_aurora` 2849, `sky_moon` 2873, `do_sky_simple` 2942, `do_sky_atmospheric` 3001, `world_blend_paper_real` 3035 |
| Ambiente e sondas | `env_sky` 3573, `env_irradiance_dir` 3636, `env_brdf_approx` 3666, `env_cube_tex` 3688, `env_probe_sample` 3739, `env_apply` 3886, `probe_cube_tex` 4739 |
| Sombras | `test_shadow_simple` 4034, `test_shadow_pcf` 4123, `test_shadow_vsm` 4229, `shadow_pcf` 4269, `csm_reference_distance` 4374, `csm_debug_tint` 4528, `shadow_fade` 4548, `shadow_color_output` 4569, `shadow_color_tint` 4613, `csm_shadow_color_tint` 4618, `shade_shadow_tint` 4628, `shade_shadow_tint_csm` 4636, `shadow_point` 5103 |
| Névoa, exposição e saída | `shade_exposure_correct` 4774, `shade_mist_factor` 4804, `shade_alpha_opaque` 4845, `shade_gbuffer0` 4857 |
| Luz da cena (nós novos) | `scene_light_shadow` 5209, `scene_light_shadow_tint` 5269, `scene_light_ies` 5299, `scene_light_dir` 5312, `scene_light_visibility` 5352 |
| BSDFs | `node_bsdf_diffuse_ambient` 5367, `node_bsdf_diffuse_ambient_ssgi` 5387, `node_bsdf_diffuse` 5424, `node_bsdf_glossy` 5434, `node_bsdf_glass` 5585, `node_bsdf_toon` 5625, `node_bsdf_principled` 5720, `node_bsdf_translucent` 5943, `node_bsdf_hair` 6037, `node_bsdf_refraction` 6173 |
| Lightmap e light volume | `lightmap_sample` 5665, `lightmap_mark_ao` 5675, `lightvol_sample` 5704 |
| Emissão, mix e SSGI | `node_emission` 6204, `node_background` 6235, `node_mix_shader` 6242, `ssgi_blend_closures` 6253, `ssgi_approximate_closure` 6282, `node_fresnel` 6296, `node_layer_weight` 6307 |
| Entradas | `node_attribute` 6341, `node_uvmap` 6348, `node_geometry` 6353, `node_tex_coord` 6373, `node_light_path` 7384, `node_object_info` 7428 |
| Texturas procedurais e imagem | `node_tex_gradient` 6463, `node_tex_checker` 6472, `node_tex_brick` 6529, `node_tex_image` 6579, `node_tex_image_box` 6585, `node_tex_noise` 6840, `node_tex_musgrave` 7053, `node_tex_sky` 7197, `node_tex_voronoi` 7258, `node_tex_wave` 7355 |
| Vetor, volume e saída | `node_bump` 7441, `node_displacement_object` 7472, `node_vector_displacement_tangent` 7484, `node_volume_absorption` 7581, `node_output_material` 7622, `node_output_world` 7627 |
| Parallax e preview | `mtex_parallax` 7632, `parallax_uv_in` 7707, `material_preview_matcap` 7719 |
| Valores por objeto (user) | `user_get_A` 7752, `user_get` 7777, `user_set_material` 7823, `user_set_world` 7858 |
| Vértice e geometria (nós da engine) | `node_damage` 7870, `node_vertex_offset` 7908, `node_vertex_wind` 7938, `node_vertex_wave` 7950, `node_shell_layer` 7971, `node_fur_shells` 7986, `node_outline` 8006, `node_billboard` 8017, `node_strands_info` 8053, `node_explode` 8061, `node_planar_reflection` 8084 |
