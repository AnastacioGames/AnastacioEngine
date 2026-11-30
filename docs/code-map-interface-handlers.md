# Mapa de código — eventos da interface (`interface_handlers.c`)

Índice de quem recebe os cliques, as teclas e o arrastar dos botões, menus e popups do editor. Não descreve
arquitetura; serve para achar a função certa sem ler 10 mil linhas.

**Linhas conferidas em 2026-11-29 (`HEAD` `296162082`).** Os números envelhecem a cada edição: confirme com
`grep -n "nome" arquivo`. `python tools/check_docs.py --fix` corrige os números deste mapa.

Arquivos vizinhos (mesma pasta `source/source/blender/editors/interface/`):

- `interface.c`: criar e terminar blocos e botões (`UI_block_end_ex`, `ui_but_update_from_old_block`,
  `UI_block_active_only_flagged_buttons`).
- `interface_templates.c`: `template_ID` e a busca de ID (`id_search_menu`, botões "Size" − / +).
- `interface_region_popup.c`: criar e redesenhar popups (`ui_popup_block_refresh`, `ui_block_region_refresh`).
- `interface_region_search.c`: a caixa de resultados de busca (lista ou grade de prévias).
- `interface_intern.h` e `include/UI_interface.h`: structs (`uiBut`, `uiBlock`, `uiPopupBlockHandle`) e flags
  (`UI_BUT_*`).

## Receitas

**O caminho de um clique.** Evento da janela → `ui_region_handler` (região comum) ou `ui_popup_handler`
(menu/popup) → `ui_handle_button_event` (botão já ativo) ou `ui_handle_button_over` (ativa o botão sob o
mouse) → `ui_do_button` → `ui_do_but_<TIPO>` → ao sair, `button_activate_exit` → `ui_apply_but` (grava o
valor) → `ui_apply_but_funcs_after` (callbacks, undo, operador).

**Tipo de botão novo.** `ui_do_but_<TIPO>` na seção "eventos por tipo" e o `case` em `ui_do_button`; se ele
grava valor, `ui_apply_but_<TIPO>` e o `case` em `ui_apply_but`.

**Botão que não fecha o menu ao ser clicado.** Flag `UI_BUT_KEEP_MENU_OPEN` (em `drawflag`), testada em
`button_activate_exit`. Dentro de uma busca ativa, o clique é desviado antes em `ui_do_but_textedit` (a caixa
de resultados cobre o popup inteiro).

**Campo de texto e busca.** Começa em `ui_textedit_begin` (cria a caixa de resultados de busca), eventos em
`ui_do_but_textedit`, termina em `ui_textedit_end`.

## `source/source/blender/editors/interface/interface_handlers.c` (10.216 linhas)

| Domínio | Funções (linha inicial) |
|---|---|
| Ajudantes de navegação e mouse | `ui_but_prev` 488, `ui_but_next` 497, `ui_but_first` 506, `ui_but_last` 518, `ui_but_is_cursor_warp` 530, `ui_mouse_scale_warp` 573, `ui_but_is_utf8` 585 |
| Aplicar valor e callbacks | `ui_handle_afterfunc_add_operator` 617, `ui_apply_but_func` 651, `ui_apply_but_undo` 710, `ui_apply_but_autokey` 734, `ui_apply_but_funcs_after` 759, `ui_apply_but_BUT` 821 … `ui_apply_but_CURVE` 970 |
| Edição de vários botões (multi) | `ui_multibut_add` 983, `ui_multibut_free` 1041, `ui_multibut_states_create` 1128, `ui_multibut_states_apply` 1153 |
| Arrastar para ligar/desligar | `ui_drag_toggle_but_is_supported` 1228, `ui_drag_toggle_set` 1310, `ui_handler_region_drag_toggle` 1375 |
| Alt+clique em vários selecionados | `ui_selectcontext_begin` 1431, `ui_selectcontext_end` 1553, `ui_selectcontext_apply` 1565 |
| Início de arrastar (drag) | `ui_but_drag_init` 1721 |
| Ligações dos Logic Bricks | `ui_linkline_remove_active` 1811, `ui_but_smart_controller_add` 1878, `ui_but_link_add` 1954, `ui_but_link_target_find` 2009, `ui_but_link_snap` 2049, `ui_apply_but_LINK` 2065 |
| Aplicar (despacho geral) | `ui_apply_but` 2112 |
| Soltar e copiar/colar | `ui_but_drop` 2297, `ui_but_copy_paste` 2327 |
| Edição de texto | `ui_textedit_set_cursor_pos` 2730, `ui_textedit_insert_buf` 2849, `ui_textedit_move` 2907, `ui_textedit_delete` 2985, `ui_textedit_autocomplete` 3031, `ui_textedit_copypaste` 3056, IME 3102–3123, `ui_textedit_begin` 3142, `ui_textedit_end` 3231, `ui_textedit_next_but` 3274, `ui_do_but_textedit` 3331 (clique nos botões "Size" da busca 3388), `ui_do_but_textedit_select` 3661 |
| Edição de número (início/fim) | `ui_numedit_begin` 3693, `ui_numedit_end` 3727, `ui_numedit_apply` 3741 |
| Abrir menus de botões | `ui_block_open_begin` 3755, `ui_block_open_end` 3834, `ui_but_menu_direction` 3849 |
| Eventos: botões simples | `ui_do_but_BUT` 3917, `ui_do_but_HOTKEYEVT` 3959, `ui_do_but_KEYEVT` 4024, `ui_do_but_TAB` 4052, `ui_do_but_TEX` 4079, `ui_do_but_SEARCH_UNLINK` 4116, `ui_do_but_TOG` 4147, `ui_do_but_EXIT` 4205 |
| Eventos: número e slider | `ui_numedit_apply_snapf` 4267, `ui_numedit_but_NUM` 4353, `ui_do_but_NUM` 4555, `ui_numedit_but_SLI` 4744, `ui_do_but_SLI` 4858 |
| Eventos: rolagem, listas, blocos | `ui_do_but_SCROLL` 5047, `ui_do_but_GRIP` 5104, `ui_do_but_LISTROW` 5157, `ui_do_but_BLOCK` 5179 |
| Eventos: cor | `ui_do_but_COLOR` 5356, `ui_do_but_UNITVEC` 5491, `ui_do_but_HSVCUBE` 5772, `ui_do_but_HSVCIRCLE` 6039, `ui_do_but_COLORBAND` 6171 |
| Eventos: curva e gráficos | `ui_do_but_CURVE` 6359, `ui_do_but_HISTOGRAM` 6530, `ui_do_but_WAVEFORM` 6605, `ui_do_but_LINK` 6661, `ui_do_but_TRACKPREVIEW` 6726 |
| Despacho por tipo | `ui_do_button` 6774 |
| Achar botão sob o mouse | `ui_but_find_active_in_region` 7089, `ui_region_contains_point_px` 7177, `ui_but_contains_point_px` 7215, `ui_but_is_interactive` 7244, `ui_but_find_mouse_over_ex` 7264, `ui_list_find_mouse_over_ex` 7313 |
| Dicas (tooltip) | `UI_but_tooltip_refresh` 7358, `ui_but_tooltip_init` 7388, `button_tooltip_timer_reset` 7398 |
| Estados do botão ativo | `button_activate_state` 7414, `button_activate_init` 7567, `button_activate_exit` 7647 (fecha o menu; exceção `UI_BUT_KEEP_MENU_OPEN` 7690), `ui_but_active_free` 7770 |
| Botão ativo pelo contexto | `UI_context_active_but_get` 7834, `UI_context_active_but_prop_get` 7850, `UI_context_active_operator_get` 7884, `UI_context_update_anim_flag` 7922 |
| Ativar e tratar evento do botão | `ui_handle_button_over` 7979, `ui_but_activate_event` 8006, `ui_handle_button_activate` 8057, `ui_handle_button_event` 8105, `ui_handle_list_event` 8372, `ui_handle_button_return_submenu` 8504 |
| Menus: movimento e rolagem | `ui_mouse_motion_towards_check` 8594, `ui_mouse_motion_keynav_test` 8686, `ui_menu_scroll_test` 8696, `ui_menu_scroll` 8709 |
| Menus: eventos | `ui_handle_menu_button` 8801, `ui_handle_menu_event` 8870 (teclas, setas, fechar ao sair), `ui_handle_menu_return_submenu` 9349 |
| Menus de pizza (pie) | `ui_but_pie_menu_apply` 9408, `ui_pie_handler` 9476 |
| Menus aninhados e retorno | `ui_handle_menus_recursive` 9734, `UI_popup_menu_retval_set` 9837 |
| Handlers registrados | `ui_region_handler` 9847, `ui_handler_region_menu` 9917, `ui_popup_handler` 10014, `UI_region_handlers_add` 10118, `UI_popup_handlers_add` 10124, `UI_popup_handlers_remove` 10129 |
| Ativar campo de texto por código | `UI_textbutton_activate_rna` 10158, `UI_textbutton_activate_but` 10188 |
