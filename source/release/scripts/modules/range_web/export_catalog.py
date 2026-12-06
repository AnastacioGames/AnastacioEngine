"""Catálogo do Export Web: o que o painel (properties_web) e a janela (range_export_web) mostram.

Opção ou botão novo do export Web entra aqui e é desenhado nos DOIS.  O teste
tools/tests/web_profile/test_export_catalog.py falha se algo ficar de fora.  Sem bpy.
"""

STEPS = ("game", "controls", "options", "export", "test")

# propriedade de RangeWebSettings -> passo da janela
PROPERTIES = {
    "page_title": "game",
    "splash_image": "game",
    "button_color": "game",
    "entry_scene": "game",
    "output_directory": "game",
    "touch_layout": "controls",
    "touch_stick": "controls",
    "microphone": "controls",
    "texture_format": "options",
    "create_zip": "options",
    "auto_preflight": "options",
    "open_after_export": "options",
    "keep_debug_overlays": "options",
    "runtime_id": "options",
    "check_compatibility": "options",
}

# Sem controle em nenhuma interface (motivo ao lado).
HIDDEN_PROPERTIES = {"schema_version": "versão interna do formato"}

# operador scene.<nome> -> passo da janela
ACTIONS = {
    "range_web_touch_editor": "controls",
    "range_web_validate": "export",
    "range_web_locate": "export",
    "range_web_export": "export",
    "range_web_serve": "test",
    "range_web_serve_lan": "test",
    "range_web_preflight": "test",
    "range_web_stop_server": "test",
    "range_web_import_preflight": "test",
}

# Layouts em que "onde o analógico aparece" faz diferença.
STICK_LAYOUTS = frozenset(("STICK", "TWIN", "WASD", "FPS", "RACE", "CUSTOM"))
