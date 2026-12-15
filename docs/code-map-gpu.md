# Mapa de código — materiais e shaders da GPU

Guia de navegação para os arquivos de material e shader da GPU, que mais mudam junto com o visual da
engine (sombra, céu, Filmic, SSGI, nós de shader, sondas, lightmap). Não descreve arquitetura; é só um
índice para achar a função certa sem ler 7 mil linhas.

**Linhas conferidas em 2026-12-15 (`HEAD` `ef87170a`).** Os números envelhecem a cada edição: use-os como
ponto de partida e confirme com `grep -n "nome_da_funcao" arquivo`. `python tools/check_docs.py --fix`
corrige os números deste mapa.

Arquivos vizinhos:

- [`GPU_material.h`](../source/source/blender/gpu/GPU_material.h) (718 linhas): API pública. Enums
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

## `source/source/blender/gpu/intern/gpu_material.c` (7.555 linhas)

Structs `GPUMaterial`/`GPULamp` ficam em `gpu_material_intern.h`, compartilhado com os arquivos abaixo.

| Domínio | Funções (linha inicial) |
|---|---|
| Construção do material | `GPU_material_builtin` 178, `GPU_material_construct_begin` 239, `gpu_material_construct_end` 428 (compila e cria o pass), `GPU_material_free` 807, `gpu_material_add_node` 1721 |
| Instancing e skinning | `GPU_material_use_instancing` 844, `GPU_material_bind_instancing_attrib` 849, `GPU_material_use_skinning` 916, `GPU_material_bind_bone_matrices` 927 |
| Bind por desenho | `GPU_material_update_lamps` 964, `GPU_material_bind` 1085, `GPU_material_bind_uniforms` 1272 (uniforms por objeto), `GPU_material_unbind` 1412, `GPU_material_load_images` 1439, `GPU_material_set_foliage_reference_position` 1461 |
| SSGI | `GPU_material_ssgi_slot` 1496, `GPU_material_ssgi_disabled_reason` 1548, `GPU_material_ssgi_approximate` 1560, `gpu_ssgi_closure` 1638, `GPU_material_ssgi_outputs` 1695 |
| Passe de sombra (lado material) | `GPU_shadow_depth_pass_set` 1571, `GPU_material_shadow_color_link` 1592, `gpu_material_link_shadow_color` 1605 |
| Alpha e efeitos de geometria | `GPU_material_alpha_blend` 1713, `GPU_material_vertex_offset` 1727, `GPU_material_shells` 1737, `GPU_material_outline` 1758, `GPU_material_strands` 1766, `GPU_material_explode` 1777, `GPU_material_planar_reflection` 1793 |
| GLSL Script e erros de nó | `gpu_material_add_script` 1805, `GPU_material_has_error` 1872, `gpu_material_add_script_uniform` 1896, `GPU_material_script_uniform_set` 1909, `GPU_material_node_error` 1965 |
| Color management (Filmic) | `gpu_view_transform_contrast` 2254, `gpu_material_link_display_transform` 2271, `GPU_material_do_color_management` 2280 |
| Shading legado (Blender Internal) | `lamp_get_visibility` 2341, `ramp_diffuse_result` 2504, `shade_light_textures` 2651, `shade_one_light` 2788 (≈460 linhas), `material_lights` 3270, `do_material_tex` 3470 (≈790 linhas, texturas mtex), `GPU_shadeinput_set` 4318, `GPU_shaderesult_set` 4426 |
| Mundo, céu e névoa | `GPU_mist_update_values` 4353, `GPU_horizon_update_color` 4365, `GPU_update_exposure_range` 4387, `GPU_sky_texture_slot` 4396, `GPU_sky_texture_follow_sun` 4410, `do_world_tex` 4966, `gpu_material_old_world` 5116, `GPU_material_world` 5264, `GPU_material_world_prefetch` 5306, `GPU_material_world_env` 5331 |
| Entrada principal e cache | `GPU_blender_material` 4886, `GPU_material_matcap` 4923, **`GPU_material_from_blender`** 5457, `GPU_material_prefetch` 5575, `GPU_material_moves_vertices` 5647, `GPU_materials_free_text` 5693, `GPU_materials_free` 5709 |
| Lâmpadas | `GPU_lamp_update` 5760, `GPU_lamp_update_colors` 5813, `gpu_lamp_from_blender` 5854, `GPU_lamp_from_blender` 6192, `GPU_lamp_free` 6343, `GPU_lamp_get_data` 7375 |
| Lâmpadas e sombras | `gpu_lamp_shadow_color_create` 6001, `gpu_lamp_create_shadow_buffer` 6026, `gpu_lamp_create_cascade` 6108 (CSM), `gpu_lamp_create_point_shadow_buffer` 6156, `GPU_lamp_shadow_set_size` 6401, `gpu_lamp_csm_auto_bias` 6480, `GPU_lamp_shadow_buffer_bind` 6542, `GPU_lamp_shadow_buffer_unbind` 6286, `GPU_lamp_shadow_color_begin` 6641, `GPU_lamp_shadow_static_ensure` 6725 (sombra estática), `GPU_lamp_shadow_static_matches` 6775 |
| Bind de lâmpadas, sondas e dano | `GPU_material_bind_shadow_lamps` 6866, `GPU_material_bind_probe` 7044, `GPU_material_bind_probe2` 7096, `GPU_material_bind_planar` 7201, `GPU_material_bind_damage` 7281, `GPU_material_bind_scene_lights` 6866 |

## `source/source/blender/gpu/intern/gpu_material_export.c` (332 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Exportação e OpenSubdiv | `GPU_shader_export` 78, `GPU_material_update_fvar_offset` 284 |

## `source/source/blender/gpu/intern/gpu_material_ies.c` (376 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| IES | `ies_parse` 182, `GPU_lamp_ies_slot` 320, `gpu_ies_atlas` 357 |

## `source/source/blender/gpu/intern/gpu_material_intern.h` (301 linhas)

Definições internas de `struct GPUMaterial` e `struct GPULamp` e o protótipo de `gpu_ies_atlas` (usado pelo bind de luzes da cena).

## `source/source/blender/gpu/shaders/gpu_shader_material.glsl` (8.302 linhas)

Funções GLSL chamadas pelos nós via `GPU_stack_link`/`GPU_link`. Nomes com o mesmo prefixo ficam juntos.

| Domínio | Funções (linha inicial) |
|---|---|
| Cor e Filmic | `rgb_to_hsv` 86, `srgb_to_linearrgb` 157, `game_filmic_curve` 193, `game_view_transform` 203, `game_view_untransform` 237 |
| Atributos, coordenadas e mapping | `vcol_attribute` 298, `uv_attribute` 303, `particle_info` 325, `mapping_point` 485, `texco_uv` 1337, `texco_object` 1361 |
| Math, mix e conversores | `math_add` 523 … `math_sqrt` 678, `vec_math_add` 691, `curves_rgb` 780, `mix_blend` 863 … `mix_linear` 1118, `hue_sat` 1156, `separate_rgb` 1171 |
| Texturas legadas (mtex) | `mtex_rgb_blend` 1405 … `mtex_value_blend` 1588, `mtex_cube_map` 1797, `mtex_bump_init_objspace` 2035, `mtex_nspace_tangent` 2301 |
| Lâmpada legada | `lamp_visibility_sun` 2324, `lamp_falloff_invlinear` 2352, `shade_diffuse_oren_nayar` 3258, `shade_phong_spec` 3434, `shade_toon_spec` 3512 |
| Mundo, estrelas e céu | `world_paper_view` 2504, `world_stars` 2518, `sky_atmosphere` 2760, `sky_aurora` 2883, `sky_moon` 2908, `do_sky_simple` 2978, `do_sky_atmospheric` 3065, `world_blend_paper_real` 3086 |
| Ambiente e sondas | `env_sky` 3656, `env_irradiance_dir` 3759, `env_brdf_approx` 3789, `env_cube_tex` 3811, `env_probe_sample` 3881, `env_apply` 4075, `probe_cube_tex` 4934 |
| Sombras | `test_shadow_simple` 4229, `test_shadow_pcf` 4318, `test_shadow_vsm` 4424, `shadow_pcf` 4464, `csm_reference_distance` 4569, `csm_debug_tint` 4723, `shadow_fade` 4743, `shadow_color_output` 4764, `shadow_color_tint` 4808, `csm_shadow_color_tint` 4813, `shade_shadow_tint` 4823, `shade_shadow_tint_csm` 4831, `shadow_point` 5298 |
| Névoa, exposição e saída | `shade_exposure_correct` 4969, `shade_mist_factor` 4999, `shade_alpha_opaque` 5040, `shade_gbuffer0` 5052 |
| Luz da cena (nós novos) | `scene_light_shadow` 5404, `scene_light_shadow_tint` 5464, `scene_light_ies` 5494, `scene_light_dir` 5507, `scene_light_visibility` 5547 |
| BSDFs | `node_bsdf_diffuse_ambient` 5562, `node_bsdf_diffuse_ambient_ssgi` 5582, `node_bsdf_diffuse` 5619, `node_bsdf_glossy` 5629, `node_bsdf_glass` 5780, `node_bsdf_toon` 5820, `node_bsdf_principled` 5915, `node_bsdf_translucent` 6145, `node_bsdf_hair` 6239, `node_bsdf_refraction` 6375 |
| Lightmap e light volume | `lightmap_sample` 5860, `lightmap_mark_ao` 5870, `lightvol_sample` 5899 |
| Emissão, mix e SSGI | `node_emission` 6406, `node_background` 6437, `node_mix_shader` 6444, `ssgi_blend_closures` 6455, `ssgi_approximate_closure` 6484, `node_fresnel` 6498, `node_layer_weight` 6509 |
| Entradas | `node_attribute` 6543, `node_uvmap` 6550, `node_geometry` 6555, `node_tex_coord` 6575, `node_light_path` 7586, `node_object_info` 7630 |
| Texturas procedurais e imagem | `node_tex_gradient` 6665, `node_tex_checker` 6674, `node_tex_brick` 6731, `node_tex_image` 6781, `node_tex_image_box` 6787, `node_tex_noise` 7042, `node_tex_musgrave` 7255, `node_tex_sky` 7399, `node_tex_voronoi` 7460, `node_tex_wave` 7557 |
| Vetor, volume e saída | `node_bump` 7643, `node_displacement_object` 7674, `node_vector_displacement_tangent` 7686, `node_volume_absorption` 7783, `node_output_material` 7824, `node_output_world` 7829 |
| Parallax e preview | `mtex_parallax` 7834, `parallax_uv_in` 7909, `material_preview_matcap` 7921 |
| Valores por objeto (user) | `user_get_A` 7954, `user_get` 7979, `user_set_material` 8025, `user_set_world` 8060 |
| Vértice e geometria (nós da engine) | `node_damage` 8072, `node_vertex_offset` 8110, `node_vertex_wind` 8140, `node_vertex_wave` 8152, `node_shell_layer` 8173, `node_fur_shells` 8188, `node_outline` 8208, `node_billboard` 8219, `node_strands_info` 8255, `node_explode` 8263, `node_planar_reflection` 8286 |
