# Mapa de código — materiais e shaders da GPU

Guia de navegação para os arquivos de material e shader da GPU, que mais mudam junto com o visual da
engine (sombra, céu, Filmic, SSGI, nós de shader, sondas, lightmap). Não descreve arquitetura; é só um
índice para achar a função certa sem ler 7 mil linhas.

**Linhas conferidas em 2026-12-10 (`HEAD` `3717a213`).** Os números envelhecem a cada edição: use-os como
ponto de partida e confirme com `grep -n "nome_da_funcao" arquivo`. `python tools/check_docs.py --fix`
corrige os números deste mapa.

Arquivos vizinhos:

- [`GPU_material.h`](../source/source/blender/gpu/GPU_material.h) (712 linhas): API pública. Enums
  `GPUBuiltin` e `GPUDynamicType` (uniforms dinâmicos), `GPUShadeInput`/`GPUShadeResult`.
- [`gpu_codegen.c`](../source/source/blender/gpu/intern/gpu_codegen.c) (4.372 linhas): monta o GLSL final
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

## `source/source/blender/gpu/intern/gpu_material.c` (7.443 linhas)

Structs `GPUMaterial`/`GPULamp` ficam em `gpu_material_intern.h`, compartilhado com os arquivos abaixo.

| Domínio | Funções (linha inicial) |
|---|---|
| Construção do material | `GPU_material_builtin` 177, `GPU_material_construct_begin` 238, `gpu_material_construct_end` 410 (compila e cria o pass), `GPU_material_free` 789, `gpu_material_add_node` 1703 |
| Instancing e skinning | `GPU_material_use_instancing` 826, `GPU_material_bind_instancing_attrib` 831, `GPU_material_use_skinning` 898, `GPU_material_bind_bone_matrices` 909 |
| Bind por desenho | `GPU_material_update_lamps` 946, `GPU_material_bind` 1067, `GPU_material_bind_uniforms` 1254 (uniforms por objeto), `GPU_material_unbind` 1394, `GPU_material_load_images` 1421, `GPU_material_set_foliage_reference_position` 1443 |
| SSGI | `GPU_material_ssgi_slot` 1478, `GPU_material_ssgi_disabled_reason` 1530, `GPU_material_ssgi_approximate` 1542, `gpu_ssgi_closure` 1620, `GPU_material_ssgi_outputs` 1677 |
| Passe de sombra (lado material) | `GPU_shadow_depth_pass_set` 1553, `GPU_material_shadow_color_link` 1574, `gpu_material_link_shadow_color` 1587 |
| Alpha e efeitos de geometria | `GPU_material_alpha_blend` 1695, `GPU_material_vertex_offset` 1709, `GPU_material_shells` 1719, `GPU_material_outline` 1740, `GPU_material_strands` 1748, `GPU_material_explode` 1759, `GPU_material_planar_reflection` 1775 |
| GLSL Script e erros de nó | `gpu_material_add_script` 1787, `GPU_material_has_error` 1854, `gpu_material_add_script_uniform` 1878, `GPU_material_script_uniform_set` 1891, `GPU_material_node_error` 1947 |
| Color management (Filmic) | `gpu_view_transform_contrast` 2211, `gpu_material_link_display_transform` 2228, `GPU_material_do_color_management` 2237 |
| Shading legado (Blender Internal) | `lamp_get_visibility` 2298, `ramp_diffuse_result` 2461, `shade_light_textures` 2608, `shade_one_light` 2727 (≈460 linhas), `material_lights` 3199, `do_material_tex` 3395 (≈790 linhas, texturas mtex), `GPU_shadeinput_set` 4243, `GPU_shaderesult_set` 4351 |
| Mundo, céu e névoa | `GPU_mist_update_values` 4278, `GPU_horizon_update_color` 4290, `GPU_update_exposure_range` 4312, `GPU_sky_texture_slot` 4321, `GPU_sky_texture_follow_sun` 4335, `do_world_tex` 4876, `gpu_material_old_world` 5022, `GPU_material_world` 5170, `GPU_material_world_prefetch` 5212, `GPU_material_world_env` 5237 |
| Entrada principal e cache | `GPU_blender_material` 4796, `GPU_material_matcap` 4833, **`GPU_material_from_blender`** 5351, `GPU_material_prefetch` 5465, `GPU_material_moves_vertices` 5537, `GPU_materials_free_text` 5583, `GPU_materials_free` 5599 |
| Lâmpadas | `GPU_lamp_update` 5648, `GPU_lamp_update_colors` 5701, `gpu_lamp_from_blender` 5742, `GPU_lamp_from_blender` 6080, `GPU_lamp_free` 6231, `GPU_lamp_get_data` 7263 |
| Lâmpadas e sombras | `gpu_lamp_shadow_color_create` 5889, `gpu_lamp_create_shadow_buffer` 5914, `gpu_lamp_create_cascade` 5996 (CSM), `gpu_lamp_create_point_shadow_buffer` 6044, `GPU_lamp_shadow_set_size` 6289, `gpu_lamp_csm_auto_bias` 6368, `GPU_lamp_shadow_buffer_bind` 6430, `GPU_lamp_shadow_buffer_unbind` 6174, `GPU_lamp_shadow_color_begin` 6529, `GPU_lamp_shadow_static_ensure` 6613 (sombra estática), `GPU_lamp_shadow_static_matches` 6663 |
| Bind de lâmpadas, sondas e dano | `GPU_material_bind_shadow_lamps` 6754, `GPU_material_bind_probe` 6932, `GPU_material_bind_probe2` 6984, `GPU_material_bind_planar` 7089, `GPU_material_bind_damage` 7169, `GPU_material_bind_scene_lights` 6754 |

## `source/source/blender/gpu/intern/gpu_material_export.c` (332 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Exportação e OpenSubdiv | `GPU_shader_export` 78, `GPU_material_update_fvar_offset` 284 |

## `source/source/blender/gpu/intern/gpu_material_ies.c` (376 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| IES | `ies_parse` 182, `GPU_lamp_ies_slot` 320, `gpu_ies_atlas` 357 |

## `source/source/blender/gpu/intern/gpu_material_intern.h` (299 linhas)

Definições internas de `struct GPUMaterial` e `struct GPULamp` e o protótipo de `gpu_ies_atlas` (usado pelo bind de luzes da cena).

## `source/source/blender/gpu/shaders/gpu_shader_material.glsl` (8.256 linhas)

Funções GLSL chamadas pelos nós via `GPU_stack_link`/`GPU_link`. Nomes com o mesmo prefixo ficam juntos.

| Domínio | Funções (linha inicial) |
|---|---|
| Cor e Filmic | `rgb_to_hsv` 86, `srgb_to_linearrgb` 157, `game_filmic_curve` 193, `game_view_transform` 203, `game_view_untransform` 237 |
| Atributos, coordenadas e mapping | `vcol_attribute` 298, `uv_attribute` 303, `particle_info` 325, `mapping_point` 485, `texco_uv` 1325, `texco_object` 1349 |
| Math, mix e conversores | `math_add` 523 … `math_sqrt` 678, `vec_math_add` 691, `curves_rgb` 780, `mix_blend` 863 … `mix_linear` 1118, `hue_sat` 1156, `separate_rgb` 1171 |
| Texturas legadas (mtex) | `mtex_rgb_blend` 1393 … `mtex_value_blend` 1576, `mtex_cube_map` 1785, `mtex_bump_init_objspace` 2023, `mtex_nspace_tangent` 2289 |
| Lâmpada legada | `lamp_visibility_sun` 2312, `lamp_falloff_invlinear` 2340, `shade_diffuse_oren_nayar` 3246, `shade_phong_spec` 3422, `shade_toon_spec` 3500 |
| Mundo, estrelas e céu | `world_paper_view` 2492, `world_stars` 2506, `sky_atmosphere` 2748, `sky_aurora` 2871, `sky_moon` 2896, `do_sky_simple` 2966, `do_sky_atmospheric` 3053, `world_blend_paper_real` 3074 |
| Ambiente e sondas | `env_sky` 3617, `env_irradiance_dir` 3720, `env_brdf_approx` 3750, `env_cube_tex` 3772, `env_probe_sample` 3842, `env_apply` 4036, `probe_cube_tex` 4895 |
| Sombras | `test_shadow_simple` 4190, `test_shadow_pcf` 4279, `test_shadow_vsm` 4385, `shadow_pcf` 4425, `csm_reference_distance` 4530, `csm_debug_tint` 4684, `shadow_fade` 4704, `shadow_color_output` 4725, `shadow_color_tint` 4769, `csm_shadow_color_tint` 4774, `shade_shadow_tint` 4784, `shade_shadow_tint_csm` 4792, `shadow_point` 5259 |
| Névoa, exposição e saída | `shade_exposure_correct` 4930, `shade_mist_factor` 4960, `shade_alpha_opaque` 5001, `shade_gbuffer0` 5013 |
| Luz da cena (nós novos) | `scene_light_shadow` 5365, `scene_light_shadow_tint` 5425, `scene_light_ies` 5455, `scene_light_dir` 5468, `scene_light_visibility` 5508 |
| BSDFs | `node_bsdf_diffuse_ambient` 5523, `node_bsdf_diffuse_ambient_ssgi` 5543, `node_bsdf_diffuse` 5580, `node_bsdf_glossy` 5590, `node_bsdf_glass` 5741, `node_bsdf_toon` 5781, `node_bsdf_principled` 5876, `node_bsdf_translucent` 6099, `node_bsdf_hair` 6193, `node_bsdf_refraction` 6329 |
| Lightmap e light volume | `lightmap_sample` 5821, `lightmap_mark_ao` 5831, `lightvol_sample` 5860 |
| Emissão, mix e SSGI | `node_emission` 6360, `node_background` 6391, `node_mix_shader` 6398, `ssgi_blend_closures` 6409, `ssgi_approximate_closure` 6438, `node_fresnel` 6452, `node_layer_weight` 6463 |
| Entradas | `node_attribute` 6497, `node_uvmap` 6504, `node_geometry` 6509, `node_tex_coord` 6529, `node_light_path` 7540, `node_object_info` 7584 |
| Texturas procedurais e imagem | `node_tex_gradient` 6619, `node_tex_checker` 6628, `node_tex_brick` 6685, `node_tex_image` 6735, `node_tex_image_box` 6741, `node_tex_noise` 6996, `node_tex_musgrave` 7209, `node_tex_sky` 7353, `node_tex_voronoi` 7414, `node_tex_wave` 7511 |
| Vetor, volume e saída | `node_bump` 7597, `node_displacement_object` 7628, `node_vector_displacement_tangent` 7640, `node_volume_absorption` 7737, `node_output_material` 7778, `node_output_world` 7783 |
| Parallax e preview | `mtex_parallax` 7788, `parallax_uv_in` 7863, `material_preview_matcap` 7875 |
| Valores por objeto (user) | `user_get_A` 7908, `user_get` 7933, `user_set_material` 7979, `user_set_world` 8014 |
| Vértice e geometria (nós da engine) | `node_damage` 8026, `node_vertex_offset` 8064, `node_vertex_wind` 8094, `node_vertex_wave` 8106, `node_shell_layer` 8127, `node_fur_shells` 8142, `node_outline` 8162, `node_billboard` 8173, `node_strands_info` 8209, `node_explode` 8217, `node_planar_reflection` 8240 |
