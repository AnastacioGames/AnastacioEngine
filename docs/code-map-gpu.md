# Mapa de código — materiais e shaders da GPU

Guia de navegação para os arquivos de material e shader da GPU, que mais mudam junto com o visual da
engine (sombra, céu, Filmic, SSGI, nós de shader, sondas, lightmap). Não descreve arquitetura; é só um
índice para achar a função certa sem ler 7 mil linhas.

**Linhas conferidas em 2026-12-11 (`HEAD` `e33f2819`).** Os números envelhecem a cada edição: use-os como
ponto de partida e confirme com `grep -n "nome_da_funcao" arquivo`. `python tools/check_docs.py --fix`
corrige os números deste mapa.

Arquivos vizinhos:

- [`GPU_material.h`](../source/source/blender/gpu/GPU_material.h) (716 linhas): API pública. Enums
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

## `source/source/blender/gpu/intern/gpu_material.c` (7.493 linhas)

Structs `GPUMaterial`/`GPULamp` ficam em `gpu_material_intern.h`, compartilhado com os arquivos abaixo.

| Domínio | Funções (linha inicial) |
|---|---|
| Construção do material | `GPU_material_builtin` 177, `GPU_material_construct_begin` 238, `gpu_material_construct_end` 422 (compila e cria o pass), `GPU_material_free` 801, `gpu_material_add_node` 1715 |
| Instancing e skinning | `GPU_material_use_instancing` 838, `GPU_material_bind_instancing_attrib` 843, `GPU_material_use_skinning` 910, `GPU_material_bind_bone_matrices` 921 |
| Bind por desenho | `GPU_material_update_lamps` 958, `GPU_material_bind` 1079, `GPU_material_bind_uniforms` 1266 (uniforms por objeto), `GPU_material_unbind` 1406, `GPU_material_load_images` 1433, `GPU_material_set_foliage_reference_position` 1455 |
| SSGI | `GPU_material_ssgi_slot` 1490, `GPU_material_ssgi_disabled_reason` 1542, `GPU_material_ssgi_approximate` 1554, `gpu_ssgi_closure` 1632, `GPU_material_ssgi_outputs` 1689 |
| Passe de sombra (lado material) | `GPU_shadow_depth_pass_set` 1565, `GPU_material_shadow_color_link` 1586, `gpu_material_link_shadow_color` 1599 |
| Alpha e efeitos de geometria | `GPU_material_alpha_blend` 1707, `GPU_material_vertex_offset` 1721, `GPU_material_shells` 1731, `GPU_material_outline` 1752, `GPU_material_strands` 1760, `GPU_material_explode` 1771, `GPU_material_planar_reflection` 1787 |
| GLSL Script e erros de nó | `gpu_material_add_script` 1799, `GPU_material_has_error` 1866, `gpu_material_add_script_uniform` 1890, `GPU_material_script_uniform_set` 1903, `GPU_material_node_error` 1959 |
| Color management (Filmic) | `gpu_view_transform_contrast` 2223, `gpu_material_link_display_transform` 2240, `GPU_material_do_color_management` 2249 |
| Shading legado (Blender Internal) | `lamp_get_visibility` 2310, `ramp_diffuse_result` 2473, `shade_light_textures` 2620, `shade_one_light` 2757 (≈460 linhas), `material_lights` 3239, `do_material_tex` 3435 (≈790 linhas, texturas mtex), `GPU_shadeinput_set` 4283, `GPU_shaderesult_set` 4391 |
| Mundo, céu e névoa | `GPU_mist_update_values` 4318, `GPU_horizon_update_color` 4330, `GPU_update_exposure_range` 4352, `GPU_sky_texture_slot` 4361, `GPU_sky_texture_follow_sun` 4375, `do_world_tex` 4926, `gpu_material_old_world` 5072, `GPU_material_world` 5220, `GPU_material_world_prefetch` 5262, `GPU_material_world_env` 5287 |
| Entrada principal e cache | `GPU_blender_material` 4846, `GPU_material_matcap` 4883, **`GPU_material_from_blender`** 5401, `GPU_material_prefetch` 5515, `GPU_material_moves_vertices` 5587, `GPU_materials_free_text` 5633, `GPU_materials_free` 5649 |
| Lâmpadas | `GPU_lamp_update` 5698, `GPU_lamp_update_colors` 5751, `gpu_lamp_from_blender` 5792, `GPU_lamp_from_blender` 6130, `GPU_lamp_free` 6281, `GPU_lamp_get_data` 7313 |
| Lâmpadas e sombras | `gpu_lamp_shadow_color_create` 5939, `gpu_lamp_create_shadow_buffer` 5964, `gpu_lamp_create_cascade` 6046 (CSM), `gpu_lamp_create_point_shadow_buffer` 6094, `GPU_lamp_shadow_set_size` 6339, `gpu_lamp_csm_auto_bias` 6418, `GPU_lamp_shadow_buffer_bind` 6480, `GPU_lamp_shadow_buffer_unbind` 6224, `GPU_lamp_shadow_color_begin` 6579, `GPU_lamp_shadow_static_ensure` 6663 (sombra estática), `GPU_lamp_shadow_static_matches` 6713 |
| Bind de lâmpadas, sondas e dano | `GPU_material_bind_shadow_lamps` 6804, `GPU_material_bind_probe` 6982, `GPU_material_bind_probe2` 7034, `GPU_material_bind_planar` 7139, `GPU_material_bind_damage` 7219, `GPU_material_bind_scene_lights` 6804 |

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

## `source/source/blender/gpu/shaders/gpu_shader_material.glsl` (8.290 linhas)

Funções GLSL chamadas pelos nós via `GPU_stack_link`/`GPU_link`. Nomes com o mesmo prefixo ficam juntos.

| Domínio | Funções (linha inicial) |
|---|---|
| Cor e Filmic | `rgb_to_hsv` 86, `srgb_to_linearrgb` 157, `game_filmic_curve` 193, `game_view_transform` 203, `game_view_untransform` 237 |
| Atributos, coordenadas e mapping | `vcol_attribute` 298, `uv_attribute` 303, `particle_info` 325, `mapping_point` 485, `texco_uv` 1325, `texco_object` 1349 |
| Math, mix e conversores | `math_add` 523 … `math_sqrt` 678, `vec_math_add` 691, `curves_rgb` 780, `mix_blend` 863 … `mix_linear` 1118, `hue_sat` 1156, `separate_rgb` 1171 |
| Texturas legadas (mtex) | `mtex_rgb_blend` 1393 … `mtex_value_blend` 1576, `mtex_cube_map` 1785, `mtex_bump_init_objspace` 2023, `mtex_nspace_tangent` 2289 |
| Lâmpada legada | `lamp_visibility_sun` 2312, `lamp_falloff_invlinear` 2340, `shade_diffuse_oren_nayar` 3246, `shade_phong_spec` 3422, `shade_toon_spec` 3500 |
| Mundo, estrelas e céu | `world_paper_view` 2492, `world_stars` 2506, `sky_atmosphere` 2748, `sky_aurora` 2871, `sky_moon` 2896, `do_sky_simple` 2966, `do_sky_atmospheric` 3053, `world_blend_paper_real` 3074 |
| Ambiente e sondas | `env_sky` 3644, `env_irradiance_dir` 3747, `env_brdf_approx` 3777, `env_cube_tex` 3799, `env_probe_sample` 3869, `env_apply` 4063, `probe_cube_tex` 4922 |
| Sombras | `test_shadow_simple` 4217, `test_shadow_pcf` 4306, `test_shadow_vsm` 4412, `shadow_pcf` 4452, `csm_reference_distance` 4557, `csm_debug_tint` 4711, `shadow_fade` 4731, `shadow_color_output` 4752, `shadow_color_tint` 4796, `csm_shadow_color_tint` 4801, `shade_shadow_tint` 4811, `shade_shadow_tint_csm` 4819, `shadow_point` 5286 |
| Névoa, exposição e saída | `shade_exposure_correct` 4957, `shade_mist_factor` 4987, `shade_alpha_opaque` 5028, `shade_gbuffer0` 5040 |
| Luz da cena (nós novos) | `scene_light_shadow` 5392, `scene_light_shadow_tint` 5452, `scene_light_ies` 5482, `scene_light_dir` 5495, `scene_light_visibility` 5535 |
| BSDFs | `node_bsdf_diffuse_ambient` 5550, `node_bsdf_diffuse_ambient_ssgi` 5570, `node_bsdf_diffuse` 5607, `node_bsdf_glossy` 5617, `node_bsdf_glass` 5768, `node_bsdf_toon` 5808, `node_bsdf_principled` 5903, `node_bsdf_translucent` 6133, `node_bsdf_hair` 6227, `node_bsdf_refraction` 6363 |
| Lightmap e light volume | `lightmap_sample` 5848, `lightmap_mark_ao` 5858, `lightvol_sample` 5887 |
| Emissão, mix e SSGI | `node_emission` 6394, `node_background` 6425, `node_mix_shader` 6432, `ssgi_blend_closures` 6443, `ssgi_approximate_closure` 6472, `node_fresnel` 6486, `node_layer_weight` 6497 |
| Entradas | `node_attribute` 6531, `node_uvmap` 6538, `node_geometry` 6543, `node_tex_coord` 6563, `node_light_path` 7574, `node_object_info` 7618 |
| Texturas procedurais e imagem | `node_tex_gradient` 6653, `node_tex_checker` 6662, `node_tex_brick` 6719, `node_tex_image` 6769, `node_tex_image_box` 6775, `node_tex_noise` 7030, `node_tex_musgrave` 7243, `node_tex_sky` 7387, `node_tex_voronoi` 7448, `node_tex_wave` 7545 |
| Vetor, volume e saída | `node_bump` 7631, `node_displacement_object` 7662, `node_vector_displacement_tangent` 7674, `node_volume_absorption` 7771, `node_output_material` 7812, `node_output_world` 7817 |
| Parallax e preview | `mtex_parallax` 7822, `parallax_uv_in` 7897, `material_preview_matcap` 7909 |
| Valores por objeto (user) | `user_get_A` 7942, `user_get` 7967, `user_set_material` 8013, `user_set_world` 8048 |
| Vértice e geometria (nós da engine) | `node_damage` 8060, `node_vertex_offset` 8098, `node_vertex_wind` 8128, `node_vertex_wave` 8140, `node_shell_layer` 8161, `node_fur_shells` 8176, `node_outline` 8196, `node_billboard` 8207, `node_strands_info` 8243, `node_explode` 8251, `node_planar_reflection` 8274 |
