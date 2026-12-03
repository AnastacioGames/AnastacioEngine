# Mapa de código — materiais e shaders da GPU

Guia de navegação para os arquivos de material e shader da GPU, que mais mudam junto com o visual da
engine (sombra, céu, Filmic, SSGI, nós de shader, sondas, lightmap). Não descreve arquitetura; é só um
índice para achar a função certa sem ler 7 mil linhas.

**Linhas conferidas em 2026-12-03 (`HEAD` `dc1c41a7`).** Os números envelhecem a cada edição: use-os como
ponto de partida e confirme com `grep -n "nome_da_funcao" arquivo`. `python tools/check_docs.py --fix`
corrige os números deste mapa.

Arquivos vizinhos:

- [`GPU_material.h`](../source/source/blender/gpu/GPU_material.h) (687 linhas): API pública. Enums
  `GPUBuiltin` e `GPUDynamicType` (uniforms dinâmicos), `GPUShadeInput`/`GPUShadeResult`.
- [`gpu_codegen.c`](../source/source/blender/gpu/intern/gpu_codegen.c) (4.249 linhas): monta o GLSL final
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

## `source/source/blender/gpu/intern/gpu_material.c` (7.118 linhas)

Structs `GPUMaterial`/`GPULamp` ficam em `gpu_material_intern.h`, compartilhado com os arquivos abaixo.

| Domínio | Funções (linha inicial) |
|---|---|
| Construção do material | `GPU_material_builtin` 148, `GPU_material_construct_begin` 209, `gpu_material_construct_end` 356 (compila e cria o pass), `GPU_material_free` 720, `gpu_material_add_node` 1593 |
| Instancing e skinning | `GPU_material_use_instancing` 757, `GPU_material_bind_instancing_attrib` 762, `GPU_material_use_skinning` 829, `GPU_material_bind_bone_matrices` 840 |
| Bind por desenho | `GPU_material_update_lamps` 877, `GPU_material_bind` 968, `GPU_material_bind_uniforms` 1146 (uniforms por objeto), `GPU_material_unbind` 1286, `GPU_material_load_images` 1313, `GPU_material_set_foliage_reference_position` 1335 |
| SSGI | `GPU_material_ssgi_slot` 1368, `GPU_material_ssgi_disabled_reason` 1419, `GPU_material_ssgi_approximate` 1432, `gpu_ssgi_closure` 1510, `GPU_material_ssgi_outputs` 1567 |
| Passe de sombra (lado material) | `GPU_shadow_depth_pass_set` 1443, `GPU_material_shadow_color_link` 1464, `gpu_material_link_shadow_color` 1477 |
| Alpha e efeitos de geometria | `GPU_material_alpha_blend` 1585, `GPU_material_vertex_offset` 1599, `GPU_material_shells` 1609, `GPU_material_outline` 1630, `GPU_material_strands` 1638, `GPU_material_explode` 1649, `GPU_material_planar_reflection` 1665 |
| GLSL Script e erros de nó | `gpu_material_add_script` 1677, `GPU_material_has_error` 1744, `gpu_material_add_script_uniform` 1768, `GPU_material_script_uniform_set` 1781, `GPU_material_node_error` 1837 |
| Color management (Filmic) | `gpu_view_transform_contrast` 2104, `gpu_material_link_display_transform` 2121, `GPU_material_do_color_management` 2135 |
| Shading legado (Blender Internal) | `lamp_get_visibility` 2159, `ramp_diffuse_result` 2322, `shade_light_textures` 2469, `shade_one_light` 2588 (≈460 linhas), `material_lights` 3060, `do_material_tex` 3199 (≈790 linhas, texturas mtex), `GPU_shadeinput_set` 3997, `GPU_shaderesult_set` 4105 |
| Mundo, céu e névoa | `GPU_mist_update_values` 4032, `GPU_horizon_update_color` 4044, `GPU_update_exposure_range` 4066, `GPU_sky_texture_slot` 4075, `GPU_sky_texture_follow_sun` 4089, `do_world_tex` 4593, `gpu_material_old_world` 4739, `GPU_material_world` 4887, `GPU_material_world_prefetch` 4929, `GPU_material_world_env` 4954 |
| Entrada principal e cache | `GPU_blender_material` 4513, `GPU_material_matcap` 4550, **`GPU_material_from_blender`** 5059, `GPU_material_prefetch` 5168, `GPU_material_moves_vertices` 5241, `GPU_materials_free_text` 5265, `GPU_materials_free` 5281 |
| Lâmpadas | `GPU_lamp_update` 5330, `GPU_lamp_update_colors` 5383, `gpu_lamp_from_blender` 5424, `GPU_lamp_from_blender` 5773, `GPU_lamp_free` 5922, `GPU_lamp_get_data` 6938 |
| Lâmpadas e sombras | `gpu_lamp_shadow_color_create` 5571, `gpu_lamp_create_shadow_buffer` 5596, `gpu_lamp_create_cascade` 5678 (CSM), `gpu_lamp_create_point_shadow_buffer` 5726, `GPU_lamp_shadow_set_size` 5979, `gpu_lamp_csm_auto_bias` 6058, `GPU_lamp_shadow_buffer_bind` 6120, `GPU_lamp_shadow_buffer_unbind` 5865, `GPU_lamp_shadow_color_begin` 6219, `GPU_lamp_shadow_static_ensure` 6296 (sombra estática), `GPU_lamp_shadow_static_matches` 6346 |
| Bind de lâmpadas, sondas e dano | `GPU_material_bind_shadow_lamps` 6437, `GPU_material_bind_probe` 6610, `GPU_material_bind_probe2` 6661, `GPU_material_bind_planar` 6764, `GPU_material_bind_damage` 6844, `GPU_material_bind_scene_lights` 6437 |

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

## `source/source/blender/gpu/shaders/gpu_shader_material.glsl` (7.974 linhas)

Funções GLSL chamadas pelos nós via `GPU_stack_link`/`GPU_link`. Nomes com o mesmo prefixo ficam juntos.

| Domínio | Funções (linha inicial) |
|---|---|
| Cor e Filmic | `rgb_to_hsv` 85, `srgb_to_linearrgb` 156, `game_filmic_curve` 192, `game_view_transform` 202, `game_view_untransform` 236 |
| Atributos, coordenadas e mapping | `vcol_attribute` 297, `uv_attribute` 302, `particle_info` 324, `mapping_point` 484, `texco_uv` 1324, `texco_object` 1348 |
| Math, mix e conversores | `math_add` 522 … `math_sqrt` 677, `vec_math_add` 690, `curves_rgb` 779, `mix_blend` 862 … `mix_linear` 1117, `hue_sat` 1155, `separate_rgb` 1170 |
| Texturas legadas (mtex) | `mtex_rgb_blend` 1392 … `mtex_value_blend` 1575, `mtex_cube_map` 1784, `mtex_bump_init_objspace` 1890, `mtex_nspace_tangent` 2156 |
| Lâmpada legada | `lamp_visibility_sun` 2179, `lamp_falloff_invlinear` 2207, `shade_diffuse_oren_nayar` 3089, `shade_phong_spec` 3265, `shade_toon_spec` 3343 |
| Mundo, estrelas e céu | `world_paper_view` 2359, `world_stars` 2373, `sky_atmosphere` 2609, `sky_aurora` 2731, `sky_moon` 2755, `do_sky_simple` 2824, `do_sky_atmospheric` 2883, `world_blend_paper_real` 2917 |
| Ambiente e sondas | `env_sky` 3455, `env_irradiance_dir` 3518, `env_brdf_approx` 3548, `env_cube_tex` 3570, `env_probe_sample` 3621, `env_apply` 3768, `probe_cube_tex` 4621 |
| Sombras | `test_shadow_simple` 3916, `test_shadow_pcf` 4005, `test_shadow_vsm` 4111, `shadow_pcf` 4151, `csm_reference_distance` 4256, `csm_debug_tint` 4410, `shadow_fade` 4430, `shadow_color_output` 4451, `shadow_color_tint` 4495, `csm_shadow_color_tint` 4500, `shade_shadow_tint` 4510, `shade_shadow_tint_csm` 4518, `shadow_point` 4983 |
| Névoa, exposição e saída | `shade_exposure_correct` 4656, `shade_mist_factor` 4686, `shade_alpha_opaque` 4727, `shade_gbuffer0` 4739 |
| Luz da cena (nós novos) | `scene_light_shadow` 5089, `scene_light_shadow_tint` 5149, `scene_light_ies` 5176, `scene_light_dir` 5188, `scene_light_visibility` 5226 |
| BSDFs | `node_bsdf_diffuse_ambient` 5241, `node_bsdf_diffuse_ambient_ssgi` 5261, `node_bsdf_diffuse` 5298, `node_bsdf_glossy` 5308, `node_bsdf_glass` 5459, `node_bsdf_toon` 5499, `node_bsdf_principled` 5594, `node_bsdf_translucent` 5817, `node_bsdf_hair` 5911, `node_bsdf_refraction` 6047 |
| Lightmap e light volume | `lightmap_sample` 5539, `lightmap_mark_ao` 5549, `lightvol_sample` 5578 |
| Emissão, mix e SSGI | `node_emission` 6078, `node_background` 6109, `node_mix_shader` 6116, `ssgi_blend_closures` 6127, `ssgi_approximate_closure` 6156, `node_fresnel` 6170, `node_layer_weight` 6181 |
| Entradas | `node_attribute` 6215, `node_uvmap` 6222, `node_geometry` 6227, `node_tex_coord` 6247, `node_light_path` 7258, `node_object_info` 7302 |
| Texturas procedurais e imagem | `node_tex_gradient` 6337, `node_tex_checker` 6346, `node_tex_brick` 6403, `node_tex_image` 6453, `node_tex_image_box` 6459, `node_tex_noise` 6714, `node_tex_musgrave` 6927, `node_tex_sky` 7071, `node_tex_voronoi` 7132, `node_tex_wave` 7229 |
| Vetor, volume e saída | `node_bump` 7315, `node_displacement_object` 7346, `node_vector_displacement_tangent` 7358, `node_volume_absorption` 7455, `node_output_material` 7496, `node_output_world` 7501 |
| Parallax e preview | `mtex_parallax` 7506, `parallax_uv_in` 7581, `material_preview_matcap` 7593 |
| Valores por objeto (user) | `user_get_A` 7626, `user_get` 7651, `user_set_material` 7697, `user_set_world` 7732 |
| Vértice e geometria (nós da engine) | `node_damage` 7744, `node_vertex_offset` 7782, `node_vertex_wind` 7812, `node_vertex_wave` 7824, `node_shell_layer` 7845, `node_fur_shells` 7860, `node_outline` 7880, `node_billboard` 7891, `node_strands_info` 7927, `node_explode` 7935, `node_planar_reflection` 7958 |
