# Mapa de código — materiais e shaders da GPU

Guia de navegação para os arquivos de material e shader da GPU, que mais mudam junto com o visual da
engine (sombra, céu, Filmic, SSGI, nós de shader, sondas, lightmap). Não descreve arquitetura; é só um
índice para achar a função certa sem ler 7 mil linhas.

**Linhas conferidas em 2026-12-10 (`HEAD` `e8502170`).** Os números envelhecem a cada edição: use-os como
ponto de partida e confirme com `grep -n "nome_da_funcao" arquivo`. `python tools/check_docs.py --fix`
corrige os números deste mapa.

Arquivos vizinhos:

- [`GPU_material.h`](../source/source/blender/gpu/GPU_material.h) (715 linhas): API pública. Enums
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

## `source/source/blender/gpu/intern/gpu_material.c` (7.466 linhas)

Structs `GPUMaterial`/`GPULamp` ficam em `gpu_material_intern.h`, compartilhado com os arquivos abaixo.

| Domínio | Funções (linha inicial) |
|---|---|
| Construção do material | `GPU_material_builtin` 177, `GPU_material_construct_begin` 238, `gpu_material_construct_end` 416 (compila e cria o pass), `GPU_material_free` 795, `gpu_material_add_node` 1709 |
| Instancing e skinning | `GPU_material_use_instancing` 832, `GPU_material_bind_instancing_attrib` 837, `GPU_material_use_skinning` 904, `GPU_material_bind_bone_matrices` 915 |
| Bind por desenho | `GPU_material_update_lamps` 952, `GPU_material_bind` 1073, `GPU_material_bind_uniforms` 1260 (uniforms por objeto), `GPU_material_unbind` 1400, `GPU_material_load_images` 1427, `GPU_material_set_foliage_reference_position` 1449 |
| SSGI | `GPU_material_ssgi_slot` 1484, `GPU_material_ssgi_disabled_reason` 1536, `GPU_material_ssgi_approximate` 1548, `gpu_ssgi_closure` 1626, `GPU_material_ssgi_outputs` 1683 |
| Passe de sombra (lado material) | `GPU_shadow_depth_pass_set` 1559, `GPU_material_shadow_color_link` 1580, `gpu_material_link_shadow_color` 1593 |
| Alpha e efeitos de geometria | `GPU_material_alpha_blend` 1701, `GPU_material_vertex_offset` 1715, `GPU_material_shells` 1725, `GPU_material_outline` 1746, `GPU_material_strands` 1754, `GPU_material_explode` 1765, `GPU_material_planar_reflection` 1781 |
| GLSL Script e erros de nó | `gpu_material_add_script` 1793, `GPU_material_has_error` 1860, `gpu_material_add_script_uniform` 1884, `GPU_material_script_uniform_set` 1897, `GPU_material_node_error` 1953 |
| Color management (Filmic) | `gpu_view_transform_contrast` 2217, `gpu_material_link_display_transform` 2234, `GPU_material_do_color_management` 2243 |
| Shading legado (Blender Internal) | `lamp_get_visibility` 2304, `ramp_diffuse_result` 2467, `shade_light_textures` 2614, `shade_one_light` 2733 (≈460 linhas), `material_lights` 3222, `do_material_tex` 3418 (≈790 linhas, texturas mtex), `GPU_shadeinput_set` 4266, `GPU_shaderesult_set` 4374 |
| Mundo, céu e névoa | `GPU_mist_update_values` 4301, `GPU_horizon_update_color` 4313, `GPU_update_exposure_range` 4335, `GPU_sky_texture_slot` 4344, `GPU_sky_texture_follow_sun` 4358, `do_world_tex` 4899, `gpu_material_old_world` 5045, `GPU_material_world` 5193, `GPU_material_world_prefetch` 5235, `GPU_material_world_env` 5260 |
| Entrada principal e cache | `GPU_blender_material` 4819, `GPU_material_matcap` 4856, **`GPU_material_from_blender`** 5374, `GPU_material_prefetch` 5488, `GPU_material_moves_vertices` 5560, `GPU_materials_free_text` 5606, `GPU_materials_free` 5622 |
| Lâmpadas | `GPU_lamp_update` 5671, `GPU_lamp_update_colors` 5724, `gpu_lamp_from_blender` 5765, `GPU_lamp_from_blender` 6103, `GPU_lamp_free` 6254, `GPU_lamp_get_data` 7286 |
| Lâmpadas e sombras | `gpu_lamp_shadow_color_create` 5912, `gpu_lamp_create_shadow_buffer` 5937, `gpu_lamp_create_cascade` 6019 (CSM), `gpu_lamp_create_point_shadow_buffer` 6067, `GPU_lamp_shadow_set_size` 6312, `gpu_lamp_csm_auto_bias` 6391, `GPU_lamp_shadow_buffer_bind` 6453, `GPU_lamp_shadow_buffer_unbind` 6197, `GPU_lamp_shadow_color_begin` 6552, `GPU_lamp_shadow_static_ensure` 6636 (sombra estática), `GPU_lamp_shadow_static_matches` 6686 |
| Bind de lâmpadas, sondas e dano | `GPU_material_bind_shadow_lamps` 6777, `GPU_material_bind_probe` 6955, `GPU_material_bind_probe2` 7007, `GPU_material_bind_planar` 7112, `GPU_material_bind_damage` 7192, `GPU_material_bind_scene_lights` 6777 |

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

## `source/source/blender/gpu/shaders/gpu_shader_material.glsl` (8.274 linhas)

Funções GLSL chamadas pelos nós via `GPU_stack_link`/`GPU_link`. Nomes com o mesmo prefixo ficam juntos.

| Domínio | Funções (linha inicial) |
|---|---|
| Cor e Filmic | `rgb_to_hsv` 86, `srgb_to_linearrgb` 157, `game_filmic_curve` 193, `game_view_transform` 203, `game_view_untransform` 237 |
| Atributos, coordenadas e mapping | `vcol_attribute` 298, `uv_attribute` 303, `particle_info` 325, `mapping_point` 485, `texco_uv` 1325, `texco_object` 1349 |
| Math, mix e conversores | `math_add` 523 … `math_sqrt` 678, `vec_math_add` 691, `curves_rgb` 780, `mix_blend` 863 … `mix_linear` 1118, `hue_sat` 1156, `separate_rgb` 1171 |
| Texturas legadas (mtex) | `mtex_rgb_blend` 1393 … `mtex_value_blend` 1576, `mtex_cube_map` 1785, `mtex_bump_init_objspace` 2023, `mtex_nspace_tangent` 2289 |
| Lâmpada legada | `lamp_visibility_sun` 2312, `lamp_falloff_invlinear` 2340, `shade_diffuse_oren_nayar` 3246, `shade_phong_spec` 3422, `shade_toon_spec` 3500 |
| Mundo, estrelas e céu | `world_paper_view` 2492, `world_stars` 2506, `sky_atmosphere` 2748, `sky_aurora` 2871, `sky_moon` 2896, `do_sky_simple` 2966, `do_sky_atmospheric` 3053, `world_blend_paper_real` 3074 |
| Ambiente e sondas | `env_sky` 3630, `env_irradiance_dir` 3733, `env_brdf_approx` 3763, `env_cube_tex` 3785, `env_probe_sample` 3855, `env_apply` 4049, `probe_cube_tex` 4908 |
| Sombras | `test_shadow_simple` 4203, `test_shadow_pcf` 4292, `test_shadow_vsm` 4398, `shadow_pcf` 4438, `csm_reference_distance` 4543, `csm_debug_tint` 4697, `shadow_fade` 4717, `shadow_color_output` 4738, `shadow_color_tint` 4782, `csm_shadow_color_tint` 4787, `shade_shadow_tint` 4797, `shade_shadow_tint_csm` 4805, `shadow_point` 5272 |
| Névoa, exposição e saída | `shade_exposure_correct` 4943, `shade_mist_factor` 4973, `shade_alpha_opaque` 5014, `shade_gbuffer0` 5026 |
| Luz da cena (nós novos) | `scene_light_shadow` 5378, `scene_light_shadow_tint` 5438, `scene_light_ies` 5468, `scene_light_dir` 5481, `scene_light_visibility` 5521 |
| BSDFs | `node_bsdf_diffuse_ambient` 5536, `node_bsdf_diffuse_ambient_ssgi` 5556, `node_bsdf_diffuse` 5593, `node_bsdf_glossy` 5603, `node_bsdf_glass` 5754, `node_bsdf_toon` 5794, `node_bsdf_principled` 5889, `node_bsdf_translucent` 6117, `node_bsdf_hair` 6211, `node_bsdf_refraction` 6347 |
| Lightmap e light volume | `lightmap_sample` 5834, `lightmap_mark_ao` 5844, `lightvol_sample` 5873 |
| Emissão, mix e SSGI | `node_emission` 6378, `node_background` 6409, `node_mix_shader` 6416, `ssgi_blend_closures` 6427, `ssgi_approximate_closure` 6456, `node_fresnel` 6470, `node_layer_weight` 6481 |
| Entradas | `node_attribute` 6515, `node_uvmap` 6522, `node_geometry` 6527, `node_tex_coord` 6547, `node_light_path` 7558, `node_object_info` 7602 |
| Texturas procedurais e imagem | `node_tex_gradient` 6637, `node_tex_checker` 6646, `node_tex_brick` 6703, `node_tex_image` 6753, `node_tex_image_box` 6759, `node_tex_noise` 7014, `node_tex_musgrave` 7227, `node_tex_sky` 7371, `node_tex_voronoi` 7432, `node_tex_wave` 7529 |
| Vetor, volume e saída | `node_bump` 7615, `node_displacement_object` 7646, `node_vector_displacement_tangent` 7658, `node_volume_absorption` 7755, `node_output_material` 7796, `node_output_world` 7801 |
| Parallax e preview | `mtex_parallax` 7806, `parallax_uv_in` 7881, `material_preview_matcap` 7893 |
| Valores por objeto (user) | `user_get_A` 7926, `user_get` 7951, `user_set_material` 7997, `user_set_world` 8032 |
| Vértice e geometria (nós da engine) | `node_damage` 8044, `node_vertex_offset` 8082, `node_vertex_wind` 8112, `node_vertex_wave` 8124, `node_shell_layer` 8145, `node_fur_shells` 8160, `node_outline` 8180, `node_billboard` 8191, `node_strands_info` 8227, `node_explode` 8235, `node_planar_reflection` 8258 |
