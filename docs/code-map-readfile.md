# Mapa de código — leitura de `.range`/`.blend` (`readfile.c`)

Índice de `readfile.c`: abertura do arquivo, remapeamento de ponteiros, `direct_link`, `lib_link`, `expand`,
append/link e bibliotecas, com destaque para os dados da engine. Não descreve a escrita (`writefile.c`).

**Linhas conferidas em 2027-01-01 (`HEAD` `ae31c2de`).** Os números envelhecem a cada edição: confirme com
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

## `source/source/blender/blenloader/intern/readfile.c` (11.773 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Mapa de ponteiros antigo/novo | `oldnewmap_insert` 316, `oldnewmap_lookup_and_inc` 388, `oldnewmap_liblookup` 418 |
| Main: juntar, separar, achar lib | `blo_join_main` 495, `blo_split_main` 587, `blo_find_main` 798 |
| BHead, cabeçalho e DNA | `get_bhead` 915, `blo_nextbhead` 1048, `decode_blender_header` 1080, `read_file_dna` 1126 |
| Abrir arquivo (engine: `.range`, chave RangeArmor, SPINDLE) | `blo_decode_and_check` 1312, **`blo_openblenderfile`** 1337, `blo_openblendermemory` 1473, `blo_openblendermemfile` 1507, `blo_freefiledata` 1525, `BLO_has_bfile_extension` 1592 |
| Tradução de ponteiros | `newdataadr` 1705, `newglobadr` 1740, `newlibadr` 1775, `newlibadr_us` 1785, `change_idid_adr` 1825 |
| Preservar caches no undo | `blo_make_image_pointer_map` 1857, `blo_make_sound_pointer_map` 1997, `blo_add_library_pointer_map` 2108 |
| Struct, listas, IDProperty | `read_struct` 2145, `link_list` 2214, `link_glob_list` 2219, `test_pointer_array` 2246, `IDP_DirectLinkProperty` 2309, `IDP_LibLinkProperty` 2310, `direct_link_id` 2510 |
| Animação | `direct_link_fcurves` 2799, `direct_link_action` 2882, `lib_link_animdata` 3011, `direct_link_animdata` 3035 |
| Nodes e constraints | `lib_link_ntree` 3107, `lib_verify_nodetree` 3193, `direct_link_nodetree` 3383, `lib_link_constraints` 3539, `direct_link_constraints` 3562 |
| Armature, câmera, lâmpada, key | `direct_link_armature` 3716, `direct_link_camera` 3753, `direct_link_lamp` 3789, `direct_link_key` 3871 |
| World (engine: clima, nuvens, névoa, `sound_modules`, propriedades) | `lib_link_world` 3928, **`direct_link_world`** 3955 |
| Texto, imagem, curva | `direct_link_text` 4108, `direct_link_image` 4173, `direct_link_curve` 4271 |
| Textura, material, partículas | `direct_link_texture` 4365, `lib_link_material` 4420, `direct_link_material` 4452, `direct_link_pointcache` 4515, `direct_link_particlesettings` 4675, `direct_link_particlesystems` 4761 |
| Mesh e lattice | `lib_link_mesh` 4888, `direct_link_customdata` 5031, `direct_link_mesh` 5150, `direct_link_latt` 5293 |
| Objeto: ligação (engine: sensores, controllers, atuadores, LOD, veículo, destruição, explosivo, raio, deform, eventos de animação, partículas GPU) | **`lib_link_object`** 5324 |
| Objeto: dados (engine: `brick_groups`, game properties, bricks, componentes Python, `init_state`, curvas das partículas GPU) | `direct_link_pose` 5658, `direct_link_modifiers` 5701, **`direct_link_object`** 6031 |
| Cena: ligação (engine: `world_sun`, cutscenes, motion takes) | `lib_link_scene` 6393 |
| Cena: dados (engine: motion takes, cutscenes, SceneFX, `gm.attachments`) | `link_recurs_seq` 6597, **`direct_link_scene`** 6734 |
| UI: window manager, screens, editores (inclui Logic Editor) | `direct_link_windowmanager` 7054, `lib_link_screen` 7205, `blo_lib_link_screen_restore` 7537, `direct_link_region` 7845, `direct_link_screen` 7940 |
| Library, som, grupo | `direct_link_library` 8242, `fix_relpaths_library` 8314, `direct_link_sound` 8371, `lib_link_group` 8425 |
| Movie clip, mask, line style | `direct_link_movieclip` 8491, `direct_link_mask` 8575, `direct_link_linestyle` 8902 |
| Despacho de leitura de ID | `dataname` 8934, `read_data_into_oldnewmap` 8976, **`read_libblock`** 9011 (`switch` por tipo de ID) |
| Global e versão (engine: carimbo Range) | **`read_global`** 9255, `link_global` 9306 |
| Chamada do versioning | `do_versions_userdef` 9339, **`do_versions`** 9366, `do_versions_after_linking` 9399 (materiais TexFace e alpha "Darken" da engine) |
| Fluxo principal | `lib_link_all` 9438, `read_userdef` 9491, **`blo_read_file_internal`** 9562 |
| Busca de blocos | `find_bhead` 9752, `find_bhead_from_idname` 9811, `is_yet_read` 9820, `expand_doit_library` 9830 |
| Expand: comuns | `expand_idprops` 9967, `expand_animdata` 10089, `expand_nodetree` 10174, `expand_material` 10230, `expand_world` 10292, `expand_mesh` 10348 |
| Expand: objeto e cena | **`expand_object`** 10479, `expand_scene` 10677 |
| Expand: despacho | `BLO_main_expander` 10858, `BLO_expand_main` 10870 |
| Append/Link | `give_base_to_objects` 11007, `link_named_part` 11113, `BLO_library_link_named_part` 11254, `library_link_begin` 11326, `library_link_end` 11393, `BLO_library_link_end` 11482 |
| Bibliotecas externas (engine: troca `.range` por `.rasec`) | **`read_libraries`** 11514 |
| Runtime embutido no executável | `blo_read_blendafterruntime` 11753 |
