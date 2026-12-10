# Mapa de código — leitura de `.range`/`.blend` (`readfile.c`)

Índice de `readfile.c`: abertura do arquivo, remapeamento de ponteiros, `direct_link`, `lib_link`, `expand`,
append/link e bibliotecas, com destaque para os dados da engine. Não descreve a escrita (`writefile.c`).

**Linhas conferidas em 2026-12-10 (`HEAD` `3717a213`).** Os números envelhecem a cada edição: confirme com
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

## `source/source/blender/blenloader/intern/readfile.c` (11.312 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Mapa de ponteiros antigo/novo | `oldnewmap_insert` 315, `oldnewmap_lookup_and_inc` 387, `oldnewmap_liblookup` 417 |
| Main: juntar, separar, achar lib | `blo_join_main` 494, `blo_split_main` 529, `blo_find_main` 627 |
| BHead, cabeçalho e DNA | `get_bhead` 735, `blo_nextbhead` 868, `decode_blender_header` 900, `read_file_dna` 946 |
| Abrir arquivo (engine: `.range`, chave RangeArmor, SPINDLE) | `blo_decode_and_check` 1132, **`blo_openblenderfile`** 1157, `blo_openblendermemory` 1293, `blo_openblendermemfile` 1327, `blo_freefiledata` 1345, `BLO_has_bfile_extension` 1412 |
| Tradução de ponteiros | `newdataadr` 1525, `newglobadr` 1560, `newlibadr` 1595, `newlibadr_us` 1605, `change_idid_adr` 1645 |
| Preservar caches no undo | `blo_make_image_pointer_map` 1677, `blo_make_sound_pointer_map` 1817, `blo_add_library_pointer_map` 1928 |
| Struct, listas, IDProperty | `read_struct` 1965, `link_list` 2019, `link_glob_list` 2024, `test_pointer_array` 2051, `IDP_DirectLinkProperty` 2178, `IDP_LibLinkProperty` 2246, `direct_link_id` 2304 |
| Animação | `direct_link_fcurves` 2593, `direct_link_action` 2676, `lib_link_animdata` 2805, `direct_link_animdata` 2829 |
| Nodes e constraints | `lib_link_ntree` 2901, `lib_verify_nodetree` 2987, `direct_link_nodetree` 3177, `lib_link_constraints` 3333, `direct_link_constraints` 3356 |
| Armature, câmera, lâmpada, key | `direct_link_armature` 3510, `direct_link_camera` 3547, `direct_link_lamp` 3583, `direct_link_key` 3665 |
| World (engine: clima, nuvens, névoa, `sound_modules`, propriedades) | `lib_link_world` 3722, **`direct_link_world`** 3749 |
| Texto, imagem, curva | `direct_link_text` 3896, `direct_link_image` 3944, `direct_link_curve` 4042 |
| Textura, material, partículas | `direct_link_texture` 4136, `lib_link_material` 4191, `direct_link_material` 4223, `direct_link_pointcache` 4286, `direct_link_particlesettings` 4446, `direct_link_particlesystems` 4532 |
| Mesh e lattice | `lib_link_mesh` 4659, `direct_link_customdata` 4801, `direct_link_mesh` 4837, `direct_link_latt` 4955 |
| Objeto: ligação (engine: sensores, controllers, atuadores, LOD, veículo, destruição, explosivo, raio, deform, eventos de animação, partículas GPU) | **`lib_link_object`** 4986 |
| Objeto: dados (engine: `brick_groups`, game properties, bricks, componentes Python, `init_state`, curvas das partículas GPU) | `direct_link_pose` 5320, `direct_link_modifiers` 5363, **`direct_link_object`** 5693 |
| Cena: ligação (engine: `world_sun`, cutscenes, motion takes) | `lib_link_scene` 6049 |
| Cena: dados (engine: motion takes, cutscenes, SceneFX, `gm.attachments`) | `link_recurs_seq` 6253, **`direct_link_scene`** 6374 |
| UI: window manager, screens, editores (inclui Logic Editor) | `direct_link_windowmanager` 6688, `lib_link_screen` 6839, `blo_lib_link_screen_restore` 7171, `direct_link_region` 7479, `direct_link_screen` 7574 |
| Library, som, grupo | `direct_link_library` 7876, `fix_relpaths_library` 7933, `direct_link_sound` 7990, `lib_link_group` 8044 |
| Movie clip, mask, line style | `direct_link_movieclip` 8110, `direct_link_mask` 8194, `direct_link_linestyle` 8521 |
| Despacho de leitura de ID | `dataname` 8553, `read_data_into_oldnewmap` 8595, **`read_libblock`** 8622 (`switch` por tipo de ID) |
| Global e versão (engine: carimbo Range) | **`read_global`** 8852, `link_global` 8907 |
| Chamada do versioning | `do_versions_userdef` 8940, **`do_versions`** 8967, `do_versions_after_linking` 9000 (materiais TexFace e alpha "Darken" da engine) |
| Fluxo principal | `lib_link_all` 9039, `read_userdef` 9092, **`blo_read_file_internal`** 9163 |
| Busca de blocos | `find_bhead` 9348, `find_bhead_from_idname` 9407, `is_yet_read` 9416, `expand_doit_library` 9423 |
| Expand: comuns | `expand_idprops` 9522, `expand_animdata` 9644, `expand_nodetree` 9729, `expand_material` 9785, `expand_world` 9847, `expand_mesh` 9903 |
| Expand: objeto e cena | **`expand_object`** 10034, `expand_scene` 10230 |
| Expand: despacho | `BLO_main_expander` 10411, `BLO_expand_main` 10423 |
| Append/Link | `give_base_to_objects` 10550, `link_named_part` 10656, `BLO_library_link_named_part` 10797, `library_link_begin` 10869, `library_link_end` 10935, `BLO_library_link_end` 11022 |
| Bibliotecas externas (engine: troca `.range` por `.rasec`) | **`read_libraries`** 11054 |
| Runtime embutido no executável | `blo_read_blendafterruntime` 11292 |
