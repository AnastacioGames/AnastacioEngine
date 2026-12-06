"""Catálogo do Export Android: o que o painel (properties_android) e a janela (range_export_android) mostram.

Opção ou botão novo do export Android entra aqui e é desenhado nos DOIS.  O teste
tools/tests/web_profile/test_android_catalog.py falha se algo ficar de fora.  Sem bpy.
"""

STEPS = ("app", "build", "signing", "tools", "install")

# propriedade de RangeAndroidSettings -> passo da janela
PROPERTIES = {
    "application_id": "app",
    "app_name": "app",
    "version_name": "app",
    "version_code": "app",
    "icon": "app",
    "orientation": "app",
    "build_type": "build",
    "output_directory": "build",
    "keystore": "signing",
    "key_alias": "signing",
    "aab": "signing",
    "jdk_directory": "tools",
    "sdk_directory": "tools",
}

# Fora do RangeAndroidSettings mas também mostradas aqui (nome -> passo).
EXTERNAL_PROPERTIES = {
    "touch_layout": "build",             # scene.range_web: o APK embute o pacote Web
    "range_android_password": "signing",  # WindowManager: nunca vai para o .range
}

# operador scene.<nome> -> passo da janela
ACTIONS = {
    "range_android_create_key": "signing",
    "range_android_build": "install",
    "range_android_install": "install",
}
