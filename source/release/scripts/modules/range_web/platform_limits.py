# Resources that are off or different in the Web and Android exports (Android runs the Web runtime or
# the same GL ES paths). One table for the notes in the editor panels and for the export report.
# Only what the engine code shows: GPU_material_ssgi_slot, GPU_material_velocity_layout_slot,
# KX_2DFilterManager, RAS_2DFilterManager, KX_LightProbe and LA_Launcher.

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
    "taa": (SEVERITY_INFO, "Web/Android: TAA may blur motion",
            "TAA only follows the camera on Web and Android: moving objects may blur.", ""),
    "clouds": (SEVERITY_INFO, "Web/Android: clouds cost more",
               "Volumetric clouds cost more GPU on Web and Android.", ""),
    "probe_volume": (SEVERITY_INFO, "Web/Android: may be darker",
                     "Light Probe Volume may be darker, or off, on devices without half float render targets.", ""),
    "previous_texture": (SEVERITY_WARNING, "Web/Android: bgl_PreviousTexture is off",
                         "bgl_PreviousTexture is not available on Web and Android.",
                         "Make the filter work without the previous frame."),
    "loading_screen": (SEVERITY_INFO, "Desktop player only", "", ""),
}


def draw_note(layout, key):
    """One line under the option that was turned on."""
    severity, note, _message, _fix = LIMITS[key]
    layout.label(text=_(note), icon='ERROR' if severity == SEVERITY_WARNING else 'INFO')


def finding(key, source, evidence=EVIDENCE_CONFIRMED):
    severity, _note, message, fix = LIMITS[key]
    return Finding("WEB-LIMIT-001", severity, evidence, Msg(message), fix=fix,
                   location={"source": source}, capability=key)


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
    for name in sorted(texts):
        # A text in the file is not proof that the filter runs: potential, and comments do not count.
        if "bgl_PreviousTexture" in re.sub(r"//[^\n]*|/\*.*?\*/", "", texts[name], flags=re.S):
            found.append(finding("previous_texture", "Text:" + name, EVIDENCE_POTENTIAL))
    return found
