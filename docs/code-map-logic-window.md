# Mapa de código — editor de Logic Bricks (`logic_window.c`)

Índice do desenho do editor de Logic Bricks: sensores, controladores, atuadores, grupos e o realce ao vivo.
Não descreve arquitetura; serve para achar a função certa sem ler 3.800 linhas.

**Linhas conferidas em 2026-12-10 (`HEAD` `5b1d37ab`).** Os números envelhecem a cada edição: confirme com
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

## `source/source/blender/editors/space_logic/logic_window.c` (4.277 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Eventos e nomes | `do_logic_buts` 108, `sensor_name` 344, `controller_name` 387, `actuator_name` 410, `set_sca_ob` 467, `get_selected_and_linked_obs` 484, `get_armature_bone_constraint` 654 |
| Menus de adicionar e estados | `do_sensor_menu` 669, `sensor_menu` 698, `do_controller_menu` 718, `controller_menu` 747, `do_actuator_menu` 767, `actuator_menu` 796, `controller_state_mask_menu` 826, `is_sensor_linked` 866 |
| Sensores | `draw_sensor_header` 1137, `draw_sensor_internal_header` 1197, `draw_sensor_animation_event` 1231, `draw_sensor_collision` 1353, `draw_sensor_joystick` 1397, `draw_sensor_keyboard` 1436, `draw_sensor_mouse` 1472, `draw_sensor_property` 1519, `draw_sensor_ray` 1606, `draw_sensor_movement` 1641, `draw_sensor_vr_head` 1650, `draw_brick_sensor` 1679 (switch) |
| Controladores | `draw_controller_header` 1752, `draw_controller_expression` 1806, `draw_controller_python` 1811, `draw_controller_state` 1827, `draw_brick_controller` 1832 (switch) |
| Atuadores (A–F) | `draw_actuator_header` 1869, `draw_actuator_action` 1929, `draw_actuator_armature` 1980, `draw_actuator_camera` 2052, `draw_actuator_constraint` 2068, `draw_actuator_edit_object` 2168 |
| 2D Filter | `filter2d_choice_menu` 2294, `filter2d_choice_draw` 2313, `draw_filter2d_uniforms` 2343, `draw_actuator_filter_2d` 2421 |
| Atuadores (G–Z) | `draw_actuator_game` 2454, `draw_actuator_message` 2468, `draw_actuator_motion` 2526, `draw_actuator_parent` 2674, `draw_actuator_property` 2691, `draw_actuator_random` 2808, `draw_actuator_scene` 2873, `draw_actuator_sound` 2924, `draw_actuator_state` 2978, `draw_actuator_vibration` 2991, `draw_actuator_wait` 3017, `draw_actuator_video` 3026, `draw_actuator_visibility` 3063, `draw_actuator_steering` 3073, `draw_actuator_mouse` 3119, `draw_brick_actuator` 3181 (switch) |
| Brick completo (caixa e links) | `draw_controller_brick` 3263, `draw_sensor_brick` 3341, `draw_actuator_brick` 3400, `sensor_is_shown` 3477 |
| Grupos | `do_sensor_group_toggle` 3531, `logic_group_move` 3556, `draw_group_move_buttons` 3631, `draw_group_header_button` 3646 |
| Colunas | `draw_sensor_column` 3665, `draw_controller_column` 3723, `draw_actuator_column` 3797 |
| Realce ao vivo | `logic_debug_link_owner` 3876, `logic_debug_draw_wire` 3890, `logic_debug_draw` 3931 |
| Entrada | **`logic_buttons`** 4029 (monta o bloco inteiro) |
