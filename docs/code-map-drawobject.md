# Mapa de código — desenho de objetos na 3D View (`drawobject.c`)

Índice de `drawobject.c`: como cada tipo de objeto aparece na 3D View (empties, lâmpadas, câmeras, mesh, curvas,
texto, partículas, edit mode, bounds, seleção), com os overlays da engine. Não descreve arquitetura.

**Linhas conferidas em 2026-12-03 (`HEAD` `bbededb3`).** Os números envelhecem a cada edição: confirme com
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

## `source/source/blender/editors/space_view3d/drawobject.c` (9.985 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Drawtype e checagens | `view3d_effective_drawtype` 235, `check_object_draw_texture` 244, `draw_glsl_material` 304, `check_alpha_pass` 324 |
| Eixos de empty, imagem e ícones | `drawaxes` 520, `drawaxes_colored` 640, `draw_empty_image` 687, `draw_ob_icon` 855, `drawcircball` 955, `drawcentercircle` 978 |
| Texto em cache (nomes, medidas) | `view3d_cached_text_draw_begin` 1052, `view3d_cached_text_draw_add` 1063, `view3d_cached_text_draw_end` 1091 |
| Lâmpadas e volumes de sombra | `drawshadbuflimits` 1214, `draw_spot_cone` 1299, `draw_transp_spot_volume` 1323, `draw_transp_sun_shadow_volume` 1436, `draw_transp_point_shadow_volume` 1500, `draw_transp_spot_shadow_volume` 1540, **`drawlamp`** 1564 |
| Câmera, tracking e estéreo | `draw_viewport_object_reconstruction` 2055, `draw_viewport_reconstruction` 2210, `drawcamera_volume` 2248, `drawcamera_stereo3d` 2310, **`drawcamera`** 2477 |
| Speaker e lattice | `draw_gizmo_speaker` 2689 (raio da distância de referência), `drawspeaker` 2696, `ensure_curve_cache` 2794, `drawlattice` 2837 |
| Edit mesh: normais, vértices, arestas | `draw_dm_face_normals` 3013, `draw_dm_vert_normals` 3078, `draw_dm_verts` 3129, `draw_dm_edges_sel` 3188, `draw_dm_edges_weight_interp` 3314, `draw_dm_edges_seams` 3380, `draw_dm_loop_normals` 3464 |
| Edit mesh: faces, creases, pesos | `draw_dm_faces_sel` 3550, `draw_dm_creases` 3585, `draw_dm_bweights` 3628 |
| Edit mesh: composição | `draw_em_fancy_verts` 3667, `draw_em_fancy_edges` 3731, `draw_em_measure_stats` 3810, `draw_em_indices` 4126, **`draw_em_fancy`** 4213 |
| Mesh em object mode | `draw_mesh_object_outline` 4489, **`draw_mesh_fancy`** 4534, `draw_mesh_object` 4809, `draw_mesh_object_body` 4884 |
| DispList (curva, superfície, metaball) | `drawDispListwire_ex` 4996, `drawDispListsolid` 5116, `drawCurveDerivedMesh` 5243, `drawDispList_nobackface` 5279, `drawDispList` 5816 |
| Prévia do texto de jogo | `draw_game_text_font_id` 5402, `game_text_line_width` 5437, `draw_game_text_atlas` 5472, `draw_game_text_preview` 5605 |
| Partículas e point cache | `draw_particle` 5887, `draw_particle_data` 6036, **`draw_new_particle_system`** 6083, `draw_ptcache_edit` 6823, `ob_draw_RE_motion` 6981 |
| Edit curve e edit font | `drawhandlesN` 7118, `drawvertsN` 7209, `draw_editnurb` 7447, `draw_editfont` 7570 |
| Formas de empty e raio (lightning) | `draw_empty_sphere` 7698, `draw_empty_cone` 7732, `draw_lightning_area` 7820, `drawcircle_size` 7860, `drawtube` 7876, `drawcone` 7899 |
| Metaball e force field | `drawmball` 7921, `draw_forcefield` 8028 |
| Bounds, colisão e texspace | `draw_box` 8177, `draw_bb_quadric` 8194, `overlay_wire_smooth_begin` 8245, `draw_bounding_volume` 8266, `draw_bounding_volume_ex` 8273 (OBB e Character), `drawtexspace` 8354 |
| Contorno, wire, hooks, cores | `draw_object_selected_outline` 8392, `draw_wire_extra` 8455, `draw_hooks` 8493, `draw_rigid_body_pivot` 8519, `draw_object_wire_color` 8552, `draw_object_matcap_check` 8618, `draw_rigidbody_shape` 8646 |
| Objeto: núcleo e seleção | **`draw_object_impl`** 8694 (≈820 linhas), `draw_object_select` 9514 |
| Seleção por cor (backbuffer) | `bbs_mesh_verts` 9591, `bbs_mesh_wire` 9613, `bbs_mesh_solid_EM` 9660, `bbs_mesh_solid_faces` 9735, `draw_object_backbufsel` 9752 |
| Instâncias, preview de LOD e entrada | `draw_object_instance` 9877, `impostor_preview_begin` 9902, `impostor_preview_end` 9947, **`draw_object`** 9954 (log de draw lento) |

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
