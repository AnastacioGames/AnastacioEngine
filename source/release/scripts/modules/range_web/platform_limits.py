# Resources that are off or different in the Web and Android exports (Android runs the Web runtime or
# the same GL ES paths). One table for the notes in the editor panels and for the export report.
# Only what the engine code shows: GPU_material_ssgi_slot, GPU_material_velocity_layout_slot,
# KX_2DFilterManager, RAS_2DFilterManager, KX_LightProbe, LA_Launcher, KX_PlanarReflector,
# KX_PyNetwork and WITH_CODEC_FFMPEG=OFF (CMakePresets.json). The game compositor has no
# Web branch, so it has no entry.

import re

from .i18n import Msg, _, tr
from .results import EVIDENCE_CONFIRMED, EVIDENCE_POTENTIAL, SEVERITY_INFO, SEVERITY_WARNING, Finding

# key: (severity, short note for the panel, report message, how to deal with it)
LIMITS = {
    "ssgi": (SEVERITY_WARNING, "Web/Android: SSGI is off",
             "Native SSGI is off on Web and Android.",
             "Use baked lighting or a Light Probe Volume for those platforms."),
    "ssao": (SEVERITY_INFO, "Web/Android: simpler SSAO",
             "Ambient Occlusion uses a simpler method on Web and Android and looks different.", ""),
    "dof": (SEVERITY_INFO, "Web/Android: DOF costs more",
            "Depth of Field runs at full resolution on Web and Android and costs more GPU.", ""),
    "env_hdri": (SEVERITY_INFO, "Web/Android: big image costs memory",
                 "An image environment in the World (background, reflection and ambient light) uses a large texture "
                 "and extra shader work: it costs more on Web and Android.",
                 "Use a smaller image or a plain World color for those platforms."),
    "taa": (SEVERITY_INFO, "Web/Android: TAA may blur motion",
            "TAA only follows the camera on Web and Android: moving objects may blur.", ""),
    "clouds": (SEVERITY_INFO, "Web/Android: clouds cost more",
               "Volumetric clouds cost more GPU on Web and Android.", ""),
    "probe_volume": (SEVERITY_INFO, "Web/Android: may be darker",
                     "Light Probe Volume costs more GPU per pixel, may use one light sample per object on materials with "
                     "many textures, and may be darker, or off, without half float render targets.", ""),
    "previous_texture": (SEVERITY_WARNING, "Web/Android: bgl_PreviousTexture is off",
                         "bgl_PreviousTexture is not available on Web and Android.",
                         "Make the filter work without the previous frame."),
    "tessellation": (SEVERITY_WARNING, "Web/Android: no tessellation",
                     "Material tessellation is off on Web and Android: the mesh is drawn without relief.",
                     "Model the relief in the mesh for those platforms."),
    "loading_screen": (SEVERITY_INFO, "Desktop player only", "", ""),
    "video": (SEVERITY_WARNING, "Web/Android: video does not play",
              "Video playback is not available on Web and Android.",
              "Use an image sequence or an animation for those platforms."),
    "planar": (SEVERITY_INFO, "",
               "Planar Reflection captures in 8 bit on Web and Android: bright values are clipped.", ""),
    "steam": (SEVERITY_WARNING, "Web/Android: Steam is not available",
              "Steam is not available on Web and Android.",
              "Offer LAN or another way to play on those platforms."),
}


def draw_note(layout, key):
    """One line under the option that was turned on."""
    severity, note, _message, _fix = LIMITS[key]
    layout.label(text=_(note), icon='ERROR' if severity == SEVERITY_WARNING else 'INFO')


def finding(key, source, evidence=EVIDENCE_CONFIRMED):
    severity, _note, message, fix = LIMITS[key]
    return Finding("WEB-LIMIT-001", severity, evidence, Msg(message), fix=fix,
                   location={"source": source}, capability=key)


def component_limit(comp):
    """Key in LIMITS for a Python component that does not work there, or None."""
    if comp.module == "anastacio_video":
        return "video"
    if comp.module.startswith("anastacio_network"):
        prop = comp.properties.get("enable_steam")
        if prop is not None and prop.value:
            return "steam"
    return None


def _uses_planar(ob):
    for slot in ob.material_slots:
        mat = slot.material
        if mat is None or not mat.use_nodes or mat.node_tree is None:
            continue
        # Like the converter: only the top level of the tree, and the first node found.
        node = next((n for n in mat.node_tree.nodes if n.type == 'PLANAR_REFLECTION'), None)
        if node is not None and getattr(node.inputs.get("Enable"), "default_value", False):
            return True
    return False


# A Python comment, skipping strings (group 1) so a "#" inside one does not cut the line.
_COMMENT = re.compile(r'''("""(?:\\[\s\S]|[^\\])*?"""|\'\'\'(?:\\[\s\S]|[^\\])*?\'\'\'|"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*')|#[^\n]*''')

# Calls in a script that point to a limit: (key, pattern).
_TEXT_LIMITS = (
    ("video", r"\b(?:VideoFFmpeg|ImageFFmpeg)\b"),
    ("steam", r"\bnetwork\.steam\b|\bnetwork[ \t]+import\b.*\bsteam\b"),
)


def check_scenes(scenes, texts):
    """Findings for what is turned on in `scenes` (bpy scenes) and `texts` ({name: code})."""
    found = []
    for scene in scenes:
        where = "Scene:" + scene.name
        if getattr(scene, "ae_ssgi_use", False):
            found.append(finding("ssgi", where))
        effects = getattr(scene, "scenefx_settings", None)
        if effects is not None:
            if effects.use_ssao and effects.ssao:
                found.append(finding("ssao", where))
            if effects.use_taa:
                found.append(finding("taa", where))
        weather = getattr(scene.world, "weather_settings", None)
        if weather is not None and weather.use_volumetric_clouds:
            found.append(finding("clouds", "World:" + scene.world.name))
        for ob in scene.objects:
            if ob.type == 'CAMERA' and ob.data.game_fx.use_dof:
                found.append(finding("dof", "Camera:" + ob.data.name))
            if getattr(ob, "ae_probe_volume", False):
                found.append(finding("probe_volume", "Object:" + ob.name))
            if ob.type in {'MESH', 'META'} and _uses_planar(ob):
                found.append(finding("planar", "Object:" + ob.name))
            if any(slot.material is not None and slot.material.game_settings.tessellation_level > 0
                   for slot in ob.material_slots):
                found.append(finding("tessellation", "Object:" + ob.name))
            for comp in ob.game.components:
                key = component_limit(comp)
                if key:
                    found.append(finding(key, "Object:" + ob.name))
    for name in sorted(texts):
        # A text in the file is not proof that the filter runs: potential, and comments do not count.
        if "bgl_PreviousTexture" in re.sub(r"//[^\n]*|/\*.*?\*/", "", texts[name], flags=re.S):
            found.append(finding("previous_texture", "Text:" + name, EVIDENCE_POTENTIAL))
        code = _COMMENT.sub(lambda m: m.group(1) or "", texts[name])
        for key, pattern in _TEXT_LIMITS:
            if re.search(pattern, code):
                found.append(finding(key, "Text:" + name, EVIDENCE_POTENTIAL))
    return found
