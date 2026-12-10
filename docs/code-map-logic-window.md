# Mapa de código — editor de Logic Bricks (`logic_window.c`)

Índice do desenho do editor de Logic Bricks: sensores, controladores, atuadores, grupos e o realce ao vivo.
Não descreve arquitetura; serve para achar a função certa sem ler 3.800 linhas.

**Linhas conferidas em 2026-12-10 (`HEAD` `be07dcc7`).** Os números envelhecem a cada edição: confirme com
`grep -n "nome" arquivo`. `python tools/check_docs.py --fix` corrige os números deste mapa.

Arquivos vizinhos:

- `source/source/blender/makesdna/DNA_sensor_types.h`, `DNA_controller_types.h`, `DNA_actuator_types.h`:
  structs e enums de cada brick.
- `source/source/blender/makesrna/intern/rna_sensor.c`, `rna_controller.c`, `rna_actuator.c`: propriedades
  que os `draw_*` mostram com `uiItemR`.
- `source/source/blender/blenkernel/intern/sca.c`: criar, copiar e liberar bricks.

## Receitas

**Brick novo (ou campo novo num brick).** 1) Struct/enum no `DNA_*_types.h`. 2) RNA em `rna_sensor.c` ou
`rna_actuator.c`. 3) `sca.c` (init e cópia). 4) Aqui: `draw_sensor_<nome>`/`draw_actuator_<nome>` e o `case`
em `draw_brick_sensor`/`draw_brick_actuator`; nome no menu em `sensor_name`/`actuator_name`. 5) Conversão
para a engine em `Converter/BL_ConvertSensors.cpp` ou `BL_ConvertActuators.cpp`.

**Layout das colunas e grupos.** `draw_*_column` desenha cada coluna; grupos em `logic_group_move`,
`draw_group_*` e `do_*_group_toggle`.

**Realce ao vivo (Highlight Active).** `logic_debug_*`, chamado no fim de `logic_buttons`.

## `source/source/blender/editors/space_logic/logic_window.c` (4.307 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Eventos e nomes | `do_logic_buts` 108, `sensor_name` 344, `controller_name` 387, `actuator_name` 410, `set_sca_ob` 467, `get_selected_and_linked_obs` 484, `get_armature_bone_constraint` 654 |
| Menus de adicionar e estados | `do_sensor_menu` 669, `sensor_menu` 698, `do_controller_menu` 718, `controller_menu` 747, `do_actuator_menu` 767, `actuator_menu` 796, `controller_state_mask_menu` 826, `is_sensor_linked` 866 |
| Sensores | `draw_sensor_header` 1158, `draw_sensor_internal_header` 1221, `draw_sensor_animation_event` 1255, `draw_sensor_collision` 1377, `draw_sensor_joystick` 1421, `draw_sensor_keyboard` 1460, `draw_sensor_mouse` 1496, `draw_sensor_property` 1543, `draw_sensor_ray` 1630, `draw_sensor_movement` 1665, `draw_sensor_vr_head` 1674, `draw_brick_sensor` 1703 (switch) |
| Controladores | `draw_controller_header` 1776, `draw_controller_expression` 1833, `draw_controller_python` 1838, `draw_controller_state` 1854, `draw_brick_controller` 1859 (switch) |
| Atuadores (A–F) | `draw_actuator_header` 1896, `draw_actuator_action` 1959, `draw_actuator_armature` 2010, `draw_actuator_camera` 2082, `draw_actuator_constraint` 2098, `draw_actuator_edit_object` 2198 |
| 2D Filter | `filter2d_choice_menu` 2324, `filter2d_choice_draw` 2343, `draw_filter2d_uniforms` 2373, `draw_actuator_filter_2d` 2451 |
| Atuadores (G–Z) | `draw_actuator_game` 2484, `draw_actuator_message` 2498, `draw_actuator_motion` 2556, `draw_actuator_parent` 2704, `draw_actuator_property` 2721, `draw_actuator_random` 2838, `draw_actuator_scene` 2903, `draw_actuator_sound` 2954, `draw_actuator_state` 3008, `draw_actuator_vibration` 3021, `draw_actuator_wait` 3047, `draw_actuator_video` 3056, `draw_actuator_visibility` 3093, `draw_actuator_steering` 3103, `draw_actuator_mouse` 3149, `draw_brick_actuator` 3211 (switch) |
| Brick completo (caixa e links) | `draw_controller_brick` 3293, `draw_sensor_brick` 3371, `draw_actuator_brick` 3430, `sensor_is_shown` 3507 |
| Grupos | `do_sensor_group_toggle` 3561, `logic_group_move` 3586, `draw_group_move_buttons` 3661, `draw_group_header_button` 3676 |
| Colunas | `draw_sensor_column` 3695, `draw_controller_column` 3753, `draw_actuator_column` 3827 |
| Realce ao vivo | `logic_debug_link_owner` 3906, `logic_debug_draw_wire` 3920, `logic_debug_draw` 3961 |
| Entrada | **`logic_buttons`** 4059 (monta o bloco inteiro) |
