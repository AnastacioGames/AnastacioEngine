# Mapa de código — desenho de objetos na 3D View (`drawobject.c`)

Índice de `drawobject.c`: como cada tipo de objeto aparece na 3D View (empties, lâmpadas, câmeras, mesh, curvas,
texto, partículas, edit mode, bounds, seleção), com os overlays da engine. Não descreve arquitetura.

**Linhas conferidas em 2026-12-25 (`HEAD` `18c31253`).** Os números envelhecem a cada edição: confirme com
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

## `source/source/blender/editors/space_view3d/drawobject.c` (10.345 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Drawtype e checagens | `view3d_effective_drawtype` 236, `check_object_draw_texture` 245, `draw_glsl_material` 305, `check_alpha_pass` 325 |
| Eixos de empty, imagem e ícones | `drawaxes` 521, `drawaxes_colored` 641, `draw_empty_image` 688, `draw_ob_icon` 856, `drawcircball` 956, `drawcentercircle` 979 |
| Texto em cache (nomes, medidas) | `view3d_cached_text_draw_begin` 1053, `view3d_cached_text_draw_add` 1064, `view3d_cached_text_draw_end` 1092 |
| Lâmpadas e volumes de sombra | `drawshadbuflimits` 1215, `draw_spot_cone` 1300, `draw_transp_spot_volume` 1324, `draw_transp_sun_shadow_volume` 1437, `draw_transp_point_shadow_volume` 1501, `draw_transp_spot_shadow_volume` 1542, **`drawlamp`** 1566 |
| Câmera, tracking e estéreo | `draw_viewport_object_reconstruction` 2066, `draw_viewport_reconstruction` 2221, `drawcamera_volume` 2259, `drawcamera_stereo3d` 2321, **`drawcamera`** 2488 |
| Speaker e lattice | `draw_gizmo_speaker` 2700 (raio da distância de referência), `drawspeaker` 2707, `ensure_curve_cache` 2805, `drawlattice` 2848 |
| Edit mesh: normais, vértices, arestas | `draw_dm_face_normals` 3024, `draw_dm_vert_normals` 3089, `draw_dm_verts` 3140, `draw_dm_edges_sel` 3199, `draw_dm_edges_weight_interp` 3325, `draw_dm_edges_seams` 3391, `draw_dm_loop_normals` 3475 |
| Edit mesh: faces, creases, pesos | `draw_dm_faces_sel` 3558, `draw_dm_creases` 3596, `draw_dm_bweights` 3639 |
| Edit mesh: composição | `draw_em_fancy_verts` 3678, `draw_em_fancy_edges` 3742, `draw_em_measure_stats` 3821, `draw_em_indices` 4137, **`draw_em_fancy`** 4234 |
| Mesh em object mode | `draw_mesh_object_outline` 4513, **`draw_mesh_fancy`** 4558, `draw_mesh_object` 4833, `draw_mesh_object_body` 4923 |
| DispList (curva, superfície, metaball) | `drawDispListwire_ex` 5035, `drawDispListsolid` 5254, `drawCurveDerivedMesh` 5409, `drawDispList_nobackface` 5445, `drawDispList` 5982 |
| Prévia do texto de jogo | `draw_game_text_font_id` 5568, `game_text_line_width` 5603, `draw_game_text_atlas` 5638, `draw_game_text_preview` 5771 |
| Partículas e point cache | `draw_particle` 6053, `draw_particle_data` 6202, **`draw_new_particle_system`** 6378, `draw_ptcache_edit` 7107, `ob_draw_RE_motion` 7265 |
| Edit curve e edit font | `drawhandlesN` 7402, `drawvertsN` 7493, `draw_editnurb` 7731, `draw_editfont` 7854 |
| Formas de empty e raio (lightning) | `draw_empty_sphere` 7982, `draw_empty_cone` 8016, `draw_lightning_area` 8104, `drawcircle_size` 8144, `drawtube` 8160, `drawcone` 8183 |
| Metaball e force field | `drawmball` 8205, `draw_forcefield` 8312 |
| Bounds, colisão e texspace | `draw_box` 8461, `draw_bb_quadric` 8478, `overlay_wire_smooth_begin` 8529, `draw_bounding_volume` 8550, `draw_bounding_volume_ex` 8548 (OBB e Character), `drawtexspace` 8638 |
| Contorno, wire, hooks, cores | `draw_object_selected_outline` 8676, `draw_wire_extra` 8739, `draw_hooks` 8777, `draw_rigid_body_pivot` 8803, `draw_object_wire_color` 8836, `draw_object_matcap_check` 8902, `draw_rigidbody_shape` 8930 |
| Objeto: núcleo e seleção | **`draw_object_impl`** 8978 (≈820 linhas), `draw_object_select` 9824 |
| Seleção por cor (backbuffer) | `bbs_mesh_verts` 9901, `bbs_mesh_wire` 9923, `bbs_mesh_solid_EM` 9970, `bbs_mesh_solid_faces` 10045, `draw_object_backbufsel` 10062 |
| Instâncias, preview de LOD e entrada | `draw_object_instance` 10187, `impostor_preview_begin` 10212, `impostor_preview_end` 10257, **`draw_object`** 10292 (log de draw lento) |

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
