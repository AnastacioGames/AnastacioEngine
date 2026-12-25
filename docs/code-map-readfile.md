# Mapa de código — leitura de `.range`/`.blend` (`readfile.c`)

Índice de `readfile.c`: abertura do arquivo, remapeamento de ponteiros, `direct_link`, `lib_link`, `expand`,
append/link e bibliotecas, com destaque para os dados da engine. Não descreve a escrita (`writefile.c`).

**Linhas conferidas em 2026-12-25 (`HEAD` `18c31253`).** Os números envelhecem a cada edição: confirme com
`grep -n "nome" arquivo`. `python tools/check_docs.py --fix` corrige os números dos mapas listados em
`CODE_MAPS` (em `tools/check_docs.py`).

Fluxo: `blo_read_file_internal` lê cada bloco (`read_libblock`: struct, depois `direct_link_*`, que troca
ponteiros de dados internos via `newdataadr`), roda `do_versions`, carrega bibliotecas (`read_libraries`), liga
ponteiros entre IDs (`lib_link_all`, via `newlibadr`) e por fim roda `do_versions_after_linking`.

## Receitas

**Campo, struct ou lista nova.** 1) DNA. 2) `write_*` em `writefile.c`. 3) `direct_link_*`: ponteiro com
`newdataadr`, lista com `link_list` (`link_glob_list` se bricks de outro objeto apontam para ela), listas e
arrays internos um a um; zerar o que é runtime. 4) Ponteiro para ID: `lib_link_*` (`newlibadr`, ou
`newlibadr_us` se conta usuário) **e** `expand_*` (senão append/link não traz o alvo). 5) Versioning, se zero
não servir como default.

**Onde mora o versioning da engine.** Em `versioning_range.c`, não aqui: `blo_do_versions_range` (antes de ligar;
ponteiros entre IDs ainda são os do arquivo) e `do_versions_after_linking_range` (depois). Gate por
`MAIN_VERSION_RANGE_ATLEAST` (subir `RANGE_MINSUBVERSION` em `BKE_blender_version.h`) ou por
`DNA_struct_elem_find`. Os blocos `versioning_250.c`, `260`, `270` e `upbge` são os herdados.

**Arquivos da Range original.** Eles não pulam `blo_do_versions_range`. `read_global` converte o carimbo
1.6 com minsubversion >= 1000 (Rev 1 e Rev 2) em 101: blocos com gate até 101 são pulados; os de 102 em diante
rodam, assim como os de `DNA_struct_elem_find` se o campo faltar no DNA do arquivo.

**Default sem versioning por versão.** Há sentinelas direto no `direct_link`: ver `direct_link_world`
(escala/falloff zero significa arquivo anterior ao efeito) e `grade_version` em `direct_link_scene`.

## `source/source/blender/blenloader/intern/readfile.c` (11.475 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Mapa de ponteiros antigo/novo | `oldnewmap_insert` 316, `oldnewmap_lookup_and_inc` 388, `oldnewmap_liblookup` 418 |
| Main: juntar, separar, achar lib | `blo_join_main` 495, `blo_split_main` 530, `blo_find_main` 740 |
| BHead, cabeçalho e DNA | `get_bhead` 857, `blo_nextbhead` 990, `decode_blender_header` 1022, `read_file_dna` 1068 |
| Abrir arquivo (engine: `.range`, chave RangeArmor, SPINDLE) | `blo_decode_and_check` 1254, **`blo_openblenderfile`** 1279, `blo_openblendermemory` 1415, `blo_openblendermemfile` 1449, `blo_freefiledata` 1467, `BLO_has_bfile_extension` 1534 |
| Tradução de ponteiros | `newdataadr` 1647, `newglobadr` 1682, `newlibadr` 1717, `newlibadr_us` 1727, `change_idid_adr` 1767 |
| Preservar caches no undo | `blo_make_image_pointer_map` 1799, `blo_make_sound_pointer_map` 1939, `blo_add_library_pointer_map` 2050 |
| Struct, listas, IDProperty | `read_struct` 2087, `link_list` 2141, `link_glob_list` 2146, `test_pointer_array` 2173, `IDP_DirectLinkProperty` 2225, `IDP_LibLinkProperty` 2226, `direct_link_id` 2426 |
| Animação | `direct_link_fcurves` 2715, `direct_link_action` 2798, `lib_link_animdata` 2927, `direct_link_animdata` 2951 |
| Nodes e constraints | `lib_link_ntree` 3023, `lib_verify_nodetree` 3109, `direct_link_nodetree` 3299, `lib_link_constraints` 3455, `direct_link_constraints` 3478 |
| Armature, câmera, lâmpada, key | `direct_link_armature` 3632, `direct_link_camera` 3669, `direct_link_lamp` 3705, `direct_link_key` 3787 |
| World (engine: clima, nuvens, névoa, `sound_modules`, propriedades) | `lib_link_world` 3844, **`direct_link_world`** 3871 |
| Texto, imagem, curva | `direct_link_text` 4024, `direct_link_image` 4072, `direct_link_curve` 4170 |
| Textura, material, partículas | `direct_link_texture` 4264, `lib_link_material` 4319, `direct_link_material` 4351, `direct_link_pointcache` 4414, `direct_link_particlesettings` 4574, `direct_link_particlesystems` 4660 |
| Mesh e lattice | `lib_link_mesh` 4787, `direct_link_customdata` 4929, `direct_link_mesh` 4965, `direct_link_latt` 5083 |
| Objeto: ligação (engine: sensores, controllers, atuadores, LOD, veículo, destruição, explosivo, raio, deform, eventos de animação, partículas GPU) | **`lib_link_object`** 5114 |
| Objeto: dados (engine: `brick_groups`, game properties, bricks, componentes Python, `init_state`, curvas das partículas GPU) | `direct_link_pose` 5448, `direct_link_modifiers` 5491, **`direct_link_object`** 5821 |
| Cena: ligação (engine: `world_sun`, cutscenes, motion takes) | `lib_link_scene` 6177 |
| Cena: dados (engine: motion takes, cutscenes, SceneFX, `gm.attachments`) | `link_recurs_seq` 6381, **`direct_link_scene`** 6518 |
| UI: window manager, screens, editores (inclui Logic Editor) | `direct_link_windowmanager` 6833, `lib_link_screen` 6984, `blo_lib_link_screen_restore` 7316, `direct_link_region` 7624, `direct_link_screen` 7719 |
| Library, som, grupo | `direct_link_library` 8021, `fix_relpaths_library` 8093, `direct_link_sound` 8150, `lib_link_group` 8204 |
| Movie clip, mask, line style | `direct_link_movieclip` 8270, `direct_link_mask` 8354, `direct_link_linestyle` 8681 |
| Despacho de leitura de ID | `dataname` 8713, `read_data_into_oldnewmap` 8755, **`read_libblock`** 8782 (`switch` por tipo de ID) |
| Global e versão (engine: carimbo Range) | **`read_global`** 9012, `link_global` 9070 |
| Chamada do versioning | `do_versions_userdef` 9103, **`do_versions`** 9130, `do_versions_after_linking` 9163 (materiais TexFace e alpha "Darken" da engine) |
| Fluxo principal | `lib_link_all` 9202, `read_userdef` 9255, **`blo_read_file_internal`** 9326 |
| Busca de blocos | `find_bhead` 9511, `find_bhead_from_idname` 9570, `is_yet_read` 9579, `expand_doit_library` 9586 |
| Expand: comuns | `expand_idprops` 9685, `expand_animdata` 9807, `expand_nodetree` 9892, `expand_material` 9948, `expand_world` 10010, `expand_mesh` 10066 |
| Expand: objeto e cena | **`expand_object`** 10197, `expand_scene` 10393 |
| Expand: despacho | `BLO_main_expander` 10574, `BLO_expand_main` 10586 |
| Append/Link | `give_base_to_objects` 10713, `link_named_part` 10819, `BLO_library_link_named_part` 10960, `library_link_begin` 11032, `library_link_end` 11098, `BLO_library_link_end` 11185 |
| Bibliotecas externas (engine: troca `.range` por `.rasec`) | **`read_libraries`** 11217 |
| Runtime embutido no executável | `blo_read_blendafterruntime` 11455 |
