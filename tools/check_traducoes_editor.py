"""Confere dentro do editor se as traducoes novas de range_web saem de verdade na UI.

Uso (Linux ou Windows, com o editor do pacote e os modulos da branch em 2.79/scripts/modules/range_web):
    AnastacioEngine -b --factory-startup --python tools/check_traducoes_editor.py

Duas conferencias, em pt_BR, es e ru_RU:
1. cada texto de translations_gaps e translations_addons passa por pgettext_iface; conta os que continuam em ingles;
2. ativa os addons MeasureIt, Node Wrangler e importadores/exportadores e conta os textos de UI deles que ficam em ingles.
Em 2.79 a traducao so vale com use_international_fonts ligado; o script liga.
Linhas "RESULT" trazem os numeros. Sobras de identificadores internos (gladvance, bl_idname...) sao esperadas.
"""
import sys
import bpy
import addon_utils
from bpy.app.translations import pgettext_iface as T

sys.path.insert(0, "")
from range_web import translations as R, translations_gaps as G, translations_addons as A

R.register()
LANGS = (("pt_BR", "PT_BR"), ("es", "ES"), ("ru_RU", "RU"))


def idioma(lang):
    s = bpy.context.user_preferences.system
    s.language = lang
    s.use_international_fonts = True
    s.use_translate_interface = True


for lang, attr in LANGS:
    idioma(lang)
    sem, outra, total = [], 0, 0
    for mod in (G, A):
        for en, tr in getattr(mod, attr).items():
            total += 1
            got = T(en)
            if got == en and tr != en:
                sem.append(en)
            elif got != tr:
                outra += 1  # ja existe outra traducao em catalogo anterior (setdefault: o primeiro vence)
    print("RESULT tabelas", lang, "total", total, "sem traducao", len(sem), "outra traducao valida", outra)

alvo = ["measureit", "node_wrangler", "io_scene_fbx", "io_scene_obj", "io_scene_x3d",
        "io_import_images_as_planes", "io_anim_nuke_chan", "io_export_after_effects"]
mods = {m.__name__ for m in addon_utils.modules()}
alvo = [m for m in alvo if m in mods]
for m in alvo:
    addon_utils.enable(m, default_set=False)
textos = set()
for base in (bpy.types.Panel, bpy.types.Operator, bpy.types.Menu, bpy.types.PropertyGroup, bpy.types.AddonPreferences):
    for c in base.__subclasses__():
        if not any(("." + m) in (c.__module__ or "") or (c.__module__ or "").startswith(m) for m in alvo):
            continue
        for a in ("bl_label", "bl_description"):
            v = getattr(c, a, None)
            if isinstance(v, str) and v.strip():
                textos.add(v)
        for p in c.bl_rna.properties:
            for v in (p.name, p.description):
                if v and v.strip():
                    textos.add(v)
for lang, _ in LANGS:
    idioma(lang)
    iguais = sorted(t for t in textos if T(t) == t)
    print("RESULT addons", lang, "textos", len(textos), "em ingles", len(iguais))
    print("   em ingles:", ", ".join(iguais))
