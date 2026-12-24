# ##### BEGIN GPL LICENSE BLOCK #####
#
#  This program is free software; you can redistribute it and/or
#  modify it under the terms of the GNU General Public License
#  as published by the Free Software Foundation; either version 2
#  of the License, or (at your option) any later version.
#
# ##### END GPL LICENSE BLOCK #####

"""Game > Performance > Scene Doctor: looks at the open scene before playing and lists what will cost
load time, memory or frame time (big textures, heavy meshes without LoD, static objects outside the
Static Batch, triangle-mesh physics on moving bodies, big shadow buffers, big sounds, scripts that run
every frame). Each issue can select its objects and, when the change is safe, fix them in one click.

Rules are plain functions in RULES: rule(scene) returns a list of Issue; Issue.fix, when set, applies
the change. New checks only need a new function in that list."""

import json
import math
import os
import time

import bpy
from bpy.app.translations import pgettext_tip as tip_
from bpy.app.handlers import persistent
from bpy.props import BoolProperty, IntProperty, StringProperty
from bpy.types import Operator, Panel

SEVERITY_ORDER = {'HIGH': 0, 'MEDIUM': 1, 'LOW': 2}
SEVERITY_ICON = {'HIGH': 'ERROR', 'MEDIUM': 'INFO', 'LOW': 'DOT'}

TEXTURE_BIG = 2048
TEXTURE_HUGE = 4096
MESH_HEAVY_TRIS = 50000
MESH_HUGE_TRIS = 200000
STATIC_TRIMESH_DENSE_TRIS = 20000
SHADOW_BUFFER_MAX = 2048
SHADOW_LAMPS_MANY = 4
SOUND_BIG_BYTES = 2 * 1024 * 1024
SOUND_STREAM_BYTES = 5 * 1024 * 1024


class Issue:
    __slots__ = ("rule", "key", "severity", "title", "detail", "objects", "fix")

    def __init__(self, rule, key, severity, title, detail="", objects=(), fix=None):
        self.rule = rule
        self.key = key
        self.severity = severity
        self.title = title
        self.detail = detail
        self.objects = list(objects)
        self.fix = fix

    def ident(self):
        return "%s:%s" % (self.rule, self.key)


# Last run: issues shown in the panel, the ones the user chose to ignore during this session, and the
# fixes applied (title, revert function) so they can be undone one by one.
_issues = []
_ignored = set()
_applied = []
_last_scene = ""
# sugestoes.json of a Game Trace run (tools/debug/relatorio_trace.py), read again at every check.
_trace_path = ""


def _scene_objects(scene):
    """Every object of the scene: inactive layers hold what AddObject spawns during the game."""
    return list(scene.objects)


def _active_objects(scene, objects):
    layers = scene.layers
    return [ob for ob in objects if any(a and b for a, b in zip(ob.layers, layers))]


def _mesh_tris(mesh):
    return sum(len(p.vertices) - 2 for p in mesh.polygons)


def _subsurf_levels(ob):
    return sum(m.levels for m in ob.modifiers if m.type == 'SUBSURF' and m.show_viewport)


def _is_pot(n):
    return n > 0 and (n & (n - 1)) == 0


def _node_images(tree, images, visited):
    if tree is None or tree in visited:
        return
    visited.add(tree)
    for node in tree.nodes:
        image = getattr(node, "image", None)
        if image is not None:
            images.add(image)
        texture = getattr(node, "texture", None)
        if texture is not None and getattr(texture, "image", None) is not None:
            images.add(texture.image)
        if node.type == 'GROUP':
            _node_images(node.node_tree, images, visited)


def _scene_images(objects):
    """Images reached by the materials of the given objects: texture slots and node trees."""
    images = {}
    for ob in objects:
        for slot in ob.material_slots:
            ma = slot.material
            if ma is None:
                continue
            found = set()
            visited = set()
            for tslot in ma.texture_slots:
                if tslot and tslot.texture and getattr(tslot.texture, "image", None) is not None:
                    found.add(tslot.texture.image)
            if ma.use_nodes:
                _node_images(ma.node_tree, found, visited)
            for image in found:
                images.setdefault(image, set()).add(ob)
    return images


def _has_logic(ob):
    game = ob.game
    return bool(game.actuators) or bool(game.components) or any(c.type == 'PYTHON' for c in game.controllers)


def _is_animated(ob):
    ad = ob.animation_data
    return ad is not None and (ad.action is not None or len(ad.drivers) > 0)


def _vram_mb(w, h):
    return w * h * 4 * 4 / 3 / (1024 * 1024)


# ---------------------------------------------------------------------------
# Rules

def rule_textures(scene, objects):
    issues = []
    npot = []
    for image, users in _scene_images(objects).items():
        if image.type in {'RENDER_RESULT', 'COMPOSITING'}:
            continue
        w, h = image.size[0], image.size[1]
        if w == 0 or h == 0:
            continue
        side = max(w, h)
        if side > TEXTURE_BIG:
            issues.append(Issue(
                "texture_big", image.name, 'HIGH' if side >= TEXTURE_HUGE else 'MEDIUM',
                tip_("Texture %s is %dx%d") % (image.name, w, h),
                tip_("About %.0f MB of video memory without compression. %d or less is usually enough "
                     "for game objects.") % (_vram_mb(w, h), TEXTURE_BIG),
                sorted(users, key=lambda o: o.name)))
        if not (_is_pot(w) and _is_pot(h)):
            npot.append(image)
    if npot:
        names = ", ".join(sorted(i.name for i in npot)[:8])
        issues.append(Issue(
            "texture_npot", "all", 'LOW',
            tip_("%d texture(s) with size not a power of two") % len(npot),
            tip_("They cannot be stored compressed (DDS) and some GPUs resize them at load: %s") % names))
    return issues


def _lod_auto():
    from bl_operators import anastacio_lod_auto
    return anastacio_lod_auto


def _collision_proxy():
    from bl_operators import anastacio_collision_proxy
    return anastacio_collision_proxy


def rule_heavy_meshes(scene, objects):
    issues = []
    seen = {}
    for ob in objects:
        if ob.type != 'MESH' or ob.data is None:
            continue
        # Objects with LoD, and the hidden levels themselves, are already handled.
        if len(ob.lod_levels) > 1 or _lod_auto().TAG in ob:
            continue
        mesh = ob.data
        if mesh not in seen:
            seen[mesh] = _mesh_tris(mesh)
        tris = seen[mesh] * (4 ** _subsurf_levels(ob))
        if tris < MESH_HEAVY_TRIS:
            continue
        detail = tip_("No LoD levels; it is drawn with all triangles at any distance.")
        if _subsurf_levels(ob):
            detail += " " + tip_("Subdivision Surface multiplies the mesh at game start.")
        lod = _lod_auto()
        reason = lod._skip_reason(ob)
        fix = None
        if reason is None:
            detail += " " + tip_("Fix generates LoD levels (Generate LODs).")

            def fix(ob=ob):
                lod.generate(bpy.context.scene, [ob])

                def revert():
                    lod.clear_generated(bpy.context.scene, ob)
                return revert
        else:
            detail += " " + tip_("Generate LODs leaves it out (%s).") % tip_(reason)
        issues.append(Issue(
            "mesh_heavy", ob.name, 'HIGH' if tris >= MESH_HUGE_TRIS else 'MEDIUM',
            tip_("%s has about %d triangles") % (ob.name, tris), detail, [ob], fix))
    return issues


def _static_batch_candidate(ob):
    if ob.type != 'MESH' or ob.use_static_batch:
        return False
    game = ob.game
    if game.physics_type not in {'STATIC', 'NO_COLLISION'}:
        return False
    if game.use_destruction or game.use_explosive or game.use_deform:
        return False
    if _is_animated(ob) or ob.parent is not None:
        return False
    if any(m.type in {'ARMATURE', 'MESH_DEFORM', 'HOOK'} for m in ob.modifiers):
        return False
    if ob.data.shape_keys is not None:
        return False
    # A LoD switch replaces the mesh of a batched object; keep them apart until that is handled.
    if len(ob.lod_levels) > 1:
        return False
    return True


def rule_static_batch(scene, objects):
    active = _active_objects(scene, objects)
    candidates = [ob for ob in active if _static_batch_candidate(ob)]
    safe = [ob for ob in candidates if not _has_logic(ob)]
    with_logic = [ob for ob in candidates if _has_logic(ob)]
    batched = sum(1 for ob in active if ob.type == 'MESH' and ob.use_static_batch)
    if not safe or len(safe) + batched < 2:
        return []

    groups = {}
    for ob in safe:
        ma = next((slot.material for slot in ob.material_slots if slot.material), None)
        groups.setdefault(ma.name if ma else "(no material)", []).append(ob)

    issues = []
    for name, obs in sorted(groups.items(), key=lambda g: -len(g[1])):
        if len(obs) < 2:
            continue  # one object per material: the batch would not save a draw call
        def fix(obs=obs):
            for ob in obs:
                ob.use_static_batch = True

            def revert():
                for ob in obs:
                    ob.use_static_batch = False
            return revert
        detail = (tip_("They never move: Static Batch draws them together in one draw call instead of %d. "
                       "Check that no script moves them before fixing.") % len(obs))
        issues.append(Issue(
            "static_batch", name, 'MEDIUM' if len(obs) >= 10 else 'LOW',
            tip_("%d static object(s) with %s outside the Static Batch") % (len(obs), name), detail,
            sorted(obs, key=lambda o: o.name), fix))
    if with_logic:
        issues.append(Issue(
            "static_batch_logic", "all", 'LOW',
            tip_("%d static object(s) with logic left out of the Static Batch") % len(with_logic),
            tip_("They have logic bricks, scripts or components. Mark them by hand only if they never move."),
            sorted(with_logic, key=lambda o: o.name)))
    return issues


def rule_physics_shapes(scene, objects):
    issues = []
    for ob in objects:
        if ob.type != 'MESH':
            continue
        game = ob.game
        trimesh = game.use_collision_bounds and game.collision_bounds_type == 'TRIANGLE_MESH'
        if game.physics_type in {'DYNAMIC', 'RIGID_BODY', 'SOFT_BODY', 'CHARACTER'} and trimesh:
            def fix(ob=ob):
                ob.game.collision_bounds_type = 'CONVEX_HULL'

                def revert():
                    ob.game.collision_bounds_type = 'TRIANGLE_MESH'
                return revert
            issues.append(Issue(
                "physics_moving_trimesh", ob.name, 'HIGH',
                tip_("%s moves with Triangle Mesh collision") % ob.name,
                tip_("Triangle Mesh is meant for static scenery; on a moving body it is slow and collides "
                     "badly. Convex Hull keeps the shape close and is much cheaper."), [ob], fix))
        elif game.physics_type == 'STATIC' and (trimesh or not game.use_collision_bounds):
            tris = _mesh_tris(ob.data) * (4 ** _subsurf_levels(ob))
            if tris >= STATIC_TRIMESH_DENSE_TRIS:
                proxy = _collision_proxy()
                reason = proxy.skip_reason(scene, ob)
                detail = tip_("A simpler invisible collision mesh (or a box) would make physics cheaper.")
                fix = None
                if reason is None:
                    detail += " " + tip_("Fix makes a decimated collision proxy; scripts that compare the hit object by name see %s_COL.") % ob.name

                    def fix(ob=ob):
                        proxy.make_proxy(bpy.context.scene, ob)

                        def revert():
                            proxy.clear(bpy.context.scene, ob)
                        return revert
                elif reason not in {"is a proxy", "has a proxy"}:
                    detail += " " + tip_("Collision proxies leave it out (%s).") % tip_(reason)
                if reason in {"is a proxy", "has a proxy"}:
                    continue
                issues.append(Issue(
                    "physics_dense_static", ob.name, 'LOW',
                    tip_("%s collides with all its %d triangles") % (ob.name, tris), detail, [ob], fix))
    return issues


# Primitive suggestions intentionally use closed, undeformed, single-shell meshes only.
COLLISION_PRIMITIVE_MIN_FIT = 0.85


def _collision_primitive_excluded(ob):
    if (ob.type != 'MESH' or ob.data is None or ob.library or ob.data.library or
            ob.mode != 'OBJECT' or ob.data.shape_keys or
            any(m.show_viewport or m.show_render for m in ob.modifiers)):
        return True
    game = ob.game
    if (game.physics_type not in {'STATIC', 'DYNAMIC', 'RIGID_BODY'} or
            not game.use_collision_bounds or
            game.collision_bounds_type not in {'TRIANGLE_MESH', 'CONVEX_HULL'} or
            game.use_collision_compound or
            getattr(game, 'collision_bound', None)):
        return True
    # Native chassis, wrappers/components and their children must retain authored collision.
    owner = ob
    while owner is not None:
        settings = owner.game
        if (getattr(settings, 'is_vehicle', False) or
                getattr(settings, 'use_destruction', False) or
                settings.physics_type in {'CHARACTER', 'SOFT_BODY'} or
                settings.use_collision_compound or
                getattr(owner, 'vehicle_wheels', ())):
            return True
        identifiers = [('%s.%s' % (getattr(c, 'module', ''), c.name)).lower()
                       for c in settings.components]
        identifiers.extend(('%s.%s' % (c.name, getattr(c, 'module', ''))).lower()
                           for c in settings.controllers if c.type == 'PYTHON')
        if any('vehicle' in name or 'destruct' in name for name in identifiers):
            return True
        owner = owner.parent
    return False


def _collision_primitive_vehicle_parts():
    return {wheel.object for owner in bpy.data.objects
            for wheel in getattr(owner, 'vehicle_wheels', ()) if wheel.object is not None}


def _collision_primitive_fit(ob, vehicle_parts=None):
    """Return (type, volume fit), or None. Never changes the mesh or its settings."""
    import bmesh
    import math

    if vehicle_parts is None:
        vehicle_parts = _collision_primitive_vehicle_parts()
    if ob in vehicle_parts or _collision_primitive_excluded(ob):
        return None
    # Column lengths include parent scale; shear is not representable by these shapes.
    basis = ob.matrix_world.to_3x3()
    scales = [basis.col[i].length for i in range(3)]
    if any(not math.isfinite(s) or s < 1e-8 for s in scales):
        return None
    if any(abs(basis.col[i].dot(basis.col[j])) > 1e-5 * scales[i] * scales[j]
           for i, j in ((0, 1), (0, 2), (1, 2))):
        return None
    bm = bmesh.new()
    try:
        bm.from_mesh(ob.data)
        if (not bm.faces or not bm.verts or
                any(not e.is_manifold for e in bm.edges) or
                any(not v.link_edges for v in bm.verts)):
            return None
        # Disconnected/overlapping shells can fake a good fill ratio.
        reached = {next(iter(bm.verts))}
        pending = list(reached)
        while pending:
            for edge in pending.pop().link_edges:
                for vertex in edge.verts:
                    if vertex not in reached:
                        reached.add(vertex)
                        pending.append(vertex)
        if len(reached) != len(bm.verts):
            return None
        bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
        volume = abs(bm.calc_volume(signed=True)) * scales[0] * scales[1] * scales[2]
        raw = [tuple(v.co) for v in bm.verts]
    finally:
        bm.free()
    lo = [min(v[i] for v in raw) for i in range(3)]
    hi = [max(v[i] for v in raw) for i in range(3)]
    center = [(a + b) * 0.5 for a, b in zip(lo, hi)]
    dimensions = [(hi[i] - lo[i]) * scales[i] for i in range(3)]
    if (not math.isfinite(volume) or volume <= 0 or
            any(not math.isfinite(d) or d < 1e-8 for d in dimensions)):
        return None
    x, y, z = dimensions
    points = [tuple((v[i] - center[i]) * scales[i] for i in range(3)) for v in raw]
    candidates = [('BOX', x * y * z)]
    tolerance = 1.00002  # floating-point containment, not a shape-fitting allowance
    uniform = max(scales) - min(scales) <= max(scales) * 1e-5
    radius = max(dimensions) * 0.5
    # Sphere stays centered at the origin in this engine and uses the authored radius.
    if (uniform and max(abs(center[i] * scales[i]) for i in range(3)) <= radius * 1e-5 and
            abs(ob.game.radius * scales[0] - radius) <= radius * 1e-5 and
            all(sum(a * a for a in p) <= radius * radius * tolerance for p in points)):
        candidates.append(('SPHERE', 4.0 / 3.0 * math.pi * radius ** 3))
    # Bullet Z cylinder permits elliptical scaling, but only circular XY fits are considered here.
    radial = max(x, y) * 0.5
    if abs(scales[0] - scales[1]) <= max(scales[:2]) * 1e-5:
        if all(p[0] ** 2 + p[1] ** 2 <= radial ** 2 * tolerance for p in points):
            candidates.append(('CYLINDER', math.pi * radial ** 2 * z))
        height = max(z - 2.0 * radial, 0.0)
        if (uniform and z > 2.0 * radial * (1.0 + 1e-5) and
                all(p[0] ** 2 + p[1] ** 2 + max(abs(p[2]) - height * 0.5, 0.0) ** 2
                    <= radial ** 2 * tolerance for p in points)):
            candidates.append(('CAPSULE', math.pi * radial ** 2 * height +
                               4.0 / 3.0 * math.pi * radial ** 3))
    fits = [(shape, volume / shape_volume) for shape, shape_volume in candidates
            if COLLISION_PRIMITIVE_MIN_FIT <= volume / shape_volume <= 1.00002]
    return max(fits, key=lambda item: item[1]) if fits else None


def rule_collision_primitive(scene, objects):
    issues = []
    vehicle_parts = _collision_primitive_vehicle_parts()
    for ob in objects:
        fit = _collision_primitive_fit(ob, vehicle_parts)
        if fit is None:
            continue
        shape, ratio = fit

        def fix(ob=ob, shape=shape):
            # Recheck after diagnosis: another fix, edit or vehicle marker may have intervened.
            current = _collision_primitive_fit(ob)
            if current is None or current[0] != shape:
                raise ValueError('Collision suggestion is stale; run Scene Doctor again')
            previous = ob.game.collision_bounds_type
            ob.game.collision_bounds_type = shape

            def revert():
                ob.game.collision_bounds_type = previous
            return revert

        issues.append(Issue(
            'collision_primitive', ob.name,
            'LOW' if ob.game.physics_type == 'STATIC' else 'MEDIUM',
            tip_('%s: use %s collision (%.1f%% fit)') % (ob.name, shape, ratio * 100.0),
            tip_('Closed mesh occupies %.1f%% of the enclosing primitive. Changes only the collision '
                 'shape; review contacts and clearance after applying. Revert restores the previous shape.')
            % (ratio * 100.0), [ob], fix))
    return issues


def rule_shadows(scene, objects):
    issues = []
    shadowed = [ob for ob in objects if ob.type == 'LAMP' and getattr(ob.data, "use_shadow", False)]
    for ob in shadowed:
        size = ob.data.shadow_buffer_size
        if size > SHADOW_BUFFER_MAX:
            def fix(lamp=ob.data, size=size):
                lamp.shadow_buffer_size = SHADOW_BUFFER_MAX

                def revert():
                    lamp.shadow_buffer_size = size
                return revert
            issues.append(Issue(
                "shadow_big", ob.name, 'MEDIUM',
                tip_("%s has a %d shadow buffer") % (ob.name, size),
                tip_("Every frame the scene is drawn into it again; %d is usually sharp enough.") % SHADOW_BUFFER_MAX,
                [ob], fix))
    spots = [ob for ob in shadowed if ob.data.type in {'SPOT', 'POINT', 'AREA'}]
    if len(spots) > SHADOW_LAMPS_MANY:
        issues.append(Issue(
            "shadow_many", "all", 'MEDIUM',
            tip_("%d lamps cast shadows") % len(spots),
            tip_("Each shadow lamp draws the scene once more per frame. Keep shadows on the lamps that "
                 "matter and turn off the rest."), sorted(spots, key=lambda o: o.name)))
    return issues


def _sound_bytes(sound):
    if sound.packed_file:
        return sound.packed_file.size
    try:
        return os.path.getsize(bpy.path.abspath(sound.filepath, library=sound.library))
    except OSError:
        return 0


def rule_sounds(scene, objects):
    issues = []
    for sound in bpy.data.sounds:
        if sound.users - int(sound.use_fake_user) <= 0:
            continue
        size = _sound_bytes(sound)
        if size >= SOUND_STREAM_BYTES and sound.use_memory_cache:
            def fix(sound=sound):
                sound.use_memory_cache = False

                def revert():
                    sound.use_memory_cache = True
                return revert
            issues.append(Issue(
                "sound_cached", sound.name, 'MEDIUM',
                tip_("Sound %s (%.1f MB) is fully loaded in memory") % (sound.name, size / 1048576),
                tip_("Long music or ambience can play streamed from the file instead of held in memory "
                     "(decoding then costs some CPU while playing). Takes effect after the file is reopened."),
                fix=fix))
        elif size >= SOUND_BIG_BYTES and sound.filepath.lower().endswith(".wav"):
            issues.append(Issue(
                "sound_wav", sound.name, 'LOW',
                tip_("Sound %s is a %.1f MB WAV") % (sound.name, size / 1048576),
                tip_("OGG makes the game smaller and faster to load with no audible difference.")))
    return issues


def rule_scripts_every_frame(scene, objects):
    busy = []
    for ob in objects:
        for cont in ob.game.controllers:
            if cont.type != 'PYTHON':
                continue
            for sens in ob.game.sensors:
                if any(c == cont for c in sens.controllers) and sens.type == 'ALWAYS' and \
                        sens.use_pulse_true_level and sens.tick_skip == 0:
                    busy.append(ob)
                    break
            else:
                continue
            break
    if not busy:
        return []
    return [Issue(
        "scripts_every_frame", "all", 'LOW',
        tip_("%d object(s) run a script every frame") % len(busy),
        tip_("Always + True Level with Skip 0 runs the script 60 times a second. If it does not need to, "
             "raise Skip or run it on an event."), sorted(busy, key=lambda o: o.name))]


def rule_instancing_unique_meshes(scene, objects):
    """Geometry Instancing draws the objects that share one mesh in a single call. When every object of
    the material has its own mesh, each one is a group of one: no gain, and on AMD the first draw of each
    group stalled the frame for ~0.75 s (alpha-to-coverage trees in RolimaRacer)."""
    issues = []
    active = set(_active_objects(scene, objects))
    users = {}
    for ob in objects:
        if ob.type != 'MESH' or ob.data is None:
            continue
        for slot in ob.material_slots:
            mat = slot.material
            if mat is not None and getattr(mat, "use_instancing", False):
                users.setdefault(mat, []).append(ob)
    for mat, obs in users.items():
        # Objects on inactive layers are AddObject templates: their copies share the mesh.
        if any(ob not in active for ob in obs):
            continue
        meshes = {}
        for ob in obs:
            meshes.setdefault(ob.data, set()).add(ob)
        if any(len(group) > 1 for group in meshes.values()):
            continue

        def fix(mat=mat):
            mat.use_instancing = False

            def revert():
                mat.use_instancing = True
            return revert
        issues.append(Issue(
            "instancing_unique", mat.name, 'MEDIUM',
            tip_("Material %s uses Geometry Instancing, but each object has its own mesh") % mat.name,
            tip_("Instancing only joins objects that share the same mesh. Here every object is a group of "
                 "one: no gain, and on some drivers (AMD) the first draw of each one stalls the frame. "
                 "Turn it off, or link the objects to one mesh (Ctrl+L > Object Data)."),
            sorted(obs, key=lambda o: o.name), fix))
    return issues


# Vertex groups the GPU takes (GPU_MAX_SKINNING_BONES), and the size from which CPU skinning is worth a hint.
GPU_SKIN_MAX_GROUPS = 64
GPU_SKIN_MIN_VERTS = 2000


def rule_gpu_skinning(scene, objects):
    """Skinned meshes left on the CPU: GPU Skinning chosen but no material has it on (the engine falls
    back), too many vertex groups, or a heavy mesh still on a CPU method. Same rule as the converter:
    parented to the armature, Armature as the first modifier."""
    armatures = {}
    for ob in objects:
        if (ob.type == 'MESH' and ob.parent is not None and ob.parent.type == 'ARMATURE' and ob.modifiers
                and ob.modifiers[0].type == 'ARMATURE'):
            armatures.setdefault(ob.parent, []).append(ob)

    issues = []
    for armob, meshes in sorted(armatures.items(), key=lambda a: a[0].name):
        arm = armob.data
        meshes = sorted(meshes, key=lambda o: o.name)
        on_gpu = arm.deform_method == 'BGE_GPU'
        over = [ob for ob in meshes if len(ob.vertex_groups) > GPU_SKIN_MAX_GROUPS]
        if on_gpu and over:
            issues.append(Issue(
                "gpu_skinning_groups", armob.name, 'MEDIUM',
                tip_("%s: %d mesh(es) with too many vertex groups for GPU Skinning") % (armob.name, len(over)),
                tip_("The GPU takes up to %d vertex groups per mesh; above that the game skins it on the CPU. "
                     "Split the mesh or remove unused groups.") % GPU_SKIN_MAX_GROUPS, over))

        fits = [ob for ob in meshes if ob not in over]
        if on_gpu:
            cpu = [ob for ob in fits if not any(m and m.use_gpu_skinning for m in ob.data.materials)]
        elif sum(len(ob.data.vertices) for ob in fits) >= GPU_SKIN_MIN_VERTS:
            cpu = fits
        else:
            cpu = []
        if not cpu:
            continue

        # Instancing is ignored on a material with GPU Skinning: leave those choices to the author.
        mats = {m for ob in cpu for m in ob.data.materials if m}
        fixable = (all(any(m for m in ob.data.materials) for ob in cpu)
                   and not any(m.use_instancing for m in mats))
        fix = None
        if fixable:
            def fix(arm=arm, mats=tuple(mats)):
                method = arm.deform_method
                old = [(m, m.use_gpu_skinning) for m in mats]
                arm.deform_method = 'BGE_GPU'
                for m in mats:
                    m.use_gpu_skinning = True

                def revert():
                    arm.deform_method = method
                    for m, value in old:
                        m.use_gpu_skinning = value
                return revert

        if on_gpu:
            title = tip_("%s: GPU Skinning is on, but %d mesh(es) stay on the CPU") % (armob.name, len(cpu))
            detail = tip_("GPU Skinning also has to be on in a material of the mesh (Material > Options); "
                          "without it the game skins the mesh on the CPU.")
        else:
            title = tip_("%s deforms %d mesh(es) on the CPU") % (armob.name, len(cpu))
            detail = tip_("GPU Skinning (Armature > Deform) moves this work to the graphics card. It uses the 4 "
                          "strongest bones per vertex, so check the animation after changing it.")
        issues.append(Issue("gpu_skinning_off", armob.name, 'MEDIUM' if on_gpu else 'LOW', title, detail,
                            cpu, fix))
    return issues


def rule_tessellation(scene, objects):
    """Information only: tessellation is silently ignored in the browser and on GPUs below OpenGL 4.0."""
    mats = {}
    for ob in objects:
        for slot in ob.material_slots:
            ma = slot.material
            if ma is not None and getattr(ma.game_settings, "tessellation_level", 0) > 0:
                mats.setdefault(ma, set()).add(ob)
    if not mats:
        return []
    users = sorted({ob for obs in mats.values() for ob in obs}, key=lambda o: o.name)
    return [Issue(
        "tessellation_fallback", "all", 'LOW',
        tip_("%d material(s) use tessellation") % len(mats),
        tip_("Tessellation needs OpenGL 4.0. In the browser and on older GPUs the material is drawn without it, "
             "with no error: the relief disappears. Check that the game still looks right without it."), users)]


# Probe Volume GI: probes per quality (engine KX_ProbeVolume, qualityMaxProbes) and the default spacing.
PROBE_VOLUME_MAX = {0: 64, 1: 128, 2: 256}
PROBE_VOLUME_SPACING = 4.0


def _probe_volume_quality(ob):
    prop = ob.game.properties.get("probe_volume_quality")
    if prop is None:
        return 1
    value = prop.value
    if isinstance(value, str):
        return {"low": 0, "medium": 1, "med": 1, "high": 2}.get(value.lower(), 1)
    return min(max(int(value), 0), 2)


def _probe_volume_dims(half, spacing):
    dims = [max(2, int(math.ceil(2.0 * h / spacing - 1e-6)) + 1) for h in half]
    return dims, dims[0] * dims[1] * dims[2]


def _probe_volume_baked_ao(objects):
    """Meshes inside any probe volume with a material that has a texture on Ambient (baked AO or light)."""
    boxes = []
    for ob in objects:
        if ob.type == 'EMPTY' and "probe_volume" in ob.game.properties:
            scale = ob.matrix_world.to_scale()
            half = [max(abs(scale[i]) * ob.empty_draw_size, 0.01) for i in range(3)]
            boxes.append((ob.matrix_world.translation, half))
    if not boxes:
        return []

    def baked(ma):
        return ma is not None and any(
            slot and slot.use and slot.texture and slot.use_map_ambient for slot in ma.texture_slots)

    found = []
    for ob in objects:
        if ob.type != 'MESH' or not any(baked(slot.material) for slot in ob.material_slots):
            continue
        p = ob.matrix_world.translation
        if any(all(abs(p[i] - c[i]) <= half[i] for i in range(3)) for c, half in boxes):
            found.append(ob)
    return sorted(found, key=lambda o: o.name)


def rule_probe_volume(scene, objects):
    """Probe Volume GI (Empty with "probe_volume"): a grid over its quality limit spreads its probes out
    (the light gets coarse), and the anti leak only sees meshes with collision."""
    issues = []
    for ob in objects:
        if ob.type != 'EMPTY' or "probe_volume" not in ob.game.properties:
            continue
        spacing = float(ob.game.properties["probe_volume"].value) or PROBE_VOLUME_SPACING
        spacing = max(spacing, 0.25)
        half = [max(abs(ob.matrix_world.to_scale()[i]) * ob.empty_draw_size, 0.01) for i in range(3)]
        quality = _probe_volume_quality(ob)
        limit = PROBE_VOLUME_MAX[quality]
        dims, total = _probe_volume_dims(half, spacing)
        if total > limit:
            used = spacing
            while _probe_volume_dims(half, used)[1] > limit:
                used *= 1.1

            def fix(prop=ob.game.properties["probe_volume"], old=ob.game.properties["probe_volume"].value, new=round(used + 0.05, 1)):
                prop.value = new

                def revert():
                    prop.value = old
                return revert
            issues.append(Issue(
                "probe_volume_many", ob.name, 'MEDIUM',
                tip_("Light Probe Volume %s needs %d probes, its quality allows %d") % (ob.name, total, limit),
                tip_("The game spreads the probes to %.1f m apart instead of %.1f m. Split the box into smaller "
                     "volumes around the places the player sees, raise probe_volume_quality, or accept the "
                     "wider spacing (Fix writes it, so the console warning goes away).") % (used, spacing),
                [ob], fix))
        if any(abs(a) > 1e-3 for a in ob.matrix_world.to_euler()):
            def fix_rot(ob=ob, old=ob.matrix_world.copy()):
                # World rotation off (any rotation mode, parent included), position and scale kept.
                from mathutils import Matrix
                loc, _rot, scale = old.decompose()
                ob.matrix_world = Matrix.Translation(loc) * Matrix.Scale(scale[0], 4, (1, 0, 0)) *                     Matrix.Scale(scale[1], 4, (0, 1, 0)) * Matrix.Scale(scale[2], 4, (0, 0, 1))

                def revert():
                    ob.matrix_world = old
                return revert
            issues.append(Issue(
                "probe_volume_rotated", ob.name, 'MEDIUM',
                tip_("Light Probe Volume %s is rotated") % ob.name,
                tip_("The probe grid always follows the world axes: the game ignores the Empty's rotation, so "
                     "the probes don't cover the box you see. Clear the rotation and resize the box (Fix clears "
                     "it), or use several boxes for a slanted room."),
                [ob], fix_rot))
        lo = [ob.matrix_world.translation[i] - half[i] for i in range(3)]
        hi = [ob.matrix_world.translation[i] + half[i] for i in range(3)]
        loose = []
        for other in objects:
            if other.type != 'MESH' or other.game.physics_type != 'NO_COLLISION':
                continue
            p = other.matrix_world.translation
            if all(lo[i] <= p[i] <= hi[i] for i in range(3)):
                loose.append(other)
        if loose:
            issues.append(Issue(
                "probe_volume_no_collision", ob.name, 'LOW',
                tip_("%d meshes inside Light Probe Volume %s have no collision") % (len(loose), ob.name),
                tip_("The grid pushes its probes out of walls and floors by casting rays at the collision "
                     "meshes. A wall or floor without collision is not seen: the probes behind it can leak "
                     "light through. Give the walls and floors collision (Static) or move the volume."),
                sorted(loose, key=lambda o: o.name)))
    baked = _probe_volume_baked_ao(objects)
    if baked:
        issues.append(Issue(
            "probe_volume_baked_ao", scene.name, 'LOW',
            tip_("%d object(s) with baked AO inside a Light Probe Volume") % len(baked),
            tip_("Their materials use a texture on Ambient. The probe grid already darkens the indirect light "
                 "there, so the shadow can count twice. Compare in the game and lower or turn off that "
                 "texture influence if it looks too dark."), baked))
    fx = getattr(scene, "scenefx_settings", None)
    volumes = [ob for ob in objects if ob.type == 'EMPTY' and "probe_volume" in ob.game.properties]
    if volumes and fx is not None and not fx.use_ssao:
        def fix_ssao(fx=fx):
            fx.use_ssao = True

            def revert():
                fx.use_ssao = False
            return revert
        issues.append(Issue(
            "probe_volume_ssao", scene.name, 'LOW',
            tip_("Light Probe Volume without SSAO"),
            tip_("The probe grid doesn't see objects smaller than its spacing, so the contact shadow under "
                 "and between them fades. SSAO (Scene > Effects) brings it back. Fix turns it on; the quality "
                 "preset can still turn it off on weak PCs."),
            volumes, fix_ssao))
    return issues



# Mirror of BL_IsAutoOccluder (BL_BlenderDataConversion.cpp), standing meshes only: what the hint counts.
AUTO_OCCLUDER_MAX_TRIANGLES = 2048
AUTO_OCCLUDER_MIN_SIDE = 1.5
AUTO_OCCLUDER_MIN_AREA = 6.0
# Below this many visible meshes the occlusion raster costs more than it saves.
AUTO_OCCLUSION_MIN_OBJECTS = 150
AUTO_OCCLUSION_MIN_OCCLUDERS = 8


def _auto_occluder_candidate(ob):
    if ob.type != 'MESH' or ob.hide_render or ob.game.physics_type not in {'STATIC', 'NO_COLLISION'}:
        return False
    if any(m.type in {'ARMATURE', 'MESH_DEFORM'} for m in ob.modifiers):
        return False
    for slot in ob.material_slots:
        ma = slot.material
        if ma and ma.game_settings.alpha_blend != 'OPAQUE':
            return False
    if not 0 < _mesh_tris(ob.data) <= AUTO_OCCLUDER_MAX_TRIANGLES:
        return False
    from mathutils import Vector
    corners = [ob.matrix_world * Vector(c) for c in ob.bound_box]
    size = [max(c[i] for c in corners) - min(c[i] for c in corners) for i in range(3)]
    side = sorted(size)
    # Floors are picked too, but only something standing up (wall, building) hides objects from a
    # camera walking on the ground: the hint counts only those, so an open field does not ask for it.
    return (side[1] >= AUTO_OCCLUDER_MIN_SIDE and side[2] * side[1] >= AUTO_OCCLUDER_MIN_AREA and
            size[2] >= AUTO_OCCLUDER_MIN_SIDE)


def rule_auto_occlusion(scene, objects):
    gs = scene.game_settings
    if gs.use_auto_occlusion and gs.use_occlusion_culling:
        return []
    active = _active_objects(scene, objects)
    if any(ob.game.physics_type == 'OCCLUDER' for ob in active):
        return []  # occluders placed by hand: the scene already chose
    meshes = [ob for ob in active if ob.type == 'MESH' and not ob.hide_render]
    if len(meshes) < AUTO_OCCLUSION_MIN_OBJECTS:
        return []
    walls = [ob for ob in meshes if _auto_occluder_candidate(ob)]
    if len(walls) < AUTO_OCCLUSION_MIN_OCCLUDERS:
        return []

    def fix(gs=gs):
        old = (gs.use_auto_occlusion, gs.use_occlusion_culling)
        gs.use_auto_occlusion = True
        gs.use_occlusion_culling = True

        def revert():
            gs.use_auto_occlusion, gs.use_occlusion_culling = old
        return revert
    return [Issue(
        "auto_occlusion", scene.name, 'LOW',
        tip_("%d wall(s) or building(s) could hide what is behind them") % len(walls),
        tip_("Automatic Occluders (Scene > Game Settings > Physics > Culling) uses large opaque static meshes to skip the objects behind "
             "them, keeping their collision, and turns itself off where it hides little. It helps most indoors "
             "and on weak GPUs. Fix turns it on."),
        sorted(walls, key=lambda o: o.name), fix)]


LEGACY_SHADOW_BIAS = 1.0   # the Blender/UPBGE default; new lamps start at SHADOW_BIAS_NEW
SHADOW_BIAS_NEW = 0.1


def rule_legacy_shadow_bias(scene, objects):
    """Lamps still on the old default shadow bias (1.0): too large for the game shadows, it detaches
    the shadow from its object. Only the untouched default is flagged, never a value the author set."""
    lamps = {}
    for ob in objects:
        if ob.type == 'LAMP' and getattr(ob.data, "use_shadow", False) and ob.data.type in {'SUN', 'SPOT', 'POINT'}:
            if abs(ob.data.shadow_buffer_bias - LEGACY_SHADOW_BIAS) < 1e-4:
                lamps.setdefault(ob.data, []).append(ob)
    if not lamps:
        return []

    def fix(lamps=tuple(lamps)):
        old = [(la, la.shadow_buffer_bias) for la in lamps]
        for la in lamps:
            la.shadow_buffer_bias = SHADOW_BIAS_NEW

        def revert():
            for la, bias in old:
                la.shadow_buffer_bias = bias
        return revert
    users = sorted({ob for obs in lamps.values() for ob in obs}, key=lambda o: o.name)
    return [Issue(
        "legacy_shadow_bias", scene.name, 'MEDIUM',
        tip_("%d lamp(s) use the old shadow bias (1.0)") % len(lamps),
        tip_("1.0 was the default of older versions and makes shadows float away from their objects. "
             "New lamps use 0.1. Update changes only the lamps still on 1.0 and can be reverted."),
        users, fix)]


def rule_legacy_auto_static_batch(scene, objects):
    """Old files have Auto Static Batch off (the setting did not exist): turning it on is safe and saves draw calls."""
    gs = scene.game_settings
    if gs.use_auto_static_batch:
        return []
    candidates = [ob for ob in _active_objects(scene, objects) if _static_batch_candidate(ob) and not _has_logic(ob)]
    if len(candidates) < 2:
        return []

    def fix(gs=gs):
        gs.use_auto_static_batch = True

        def revert():
            gs.use_auto_static_batch = False
        return revert
    return [Issue(
        "legacy_auto_static_batch", scene.name, 'MEDIUM',
        tip_("Auto Static Batch is off with %d static object(s)") % len(candidates),
        tip_("Old files do not have it. It draws the objects that never move together, with fewer draw calls. "
             "Scene > Game Settings > Physics > Culling."),
        sorted(candidates, key=lambda o: o.name), fix)]


def rule_legacy_capsule(scene, objects):
    """Information only: the legacy capsule keeps the old height the game was tuned for."""
    capsules = [ob for ob in _active_objects(scene, objects)
                if ob.type == 'MESH' and ob.use_legacy_capsule_height and ob.game.use_collision_bounds
                and ob.game.collision_bounds_type == 'CAPSULE']
    if not capsules:
        return []
    return [Issue(
        "legacy_capsule", scene.name, 'LOW',
        tip_("%d capsule(s) use the legacy height") % len(capsules),
        tip_("Old files keep the taller capsule they were tuned for. New capsules fit the mesh height. "
             "To switch, turn off Legacy Capsule Height on the object and test the movement and collisions."),
        sorted(capsules, key=lambda o: o.name))]


def rule_legacy_fixed_timestep(scene, objects):
    """Information only: changing it alters the physics and the pace of the game."""
    gs = scene.game_settings
    if gs.use_fixed_timestep:
        return []
    return [Issue(
        "legacy_fixed_timestep", scene.name, 'LOW',
        tip_("Fixed Timestep is off"),
        tip_("New scenes run the physics at a fixed rate. Old files keep it off, so the physics follows the frame "
             "rate. Turning it on changes how the game feels: test it before saving. Scene > Game Settings > Physics."),
        [])]


def rule_legacy_world(scene, objects):
    """Information only: old worlds keep the procedural sky they were made with."""
    world = scene.world
    if world is None or not _file_is_legacy() or not (world.use_sky_paper or world.use_sky_blend or world.use_sky_real):
        return []
    return [Issue(
        "legacy_world", scene.name, 'LOW',
        tip_("The World uses the old procedural sky"),
        tip_("Old files keep the sky they were made with. Sky Layers and the HDRI sky look better and cost less; "
             "switching changes the look of the scene, so it is your choice."), [])]


def rule_legacy_materials(scene, objects):
    """Information only: BSDF roughness and metallic at 0 in old materials."""
    mats = {}
    for ob in (objects if _file_is_legacy() else ()):
        if ob.type == 'MESH':
            for slot in ob.material_slots:
                m = slot.material
                if m is not None and not m.use_shadeless and m.specular_roughness_bsdf == 0.0 \
                        and m.specular_metallic_bsdf == 0.0:
                    mats[m] = ob
    if len(mats) < 3:
        return []
    return [Issue(
        "legacy_materials", scene.name, 'LOW',
        tip_("%d material(s) have BSDF roughness and metallic at 0") % len(mats),
        tip_("Old materials never set them. The renderer limits very low roughness, so nothing breaks; "
             "adjust them in the material if you want PBR reflections."),
        sorted(set(mats.values()), key=lambda o: o.name))]


def rule_shadow_culling(scene, objects):
    """Files opened without versioning and saved again keep Shadow Culling at 0."""
    gs = scene.game_settings
    if gs.shadows_on_off:
        return []
    suns = [ob for ob in _active_objects(scene, objects)
            if ob.type == 'LAMP' and ob.data.type in {'SUN', 'SPOT'} and getattr(ob.data, "use_shadow", False)]
    if not suns:
        return []

    def fix(gs=gs):
        gs.shadows_on_off = 1

        def revert():
            gs.shadows_on_off = 0
        return revert
    return [Issue(
        "shadow_culling", scene.name, 'MEDIUM',
        tip_("Shadow Culling is off with %d shadow lamp(s)") % len(suns),
        tip_("Shadow Culling at 0 is usually left over from an old file: shadows can go stale on moving "
             "objects. Fix turns it back on (the new scene default)."),
        sorted(suns, key=lambda o: o.name), fix)]


def _trace_suggestions():
    if not _trace_path:
        return []
    with open(_trace_path, encoding="utf-8") as f:
        return json.load(f).get("sugestoes", [])


def rule_game_trace(scene, objects):
    """Fixes the Game Trace measured in a game run, checked again against the open file."""
    issues = []
    names = {ob.name: ob for ob in objects}
    source = tip_("Measured by the Game Trace: %s.")
    for sug in _trace_suggestions():
        gain = sug.get("ganho", "")
        if sug.get("regra") == "on_demand":
            ob = names.get(sug.get("objeto", ""))
            if ob is None or ob.game_load_mode != 'ON_DEMAND':
                continue  # not in this scene, or already changed

            def fix(ob=ob):
                ob.game_load_mode = 'SCENE'

                def revert():
                    ob.game_load_mode = 'ON_DEMAND'
                return revert
            issues.append(Issue(
                "trace_on_demand", ob.name, 'MEDIUM',
                tip_("%s is converted during the game (On Demand)") % ob.name,
                (source % gain) + " " + tip_("Fix sets Load Mode to With Scene: it is created at load and stops "
                                             "costing a stall in the game, but uses memory from the start."),
                [ob], fix))
        elif sug.get("regra") == "static_batch":
            obs = [names[n] for n in sug.get("objetos", []) if n in names]
            obs = [ob for ob in obs if _static_batch_candidate(ob) and not _has_logic(ob)]
            if len(obs) < 2:
                continue

            def fix(obs=obs):
                for ob in obs:
                    ob.use_static_batch = True

                def revert():
                    for ob in obs:
                        ob.use_static_batch = False
                return revert
            issues.append(Issue(
                "trace_static_batch", sug.get("alvo", ""), 'MEDIUM',
                tip_("%d static object(s) with %s drawn one by one") % (len(obs), sug.get("alvo", "")),
                (source % gain) + " " + tip_("Fix marks Static Batch on them (Auto Static Batch is off in this "
                                             "scene). Check that no script moves them before fixing."),
                sorted(obs, key=lambda o: o.name), fix))
    return issues


RULES = (
    rule_textures,
    rule_heavy_meshes,
    rule_static_batch,
    rule_physics_shapes,
    rule_collision_primitive,
    rule_shadows,
    rule_instancing_unique_meshes,
    rule_sounds,
    rule_scripts_every_frame,
    rule_probe_volume,
    rule_gpu_skinning,
    rule_tessellation,
    rule_auto_occlusion,
    rule_shadow_culling,
    rule_legacy_shadow_bias,
    rule_legacy_auto_static_batch,
    rule_legacy_capsule,
    rule_legacy_fixed_timestep,
    rule_legacy_world,
    rule_legacy_materials,
    rule_game_trace,
)


# ---------------------------------------------------------------------------
# Compatibility report: linked files and data-blocks that are missing, and libraries the engine found
# by name. Checked for every file, old or current.

_DATA_COLLECTIONS = ("scenes", "objects", "groups", "meshes", "materials", "textures", "images", "actions",
                     "armatures", "curves", "lamps", "cameras", "worlds", "sounds", "texts", "node_groups")


def _names(names, limit=4):
    names = sorted(names)
    text = ", ".join(names[:limit])
    return text if len(names) <= limit else text + " (+%d)" % (len(names) - limit)


def _file_name(path):
    return path.replace("\\", "/").rsplit("/", 1)[-1]


def rule_missing_libraries(scene, objects):
    missing = [lib for lib in bpy.data.libraries if lib.is_missing]
    if not missing:
        return []
    return [Issue(
        "missing_libraries", "file", 'HIGH',
        tip_("%d linked file(s) not found") % len(missing),
        _names(lib.filepath for lib in missing))]


def rule_missing_data(scene, objects):
    missing = []
    for attr in _DATA_COLLECTIONS:
        for block in getattr(bpy.data, attr, ()):
            if block.is_missing and block.library is not None:
                missing.append("%s (%s)" % (block.name, _file_name(block.library.filepath)))
    if not missing:
        return []
    return [Issue(
        "missing_data", "file", 'HIGH',
        tip_("%d linked item(s) missing (empty placeholders)") % len(missing),
        _names(missing, 8))]


def rule_relocated_libraries(scene, objects):
    moved = [lib for lib in bpy.data.libraries if lib.relocated_from]
    if not moved:
        return []
    detail = tip_("Saving the file keeps the new path.") + " "
    detail += _names("%s -> %s" % (lib.relocated_from, lib.filepath) for lib in moved)
    return [Issue(
        "relocated_libraries", "file", 'MEDIUM',
        tip_("%d linked file(s) found in the project folder") % len(moved),
        detail)]


def rule_auto_converted(scene, objects):
    """What the engine already converts by itself in Blender Game and UPBGE files."""
    if tuple(bpy.data.range_version) != (0, 0, 0):
        return []
    return [Issue(
        "auto_converted", "file", 'LOW',
        tip_("Converted automatically from %s") % _file_origin_text(),
        tip_("Mouse wheel and movement sensors, sky flags, shadow filters; scripts can keep 'import bge'."))]


COMPAT_RULES = (rule_missing_libraries, rule_missing_data, rule_relocated_libraries, rule_auto_converted)
COMPAT_NOTICE = {"missing_libraries", "missing_data", "relocated_libraries"}   # these open the notice


def diagnose(scene):
    objects = _scene_objects(scene)
    issues = []
    for rule in tuple(RULES) + COMPAT_RULES:
        try:
            issues.extend(rule(scene, objects))
        except Exception as ex:
            issues.append(Issue(rule.__name__, "error", 'HIGH', tip_("Check %s failed: %s") % (rule.__name__, ex)))
    issues.sort(key=lambda i: (SEVERITY_ORDER[i.severity], i.rule, i.key))
    return issues


def _write_json(scene, issues):
    from bl_operators.anastacio_performance_report import reports_dir
    name = bpy.path.display_name_from_filepath(bpy.data.filepath) or "untitled"
    path = os.path.join(reports_dir(), "scene_doctor_%s.json" % bpy.path.clean_name(name))
    data = {
        "file": bpy.data.filepath,
        "scene": scene.name,
        "time": time.strftime("%Y-%m-%d %H:%M:%S"),
        "issues": [{"rule": i.rule, "key": i.key, "severity": i.severity, "title": i.title,
                    "detail": i.detail, "objects": [o.name for o in i.objects],
                    "fixable": i.fix is not None} for i in issues],
    }
    with open(path, "w", encoding="utf-8") as f:
        json.dump(data, f, indent=1)
    return path


def _visible_issues():
    return [i for i in _issues if i.ident() not in _ignored]


def _run(context):
    global _issues, _last_scene
    _issues = diagnose(context.scene)
    _last_scene = context.scene.name
    return _visible_issues()


# ---------------------------------------------------------------------------
# Operators and panel

class GAME_OT_scene_doctor(Operator):
    """Check the scene for what costs load time, memory or frame time, with one-click fixes"""
    bl_idname = "game.scene_doctor"
    bl_label = "Scene Doctor"

    @classmethod
    def poll(cls, context):
        return context.scene is not None

    def execute(self, context):
        issues = _run(context)
        try:
            _write_json(context.scene, issues)
        except OSError:
            pass
        for area in context.screen.areas:
            if area.type == 'PROPERTIES':
                area.spaces.active.context = 'SCENE'
                area.tag_redraw()
        if issues:
            self.report({'INFO'}, tip_("Scene Doctor: %d issue(s), see Properties > Scene") % len(issues))
        else:
            self.report({'INFO'}, tip_("Scene Doctor: nothing to improve"))
        return {'FINISHED'}


class GAME_OT_scene_doctor_trace(Operator):
    """Load the fixes a Game Trace run suggested (sugestoes.json in the trace folder) and check the scene"""
    bl_idname = "game.scene_doctor_trace"
    bl_label = "Game Trace Suggestions"

    filepath: StringProperty(subtype='FILE_PATH')
    filter_glob: StringProperty(default="*.json", options={'HIDDEN'})

    def invoke(self, context, event):
        context.window_manager.fileselect_add(self)
        return {'RUNNING_MODAL'}

    def execute(self, context):
        global _trace_path
        if not self.filepath:
            self.report({'ERROR'}, tip_("Pick the sugestoes.json of a Game Trace run"))
            return {'CANCELLED'}
        try:
            with open(self.filepath, encoding="utf-8") as f:
                ok = "sugestoes" in json.load(f)
        except (OSError, ValueError):
            ok = False
        if not ok:
            self.report({'ERROR'}, tip_("Not a sugestoes.json of the Game Trace: %s") % self.filepath)
            return {'CANCELLED'}
        _trace_path = self.filepath
        return bpy.ops.game.scene_doctor()


class GAME_OT_scene_doctor_trace_clear(Operator):
    """Stop using the Game Trace suggestions"""
    bl_idname = "game.scene_doctor_trace_clear"
    bl_label = "Clear Game Trace Suggestions"

    def execute(self, context):
        global _trace_path
        _trace_path = ""
        _run(context)
        return {'FINISHED'}


def _issue_at(index):
    issues = _visible_issues()
    return issues[index] if 0 <= index < len(issues) else None


class GAME_OT_scene_doctor_select(Operator):
    """Select the objects of this issue"""
    bl_idname = "game.scene_doctor_select"
    bl_label = "Select"
    bl_options = {'REGISTER', 'UNDO'}

    index: IntProperty(options={'HIDDEN'})

    def execute(self, context):
        issue = _issue_at(self.index)
        if issue is None or not issue.objects:
            return {'CANCELLED'}
        for ob in context.scene.objects:
            ob.select = False
        for ob in issue.objects:
            if ob.name in context.scene.objects:
                ob.select = True
        context.scene.objects.active = issue.objects[0]
        return {'FINISHED'}


class GAME_OT_scene_doctor_fix(Operator):
    """Apply the suggested change for this issue"""
    bl_idname = "game.scene_doctor_fix"
    bl_label = "Fix"
    bl_options = {'REGISTER', 'UNDO'}

    index: IntProperty(options={'HIDDEN'})

    def execute(self, context):
        issue = _issue_at(self.index)
        if issue is None or issue.fix is None:
            return {'CANCELLED'}
        revert = issue.fix()
        if revert is not None:
            _applied.append((issue.title, revert))
        self.report({'INFO'}, tip_("Fixed: %s") % issue.title)
        _run(context)
        return {'FINISHED'}


class GAME_OT_scene_doctor_revert(Operator):
    """Undo this fix"""
    bl_idname = "game.scene_doctor_revert"
    bl_label = "Revert"
    bl_options = {'REGISTER', 'UNDO'}

    index: IntProperty(options={'HIDDEN'})

    def execute(self, context):
        if not 0 <= self.index < len(_applied):
            return {'CANCELLED'}
        title, revert = _applied.pop(self.index)
        try:
            revert()
        except ReferenceError:
            self.report({'WARNING'}, tip_("Could not revert, the data no longer exists: %s") % title)
            return {'CANCELLED'}
        self.report({'INFO'}, tip_("Reverted: %s") % title)
        _run(context)
        return {'FINISHED'}


class GAME_OT_scene_doctor_revert_all(Operator):
    """Undo every applied fix"""
    bl_idname = "game.scene_doctor_revert_all"
    bl_label = "Revert All"
    bl_options = {'REGISTER', 'UNDO'}

    def execute(self, context):
        done = lost = 0
        while _applied:
            title, revert = _applied.pop()
            try:
                revert()
                done += 1
            except ReferenceError:
                lost += 1
        self.report({'WARNING' if lost else 'INFO'},
                    tip_("Reverted %d fix(es)") % done + (" (%d no longer exist)" % lost if lost else ""))
        _run(context)
        return {'FINISHED'}


class GAME_OT_scene_doctor_ignore(Operator):
    """Hide this issue until Blender is restarted"""
    bl_idname = "game.scene_doctor_ignore"
    bl_label = "Ignore"

    index: IntProperty(options={'HIDDEN'})

    def execute(self, context):
        issue = _issue_at(self.index)
        if issue is None:
            return {'CANCELLED'}
        _ignored.add(issue.ident())
        return {'FINISHED'}


class SCENE_PT_scene_doctor(Panel):
    bl_label = "Scene Doctor"
    bl_space_type = 'PROPERTIES'
    bl_region_type = 'WINDOW'
    bl_context = "scene"

    @classmethod
    def poll(cls, context):
        return context.scene is not None

    def draw(self, context):
        layout = self.layout
        row = layout.row(align=True)
        row.operator("game.scene_doctor", text="Check Scene", icon='VIEWZOOM')
        row.operator("game.scene_doctor_trace", text="Game Trace...", icon='FILE_TEXT')
        if _trace_path:
            row = layout.row(align=True)
            row.label(text=tip_("Game Trace: %s") % os.path.basename(os.path.dirname(_trace_path)), translate=False)
            row.operator("game.scene_doctor_trace_clear", text="", icon='X')

        if _applied:
            box = layout.box()
            row = box.row(align=True)
            row.label(text="Applied fixes")
            if len(_applied) > 1:
                row.operator("game.scene_doctor_revert_all", text="Revert All")
            for index, (title, _revert) in enumerate(_applied):
                row = box.row(align=True)
                row.label(text=title, translate=False, icon='FILE_TICK')
                row.operator("game.scene_doctor_revert", text="Revert").index = index

        if _last_scene != context.scene.name:
            layout.label(text="Not checked yet")
            return
        issues = _visible_issues()
        if not issues:
            layout.label(text="Nothing to improve", icon='FILE_TICK')
            return

        for index, issue in enumerate(issues):
            box = layout.box()
            row = box.row(align=True)
            row.label(text=issue.title, translate=False, icon=SEVERITY_ICON[issue.severity])
            if issue.objects:
                row.operator("game.scene_doctor_select", text="", icon='RESTRICT_SELECT_OFF').index = index
            if issue.fix is not None:
                row.operator("game.scene_doctor_fix", text="Fix").index = index
            row.operator("game.scene_doctor_ignore", text="", icon='X').index = index
            if issue.detail:
                col = box.column(align=True)
                col.scale_y = 0.8
                for line in _wrap(issue.detail, 70):
                    col.label(text=line, translate=False)


def _wrap(text, width):
    lines, line = [], ""
    for word in text.split():
        if line and len(line) + 1 + len(word) > width:
            lines.append(line)
            line = word
        else:
            line = word if not line else line + " " + word
    if line:
        lines.append(line)
    return lines


class GAME_OT_scene_doctor_legacy_notice(Operator):
    """Old settings found when the file was opened"""
    bl_idname = "game.scene_doctor_legacy_notice"
    bl_label = "Update"
    bl_options = {'REGISTER', 'UNDO'}

    dialog_centered: BoolProperty(default=True, options={'HIDDEN', 'SKIP_SAVE'})

    def invoke(self, context, event):
        return context.window_manager.invoke_props_dialog(self, width=440)

    def draw(self, context):
        layout = self.layout
        fixes = [i for i in _visible_issues() if i.rule in LEGACY_RULES]
        for issue in _visible_issues():
            if issue.rule in COMPAT_NOTICE:
                layout.label(text=issue.title, translate=False, icon=SEVERITY_ICON[issue.severity])
        if fixes:
            layout.label(text="This file has settings from an older version", icon='ERROR')
        if _file_origin:
            layout.label(text=tip_("Saved by: %s") % _file_origin, translate=False, icon='FILE_BLEND')
        box = layout.box() if fixes else layout
        notes = 0
        for issue in _visible_issues():
            if issue.rule in LEGACY_RULES:
                box.label(text=issue.title, translate=False, icon=LEGACY_ICONS.get(issue.rule, 'DOT'))
            elif issue.rule in LEGACY_NOTES:
                notes += 1
        if _file_newer:
            warn = layout.box()
            warn.label(text="Saved by a newer engine version", icon='ERROR')
            warn.label(text="Saving here may drop settings this version does not know.", icon='INFO')
        col = layout.column(align=True)
        col.scale_y = 0.8
        if fixes:
            col.label(text="OK updates these settings to the current defaults.", icon='FILE_REFRESH')
            col.label(text="Esc keeps the file as it is.", icon='CANCEL')
            col.label(text="Each change can be reverted in Scene Doctor.", icon='LOOP_BACK')
        else:
            col.label(text="OK or Esc closes this notice. Nothing is changed.", icon='CANCEL')
        if notes:
            col.label(text=tip_("%d more note(s) in Scene Doctor (not changed).") % notes, translate=False, icon='INFO')

    def execute(self, context):
        _apply_legacy_fixes(context)
        return {'FINISHED'}


def _apply_legacy_fixes(context):
    for issue in [i for i in _visible_issues() if i.rule in LEGACY_RULES and i.fix is not None]:
        revert = issue.fix()
        if revert is not None:
            _applied.append((issue.title, revert))
    _run(context)


_CARD_KINDS = {"materials": "%d material(s)", "textures": "%d texture(s)", "images": "%d image(s)",
               "meshes": "%d mesh(es)", "objects": "%d object(s)", "actions": "%d action(s)",
               "sounds": "%d sound(s)"}


def _compat_blocks(visible):
    """Card blocks: one line per file, names only (the full paths stay in Scene Doctor)."""
    titles = {i.rule: i.title for i in visible if i.rule in COMPAT_NOTICE}
    blocks = []
    if "missing_libraries" in titles or "missing_data" in titles:
        files = {}  # library path -> {collection: count}
        if "missing_libraries" in titles:
            for lib in bpy.data.libraries:
                if lib.is_missing:
                    files[lib.filepath] = {}
        if "missing_data" in titles:
            for attr in _DATA_COLLECTIONS:
                for block in getattr(bpy.data, attr, ()):
                    if block.is_missing and block.library is not None:
                        kinds = files.setdefault(block.library.filepath, {})
                        kind = attr if attr in _CARD_KINDS else ""
                        kinds[kind] = kinds.get(kind, 0) + 1
        lines = []
        for path in sorted(files, key=lambda p: _file_name(p).lower()):
            parts = [tip_(_CARD_KINDS.get(kind, "%d other item(s)")) % n for kind, n in sorted(files[path].items())]
            lines.append(_file_name(path) + (": " + ", ".join(parts) if parts else ""))
        blocks.append({"titulo": titles.get("missing_libraries") or titles["missing_data"], "linhas": lines,
                       "nota": tip_("Objects that use them may show up without texture or invisible."),
                       "cor": "falta"})
    if "relocated_libraries" in titles:
        lines = sorted((_file_name(lib.filepath) for lib in bpy.data.libraries if lib.relocated_from), key=str.lower)
        blocks.append({"titulo": titles["relocated_libraries"], "linhas": lines,
                       "nota": tip_("Saving the file keeps the new path."), "cor": "ok"})
    return blocks


def _show_legacy_notice():
    """The styled card (like the Tutorials window); the plain dialog if it cannot open."""
    try:
        import anastacio_card_legado
        visible = _visible_issues()
        anastacio_card_legado.abrir(
            {"origem": _file_origin, "mais_novo": _file_newer,
             "compat": _compat_blocks(visible),
             "itens": [(i.title, i.detail) for i in visible if i.rule in LEGACY_RULES],
             "notas": sum(1 for i in visible if i.rule in LEGACY_NOTES)},
            lambda: _apply_legacy_fixes(bpy.context))
    except Exception:
        bpy.ops.game.scene_doctor_legacy_notice('INVOKE_DEFAULT')


LEGACY_RULES = {"legacy_shadow_bias", "legacy_auto_static_batch"}
LEGACY_NOTES = {"legacy_capsule", "legacy_fixed_timestep", "legacy_world", "legacy_materials"}   # shown in Scene Doctor, never changed by OK
LEGACY_ICONS = {"legacy_shadow_bias": 'LAMP_SUN', "legacy_auto_static_batch": 'MOD_BUILD'}


_notify_pending = False
_file_origin = ""   # e.g. "UPBGE", "Blender Game 2.79", "Range Engine", "AGE 1.6.120"
_file_legacy = False  # saved by another version (see _file_is_legacy)
_file_newer = False   # saved by a newer AGE or by the original Range: saving here may drop unknown fields


@persistent
def _notify_legacy(*args):
    """scene_update_post (this engine has no app.timers): show the notice as soon as a window can take
    a dialog, once, then stop listening."""
    global _notify_pending
    if not _notify_pending or not bpy.context.window_manager.windows:
        return
    _notify_pending = False
    if _notify_legacy in bpy.app.handlers.scene_update_post:
        bpy.app.handlers.scene_update_post.remove(_notify_legacy)
    try:
        _show_legacy_notice()
    except RuntimeError:
        pass


CURRENT_RANGE_VERSION = (1, 6, 121)   # keep with RANGE_VERSION/SUBVERSION/MINSUBVERSION (BKE_blender_version.h)


def _file_origin_text():
    """Which engine saved the file, from the version stamps (Blender Game and UPBGE have no Range stamp)."""
    try:
        rv = tuple(bpy.data.range_version)
        uv = tuple(bpy.data.upbge_version)
    except AttributeError:
        return ""
    if rv >= (1, 7, 0):
        return "Range Engine %d.%d.%d" % rv
    if rv != (0, 0, 0):
        return "AGE / Range %d.%d.%d" % rv
    if uv != (0, 0):
        return "UPBGE (Blender %d.%d)" % tuple(bpy.data.version[:2])
    return "Blender Game (Blender %d.%d)" % tuple(bpy.data.version[:2])


def _file_is_legacy():
    """True for files saved by an older AGE (or UPBGE/Blender Game: version 0) and for the original Range
    Engine (1.7+), whose defaults differ from the current ones."""
    try:
        rv = tuple(bpy.data.range_version)
    except AttributeError:
        return False
    return rv != CURRENT_RANGE_VERSION


@persistent
def _load_post(*args):
    global _issues, _notify_pending, _file_newer, _file_origin, _file_legacy
    _file_newer = False
    _file_origin = ""
    _notify_pending = False   # a notice still waiting belongs to the previous file
    if _notify_legacy in bpy.app.handlers.scene_update_post:
        bpy.app.handlers.scene_update_post.remove(_notify_legacy)
    if bpy.app.background or bpy.context.scene is None:
        return
    scene = bpy.context.scene
    objects = _scene_objects(scene)
    _file_legacy = _file_is_legacy()
    rules = list(COMPAT_RULES)
    migrate = False
    if _file_legacy:
        rv = tuple(bpy.data.range_version)
        _file_newer = rv > CURRENT_RANGE_VERSION
        _file_origin = _file_origin_text()
        migrate = not _file_newer or rv >= (1, 7, 0)   # a newer AGE has its own defaults: warn, never migrate
    if migrate:
        rules += [rule_legacy_shadow_bias, rule_legacy_auto_static_batch, rule_legacy_capsule,
                  rule_legacy_fixed_timestep, rule_legacy_world, rule_legacy_materials]
    found = []
    for rule in rules:
        try:
            found.extend(rule(scene, objects))
        except Exception as ex:
            print("Scene Doctor: %s failed: %s" % (rule.__name__, ex))
    if _file_newer or any(i.rule in LEGACY_RULES or i.rule in COMPAT_NOTICE for i in found):
        _issues = found
        _notify_pending = True
        if _notify_legacy not in bpy.app.handlers.scene_update_post:
            bpy.app.handlers.scene_update_post.append(_notify_legacy)


def register_props():
    if _load_post not in bpy.app.handlers.load_post:
        bpy.app.handlers.load_post.append(_load_post)


def unregister_props():
    if _load_post in bpy.app.handlers.load_post:
        bpy.app.handlers.load_post.remove(_load_post)
    if _notify_legacy in bpy.app.handlers.scene_update_post:
        bpy.app.handlers.scene_update_post.remove(_notify_legacy)


classes = (
    GAME_OT_scene_doctor_legacy_notice,
    GAME_OT_scene_doctor,
    GAME_OT_scene_doctor_select,
    GAME_OT_scene_doctor_fix,
    GAME_OT_scene_doctor_revert,
    GAME_OT_scene_doctor_revert_all,
    GAME_OT_scene_doctor_ignore,
    GAME_OT_scene_doctor_trace,
    GAME_OT_scene_doctor_trace_clear,
    SCENE_PT_scene_doctor,
)
