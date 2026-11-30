# Mapa de código — materiais e shaders da GPU

Guia de navegação para os arquivos de material e shader da GPU, que mais mudam junto com o visual da
engine (sombra, céu, Filmic, SSGI, nós de shader, sondas, lightmap). Não descreve arquitetura; é só um
índice para achar a função certa sem ler 7 mil linhas.

**Linhas conferidas em 2026-11-29 (`HEAD` `cdfd479e`).** Os números envelhecem a cada edição: use-os como
ponto de partida e confirme com `grep -n "nome_da_funcao" arquivo`. `python tools/check_docs.py --fix`
corrige os números deste mapa.

Arquivos vizinhos:

- [`GPU_material.h`](../source/source/blender/gpu/GPU_material.h) (678 linhas): API pública. Enums
  `GPUBuiltin` e `GPUDynamicType` (uniforms dinâmicos), `GPUShadeInput`/`GPUShadeResult`.
- [`gpu_codegen.c`](../source/source/blender/gpu/intern/gpu_codegen.c) (4.053 linhas): monta o GLSL final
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

## `source/source/blender/gpu/intern/gpu_material.c` (7.040 linhas)

Structs `GPUMaterial`/`GPULamp` ficam em `gpu_material_intern.h`, compartilhado com os arquivos abaixo.

| Domínio | Funções (linha inicial) |
|---|---|
| Construção do material | `GPU_material_builtin` 148, `GPU_material_construct_begin` 209, `gpu_material_construct_end` 313 (compila e cria o pass), `GPU_material_free` 667, `gpu_material_add_node` 1516 |
| Instancing e skinning | `GPU_material_use_instancing` 704, `GPU_material_bind_instancing_attrib` 709, `GPU_material_use_skinning` 776, `GPU_material_bind_bone_matrices` 787 |
| Bind por desenho | `GPU_material_update_lamps` 824, `GPU_material_bind` 913, `GPU_material_bind_uniforms` 1084 (uniforms por objeto), `GPU_material_unbind` 1224, `GPU_material_load_images` 1251, `GPU_material_set_foliage_reference_position` 1258 |
| SSGI | `GPU_material_ssgi_slot` 1291, `GPU_material_ssgi_disabled_reason` 1342, `GPU_material_ssgi_approximate` 1355, `gpu_ssgi_closure` 1433, `GPU_material_ssgi_outputs` 1490 |
| Passe de sombra (lado material) | `GPU_shadow_depth_pass_set` 1366, `GPU_material_shadow_color_link` 1387, `gpu_material_link_shadow_color` 1400 |
| Alpha e efeitos de geometria | `GPU_material_alpha_blend` 1508, `GPU_material_vertex_offset` 1522, `GPU_material_shells` 1532, `GPU_material_outline` 1553, `GPU_material_strands` 1561, `GPU_material_explode` 1572, `GPU_material_planar_reflection` 1588 |
| GLSL Script e erros de nó | `gpu_material_add_script` 1600, `GPU_material_has_error` 1667, `gpu_material_add_script_uniform` 1691, `GPU_material_script_uniform_set` 1704, `GPU_material_node_error` 1760 |
| Color management (Filmic) | `gpu_view_transform_contrast` 2027, `gpu_material_link_display_transform` 2044, `GPU_material_do_color_management` 2058 |
| Shading legado (Blender Internal) | `lamp_get_visibility` 2082, `ramp_diffuse_result` 2245, `shade_light_textures` 2392, `shade_one_light` 2511 (≈460 linhas), `material_lights` 2983, `do_material_tex` 3122 (≈790 linhas, texturas mtex), `GPU_shadeinput_set` 3920, `GPU_shaderesult_set` 4028 |
| Mundo, céu e névoa | `GPU_mist_update_values` 3955, `GPU_horizon_update_color` 3967, `GPU_update_exposure_range` 3989, `GPU_sky_texture_slot` 3998, `GPU_sky_texture_follow_sun` 4012, `do_world_tex` 4516, `gpu_material_old_world` 4662, `GPU_material_world` 4810, `GPU_material_world_prefetch` 4852, `GPU_material_world_env` 4877 |
| Entrada principal e cache | `GPU_blender_material` 4436, `GPU_material_matcap` 4473, **`GPU_material_from_blender`** 4982, `GPU_material_prefetch` 5090, `GPU_material_moves_vertices` 5163, `GPU_materials_free_text` 5187, `GPU_materials_free` 5203 |
| Lâmpadas | `GPU_lamp_update` 5252, `GPU_lamp_update_colors` 5305, `gpu_lamp_from_blender` 5346, `GPU_lamp_from_blender` 5695, `GPU_lamp_free` 5844, `GPU_lamp_get_data` 6860 |
| Lâmpadas e sombras | `gpu_lamp_shadow_color_create` 5493, `gpu_lamp_create_shadow_buffer` 5518, `gpu_lamp_create_cascade` 5600 (CSM), `gpu_lamp_create_point_shadow_buffer` 5648, `GPU_lamp_shadow_set_size` 5901, `gpu_lamp_csm_auto_bias` 5980, `GPU_lamp_shadow_buffer_bind` 6042, `GPU_lamp_shadow_buffer_unbind` 5787, `GPU_lamp_shadow_color_begin` 6141, `GPU_lamp_shadow_static_ensure` 6218 (sombra estática), `GPU_lamp_shadow_static_matches` 6268 |
| Bind de lâmpadas, sondas e dano | `GPU_material_bind_shadow_lamps` 6359, `GPU_material_bind_probe` 6532, `GPU_material_bind_probe2` 6583, `GPU_material_bind_planar` 6686, `GPU_material_bind_damage` 6766, `GPU_material_bind_scene_lights` 6359 |

## `source/source/blender/gpu/intern/gpu_material_export.c` (330 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Exportação e OpenSubdiv | `GPU_shader_export` 78, `GPU_material_update_fvar_offset` 282 |

## `source/source/blender/gpu/intern/gpu_material_ies.c` (376 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| IES | `ies_parse` 182, `GPU_lamp_ies_slot` 320, `gpu_ies_atlas` 357 |

## `source/source/blender/gpu/intern/gpu_material_intern.h` (295 linhas)

Definições internas de `struct GPUMaterial` e `struct GPULamp` e o protótipo de `gpu_ies_atlas` (usado pelo bind de luzes da cena).

## `source/source/blender/gpu/shaders/gpu_shader_material.glsl` (7.930 linhas)

Funções GLSL chamadas pelos nós via `GPU_stack_link`/`GPU_link`. Nomes com o mesmo prefixo ficam juntos.

| Domínio | Funções (linha inicial) |
|---|---|
| Cor e Filmic | `rgb_to_hsv` 85, `srgb_to_linearrgb` 156, `game_filmic_curve` 192, `game_view_transform` 202, `game_view_untransform` 236 |
| Atributos, coordenadas e mapping | `vcol_attribute` 295, `uv_attribute` 300, `particle_info` 322, `mapping_point` 482, `texco_uv` 1322, `texco_object` 1346 |
| Math, mix e conversores | `math_add` 520 … `math_sqrt` 675, `vec_math_add` 688, `curves_rgb` 777, `mix_blend` 860 … `mix_linear` 1115, `hue_sat` 1153, `separate_rgb` 1168 |
| Texturas legadas (mtex) | `mtex_rgb_blend` 1390 … `mtex_value_blend` 1573, `mtex_cube_map` 1782, `mtex_bump_init_objspace` 1888, `mtex_nspace_tangent` 2154 |
| Lâmpada legada | `lamp_visibility_sun` 2177, `lamp_falloff_invlinear` 2205, `shade_diffuse_oren_nayar` 3087, `shade_phong_spec` 3263, `shade_toon_spec` 3335 |
| Mundo, estrelas e céu | `world_paper_view` 2357, `world_stars` 2371, `sky_atmosphere` 2607, `sky_aurora` 2729, `sky_moon` 2753, `do_sky_simple` 2822, `do_sky_atmospheric` 2881, `world_blend_paper_real` 2915 |
| Ambiente e sondas | `env_sky` 3447, `env_irradiance_dir` 3480, `env_brdf_approx` 3510, `env_cube_tex` 3532, `env_probe_sample` 3583, `env_apply` 3730, `probe_cube_tex` 4583 |
| Sombras | `test_shadow_simple` 3878, `test_shadow_pcf` 3967, `test_shadow_vsm` 4073, `shadow_pcf` 4113, `csm_reference_distance` 4218, `csm_debug_tint` 4372, `shadow_fade` 4392, `shadow_color_output` 4413, `shadow_color_tint` 4457, `csm_shadow_color_tint` 4462, `shade_shadow_tint` 4472, `shade_shadow_tint_csm` 4480, `shadow_point` 4945 |
| Névoa, exposição e saída | `shade_exposure_correct` 4618, `shade_mist_factor` 4648, `shade_alpha_opaque` 4689, `shade_gbuffer0` 4701 |
| Luz da cena (nós novos) | `scene_light_shadow` 5051, `scene_light_shadow_tint` 5111, `scene_light_ies` 5138, `scene_light_dir` 5150, `scene_light_visibility` 5188 |
| BSDFs | `node_bsdf_diffuse_ambient` 5203, `node_bsdf_diffuse_ambient_ssgi` 5223, `node_bsdf_diffuse` 5260, `node_bsdf_glossy` 5270, `node_bsdf_glass` 5421, `node_bsdf_toon` 5461, `node_bsdf_principled` 5556, `node_bsdf_translucent` 5779, `node_bsdf_hair` 5873, `node_bsdf_refraction` 6009 |
| Lightmap e light volume | `lightmap_sample` 5501, `lightmap_mark_ao` 5511, `lightvol_sample` 5540 |
| Emissão, mix e SSGI | `node_emission` 6040, `node_background` 6071, `node_mix_shader` 6078, `ssgi_blend_closures` 6089, `ssgi_approximate_closure` 6118, `node_fresnel` 6132, `node_layer_weight` 6143 |
| Entradas | `node_attribute` 6177, `node_uvmap` 6184, `node_geometry` 6189, `node_tex_coord` 6209, `node_light_path` 7220, `node_object_info` 7264 |
| Texturas procedurais e imagem | `node_tex_gradient` 6299, `node_tex_checker` 6308, `node_tex_brick` 6365, `node_tex_image` 6415, `node_tex_image_box` 6421, `node_tex_noise` 6676, `node_tex_musgrave` 6889, `node_tex_sky` 7033, `node_tex_voronoi` 7094, `node_tex_wave` 7191 |
| Vetor, volume e saída | `node_bump` 7277, `node_displacement_object` 7308, `node_vector_displacement_tangent` 7320, `node_volume_absorption` 7417, `node_output_material` 7458, `node_output_world` 7463 |
| Parallax e preview | `mtex_parallax` 7468, `parallax_uv_in` 7543, `material_preview_matcap` 7555 |
| Valores por objeto (user) | `user_get_A` 7588, `user_get` 7613, `user_set_material` 7659, `user_set_world` 7694 |
| Vértice e geometria (nós da engine) | `node_damage` 7706, `node_vertex_offset` 7744, `node_vertex_wind` 7774, `node_vertex_wave` 7786, `node_shell_layer` 7801, `node_fur_shells` 7816, `node_outline` 7836, `node_billboard` 7847, `node_strands_info` 7883, `node_explode` 7891, `node_planar_reflection` 7914 |
