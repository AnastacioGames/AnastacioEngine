# Coletor bpy do perfil Web (marco C, parte editor). Le o estado do .blend e monta o Snapshot
# consumido por collect.resolve. So le: nao altera dados, nao importa nem executa scripts.
# Roda no thread principal do editor; nao chamar de draw() (plano, secao 7).

import hashlib
import glob
import os

import bpy

from . import collect
from . import platform_limits
from . import rules_files
from .i18n import Msg
from .results import Report

ASSET_IMAGE = Msg("Image")
ASSET_SOUND = "Som"
ASSET_FONT = "Fonte"
ASSET_LIBRARY = "Biblioteca"


def project_root():
    """Pasta do .blend; o motor a coloca no sys.path. Vazio se o arquivo nunca foi salvo."""
    path = bpy.data.filepath
    return os.path.dirname(os.path.abspath(path)) if path else ""


def _abs(path):
    return os.path.normpath(bpy.path.abspath(path)) if path else ""


def _project_tops(root):
    if not root or not os.path.isdir(root):
        return set()
    tops = set()
    for entry in os.listdir(root):
        full = os.path.join(root, entry)
        if entry.endswith(".py"):
            tops.add(entry[:-3])
        elif os.path.isfile(os.path.join(full, "__init__.py")):
            tops.add(entry)
        elif os.path.isdir(full) and any(n.endswith(".py") for n in os.listdir(full)):
            tops.add(entry)  # pacote sem __init__.py (namespace): o Python importa igual
    return tops


def make_finder(root, seen_hashes):
    """find_module(nome) sobre a pasta do projeto: nome/__init__.py ou nome.py. Le como texto
    (nunca importa). `seen_hashes` acumula {caminho: sha256} para o hash do snapshot."""
    def find(name):
        if not root:
            return None
        rel = name.replace(".", os.sep)
        for candidate in (rel + ".py", os.path.join(rel, "__init__.py")):
            path = os.path.join(root, candidate)
            if os.path.isfile(path):
                try:
                    with open(path, "rb") as f:
                        data = f.read()
                except OSError:
                    return None
                seen_hashes[path] = hashlib.sha256(data).hexdigest()
                return path, data.decode("utf-8", errors="replace")
        return None
    return find


def _scene_objects(scenes):
    """(cena, objeto) para toda cena; depois objetos sem cena (pool de spawn). Nada e excluido
    por estar oculto ou inativo no frame inicial."""
    placed = set()
    for scene in scenes:
        for ob in scene.objects:
            placed.add(ob.name)
            yield scene.name, ob
    for ob in bpy.data.objects:
        if ob.name not in placed:
            yield "", ob


def _object_references(scene_name, ob):
    where = [scene_name or "(fora de cena)", ob.name]
    lib = getattr(ob, "library", None)
    lib_path = lib.filepath if lib else ""
    for c in ob.game.controllers:
        if c.type != 'PYTHON':
            continue
        chain = where + [c.name]
        if c.mode == 'MODULE':
            yield collect.Reference(collect.KIND_MODULE, c.module, chain, scene_name, ob.name,
                                    "Controller:%s%s" % (c.name, " @ " + lib_path if lib_path else ""))
        else:
            yield collect.Reference(collect.KIND_TEXT, c.text.name if c.text else "", chain,
                                    scene_name, ob.name,
                                    "Controller:%s%s" % (c.name, " @ " + lib_path if lib_path else ""))
    for comp in ob.game.components:
        yield collect.Reference(collect.KIND_MODULE, comp.module, where + [comp.name],
                                scene_name, ob.name, "Component:%s" % comp.name, is_module=True)


def collect_references(scenes):
    refs = []
    for scene_name, ob in _scene_objects(scenes):
        refs.extend(_object_references(scene_name, ob))
    return refs


def collect_assets():
    """[(tipo, caminho_absoluto, origem)] de arquivos externos referenciados. Ignora dados
    empacotados, gerados e sem uso (nao sobrevivem ao salvar)."""
    assets = []
    for img in bpy.data.images:
        if img.packed_file or img.source not in {'FILE', 'SEQUENCE', 'MOVIE'} or not img.filepath:
            continue
        if img.users == 0:
            continue
        assets.append((ASSET_IMAGE, _abs(img.filepath), {"datablock": "Image:" + img.name,
                                                          "chain": "Image > " + img.name}))
    for snd in bpy.data.sounds:
        if snd.packed_file or not snd.filepath or snd.users == 0:
            continue
        assets.append((ASSET_SOUND, _abs(snd.filepath), {"datablock": "Sound:" + snd.name,
                                                          "chain": "Som > " + snd.name}))
    for font in bpy.data.fonts:
        if font.packed_file or not font.filepath or font.filepath.startswith("<"):
            continue
        assets.append((ASSET_FONT, _abs(font.filepath), {"datablock": "Font:" + font.name,
                                                          "chain": "Fonte > " + font.name}))
    # UI Tree: o jogo lê o TTF do disco, então ele vai no pacote mesmo que o
    # .blend também tenha uma cópia empacotada.
    ui_fonts = {}
    for tree in bpy.data.node_groups:
        if tree.bl_idname == "RangeUITree":
            for node in tree.nodes:
                path = getattr(node, "font", "")
                if path:
                    ui_fonts.setdefault(_abs(path), "UI Tree > %s > %s" % (tree.name, node.name))
    for path, chain in sorted(ui_fonts.items()):
        assets.append((ASSET_FONT, path, {"datablock": "NodeTree:" + chain.split(" > ")[1], "chain": chain}))
    for lib in bpy.data.libraries:
        assets.append((ASSET_LIBRARY, _abs(lib.filepath), {"datablock": "Library:" + lib.name,
                                                            "chain": "Biblioteca > " + lib.name}))
    return assets


def build_snapshot(scenes, stdlib=None):
    """Retorna (Snapshot, assets, hashes_de_arquivos)."""
    root = project_root()
    seen = {}
    texts = {t.name: t.as_string() for t in bpy.data.texts}
    snapshot = collect.Snapshot(collect_references(scenes), texts=texts,
                                find_module=make_finder(root, seen),
                                project_tops=_project_tops(root), stdlib=stdlib)
    return snapshot, collect_assets(), seen


def snapshot_hash(snapshot, assets, file_hashes):
    h = hashlib.sha256()
    for ref in snapshot.references:
        h.update(repr((ref.kind, ref.target, ref.scene, ref.object)).encode("utf-8"))
    for name in sorted(snapshot.texts):
        h.update(name.encode("utf-8"))
        h.update(snapshot.texts[name].encode("utf-8"))
    for path in sorted(file_hashes):
        h.update(("%s:%s" % (path, file_hashes[path])).encode("utf-8"))
    for kind, path, _origin in assets:
        h.update(("%s:%s" % (kind, path)).encode("utf-8"))
    return h.hexdigest()


def input_map_files(root=None):
    """Mapas do Input System: o motor le <pasta do .range>/KeyMapping/*.json (KX_InputSystem)."""
    folder = os.path.join(root if root is not None else project_root(), "KeyMapping")
    if not os.path.isdir(folder):
        return []
    return sorted(os.path.join(folder, n) for n in os.listdir(folder)
                  if n.endswith(".json") and os.path.isfile(os.path.join(folder, n)))


def load_input_maps(root=None):
    """{nome do mapa: dados}; JSON ilegivel fica de fora (o motor tambem o ignora)."""
    import json
    maps = {}
    for path in input_map_files(root):
        try:
            with open(path, encoding="utf-8") as f:
                maps[os.path.splitext(os.path.basename(path))[0]] = json.load(f)
        except (OSError, ValueError):
            continue
    return maps


def collect_input_sensors(scenes):
    """[(cena, objeto, sensor, tipo, dados)] dos sensores Keyboard e Joystick, para touch.check_touch."""
    out = []
    for scene_name, ob in _scene_objects(scenes):
        for s in ob.game.sensors:
            if s.type == 'KEYBOARD':
                info = {"key": s.key, "all_keys": s.use_all_keys}
            elif s.type == 'JOYSTICK':
                info = {"event_type": s.event_type, "button": s.button_number, "stick": s.axis_number,
                        "axis": s.single_axis_number, "all_events": s.use_all_events}
            else:
                continue
            out.append((scene_name, ob.name, s.name, s.type, info))
    return out


def collect_extra_files(scenes=None, stdlib=None):
    """Arquivos do projeto para o `--extra` do empacotador: modulos .py alcancados pelos
    controllers, assets externos e os mapas KeyMapping/*.json do Input System, desde que estejam
    dentro da pasta do projeto (o caminho relativo e mantido via --extra-root). Fora dela nao ha
    caminho estavel no pacote."""
    scenes = list(scenes if scenes is not None else bpy.data.scenes)
    snapshot, assets, seen = build_snapshot(scenes, stdlib=stdlib)
    collect.resolve(snapshot)
    root = project_root()
    prefix = root + os.sep
    paths = set(seen) | {p for _kind, p, _origin in assets if os.path.isfile(p)}
    if root:
        paths |= set(input_map_files(root))
        paths |= set(_library_files(root))
        paths |= set(_voice_files(root, scenes))
    return sorted(p for p in paths if p.startswith(prefix))


def world_sound_remap(root, scratch):
    """Arquivos dos slots do World Sound (World > Sound) para o pacote Web. O runtime resolve o
    caminho do slot a partir da pasta do .range, entao na copia do jogo ele precisa ser relativo:
    dentro do projeto vira //caminho/relativo; fora dele (ex.: efeitos da engine em
    datafiles/sounds/effects) o arquivo e copiado para `scratch` com nome por hash e vai ao lado
    do .range. Retorna ({caminho absoluto: caminho // na copia}, [extras para o empacotador]).
    Arquivo inexistente fica como esta (o runtime toca silencio e avisa)."""
    import shutil
    remap, extras = {}, []
    prefix = os.path.normcase(root + os.sep) if root else None
    folder = os.path.join(scratch, "world_sounds")  # longe da copia do jogo, tambem em scratch
    for world in bpy.data.worlds:
        if world.library:
            continue  # o runtime resolve pela pasta da biblioteca; a copia principal nao a altera
        for module in getattr(world, "sound_modules", ()):
            for entry in module.sounds:
                path = _abs(entry.filepath)
                if not path or path in remap or not os.path.isfile(path):
                    continue
                if prefix and os.path.normcase(path).startswith(prefix):
                    remap[path] = "//" + os.path.relpath(path, root).replace(os.sep, "/")
                    extras.append(path)
                    continue
                with open(path, "rb") as f:
                    digest = hashlib.sha256(f.read()).hexdigest()[:24]
                name = "ws_" + digest + os.path.splitext(path)[1].lower()
                os.makedirs(folder, exist_ok=True)
                target = os.path.join(folder, name)
                if not os.path.isfile(target):
                    shutil.copy2(path, target)
                    extras.append(target)
                remap[path] = "//" + name
    return remap, extras


def _voice_files(root, scenes):
    """Falas da cutscene (evento Dialog, por caminho) e vozes dos Takes (sounds/take_*.wav)."""
    files = glob.glob(os.path.join(root, "sounds", "take_*.wav"))
    for scene in scenes:
        # Cenas sem cutscene (ex.: arquivos antigos) têm cutscene_settings vazio.
        settings = getattr(scene, "cutscene_settings", None)
        for sequence in (settings.sequences if settings else ()):
            for event in sequence.events:
                path = event.dialog_audio_path
                if event.type == 'DIALOG' and path and not path.startswith("slot:"):
                    full = _abs(path)
                    if os.path.isfile(full):
                        files.append(full)
    return files


def _library_files(root):
    """.range/.blend do projeto que o jogo pode abrir por LibLoad (o caminho costuma ser montado
    no script, então a análise estática não acha todos). O arquivo principal já vai no pacote."""
    main = os.path.realpath(bpy.data.filepath) if bpy.data.filepath else ""
    out = []
    for folder, dirs, files in os.walk(root):
        dirs[:] = [d for d in dirs if not d.startswith(".") and d != "__pycache__"]
        if folder != root and ("index.html" in files or any(f.lower().endswith(".exe") for f in files)):
            dirs[:] = []  # pacote já exportado (Web ou desktop) dentro do projeto
            continue
        for name in files:
            if os.path.splitext(name)[1].lower() in (".range", ".blend", ".rasec"):
                path = os.path.join(folder, name)
                if os.path.realpath(path) != main:
                    out.append(path)
    return out


def collect_report(scenes=None, stdlib=None, touch_layout=None):
    """Coleta e resolve. `scenes` None = todas as cenas do arquivo. Retorna Report (sem regras
    de renderizacao/midia, que pertencem a marcos posteriores). Com `touch_layout`, inclui o aviso
    de entrada que o controle na tela nao aperta (WEB-INPUT-001)."""
    scenes = list(scenes if scenes is not None else bpy.data.scenes)
    snapshot, assets, file_hashes = build_snapshot(scenes, stdlib=stdlib)
    # Referencia do runtime a um Text/modulo so e "necessaria" se o objeto existe no pacote;
    # como nada e excluido por estar oculto, todas contam como requeridas.
    report = Report(snapshot_hash(snapshot, assets, file_hashes))
    findings, _visited = collect.resolve(snapshot)
    report.extend(findings)
    # Asset fora da pasta do projeto (ou symlink que escapa) nao entra no pacote: PKG-005.
    report.extend(collect.check_assets(assets, os.path.isfile, roots=(project_root(),)))
    report.extend(_check_package_files(project_root(), assets, file_hashes))
    report.extend(platform_limits.check_scenes(scenes, snapshot.texts))
    if touch_layout is not None:
        from . import touch
        report.extend(touch.check_touch(touch_layout, collect_input_sensors(scenes),
                                        load_input_maps() if project_root() else {}))
    return report


def _check_package_files(root, assets, module_files):
    """Destinos virtuais (colisao/caixa: PKG-005/006) e tipo de arquivo (PKG-008/009) do que
    entra no pacote: modulos alcancados e assets dentro da pasta do projeto."""
    if not root:
        return []
    prefix = root + os.sep
    paths = set(module_files) | {p for _kind, p, _origin in assets if os.path.isfile(p)}
    inside = sorted(p for p in paths if p.startswith(prefix))
    findings = rules_files.check_destinations(
        [(p[len(prefix):].replace(os.sep, "/"), p) for p in inside])
    for p in inside:
        try:
            with open(p, "rb") as f:
                head = f.read(4)
        except OSError:
            continue  # ilegivel: o empacotador reporta
        findings.extend(rules_files.check_file_kind(os.path.basename(p), head, source=p))
    return findings
