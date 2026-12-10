# Mapa de código — desenho de objetos na 3D View (`drawobject.c`)

Índice de `drawobject.c`: como cada tipo de objeto aparece na 3D View (empties, lâmpadas, câmeras, mesh, curvas,
texto, partículas, edit mode, bounds, seleção), com os overlays da engine. Não descreve arquitetura.

**Linhas conferidas em 2026-12-10 (`HEAD` `3717a213`).** Os números envelhecem a cada edição: confirme com
`grep -n "nome" arquivo`. `python tools/check_docs.py --fix` corrige os números deste mapa.

Passes, grade, seleção por região e offscreen ficam em [code-map-view3d-draw.md](code-map-view3d-draw.md).
Armature (`drawarmature.c`) e os `view3d_draw_probes.c`, `view3d_draw_reflections.c` e `view3d_rain.c`, na mesma
pasta, são arquivos à parte. Regra da casa: não mudar o shading dos meshes; ajustes visuais vão nos overlays.

A entrada é `draw_object` (no fim do arquivo), que chama `draw_object_impl`: um `switch` pelo tipo do objeto
seguido dos extras. Para a maioria das tarefas, comece pela tabela de blocos abaixo.

## Receitas

**Overlay novo de um objeto.** 1) Escreva `draw_<coisa>` perto de `draw_lightning_area` (declare no topo se for
usada antes). 2) Chame no `case` do tipo em `draw_object_impl`, dentro de `!render_override`. 3) Linhas suaves:
adiar para o passe transparente com `ED_view3d_after_add` (como empty e câmera) ou usar
`overlay_wire_smooth_begin`/`end`; não ligar suavização com `G_PICKSEL`. 4) Em espaço de objeto, respeitar
`DRAW_CONSTCOLOR` antes de trocar a cor.

**Ícone 3D sobre o objeto.** `draw_ob_icon`, com o tipo `draw3d_iconType`; ver o ícone de script (componentes).

**Forma de colisão.** `draw_bounding_volume_ex` (bounds do jogo) ou `draw_rigidbody_shape` (rigid body).

**Reverb area.** Não há função própria aqui: o RNA troca o `empty_drawtype` para cubo ou esfera
(`rna_reverb_area_sync_empty_draw`, em `rna_object_game.c`) e `drawaxes` desenha.

## `source/source/blender/editors/space_view3d/drawobject.c` (10.309 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Drawtype e checagens | `view3d_effective_drawtype` 236, `check_object_draw_texture` 245, `draw_glsl_material` 305, `check_alpha_pass` 325 |
| Eixos de empty, imagem e ícones | `drawaxes` 521, `drawaxes_colored` 641, `draw_empty_image` 688, `draw_ob_icon` 856, `drawcircball` 956, `drawcentercircle` 979 |
| Texto em cache (nomes, medidas) | `view3d_cached_text_draw_begin` 1053, `view3d_cached_text_draw_add` 1064, `view3d_cached_text_draw_end` 1092 |
| Lâmpadas e volumes de sombra | `drawshadbuflimits` 1215, `draw_spot_cone` 1300, `draw_transp_spot_volume` 1324, `draw_transp_sun_shadow_volume` 1437, `draw_transp_point_shadow_volume` 1501, `draw_transp_spot_shadow_volume` 1541, **`drawlamp`** 1565 |
| Câmera, tracking e estéreo | `draw_viewport_object_reconstruction` 2056, `draw_viewport_reconstruction` 2211, `drawcamera_volume` 2249, `drawcamera_stereo3d` 2311, **`drawcamera`** 2478 |
| Speaker e lattice | `draw_gizmo_speaker` 2690 (raio da distância de referência), `drawspeaker` 2697, `ensure_curve_cache` 2795, `drawlattice` 2838 |
| Edit mesh: normais, vértices, arestas | `draw_dm_face_normals` 3014, `draw_dm_vert_normals` 3079, `draw_dm_verts` 3130, `draw_dm_edges_sel` 3189, `draw_dm_edges_weight_interp` 3315, `draw_dm_edges_seams` 3381, `draw_dm_loop_normals` 3465 |
| Edit mesh: faces, creases, pesos | `draw_dm_faces_sel` 3551, `draw_dm_creases` 3586, `draw_dm_bweights` 3629 |
| Edit mesh: composição | `draw_em_fancy_verts` 3668, `draw_em_fancy_edges` 3732, `draw_em_measure_stats` 3811, `draw_em_indices` 4127, **`draw_em_fancy`** 4224 |
| Mesh em object mode | `draw_mesh_object_outline` 4503, **`draw_mesh_fancy`** 4548, `draw_mesh_object` 4823, `draw_mesh_object_body` 4913 |
| DispList (curva, superfície, metaball) | `drawDispListwire_ex` 5025, `drawDispListsolid` 5244, `drawCurveDerivedMesh` 5399, `drawDispList_nobackface` 5435, `drawDispList` 5972 |
| Prévia do texto de jogo | `draw_game_text_font_id` 5558, `game_text_line_width` 5593, `draw_game_text_atlas` 5628, `draw_game_text_preview` 5761 |
| Partículas e point cache | `draw_particle` 6043, `draw_particle_data` 6192, **`draw_new_particle_system`** 6368, `draw_ptcache_edit` 7097, `ob_draw_RE_motion` 7255 |
| Edit curve e edit font | `drawhandlesN` 7392, `drawvertsN` 7483, `draw_editnurb` 7721, `draw_editfont` 7844 |
| Formas de empty e raio (lightning) | `draw_empty_sphere` 7972, `draw_empty_cone` 8006, `draw_lightning_area` 8094, `drawcircle_size` 8134, `drawtube` 8150, `drawcone` 8173 |
| Metaball e force field | `drawmball` 8195, `draw_forcefield` 8302 |
| Bounds, colisão e texspace | `draw_box` 8451, `draw_bb_quadric` 8468, `overlay_wire_smooth_begin` 8519, `draw_bounding_volume` 8540, `draw_bounding_volume_ex` 8538 (OBB e Character), `drawtexspace` 8628 |
| Contorno, wire, hooks, cores | `draw_object_selected_outline` 8666, `draw_wire_extra` 8729, `draw_hooks` 8767, `draw_rigid_body_pivot` 8793, `draw_object_wire_color` 8826, `draw_object_matcap_check` 8892, `draw_rigidbody_shape` 8920 |
| Objeto: núcleo e seleção | **`draw_object_impl`** 8968 (≈820 linhas), `draw_object_select` 9788 |
| Seleção por cor (backbuffer) | `bbs_mesh_verts` 9865, `bbs_mesh_wire` 9887, `bbs_mesh_solid_EM` 9934, `bbs_mesh_solid_faces` 10009, `draw_object_backbufsel` 10026 |
| Instâncias, preview de LOD e entrada | `draw_object_instance` 10151, `impostor_preview_begin` 10176, `impostor_preview_end` 10221, **`draw_object`** 10256 (log de draw lento) |

## Blocos dentro de `draw_object_impl`

Linhas fixas, que o `--fix` não atualiza.

| Bloco | Linha |
|---|---|
| Visibilidade (inclui LOD invisível) e emissor de partículas | 8711 |
| Início do `switch` por tipo | 8899 |
| Casos mesh, font, curve/surf, metaball | 8900, 8908, 8929, 8949 |
| Casos empty (com área do raio), lamp, camera | 8967, 8995, 9006 |
| Casos speaker, lattice, armature | 9029, 9056, 9072 |
| Force field | 9111 |
| Ícone de script (componentes Python) | 9129 |
| Bounds de colisão do jogo e rigid body | 9274 |
| Extras (eixos, bounds, texspace, nome, wire) | 9285 |
| Esfera de colisão (raio de inércia) | 9317 |
| Centros dos objetos | 9356 |
| Linhas de ajuda (hooks, parent, constraints) | 9395 |

## Outros desenhos da engine fora de funções próprias

| O quê | Onde |
|---|---|
| Volume de culling da câmera (`GAME_CAM_SHOW_CULLING_BOX`) | dentro de `drawcamera`, linha 2572 |
| Mesh trocada pelo nível de LOD com o jogo na viewport | começo de `draw_mesh_fancy` |
| Billboard e atlas de impostor no LOD | `impostor_preview_begin` (só com `WITH_GAMEENGINE`) |
