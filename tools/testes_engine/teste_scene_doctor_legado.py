"""Teste em background das regras de arquivo antigo do Scene Doctor.

Uso: python tools/testes_engine/teste_scene_doctor_legado.py
- confere CURRENT_RANGE_VERSION do script com BKE_blender_version.h;
- abre artifacts/testes/legado/legado.blend (UPBGE) e b.range (1.6.120) no motor e confere as regras.
"""
import os, re, subprocess, sys, tempfile

RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
EXE = os.path.join(RAIZ, "build", "bin", "AnastacioEngine.exe")
DOC = os.path.join(RAIZ, "source", "release", "scripts", "startup", "bl_operators", "anastacio_scene_doctor.py")
HDR = os.path.join(RAIZ, "source", "source", "blender", "blenkernel", "BKE_blender_version.h")
DIR = os.path.join(RAIZ, "artifacts", "testes", "legado")

falhas = []
def conferir(ok, msg):
    print(("OK    " if ok else "FALHA ") + msg)
    if not ok:
        falhas.append(msg)

h = open(HDR, encoding="utf-8", errors="replace").read()
v = tuple(int(re.search(r"#define %s\s+(\d+)" % n, h).group(1)) for n in ("RANGE_VERSION", "RANGE_SUBVERSION", "RANGE_MINSUBVERSION"))
m = re.search(r"CURRENT_RANGE_VERSION = \((\d+), (\d+), (\d+)\)", open(DOC, encoding="utf-8").read())
conferir(m is not None and tuple(map(int, m.groups())) == v, "CURRENT_RANGE_VERSION %s == BKE_blender_version.h %s" % (m.groups() if m else None, v))

PROBE = r'''
import bpy, importlib, json, sys
mod = importlib.import_module("bl_operators.anastacio_scene_doctor")
sc = bpy.context.scene
out = {"rv": list(bpy.data.range_version), "uv": list(bpy.data.upbge_version), "legacy": mod._file_is_legacy(), "rules": {}}
objs = mod._scene_objects(sc)
for r in (mod.rule_legacy_shadow_bias, mod.rule_legacy_auto_static_batch, mod.rule_legacy_capsule,
          mod.rule_legacy_fixed_timestep, mod.rule_legacy_world, mod.rule_legacy_materials):
    iss = r(sc, objs)
    entry = {"n": len(iss), "fix": bool(iss and iss[0].fix)}
    if entry["fix"]:
        undo = iss[0].fix()
        entry["fixed_gone"] = len(r(sc, objs)) == 0
        undo()
        entry["reverted_back"] = len(r(sc, objs)) == 1
    out["rules"][r.__name__] = entry
print("PROBE:" + json.dumps(out))
'''

def sondar(arquivo):
    with tempfile.NamedTemporaryFile("w", suffix=".py", delete=False, encoding="utf-8") as f:
        f.write(PROBE)
        sp = f.name
    try:
        r = subprocess.run([EXE, "-b", arquivo, "-P", sp], capture_output=True, text=True, timeout=120)
    finally:
        os.unlink(sp)
    for ln in r.stdout.splitlines():
        if ln.startswith("PROBE:"):
            import json
            return json.loads(ln[6:])
    print(r.stdout[-1500:], r.stderr[-800:])
    return None

if not os.path.isdir(DIR):
    print("Arquivos de teste ausentes (artifacts/ não vai para o git): só a checagem de versão foi feita.")
elif not os.path.exists(EXE):
    conferir(False, "AnastacioEngine.exe não encontrado em build/bin")
else:
    a = sondar(os.path.join(DIR, "legado.blend"))
    conferir(a is not None, "arquivo UPBGE abre e a sonda roda")
    if a:
        conferir(a["rv"] == [0, 0, 0] and a["uv"][0] == 2, "UPBGE lê range_version 0.0.0 e upbge_version 2.x: %s %s" % (a["rv"], a["uv"]))
        conferir(a["legacy"], "UPBGE é tratado como legado")
        r = a["rules"]
        conferir(r["rule_legacy_shadow_bias"]["n"] == 1 and r["rule_legacy_shadow_bias"].get("fixed_gone") and r["rule_legacy_shadow_bias"].get("reverted_back"), "bias da sombra: achado, troca e reversão")
        conferir(r["rule_legacy_fixed_timestep"]["n"] == 1 and not r["rule_legacy_fixed_timestep"]["fix"], "Fixed Timestep: só nota")
    b = sondar(os.path.join(DIR, "b.range"))
    conferir(b is not None, "arquivo 1.6.120 abre e a sonda roda")
    if b:
        r = b["rules"]
        conferir(b["legacy"] and b["rv"] == [1, 6, 120], "1.6.120 é legado: %s" % b["rv"])
        sb = r["rule_legacy_auto_static_batch"]
        conferir(sb["n"] == 1 and sb.get("fixed_gone") and sb.get("reverted_back"), "Auto Static Batch: achado, troca e reversão")
        conferir(r["rule_legacy_shadow_bias"]["n"] == 0, "bias da sombra não acusa onde já foi ajustado")

print("\n%d falha(s)" % len(falhas))
sys.exit(1 if falhas else 0)
