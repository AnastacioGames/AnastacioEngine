# Indice de codigo: dna-blend

> Gerado por `tools/build_code_index.py` (regex sobre o codigo, sem LLM). Colunas: linhas | classes declaradas (.h) ou implementadas (.cpp).
> Arquivos com mais de 1500 linhas estao marcados com **grande**: nao leia inteiros; veja `docs/code-map-*.md` quando existir.

## source/source/blender/makesdna

| arquivo | linhas | classes |
|---|---:|---|
| DNA_ID.h | 450 |  |
| DNA_action_types.h | 788 |  |
| DNA_actuator_types.h | 789 |  |
| DNA_actuator_weather.h | 163 |  |
| DNA_anim_types.h | 1005 |  |
| DNA_armature_types.h | 249 |  |
| DNA_boid_types.h | 231 |  |
| DNA_brush_types.h | 352 |  |
| DNA_cachefile_types.h | 84 |  |
| DNA_camera_types.h | 250 |  |
| DNA_cloth_types.h | 117 |  |
| DNA_color_types.h | 182 |  |
| DNA_constraint_types.h | 867 |  |
| DNA_controller_types.h | 93 |  |
| DNA_curve_types.h | 497 |  |
| DNA_customdata_types.h | 200 |  |
| DNA_defs.h | 61 |  |
| DNA_documentation.h | 83 |  |
| DNA_dynamicpaint_types.h | 253 |  |
| DNA_effect_types.h | 133 |  |
| DNA_fileglobal_types.h | 59 |  |
| DNA_freestyle_types.h | 150 |  |
| DNA_genfile.h | 112 |  |
| DNA_gpencil_types.h | 342 |  |
| DNA_gpu_types.h | 69 |  |
| DNA_group_types.h | 57 |  |
| DNA_image_types.h | 204 |  |
| DNA_ipo_types.h | 501 |  |
| DNA_key_types.h | 130 |  |
| DNA_lamp_types.h | 246 |  |
| DNA_lattice_types.h | 76 |  |
| DNA_linestyle_types.h | 568 |  |
| DNA_listBase.h | 59 |  |
| DNA_mask_types.h | 228 |  |
| DNA_material_types.h | 520 |  |
| DNA_mesh_types.h | 233 |  |
| DNA_meshdata_types.h | 516 |  |
| DNA_meta_types.h | 122 |  |
| DNA_modifier_types.h **grande** | 1635 |  |
| DNA_movieclip_types.h | 159 |  |
| DNA_nla_types.h | 96 |  |
| DNA_node_types.h | 1242 |  |
| DNA_object_enums.h | 45 |  |
| DNA_object_fluidsim_types.h | 185 |  |
| DNA_object_force_types.h | 474 |  |
| DNA_object_types.h | 1321 |  |
| DNA_outliner_types.h | 104 |  |
| DNA_packedFile_types.h | 51 |  |
| DNA_particle_types.h | 619 |  |
| DNA_property_types.h | 61 |  |
| DNA_python_component_types.h | 82 |  |
| DNA_rigidbody_types.h | 313 |  |
| DNA_scene_types.h **grande** | 2766 |  |
| DNA_screen_types.h | 444 |  |
| DNA_sdna_types.h | 76 |  |
| DNA_sensor_types.h | 460 |  |
| DNA_sequence_types.h | 592 |  |
| DNA_smoke_types.h | 289 |  |
| DNA_sound_types.h | 130 |  |
| DNA_space_types.h **grande** | 1561 |  |
| DNA_speaker_types.h | 75 |  |
| DNA_text_types.h | 72 |  |
| DNA_texture_types.h | 733 |  |
| DNA_tracking_types.h | 518 |  |
| DNA_userdef_types.h | 1019 |  |
| DNA_vec_types.h | 88 |  |
| DNA_vfont_types.h | 65 |  |
| DNA_view2d_types.h | 166 |  |
| DNA_view3d_types.h | 430 |  |
| DNA_windowmanager_types.h | 411 |  |
| DNA_world_types.h | 471 |  |

## source/source/blender/makesdna/intern

| arquivo | linhas | classes |
|---|---:|---|
| dna_genfile.c **grande** | 1635 |  |
| makesdna.c | 1354 |  |

## source/source/blender/blenloader

| arquivo | linhas | classes |
|---|---:|---|
| BLO_blend_defs.h | 80 |  |
| BLO_readfile.h | 166 | `BlendFileReadParams` |
| BLO_runtime.h | 44 |  |
| BLO_undofile.h | 63 |  |
| BLO_writefile.h | 39 |  |

## source/source/blender/blenloader/intern

| arquivo | linhas | classes |
|---|---:|---|
| blend_validate.c | 145 |  |
| readblenentry.c | 483 |  |
| readfile.c **grande** | 11312 |  |
| readfile.h | 174 |  |
| runtime.c | 141 |  |
| undofile.c | 186 |  |
| versioning_250.c **grande** | 2752 |  |
| versioning_260.c **grande** | 2727 |  |
| versioning_270.c **grande** | 1879 |  |
| versioning_defaults.c | 467 |  |
| versioning_legacy.c **grande** | 3530 |  |
| versioning_range.c | 947 |  |
| versioning_upbge.c | 386 |  |
| versioning_userdef.c | 1353 |  |
| writefile.c **grande** | 4395 |  |
