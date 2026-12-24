# Perfil Web da Range Engine (marco A de docs/web-profile-validation-plan.md).
# Somente autoria: guarda configuracoes e mostra o estado. Nao faz I/O no draw()
# e ainda nao valida nem exporta; o botao Exportar Web fica indisponivel com motivo unico.

import json
import os

import bpy
from bpy.types import Operator, Panel, PropertyGroup

from range_web.i18n import _
from range_web import export_catalog

from .properties_scene import SceneButtonsPanel

WEB_SCHEMA_VERSION = 1
WEB_RUNTIME_ID = "web-runtime-release"
WEB_EXPORT_BLOCKED_REASON = "Export from a development tree with tools/web/package-web.py."

_MAX_ROWS_SHOWN = 30
_ENGINE_API_MODULES = frozenset(("Range", "mathutils", "bgl", "blf", "aud"))
_SEVERITY_ICONS = {'ERROR': 'CANCEL', 'WARNING': 'ERROR', 'INFO': 'INFO'}

# Onde procurar o runtime instalado: variável de ambiente, a pasta web/ do pacote da release
# (web/runtime e web/tools ao lado do executável) e, em árvore de desenvolvimento, a saída dos presets web-runtime*.
_DEV_RUNTIME_DIRS = {"web-runtime-release": "build-web-release/bin", "web-runtime": "build-web/bin"}
_RELEASE_RUNTIME_DIR = os.path.join("web", "runtime")
_RELEASE_PACKAGER = os.path.join("web", "tools", "package-web.py")


def _runtime_candidates():
    import os
    dirs = []
    env = os.environ.get("RANGE_WEB_RUNTIME_DIR")
    if env:
        dirs.append(env)
    release = os.path.join(os.path.dirname(bpy.app.binary_path), _RELEASE_RUNTIME_DIR)
    if os.path.isdir(release):
        dirs.append(release)
    rel = _DEV_RUNTIME_DIRS.get(bpy.context.scene.range_web.runtime_id)
    here = os.path.dirname(os.path.abspath(__file__))
    while rel and here != os.path.dirname(here):
        here = os.path.dirname(here)
        candidate = os.path.join(here, rel)
        if os.path.isdir(candidate):
            dirs.append(candidate)
            break
    return dirs


_MIC_NODES = {"RangeLogicMicrophone", "RangeLogicVoice", "RangeUIMicMeter", "RangeUIMicrophoneOn"}
_MIC_WORDS = ("microphoneStart", "playLive", "aud.Microphone")


def scene_uses_microphone():
    """True quando o jogo usa o microfone: bricks, nos da Logic/UI Tree ou scripts."""
    for ob in bpy.data.objects:
        game = getattr(ob, "game", None)
        if game is None:
            continue
        if any(s.type == 'MICROPHONE' for s in game.sensors):
            return True
        if any(a.type == 'VOICE' for a in game.actuators):
            return True
    for tree in bpy.data.node_groups:
        if any(n.bl_idname in _MIC_NODES for n in tree.nodes):
            return True
    for text in bpy.data.texts:
        body = text.as_string()
        if any(w in body for w in _MIC_WORDS):
            return True
    return False


def web_microphone_enabled(web):
    if web.microphone == 'AUTO':
        return scene_uses_microphone()
    return web.microphone == 'ON'


def _packager_path():
    import os
    release = os.path.join(os.path.dirname(bpy.app.binary_path), _RELEASE_PACKAGER)
    if os.path.isfile(release):
        return release
    here = os.path.dirname(os.path.abspath(__file__))
    while here != os.path.dirname(here):
        here = os.path.dirname(here)
        candidate = os.path.join(here, "tools", "web", "package-web.py")
        if os.path.isfile(candidate):
            return candidate
    return None


def custom_touch_path():
    """touch_layout.json ao lado do .range; None se o arquivo ainda nao foi salvo."""
    from range_web import touch
    if not bpy.data.filepath:
        return None
    return os.path.join(os.path.dirname(bpy.data.filepath), touch.CUSTOM_FILE)


# Ultima mensagem dos operadores Web: a janela Export to Web (range_export_web) mostra o mesmo texto.
last_message = {}


def _tell(operator, level, text):
    last_message.update(level=next(iter(level)), text=text)
    operator.report(level, text)


def _packager_module():
    """O empacotador como modulo: e a unica fonte do formato do controle personalizado."""
    import importlib.util
    path = _packager_path()
    if path is None:
        return None
    spec = importlib.util.spec_from_file_location("range_package_web", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _load_controls(packager, path):
    with open(path, "rb") as f:
        return packager.parse_touch_layout(f.read(packager.TOUCH_FILE_LIMIT + 1))["controls"]


def read_custom_touch():
    """(controles, None) ou (None, motivo)."""
    path = custom_touch_path()
    if path is None or not os.path.isfile(path):
        return None, _("No custom controls yet: save the .range and click Edit touch controls.")
    packager = _packager_module()
    if packager is None:
        return None, _(WEB_EXPORT_BLOCKED_REASON)
    try:
        return _load_controls(packager, path), None
    except (OSError, ValueError) as exc:
        return None, _("Invalid touch_layout.json: %s") % exc


def _touch_editor_callbacks(packager, path, game_url, language):
    """page/save do servidor do editor. Rodam na thread do servidor: nada de bpy aqui dentro."""
    from range_web import touch
    template = os.path.join(os.path.dirname(os.path.abspath(touch.__file__)), "touch_editor.html")

    def save(raw):
        data = packager.parse_touch_layout(raw)
        text = json.dumps(data, indent=2, ensure_ascii=False) + "\n"
        with open(path + ".tmp", "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        os.replace(path + ".tmp", path)

    def page(token):
        try:
            controls = _load_controls(packager, path)
        except (OSError, ValueError):
            controls = touch.preset_controls("stick")
        config = {"token": token, "controls": controls, "language": language, "game": game_url,
                  "keys": packager.TOUCH_KEYS, "mouse": packager.TOUCH_MOUSE, "max": packager.TOUCH_MAX_CONTROLS,
                  "presets": {n: touch.preset_controls(n) for n in touch.LAYOUTS if n != "none"}}
        with open(template, "r", encoding="utf-8") as f:
            html = f.read()
        return html.replace("__CONFIG__", packager.script_json(config)).encode("utf-8")

    return page, save


_SPLASH_EXTS = (".png", ".jpg", ".jpeg", ".webp", ".gif")


def _page_args(web, game):
    """Argumentos da tela de carregamento para o empacotador."""
    title = web.page_title.strip() or os.path.splitext(os.path.basename(game))[0]
    color = "#%02x%02x%02x" % tuple(min(255, max(0, round(c * 255))) for c in web.button_color)
    # --title=...: um titulo que comeca com "-" nao pode ser lido como opcao.
    args = ["--title=" + title, "--accent", color]
    if web.splash_image:
        args += ["--splash", bpy.path.abspath(web.splash_image)]
    return args


def _itch_warnings(output):
    """Linhas "ITCH <codigo> <valor>" do empacotador, traduzidas."""
    texts = {
        "files": _("itch.io: too many files (%s, limit 1000)"),
        "total": _("itch.io: package too large (%s bytes, limit 500 MB)"),
        "file": _("itch.io: a file is too large (%s bytes, limit 200 MB)"),
        "path": _("itch.io: a file path is too long (%s characters, limit 240)"),
    }
    found = []
    for line in output.splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[0] == "ITCH" and parts[1] in texts:
            found.append(texts[parts[1]] % parts[2])
    return found


def _run_validation(context):
    """Coleta e valida agora; é o único caminho usado pelo botão Validar e pelo Exportar."""
    import sys
    from range_web import collect_bpy, runtime

    # Com manifesto do runtime, os módulos Python vêm dele. Sem manifesto (WEB-PKG-001 já
    # vai no relatório), a biblioteca padrão do interpretador em uso serve de aproximação
    # para WEB-PY-001/PKG-003; os módulos da API do motor (KX_PythonInit.cpp) contam como presentes.
    info = runtime.find_runtime(context.scene.range_web.runtime_id, _runtime_candidates())
    stdlib = info.python_modules()
    if stdlib is None:
        stdlib = set(sys.stdlib_module_names) | set(sys.builtin_module_names) | _ENGINE_API_MODULES
    chosen = context.scene.range_web.touch_layout.lower()
    if chosen == "custom":
        chosen = read_custom_touch()[0]  # arquivo ruim: o Exportar para com o motivo
    report = collect_bpy.collect_report(stdlib=stdlib, touch_layout=chosen)
    report.extend(info.findings)
    return report, info


def _merge_preflight(report, package_dir):
    """Roda o pré-voo no navegador sobre o pacote e junta os achados ao relatório.

    Devolve a mensagem para o usuário; falha de ambiente (sem navegador, sem resposta)
    nunca vira erro do jogo."""
    from range_web import preflight_run

    found, why = preflight_run.run_preflight(package_dir)
    report.findings = [f for f in report.findings if f.location.get("origin") != "preflight"]
    if found is None:
        return _("Preflight not run: %s") % why
    for finding in found:
        finding.location["origin"] = "preflight"
    report.extend(found)
    return _("Preflight: %d problem(s).") % len(found) if found else _("Preflight found no problems.")


def _package_dir(context):
    return bpy.path.abspath(context.scene.range_web.output_directory)


def _serve_blocked_reason(context):
    """None se 'Abrir no navegador' pode rodar; senão o motivo (mostrado no painel)."""
    from range_web import local_server
    return local_server.package_problem(_package_dir(context), bpy.data.filepath or None)


def _preflight_blocked_reason(context):
    from range_web import local_server, preflight_run
    why = local_server.package_problem(_package_dir(context))
    if why:
        return why
    if preflight_run.find_browser() is None:
        return _("Chrome or Edge not found for the automatic test.")
    return None


def _open_in_browser(package_dir, source_file):
    """Sobe o servidor local e abre o navegador padrão. Devolve (ok, mensagem para o usuário)."""
    import webbrowser
    from range_web import local_server

    why = local_server.package_problem(package_dir, source_file)
    if why:
        return False, why
    try:
        url = local_server.start(package_dir)
    except OSError as exc:
        return False, _("Could not start the local server: %s") % exc
    if not bpy.app.background:
        webbrowser.open(url)
    return True, _("Serving at %s (click Play on the page).") % url


# Último Report da validação. Transitório: não vai para o .blend e é descartado ao recarregar.
_last_report = None


class RangeWebSettings(PropertyGroup):
    schema_version: bpy.props.IntProperty(
        name="Schema",
        description="Version of the Web profile settings",
        default=WEB_SCHEMA_VERSION,
        options={'HIDDEN'},
    )
    check_compatibility: bpy.props.BoolProperty(
        name="Check Web compatibility",
        description="Shows Web compatibility warnings while editing. "
                    "Web export always validates, regardless of this option",
        default=False,
    )
    runtime_id: bpy.props.StringProperty(
        name="Web runtime",
        description="Web runtime used in the package; availability is checked on export",
        default=WEB_RUNTIME_ID,
    )
    entry_scene: bpy.props.StringProperty(
        name="Entry scene",
        description="Initial scene of the Web package; empty uses the current scene",
        default="",
    )
    auto_preflight: bpy.props.BoolProperty(
        name="Preflight after export",
        description="After exporting, opens the package in a windowless Chrome/Edge (about 15 s) "
                    "and adds the problems seen in the browser to the report",
        default=True,
    )
    open_after_export: bpy.props.BoolProperty(
        name="Open after export",
        description="After exporting, starts a local server and opens the game in the default browser",
        default=False,
    )
    keep_debug_overlays: bpy.props.BoolProperty(
        name="Keep debug overlays",
        description="Keeps the framerate/profile and debug properties overlays in the exported game "
                    "as saved in the scene. Off: the published game never shows them",
        default=False,
    )
    texture_format: bpy.props.EnumProperty(
        name="Prepared textures",
        description="Format of the textures prepared in Game > Performance > Prepare Textures",
        items=(
            ('KTX2', "KTX2 (all devices)", "Basis Universal: compressed on the GPU of desktop browsers (BC) "
                                           "and phones (ETC2 / ASTC). Converted on export, cached in //textures_ktx2/"),
            ('DDS', "DDS (desktop browsers)", "The prepared DDS files: compressed on desktop browsers, "
                                              "decoded to RGBA on phones"),
        ),
        default='KTX2',
    )
    output_directory: bpy.props.StringProperty(
        name="Destination",
        description="Output directory of the Web package",
        subtype='DIR_PATH',
        default="//web/",
    )
    create_zip: bpy.props.BoolProperty(
        name="Create ZIP (itch.io)",
        description="Also writes <game>-web.zip next to the destination folder, with index.html at the root, "
                    "ready to upload as an HTML game",
        default=False,
    )
    page_title: bpy.props.StringProperty(
        name="Page title",
        description="Title shown on the browser tab and on the loading screen; empty uses the file name",
        default="",
    )
    splash_image: bpy.props.StringProperty(
        name="Loading image",
        description="Background image of the loading screen (PNG, JPG, WebP or GIF); empty keeps it plain",
        subtype='FILE_PATH',
        default="",
    )
    button_color: bpy.props.FloatVectorProperty(
        name="Play button color",
        description="Color of the Play button and of the loading bar",
        subtype='COLOR_GAMMA',
        size=3,
        min=0.0,
        max=1.0,
        default=(232 / 255, 134 / 255, 42 / 255),
    )
    # Controle na tela (A1): vale para o Web e para o APK, que embute este pacote.
    touch_layout: bpy.props.EnumProperty(
        name="Touch controls",
        description="On-screen controls shown on touch screens (phones, tablets and the Android app)",
        items=(
            ('NONE', "None", "No on-screen controls; taps reach the game as mouse clicks"),
            ('STICK', "Stick + 2 buttons", "Left stick and A/B buttons, as gamepad 0"),
            ('DPAD', "D-pad + 4 buttons", "D-pad and A/B/X/Y buttons, as gamepad 0"),
            ('TWIN', "Two sticks", "Left and right sticks, as gamepad 0"),
            ('WASD', "Stick as WASD + Space", "For games that read the keyboard: the stick presses W/A/S/D "
                                               "and the button presses Space"),
            ('ARROWS', "D-pad as arrows + Space/Enter", "For games that read the keyboard: the d-pad presses "
                                                         "the arrow keys and the buttons press Space and Enter"),
            ('FPS', "First person (WASD + look)", "For first-person games that read the keyboard and mouse: the "
                                                  "left stick presses W/A/S/D, the right stick moves the mouse to "
                                                  "look around and the buttons press Space and the left mouse button"),
            ('RACE', "Racing (steer + pedals)", "For racing games that read gamepad 0: steering on the left stick, "
                                                "pedals on the triggers, A/B/X/Y, Start and RB. A button lets the "
                                                "player switch between stick, arrows and tilting the device"),
            ('CUSTOM', "Custom", "Your own controls, drawn in the visual editor and saved in touch_layout.json "
                                 "next to the .range"),
        ),
        default='STICK',
    )
    # Microfone (U5): no APK so pede RECORD_AUDIO quando ligado; Auto liga se a cena usar o microfone.
    microphone: bpy.props.EnumProperty(
        name="Microphone",
        description="Let the game use the microphone (the browser asks the player; the Android app gets the "
                    "RECORD_AUDIO permission)",
        items=(
            ('AUTO', "Auto", "On when a Microphone sensor, Voice actuator, microphone node or script uses it"),
            ('ON', "On", "Always ask for the microphone"),
            ('OFF', "Off", "Never ask for the microphone"),
        ),
        default='AUTO',
    )
    touch_stick: bpy.props.EnumProperty(
        name="Stick mode",
        description="Where the on-screen stick appears",
        items=(
            ('DYNAMIC', "Where the finger touches", "The stick appears under the finger, anywhere on its half of the screen"),
            ('FIXED', "In the corner", "The stick stays in the corner"),
        ),
        default='DYNAMIC',
    )


class SCENE_PT_range_web_main(SceneButtonsPanel, Panel):
    bl_label = "Export Window"
    bl_context = "export"
    COMPAT_ENGINES = {'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        return (context.scene.render.engine in cls.COMPAT_ENGINES and
                context.window_manager.ae_export_panel_category == 'WEB')

    def draw_header(self, context):
        self.layout.label(text="", icon='WEB')

    def draw(self, context):
        # Mesmas opcoes em passos (range_export_web.py). Opcao nova vai nos dois: range_web/export_catalog.py.
        self.layout.label(text="You can export in a separate window, step by step,")
        self.layout.label(text="or use the Classic Menu below.")
        col = self.layout.column()
        col.scale_y = 1.6  # do tamanho do botão Export to Desktop
        col.operator("wm.export_to_web", text="Export to Web...", icon='EXPORT')


class SCENE_PT_range_web(SceneButtonsPanel, Panel):
    bl_label = "Classic Menu"
    bl_context = "export"
    COMPAT_ENGINES = {'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        return (context.scene.render.engine in cls.COMPAT_ENGINES and
                context.window_manager.ae_export_panel_category == 'WEB')

    def draw_header(self, context):
        self.layout.label(text="", icon='WEB')

    SECTIONS = (("package", "Package", "PACKAGE"), ("loading_screen", "Loading Screen", "IMAGE_DATA"),
                ("touch_controls", "Touch Controls", "HAND"), ("microphone", "Microphone", "REC"),
                ("validation", "Validation", "VIEWZOOM"), ("export", "Export", "EXPORT"),
                ("browser_test", "Browser Test", "WORLD"))

    def draw(self, context):
        wm = context.window_manager
        web = context.scene.range_web
        for index, (name, label, icon) in enumerate(self.SECTIONS):
            box = self.layout.box()
            opened = wm.range_web_sections[index]
            row = box.row()
            row.prop(wm, "range_web_sections", index=index, text=label, icon='TRIA_DOWN' if opened else 'TRIA_RIGHT',
                     emboss=False)
            if opened:
                getattr(self, "_sec_" + name)(box, context, web)

    @staticmethod
    def _sec_package(box, context, web):
        box.prop(web, "runtime_id")
        box.prop(web, "entry_scene")
        box.prop(web, "output_directory")
        box.label(text="Empty entry scene uses the current scene", icon='INFO')

    @staticmethod
    def _sec_loading_screen(box, context, web):
        box.prop(web, "page_title")
        box.prop(web, "splash_image")
        box.prop(web, "button_color")

    @staticmethod
    def _sec_touch_controls(box, context, web):
        box.prop(web, "touch_layout")
        row = box.row()
        row.enabled = web.touch_layout in export_catalog.STICK_LAYOUTS
        row.prop(web, "touch_stick", expand=True)
        box.operator("scene.range_web_touch_editor", icon='GREASEPENCIL')
        if web.touch_layout == 'CUSTOM':
            path = custom_touch_path()
            if path is None or not os.path.isfile(path):
                box.label(text="No custom controls yet: save the .range and click Edit touch controls.",
                          icon='ERROR')
        box.label(text="Shown only on touch screens; test on a PC with ?touch=1 in the address.", icon='INFO')

    @staticmethod
    def _sec_microphone(box, context, web):
        box.prop(web, "microphone")
        if web.microphone == 'AUTO':
            used = scene_uses_microphone()
            box.label(text=_("Used by this game: on") if used else _("Not used by this game: off"),
                      icon='CHECKBOX_HLT' if used else 'CHECKBOX_DEHLT')
        box.label(text="Starts after the first tap or click; needs https (or localhost).", icon='INFO')

    @staticmethod
    def _sec_validation(box, context, web):
        box.prop(web, "check_compatibility")
        box.operator("scene.range_web_validate", icon='FILE_REFRESH')
        SCENE_PT_range_web._draw_report(box)

    @staticmethod
    def _sec_export(box, context, web):
        row = box.row()
        row.prop(web, "auto_preflight")
        row.prop(web, "open_after_export")
        box.prop(web, "keep_debug_overlays")
        box.prop(web, "texture_format")
        box.prop(web, "create_zip")
        box.operator("scene.range_web_export", icon='EXPORT')
        box.label(text="Validates again before exporting; errors block the export", icon='INFO')

    @staticmethod
    def _sec_browser_test(box, context, web):
        from range_web import local_server
        # Botões só liberam com o ambiente pronto; o motivo aparece em vez de um clique mudo.
        why = _serve_blocked_reason(context)
        row = box.row()
        row.enabled = why is None
        row.operator("scene.range_web_serve", icon='URL')
        row = box.row()
        row.enabled = why is None
        row.operator("scene.range_web_serve_lan", icon='WORLD')
        why_pre = _preflight_blocked_reason(context)
        row = box.row()
        row.enabled = why_pre is None
        row.operator("scene.range_web_preflight", icon='PLAY')
        for reason in {why, why_pre} - {None}:
            box.label(text=reason, icon='INFO')
        served = local_server.url()
        if local_server.editor_running() and not served:
            box.operator("scene.range_web_stop_server", icon='PAUSE')
        if served:
            if local_server.is_lan():
                column = box.column(align=True)
                column.label(text="On the phone, same Wi-Fi, type:", icon='WORLD')
                for address in local_server.lan_urls():
                    column.label(text=address)
                column.label(text=_("Devices that opened the page: %d") % local_server.lan_client_count())
                column.label(text="Does not open? Allow the editor in the Windows firewall", icon='INFO')
                column.label(text="No microphone, tilt or keep-screen-on over Wi-Fi (needs https)", icon='INFO')
                column.label(text="Anyone on this network can download the game", icon='ERROR')
            else:
                box.label(text=_("Serving at %s") % served, icon='WORLD')
            box.operator("scene.range_web_stop_server", icon='PAUSE')
        box.operator("scene.range_web_import_preflight", icon='FILE_FOLDER')
        box.label(text="Desktop preview (P key) is not a Web test.", icon='INFO')

    @staticmethod
    def _draw_report(layout):
        from range_web.i18n import tr
        # Só lê o resultado guardado; a coleta roda no operador, nunca aqui.
        report = _last_report
        if report is None:
            layout.label(text="No check has been run.", icon='INFO')
            return
        layout.label(text=report.summary(), icon='CANCEL' if report.errors else 'FILE_TICK')
        layout.label(text="Result of the last validation; revalidate after editing.")
        for index, finding in enumerate(report.findings[:_MAX_ROWS_SHOWN]):
            box = layout.box()
            row = box.row()
            # Mensagens do runtime trazem quebras de linha; o label as desenharia como quadrados.
            lines = "%s  %s" % (finding.rule_id, tr(finding.message))
            head, *rest = lines.splitlines() or [""]
            row.label(text=head, icon=_SEVERITY_ICONS[finding.severity])
            loc = finding.location
            if loc.get("object") or loc.get("scene"):
                row.operator("scene.range_web_locate", text="Locate").index = index
            if loc.get("chain"):
                box.label(text=loc["chain"])
            if finding.fix:
                rest += tr(finding.fix).splitlines()
            for line in rest:
                if line.strip():
                    box.label(text=line)
        hidden = len(report.findings) - _MAX_ROWS_SHOWN
        if hidden > 0:
            layout.label(text=_("... and %d more result(s).") % hidden)


class SCENE_OT_range_web_validate(Operator):
    """Analyzes the file's scenes, controllers, scripts and assets against the Web profile"""
    bl_idname = "scene.range_web_validate"
    bl_label = "Validate Web"

    def execute(self, context):
        global _last_report
        # O pré-voo importado descreve o pacote no navegador, não o .blend; sobrevive a um novo Validar.
        kept = [f for f in (_last_report.findings if _last_report else [])
                if f.location.get("origin") == "preflight"]
        _last_report, _info = _run_validation(context)
        _last_report.extend(kept)
        _tell(self, {'WARNING' if _last_report.errors else 'INFO'}, _last_report.summary())
        return {'FINISHED'}


def _save_game_copy(game, game_copy, sound_remap=None):
    """Copy of the saved .range for the package; prepared textures go in as KTX2 or DDS, and
    World Sound slots get the package-relative paths in `sound_remap` (restored afterwards).

    KTX2 (default) transcodes at load to what the GPU takes: BC on desktop browsers, ETC2 / ASTC
    on phones, RGBA otherwise. DDS uploads S3TC on desktop browsers and is decoded on phones.
    Paths are kept as saved (relative_remap off): the package puts the .range and its extra files
    at the same relative places.
    """
    import shutil
    from bl_operators import anastacio_prepare_textures as textures
    from bl_operators.anastacio_export_assets import _without_save_handlers
    import contextlib
    has_textures = any(textures.KEY in image for image in bpy.data.images)
    entries = []
    for world in bpy.data.worlds:
        for module in getattr(world, "sound_modules", ()):
            for entry in module.sounds:
                new = (sound_remap or {}).get(os.path.normpath(bpy.path.abspath(entry.filepath))
                                              if entry.filepath else "")
                if new:
                    entries.append((entry, entry.filepath, new))
    if not has_textures and not entries:
        shutil.copy2(game, game_copy)
        return
    container = bpy.context.scene.range_web.texture_format
    prepared = textures.export_prepared_textures(container) if has_textures else contextlib.nullcontext()
    try:
        for entry, _old, new in entries:
            entry.filepath = new
        with prepared, _without_save_handlers():
            saved = bpy.ops.wm.save_as_mainfile(filepath=game_copy, copy=True, relative_remap=False,
                                                compress=False, check_existing=False)
    finally:
        for entry, old, _new in entries:
            entry.filepath = old
    if 'FINISHED' not in saved:
        raise RuntimeError("could not save the game copy with the prepared textures")


class SCENE_OT_range_web_export(Operator):
    """Validates again and generates the Web package; errors block it and the previous export is preserved"""
    bl_idname = "scene.range_web_export"
    bl_label = "Export Web"

    def execute(self, context):
        global _last_report
        import os
        import shutil
        import subprocess
        import sys
        import tempfile
        import time
        from range_web import export
        from range_web.i18n import tr

        web = context.scene.range_web
        # Em modo background is_dirty nunca zera (não há janela para reiniciá-lo).
        if not bpy.data.filepath or (bpy.data.is_dirty and not bpy.app.background):
            _tell(self, {'WARNING'}, _("Save the file before exporting: the package uses the saved .range."))
            return {'CANCELLED'}
        packager = _packager_path()
        # O Python embutido no pacote vem primeiro: o usuário da release pode não ter Python instalado.
        python = bpy.app.binary_path_python or shutil.which("python") or shutil.which("python3")
        if packager is None or python is None:
            _tell(self, {'WARNING'}, _(WEB_EXPORT_BLOCKED_REASON))
            return {'CANCELLED'}

        _last_report, info = _run_validation(context)
        if not info.usable:
            _tell(self, {'WARNING'}, _("Web runtime unavailable; see WEB-PKG-001 in the report."))
            return {'CANCELLED'}
        dest = bpy.path.abspath(web.output_directory)
        game = bpy.data.filepath
        if web.touch_layout == 'CUSTOM':
            why = read_custom_touch()[1]
            if why:
                _tell(self, {'WARNING'}, why)
                return {'CANCELLED'}
        splash = bpy.path.abspath(web.splash_image) if web.splash_image else ""
        if splash and not (os.path.isfile(splash) and splash.lower().endswith(_SPLASH_EXTS)):
            _tell(self, {'WARNING'}, _("Loading image not found or not PNG, JPG, WebP or GIF: %s") % splash)
            return {'CANCELLED'}
        from range_web import collect_bpy
        extras = collect_bpy.collect_extra_files()
        page_args = _page_args(web, game)
        # O ZIP fica ao lado da pasta (dentro dela iria junto para o APK) e so e trocado apos o export dar certo.
        zip_name = os.path.splitext(os.path.basename(game))[0] + "-web.zip"
        zip_path = os.path.join(os.path.dirname(os.path.normpath(dest)), zip_name)
        zip_scratch = tempfile.TemporaryDirectory() if web.create_zip else None
        packager_output = []

        def build(out):
            with tempfile.TemporaryDirectory() as scratch:
                name = "pkg"
                game_copy = os.path.join(scratch, os.path.splitext(os.path.basename(game))[0] + ".range")
                sound_remap, sound_extras = collect_bpy.world_sound_remap(collect_bpy.project_root(), scratch)
                _save_game_copy(game, game_copy, sound_remap)
                cmd = [python, packager, "--game", game_copy, "--name", name,
                       "--runtime-dir", info.directory, "--out-dir", scratch]
                # Versao unica por export: o ?v= impede o navegador de misturar runtime antigo em cache com o novo.
                cmd += ["--version", time.strftime("%Y%m%d-%H%M%S")]
                cmd += ["--extra-root", collect_bpy.project_root()]
                cmd += ["--touch-stick", web.touch_stick.lower()]
                if web.touch_layout == 'CUSTOM':
                    cmd += ["--touch-file", custom_touch_path()]
                else:
                    cmd += ["--touch-layout", web.touch_layout.lower()]
                cmd += page_args
                if zip_scratch:
                    cmd += ["--zip-out", os.path.join(zip_scratch.name, zip_name)]
                if web.keep_debug_overlays:
                    cmd.append("--debug-overlays")
                if web_microphone_enabled(web):
                    cmd.append("--microphone")
                # Lista em arquivo: centenas de --extra estouram o limite da linha de comando
                # do Windows (WinError 206 no RolimaRacer).
                extra_list = os.path.join(scratch, "extras.txt")
                with open(extra_list, "w", encoding="utf-8") as f:
                    f.write("".join(e + "\n" for e in sorted(set(extras) | set(sound_extras))))
                cmd += ["--extra-list", extra_list]
                result = subprocess.run(cmd, capture_output=True, text=True)
                packager_output.append(result.stdout)
                if result.returncode != 0:
                    raise RuntimeError(result.stderr.strip() or "empacotador falhou")
                for entry in os.listdir(os.path.join(scratch, name)):
                    shutil.move(os.path.join(scratch, name, entry), os.path.join(out, entry))

        try:
            from range_web import local_server
            with local_server.paused():  # um celular baixando seguraria arquivos da pasta
                export.export_package(_last_report, dest, build, protected=(game,))
        except export.ExportBlocked as exc:
            _tell(self, {'WARNING'}, _("%s Fix and validate again.") % tr(exc.args[0]))
            return {'CANCELLED'}
        except ValueError as exc:
            # Destino recusado (check_destination): nada foi gerado nem apagado.
            _tell(self, {'WARNING'}, tr(exc.args[0]))
            return {'CANCELLED'}
        except Exception as exc:
            _tell(self, {'WARNING'}, _("Export failed; the previous one was preserved: %s") % exc)
            return {'CANCELLED'}
        message = _("Web package generated at %s") % dest
        zip_problems = []
        if zip_scratch:
            try:
                # Copia ao lado e troca de uma vez: uma falha no meio nao trunca o ZIP anterior.
                shutil.copyfile(os.path.join(zip_scratch.name, zip_name), zip_path + ".tmp")
                os.replace(zip_path + ".tmp", zip_path)
                message += ". " + _("ZIP: %s") % zip_path
                zip_problems = _itch_warnings("".join(packager_output))
            except OSError as exc:
                zip_problems = [_("The ZIP was NOT updated; do not upload the old one: %s") % exc]
                try:
                    os.remove(zip_path + ".tmp")
                except OSError:
                    pass
            zip_scratch.cleanup()
        for problem in zip_problems:
            message += ". " + problem
        if web.auto_preflight:
            message += ". " + _merge_preflight(_last_report, dest)
        if web.open_after_export and not bpy.app.background and not _last_report.errors:
            message += ". " + _open_in_browser(dest, None)[1]
        _tell(self, {'WARNING' if _last_report.errors or zip_problems else 'INFO'}, message)
        return {'FINISHED'}


class SCENE_OT_range_web_preflight(Operator):
    """Opens the exported package in a windowless Chrome/Edge and adds what the browser saw to the report (about 15 s)"""
    bl_idname = "scene.range_web_preflight"
    bl_label = "Test package in browser"

    @classmethod
    def poll(cls, context):
        return _preflight_blocked_reason(context) is None

    def execute(self, context):
        global _last_report
        from range_web import results

        dest = bpy.path.abspath(context.scene.range_web.output_directory)
        if _last_report is None:
            _last_report = results.Report()
        message = _merge_preflight(_last_report, dest)
        _tell(self, {'WARNING' if _last_report.errors else 'INFO'}, message)
        return {'FINISHED'}


class SCENE_OT_range_web_serve(Operator):
    """Starts a local server with the exported package and opens the game in the default browser"""
    bl_idname = "scene.range_web_serve"
    bl_label = "Open in browser"

    @classmethod
    def poll(cls, context):
        return _serve_blocked_reason(context) is None

    def execute(self, context):
        dest = bpy.path.abspath(context.scene.range_web.output_directory)
        ok, message = _open_in_browser(dest, bpy.data.filepath)
        _tell(self, {'INFO' if ok else 'WARNING'}, message)
        return {'FINISHED' if ok else 'CANCELLED'}


class SCENE_OT_range_web_serve_lan(Operator):
    """Serves the exported package to the local network so a phone on the same Wi-Fi can play it. """ \
    """Anyone on this network can download the game until the server is stopped"""
    bl_idname = "scene.range_web_serve_lan"
    bl_label = "Test on phone (Wi-Fi)"

    @classmethod
    def poll(cls, context):
        return _serve_blocked_reason(context) is None

    def execute(self, context):
        from range_web import local_server
        dest = bpy.path.abspath(context.scene.range_web.output_directory)
        why = local_server.package_problem(dest, bpy.data.filepath)
        if why:
            _tell(self, {'WARNING'}, why)
            return {'CANCELLED'}
        try:
            local_server.start(dest, lan=True)
        except OSError as exc:
            _tell(self, {'WARNING'}, _("Could not start the local server: %s") % exc)
            return {'CANCELLED'}
        urls = local_server.lan_urls()
        if not urls:
            local_server.stop()
            _tell(self, {'WARNING'}, _("No local network found; connect to Wi-Fi or cable and try again."))
            return {'CANCELLED'}
        _tell(self, {'INFO'}, _("On the phone, open %s") % urls[0])
        return {'FINISHED'}


class SCENE_OT_range_web_touch_editor(Operator):
    """Opens the visual editor of the on-screen touch controls in the browser (this computer only). """ \
    """It saves touch_layout.json next to the .range"""
    bl_idname = "scene.range_web_touch_editor"
    bl_label = "Edit touch controls"

    def execute(self, context):
        import webbrowser
        from range_web import local_server, touch

        web = context.scene.range_web
        path = custom_touch_path()
        if path is None:
            _tell(self, {'WARNING'}, _("Save the .range first: the controls are saved next to it."))
            return {'CANCELLED'}
        packager = _packager_module()
        if packager is None:
            _tell(self, {'WARNING'}, _(WEB_EXPORT_BLOCKED_REASON))
            return {'CANCELLED'}
        # Arquivo com erro nao e sobrescrito: o usuario corrige ou apaga.
        if os.path.isfile(path):
            why = read_custom_touch()[1]
            if why:
                _tell(self, {'WARNING'}, why)
                return {'CANCELLED'}
        package = _package_dir(context)
        game_url = "/index.html?touch=0" if os.path.isfile(os.path.join(package, "index.html")) else ""
        page, save = _touch_editor_callbacks(packager, path, game_url, bpy.app.translations.locale or "en")
        try:
            if not os.path.isfile(path):
                start_from = web.touch_layout.lower()
                if start_from in ("custom", "none"):
                    start_from = "stick"
                save(json.dumps({"version": packager.TOUCH_FILE_VERSION,
                                 "controls": touch.preset_controls(start_from)}).encode("utf-8"))
            url = local_server.start_editor(package, page, save, path)
        except (OSError, ValueError) as exc:
            _tell(self, {'WARNING'}, _("Could not open the touch editor: %s") % exc)
            return {'CANCELLED'}
        web.touch_layout = 'CUSTOM'
        if not bpy.app.background:
            webbrowser.open(url)
        _tell(self, {'INFO'}, _("Editor open in the browser. Save the .range to keep Custom selected."))
        return {'FINISHED'}


class SCENE_OT_range_web_stop_server(Operator):
    """Stops the local server of the Web package"""
    bl_idname = "scene.range_web_stop_server"
    bl_label = "Stop server"

    def execute(self, context):
        from range_web import local_server
        local_server.stop()
        local_server.stop_editor()
        _tell(self, {'INFO'}, _("Local server stopped."))
        return {'FINISHED'}


class SCENE_OT_range_web_import_preflight(Operator):
    """Reads the preflight report (JSON) of the package in the browser and adds the results to the report"""
    bl_idname = "scene.range_web_import_preflight"
    bl_label = "Import Web preflight"

    filepath: bpy.props.StringProperty(subtype='FILE_PATH', options={'HIDDEN', 'SKIP_SAVE'})
    filter_glob: bpy.props.StringProperty(default="*.json", options={'HIDDEN'})
    # A janela Export to Web fecha para o seletor de arquivos aparecer e volta nos erros importados.
    reopen_window: bpy.props.BoolProperty(options={'HIDDEN', 'SKIP_SAVE'})

    def invoke(self, context, event):
        context.window_manager.fileselect_add(self)
        return {'RUNNING_MODAL'}

    def execute(self, context):
        global _last_report
        from range_web import preflight, results

        # Pré-voo descreve um pacote já publicado; o Exportar revalida e não o reaproveita.
        if _last_report is None:
            _last_report = results.Report()
        _last_report.findings = [f for f in _last_report.findings
                                 if f.location.get("origin") != "preflight"]
        found = preflight.load_preflight(bpy.path.abspath(self.filepath))
        for finding in found:
            finding.location["origin"] = "preflight"
        _last_report.extend(found)
        _tell(self, {'WARNING' if found else 'INFO'},
                    _("Preflight: %d problem(s).") % len(found) if found else _("Preflight found no problems."))
        if self.reopen_window and not bpy.app.background:
            bpy.ops.wm.export_to_web('INVOKE_DEFAULT', step="test", problems=True)
        return {'FINISHED'}


class SCENE_OT_range_web_locate(Operator):
    """Selects the origin of the result (scene and object)"""
    bl_idname = "scene.range_web_locate"
    bl_label = "Locate"

    index: bpy.props.IntProperty(options={'HIDDEN', 'SKIP_SAVE'})

    def execute(self, context):
        report = _last_report
        if report is None or not (0 <= self.index < len(report.findings)):
            _tell(self, {'WARNING'}, _("Stale result; validate again."))
            return {'CANCELLED'}
        loc = report.findings[self.index].location
        scene = bpy.data.scenes.get(loc.get("scene", ""))
        if scene is not None and context.screen is not None:
            context.screen.scene = scene
        scene = scene or context.scene
        ob = scene.objects.get(loc.get("object", ""))
        if ob is None:
            _tell(self, {'INFO'}, loc.get("chain") or _("Origin outside the scenes (spawn pool object)."))
            return {'FINISHED'}
        for other in scene.objects:
            other.select = False
        ob.select = True
        scene.objects.active = ob
        _tell(self, {'INFO'}, loc.get("chain", ob.name))
        return {'FINISHED'}


@bpy.app.handlers.persistent
def _stop_lan_server_on_load(*args):
    # Abrir outro arquivo nao pode deixar o jogo anterior exposto na rede.
    from range_web import local_server
    if local_server.is_lan():
        local_server.stop()
    local_server.stop_editor()  # o editor grava ao lado do .range anterior


if not any(h.__name__ == "_stop_lan_server_on_load" for h in bpy.app.handlers.load_pre):
    bpy.app.handlers.load_pre.append(_stop_lan_server_on_load)


classes = (
    RangeWebSettings,
    SCENE_OT_range_web_validate,
    SCENE_OT_range_web_locate,
    SCENE_OT_range_web_export,
    SCENE_OT_range_web_preflight,
    SCENE_OT_range_web_serve,
    SCENE_OT_range_web_serve_lan,
    SCENE_OT_range_web_touch_editor,
    SCENE_OT_range_web_stop_server,
    SCENE_OT_range_web_import_preflight,
    SCENE_PT_range_web_main,
    SCENE_PT_range_web,
)

if __name__ == "__main__":  # only for live edit.
    from bpy.utils import register_module
    register_module(__name__)
