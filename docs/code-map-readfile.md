# Mapa de código — leitura de `.range`/`.blend` (`readfile.c`)

Índice de `readfile.c`: abertura do arquivo, remapeamento de ponteiros, `direct_link`, `lib_link`, `expand`,
append/link e bibliotecas, com destaque para os dados da engine. Não descreve a escrita (`writefile.c`).

**Linhas conferidas em 2026-12-25 (`HEAD` `f284dabc`).** Os números envelhecem a cada edição: confirme com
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

## `source/source/blender/blenloader/intern/readfile.c` (11.669 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Mapa de ponteiros antigo/novo | `oldnewmap_insert` 316, `oldnewmap_lookup_and_inc` 388, `oldnewmap_liblookup` 418 |
| Main: juntar, separar, achar lib | `blo_join_main` 495, `blo_split_main` 530, `blo_find_main` 740 |
| BHead, cabeçalho e DNA | `get_bhead` 857, `blo_nextbhead` 990, `decode_blender_header` 1022, `read_file_dna` 1068 |
| Abrir arquivo (engine: `.range`, chave RangeArmor, SPINDLE) | `blo_decode_and_check` 1254, **`blo_openblenderfile`** 1279, `blo_openblendermemory` 1415, `blo_openblendermemfile` 1449, `blo_freefiledata` 1467, `BLO_has_bfile_extension` 1534 |
| Tradução de ponteiros | `newdataadr` 1647, `newglobadr` 1682, `newlibadr` 1717, `newlibadr_us` 1727, `change_idid_adr` 1767 |
| Preservar caches no undo | `blo_make_image_pointer_map` 1799, `blo_make_sound_pointer_map` 1939, `blo_add_library_pointer_map` 2050 |
| Struct, listas, IDProperty | `read_struct` 2087, `link_list` 2156, `link_glob_list` 2161, `test_pointer_array` 2188, `IDP_DirectLinkProperty` 2251, `IDP_LibLinkProperty` 2252, `direct_link_id` 2452 |
| Animação | `direct_link_fcurves` 2741, `direct_link_action` 2824, `lib_link_animdata` 2953, `direct_link_animdata` 2977 |
| Nodes e constraints | `lib_link_ntree` 3049, `lib_verify_nodetree` 3135, `direct_link_nodetree` 3325, `lib_link_constraints` 3481, `direct_link_constraints` 3504 |
| Armature, câmera, lâmpada, key | `direct_link_armature` 3658, `direct_link_camera` 3695, `direct_link_lamp` 3731, `direct_link_key` 3813 |
| World (engine: clima, nuvens, névoa, `sound_modules`, propriedades) | `lib_link_world` 3870, **`direct_link_world`** 3897 |
| Texto, imagem, curva | `direct_link_text` 4050, `direct_link_image` 4115, `direct_link_curve` 4213 |
| Textura, material, partículas | `direct_link_texture` 4307, `lib_link_material` 4362, `direct_link_material` 4394, `direct_link_pointcache` 4457, `direct_link_particlesettings` 4617, `direct_link_particlesystems` 4703 |
| Mesh e lattice | `lib_link_mesh` 4830, `direct_link_customdata` 4973, `direct_link_mesh` 5092, `direct_link_latt` 5235 |
| Objeto: ligação (engine: sensores, controllers, atuadores, LOD, veículo, destruição, explosivo, raio, deform, eventos de animação, partículas GPU) | **`lib_link_object`** 5266 |
| Objeto: dados (engine: `brick_groups`, game properties, bricks, componentes Python, `init_state`, curvas das partículas GPU) | `direct_link_pose` 5600, `direct_link_modifiers` 5643, **`direct_link_object`** 5973 |
| Cena: ligação (engine: `world_sun`, cutscenes, motion takes) | `lib_link_scene` 6335 |
| Cena: dados (engine: motion takes, cutscenes, SceneFX, `gm.attachments`) | `link_recurs_seq` 6539, **`direct_link_scene`** 6676 |
| UI: window manager, screens, editores (inclui Logic Editor) | `direct_link_windowmanager` 6996, `lib_link_screen` 7147, `blo_lib_link_screen_restore` 7479, `direct_link_region` 7787, `direct_link_screen` 7882 |
| Library, som, grupo | `direct_link_library` 8184, `fix_relpaths_library` 8256, `direct_link_sound` 8313, `lib_link_group` 8367 |
| Movie clip, mask, line style | `direct_link_movieclip` 8433, `direct_link_mask` 8517, `direct_link_linestyle` 8844 |
| Despacho de leitura de ID | `dataname` 8876, `read_data_into_oldnewmap` 8918, **`read_libblock`** 8953 (`switch` por tipo de ID) |
| Global e versão (engine: carimbo Range) | **`read_global`** 9197, `link_global` 9264 |
| Chamada do versioning | `do_versions_userdef` 9297, **`do_versions`** 9324, `do_versions_after_linking` 9357 (materiais TexFace e alpha "Darken" da engine) |
| Fluxo principal | `lib_link_all` 9396, `read_userdef` 9449, **`blo_read_file_internal`** 9520 |
| Busca de blocos | `find_bhead` 9705, `find_bhead_from_idname` 9764, `is_yet_read` 9773, `expand_doit_library` 9780 |
| Expand: comuns | `expand_idprops` 9879, `expand_animdata` 10001, `expand_nodetree` 10086, `expand_material` 10142, `expand_world` 10204, `expand_mesh` 10260 |
| Expand: objeto e cena | **`expand_object`** 10391, `expand_scene` 10587 |
| Expand: despacho | `BLO_main_expander` 10768, `BLO_expand_main` 10780 |
| Append/Link | `give_base_to_objects` 10907, `link_named_part` 11013, `BLO_library_link_named_part` 11154, `library_link_begin` 11226, `library_link_end` 11292, `BLO_library_link_end` 11379 |
| Bibliotecas externas (engine: troca `.range` por `.rasec`) | **`read_libraries`** 11411 |
| Runtime embutido no executável | `blo_read_blendafterruntime` 11649 |
