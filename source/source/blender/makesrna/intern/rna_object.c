/*
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 */

/** \file blender/makesrna/intern/rna_object.c
 *  \ingroup RNA
 */

#include <stdio.h>
#include <stdlib.h>

#include "DNA_action_types.h"
#include "DNA_customdata_types.h"
#include "DNA_controller_types.h"
#include "DNA_sensor_types.h"
#include "DNA_actuator_types.h"
#include "DNA_group_types.h"
#include "DNA_material_types.h"
#include "DNA_mesh_types.h"
#include "DNA_object_force_types.h"
#include "DNA_object_types.h"
#include "DNA_property_types.h"
#include "DNA_scene_types.h"
#include "DNA_meta_types.h"

#include "BLI_utildefines.h"
#include "BLI_listbase.h"
#include "BLI_string.h"
#include "BLI_string_utils.h"
#include "BLI_path_util.h"

//#include "BKE_action.h"
#include "BKE_camera.h"
#include "BKE_paint.h"
#include "BKE_editlattice.h"
#include "BKE_editmesh.h"
#include "BKE_group.h" /* needed for BKE_group_object_exists() */
#include "BKE_property.h"
#include "BKE_object_deform.h"

#include "RNA_access.h"
#include "RNA_define.h"
#include "RNA_enum_types.h"

#include "rna_internal.h"

#include "BLI_sys_types.h" /* needed for intptr_t used in ED_mesh.h */
#include "BLI_math_base.h"
#include "ED_mesh.h"

#include "WM_api.h"
#include "WM_types.h"

const EnumPropertyItem rna_enum_object_mode_items[] = {
	{OB_MODE_OBJECT, "OBJECT", ICON_OBJECT_DATAMODE, "Object Mode", ""},
	{OB_MODE_EDIT, "EDIT", ICON_EDITMODE_HLT, "Edit Mode", ""},
	{OB_MODE_POSE, "POSE", ICON_POSE_HLT, "Pose Mode", ""},
	{OB_MODE_SCULPT, "SCULPT", ICON_SCULPTMODE_HLT, "Sculpt Mode", ""},
	{OB_MODE_VERTEX_PAINT, "VERTEX_PAINT", ICON_VPAINT_HLT, "Vertex Paint", ""},
	{OB_MODE_WEIGHT_PAINT, "WEIGHT_PAINT", ICON_WPAINT_HLT, "Weight Paint", ""},
	{OB_MODE_TEXTURE_PAINT, "TEXTURE_PAINT", ICON_TPAINT_HLT, "Texture Paint", ""},
	{OB_MODE_PARTICLE_EDIT, "PARTICLE_EDIT", ICON_PARTICLEMODE, "Particle Edit", ""},
	{OB_MODE_GPENCIL, "GPENCIL_EDIT", ICON_GREASEPENCIL, "Edit Strokes", "Edit Grease Pencil Strokes"},
	{0, NULL, 0, NULL, NULL}
};

const EnumPropertyItem rna_enum_object_empty_drawtype_items[] = {
	{OB_PLAINAXES, "PLAIN_AXES", 0, "Plain Axes", ""},
	{OB_ARROWS, "ARROWS", 0, "Arrows", ""},
	{OB_SINGLE_ARROW, "SINGLE_ARROW", 0, "Single Arrow", ""},
	{OB_CIRCLE, "CIRCLE", 0, "Circle", ""},
	{OB_CUBE, "CUBE", 0, "Cube", ""},
	{OB_EMPTY_SPHERE, "SPHERE", 0, "Sphere", ""},
	{OB_EMPTY_CONE, "CONE", 0, "Cone", ""},
	{OB_EMPTY_IMAGE, "IMAGE", 0, "Image", ""},
	{0, NULL, 0, NULL, NULL}
};


static const EnumPropertyItem parent_type_items[] = {
	{PAROBJECT, "OBJECT", 0, "Object", "The object is parented to an object"},
	{PARSKEL, "ARMATURE", 0, "Armature", ""},
	{PARSKEL, "LATTICE", 0, "Lattice", "The object is parented to a lattice"}, /* PARSKEL reuse will give issues */
	{PARVERT1, "VERTEX", 0, "Vertex", "The object is parented to a vertex"},
	{PARVERT3, "VERTEX_3", 0, "3 Vertices", ""},
	{PARBONE, "BONE", 0, "Bone", "The object is parented to a bone"},
	{0, NULL, 0, NULL, NULL}
};

#ifndef RNA_RUNTIME
static const EnumPropertyItem dupli_items[] = {
	{0, "NONE", 0, "None", ""},
	{OB_DUPLIFRAMES, "FRAMES", 0, "Frames", "Make copy of object for every frame"},
	{OB_DUPLIVERTS, "VERTS", 0, "Verts", "Duplicate child objects on all vertices"},
	{OB_DUPLIFACES, "FACES", 0, "Faces", "Duplicate child objects on all faces"},
	{OB_DUPLIGROUP, "GROUP", 0, "Group", "Enable group instancing"},
	{0, NULL, 0, NULL, NULL}
};
#endif

static const EnumPropertyItem collision_bounds_items[] = {
	{OB_BOUND_BOX, "BOX", ICON_MESH_CUBE, "Box", ""},
	{OB_BOUND_ORIENTED_BOX, "ORIENTED_BOX", ICON_MESH_CUBE, "Oriented Box",
	 "Smallest rotated box around the mesh vertices"},
	{OB_BOUND_SPHERE, "SPHERE", ICON_MESH_UVSPHERE, "Sphere", ""},
	{OB_BOUND_CYLINDER, "CYLINDER", ICON_MESH_CYLINDER, "Cylinder", ""},
	{OB_BOUND_CONE, "CONE", ICON_MESH_CONE, "Cone", ""},
	{OB_BOUND_CONVEX_HULL, "CONVEX_HULL", ICON_MESH_ICOSPHERE, "Convex Hull", ""},
	{OB_BOUND_TRIANGLE_MESH, "TRIANGLE_MESH", ICON_MESH_MONKEY, "Triangle Mesh", ""},
	{OB_BOUND_CAPSULE, "CAPSULE", ICON_MESH_CAPSULE, "Capsule", ""},
	{OB_BOUND_EMPTY, "Empty", ICON_EMPTY_DATA, "Empty", ""},
	/*{OB_DYN_MESH, "DYNAMIC_MESH", 0, "Dynamic Mesh", ""}, */
	{0, NULL, 0, NULL, NULL}
};

static const EnumPropertyItem gearbox_type_items[] = {
	{OB_GEARBOX_AUTOMATIC, "AUTOMATIC", 0, "Automatic", "Game logic shifts gears by RPM threshold"},
	{OB_GEARBOX_MANUAL, "MANUAL", 0, "Manual", "Player shifts gears by key input"},
	{0, NULL, 0, NULL, NULL}
};

const EnumPropertyItem rna_enum_metaelem_type_items[] = {
	{MB_BALL, "BALL", ICON_META_BALL, "Ball", ""},
	{MB_TUBE, "CAPSULE", ICON_META_CAPSULE, "Capsule", ""},
	{MB_PLANE, "PLANE", ICON_META_PLANE, "Plane", ""},
	{MB_ELIPSOID, "ELLIPSOID", ICON_META_ELLIPSOID, "Ellipsoid", ""}, /* NOTE: typo at original definition! */
	{MB_CUBE, "CUBE", ICON_META_CUBE, "Cube", ""},
	{0, NULL, 0, NULL, NULL}
};

/* used for 2 enums */
#define OBTYPE_CU_CURVE {OB_CURVE, "CURVE", 0, "Curve", ""}
#define OBTYPE_CU_SURF {OB_SURF, "SURFACE", 0, "Surface", ""}
#define OBTYPE_CU_FONT {OB_FONT, "FONT", 0, "Font", ""}

const EnumPropertyItem rna_enum_object_type_items[] = {
	{OB_MESH, "MESH", 0, "Mesh", ""},
	OBTYPE_CU_CURVE,
	OBTYPE_CU_SURF,
	{OB_MBALL, "META", 0, "Meta", ""},
	OBTYPE_CU_FONT,
	{0, "", 0, NULL, NULL},
	{OB_ARMATURE, "ARMATURE", 0, "Armature", ""},
	{OB_LATTICE, "LATTICE", 0, "Lattice", ""},
	{OB_EMPTY, "EMPTY", 0, "Empty", ""},
	{0, "", 0, NULL, NULL},
	{OB_CAMERA, "CAMERA", 0, "Camera", ""},
	{OB_LAMP, "LAMP", 0, "Lamp", ""},
	{OB_SPEAKER, "SPEAKER", 0, "Speaker", ""},
	{0, NULL, 0, NULL, NULL}
};

const EnumPropertyItem rna_enum_object_type_curve_items[] = {
	OBTYPE_CU_CURVE,
	OBTYPE_CU_SURF,
	OBTYPE_CU_FONT,
	{0, NULL, 0, NULL, NULL}
};

const EnumPropertyItem rna_enum_object_axis_items[] = {
	{OB_POSX, "POS_X", 0, "+X", ""},
	{OB_POSY, "POS_Y", 0, "+Y", ""},
	{OB_POSZ, "POS_Z", 0, "+Z", ""},
	{OB_NEGX, "NEG_X", 0, "-X", ""},
	{OB_NEGY, "NEG_Y", 0, "-Y", ""},
	{OB_NEGZ, "NEG_Z", 0, "-Z", ""},
	{0, NULL, 0, NULL, NULL}
};

#ifdef RNA_RUNTIME

#include "BLI_math.h"

#include "DNA_key_types.h"
#include "DNA_constraint_types.h"
#include "DNA_lattice_types.h"
#include "DNA_node_types.h"

#include "BKE_armature.h"
#include "BKE_bullet.h"
#include "BKE_colortools.h"
#include "BKE_constraint.h"
#include "BKE_context.h"
#include "BKE_curve.h"
#include "BKE_depsgraph.h"
#include "BKE_effect.h"
#include "BKE_global.h"
#include "BKE_key.h"
#include "BKE_object.h"
#include "BKE_material.h"
#include "BKE_mesh.h"
#include "BKE_particle.h"
#include "BKE_scene.h"
#include "BKE_deform.h"
#include "BKE_python_component.h"
#include "BKE_report.h"

#include "DNA_python_component_types.h"

#include "ED_object.h"
#include "ED_particle.h"
#include "ED_view3d.h"
#include "ED_curve.h"
#include "ED_lattice.h"

static void rna_Object_internal_update(Main *UNUSED(bmain), Scene *UNUSED(scene), PointerRNA *ptr)
{
	DAG_id_tag_update(ptr->id.data, OB_RECALC_OB);
}

static void rna_GameObjectSettings_is_vehicle_set(PointerRNA *ptr, bool value)
{
	Object *ob = ptr->data;
	const bool was_vehicle = (ob->gameflag2 & OB_VEHICLE) != 0;

	if (value) {
		ob->gameflag2 |= OB_VEHICLE;

		/* A newly enabled chassis has no wheel setup yet.  These values match
		 * the playable component's legacy 3200 engine-force behavior
		 * (320 Nm * scale 10) and its RPM fallback. */
		if (!was_vehicle && ob->vehicle_wheels.first == NULL &&
		    ob->vehicle_max_torque == 0.0f && ob->vehicle_max_rpm == 0.0f) {
			ob->vehicle_max_torque = 320.0f;
			ob->vehicle_max_rpm = 6000.0f;
		}
	}
	else {
		ob->gameflag2 &= ~OB_VEHICLE;
	}
}

/* Native destruction: the struct is zeroed on objects created before it existed (and on new ones),
 * so the first enable seeds the defaults. Values validated by the Python prototype. */
static void rna_GameObjectSettings_use_destruction_set(PointerRNA *ptr, bool value)
{
	Object *ob = ptr->data;
	RangeDestructionSettings *ds = &ob->destruction;

	if (value) {
		ob->gameflag2 |= OB_DESTRUCTIBLE;
		if (ds->break_impulse == 0.0f) {
			ds->break_impulse = 10.0f;
			ds->burst_speed = 2.0f;
			ds->debris_lifetime = 10.0f;
			ds->flags = DESTRUCTION_BREAK_ON_COLLISION | DESTRUCTION_INHERIT_VELOCITY;
			ds->fx.effect_life = 0.25f;
		}
	}
	else {
		ob->gameflag2 &= ~OB_DESTRUCTIBLE;
	}
}

static void rna_GameObjectSettings_use_explosive_set(PointerRNA *ptr, bool value)
{
	Object *ob = ptr->data;
	RangeExplosiveSettings *es = &ob->explosive;

	if (value) {
		ob->gameflag2 |= OB_EXPLOSIVE;
		if (es->radius == 0.0f) {
			es->radius = 5.0f;
			es->force = 30.0f;
			es->up_bias = 0.3f;
			es->fuse = 0.0f;
			es->impact_impulse = 12.0f;
			es->effect_life = 0.25f;
			es->flags = EXPLOSIVE_OCCLUSION | EXPLOSIVE_ON_IMPACT | EXPLOSIVE_CHAIN_REACTION;
		}
	}
	else {
		ob->gameflag2 &= ~OB_EXPLOSIVE;
	}
}

static void rna_GameObjectSettings_use_deform_set(PointerRNA *ptr, bool value)
{
	Object *ob = ptr->data;
	RangeDeformSettings *ds = &ob->deform;

	if (value) {
		ob->gameflag2 |= OB_DEFORMABLE;
		if (ds->radius == 0.0f) {
			ds->dent_impulse = 3.0f;
			ds->radius = 0.5f;
			ds->depth = 0.01f;
			ds->max_depth = 0.3f;
			ds->flags = DEFORM_ON_COLLISION;
		}
		if (ds->bend_max_angle == 0.0f) {
			ds->bend_axis = 2;
			ds->bend_angle = DEG2RADF(2.0f);
			ds->bend_max_angle = DEG2RADF(75.0f);
		}
	}
	else {
		ob->gameflag2 &= ~OB_DEFORMABLE;
	}
}

static void rna_Object_internal_update_draw(Main *UNUSED(bmain), Scene *UNUSED(scene), PointerRNA *ptr)
{
	DAG_id_tag_update(ptr->id.data, OB_RECALC_OB);
	WM_main_add_notifier(NC_OBJECT | ND_DRAW, ptr->id.data);
}

static void rna_Object_matrix_world_update(Main *bmain, Scene *scene, PointerRNA *ptr)
{
	/* don't use compat so we get predictable rotation */
	BKE_object_apply_mat4(ptr->id.data, ((Object *)ptr->id.data)->obmat, false, true);
	rna_Object_internal_update(bmain, scene, ptr);
}

static void rna_Object_use_gpu_particles_update(Main *UNUSED(bmain), Scene *UNUSED(scene), PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;
	if (ob->gameflag2 & OB_GPU_PARTICLES) {
		if (!BKE_bproperty_object_get(ob, "GPU_Particles_Enabled")) {
			bProperty *prop = BKE_bproperty_new(GPROP_BOOL);
			BLI_strncpy(prop->name, "GPU_Particles_Enabled", sizeof(prop->name));
			prop->data = 1; /* default: emissao ativa */
			BLI_addtail(&ob->prop, prop);
			BLI_uniquename(&ob->prop, prop, "GPU_Particles_Enabled", '.', offsetof(bProperty, name), sizeof(prop->name));
		}
	}
}

static void rna_Object_use_reverb_area_update(Main *bmain, Scene *scene, PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;
	RangeReverbAreaSettings *ra = &ob->reverb_area;

	if (!(ob->gameflag2 & OB_REVERB_AREA)) {
		return;
	}

	/* First enable (new object or file saved before reverb areas existed): the struct is zeroed,
	 * so seed the Generic behavior and take the shape from how the Empty is already drawn. */
	if (ra->inner_factor == 0.0f) {
		ra->shape = (ob->empty_drawtype == OB_CUBE) ? REVERB_AREA_SHAPE_BOX : REVERB_AREA_SHAPE_SPHERE;
		ra->preset = REVERB_AREA_PRESET_GENERIC;
		ra->use_filter = 1;
		ra->inner_factor = 0.8f;
		ra->priority = 0;
		rna_reverb_area_apply_preset(ra, REVERB_AREA_PRESET_GENERIC);
	}

	rna_reverb_area_sync_empty_draw(ob);
	rna_Object_internal_update(bmain, scene, ptr);
}

static void rna_Object_use_lightning_update(Main *bmain, Scene *scene, PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;
	RangeLightningSettings *ls = &ob->lightning;

	/* First enable (new object or file saved before lightning emitters existed): zeroed struct. */
	if ((ob->gameflag2 & OB_LIGHTNING) && ls->height == 0.0f) {
		ls->flags = LIGHTNING_HIT_GROUND | LIGHTNING_PREVIEW;
		ls->mode = LIGHTNING_MODE_AUTOMATIC;
		ls->shape = LIGHTNING_SHAPE_CIRCLE;
		ls->rate = 6.0f;
		ls->big_chance = 0.8f;
		ls->start_time = 0.0f;
		ls->end_time = 0.0f;
		ls->height = 60.0f;
		ls->intensity = 1.0f;
		ls->width = 1.0f;
		ls->color[0] = 0.65f;
		ls->color[1] = 0.72f;
		ls->color[2] = 1.0f;
		ls->flash_distance = 150.0f;
		if (ob->empty_drawsize < 2.0f) {
			ob->empty_drawsize = 10.0f;
		}
	}
	rna_Object_internal_update(bmain, scene, ptr);
	rna_Object_lightning_preview_update(bmain, scene, ptr);
}

static void rna_Object_hide_update(Main *bmain, Scene *UNUSED(scene), PointerRNA *UNUSED(ptr))
{
	DAG_id_type_tag(bmain, ID_OB);
}

static void rna_Object_matrix_local_get(PointerRNA *ptr, float values[16])
{
	Object *ob = ptr->id.data;
	BKE_object_matrix_local_get(ob, (float(*)[4])values);
}

static void rna_Object_matrix_local_set(PointerRNA *ptr, const float values[16])
{
	Object *ob = ptr->id.data;
	float local_mat[4][4];

	/* localspace matrix is truly relative to the parent, but parameters stored in object are
	 * relative to parentinv matrix. Undo the parent inverse part before applying it as local matrix. */
	if (ob->parent) {
		float invmat[4][4];
		invert_m4_m4(invmat, ob->parentinv);
		mul_m4_m4m4(local_mat, invmat, (float(*)[4])values);
	}
	else {
		copy_m4_m4(local_mat, (float(*)[4])values);
	}

	/* don't use compat so we get predictable rotation, and do not use parenting either, because it's a local matrix! */
	BKE_object_apply_mat4(ob, local_mat, false, false);
}

static void rna_Object_matrix_basis_get(PointerRNA *ptr, float values[16])
{
	Object *ob = ptr->id.data;
	BKE_object_to_mat4(ob, (float(*)[4])values);
}

static void rna_Object_matrix_basis_set(PointerRNA *ptr, const float values[16])
{
	Object *ob = ptr->id.data;
	BKE_object_apply_mat4(ob, (float(*)[4])values, false, false);
}

void rna_Object_internal_update_data(Main *UNUSED(bmain), Scene *UNUSED(scene), PointerRNA *ptr)
{
	DAG_id_tag_update(ptr->id.data, OB_RECALC_DATA);
	WM_main_add_notifier(NC_OBJECT | ND_DRAW, ptr->id.data);
}

static void rna_Object_active_shape_update(Main *bmain, Scene *scene, PointerRNA *ptr)
{
	Object *ob = ptr->id.data;

	if (scene->obedit == ob) {
		/* exit/enter editmode to get new shape */
		switch (ob->type) {
			case OB_MESH:
				EDBM_mesh_load(bmain, ob);
				EDBM_mesh_make(ob, scene->toolsettings->selectmode, true);

				DAG_id_tag_update(ob->data, 0);

				EDBM_mesh_normals_update(((Mesh *)ob->data)->edit_btmesh);
				BKE_editmesh_tessface_calc(((Mesh *)ob->data)->edit_btmesh);
				break;
			case OB_CURVE:
			case OB_SURF:
				ED_curve_editnurb_load(bmain, ob);
				ED_curve_editnurb_make(ob);
				break;
			case OB_LATTICE:
				BKE_editlattice_load(ob);
				BKE_editlattice_make(ob);
				break;
		}
	}

	rna_Object_internal_update_data(bmain, scene, ptr);
}

static void rna_Object_dependency_update(Main *bmain, Scene *UNUSED(scene), PointerRNA *ptr)
{
	DAG_id_tag_update(ptr->id.data, OB_RECALC_OB);
	DAG_relations_tag_update(bmain);
	WM_main_add_notifier(NC_OBJECT | ND_PARENT, ptr->id.data);
}

/* when changing the selection flag the scene needs updating */
static void rna_Object_select_update(Main *UNUSED(bmain), Scene *scene, PointerRNA *ptr)
{
	if (scene) {
		Object *ob = (Object *)ptr->id.data;
		short mode = (ob->flag & SELECT) ? BA_SELECT : BA_DESELECT;
		ED_base_object_select(BKE_scene_base_find(scene, ob), mode);
	}
}

static void rna_Base_select_update(Main *UNUSED(bmain), Scene *UNUSED(scene), PointerRNA *ptr)
{
	Base *base = (Base *)ptr->data;
	short mode = (base->flag & BA_SELECT) ? BA_SELECT : BA_DESELECT;
	ED_base_object_select(base, mode);
}

static void rna_Object_layer_update__internal(Main *bmain, Scene *scene, Base *base, Object *ob)
{
	/* try to avoid scene sort */
	if (scene == NULL) {
		/* pass - unlikely but when running scripts on startup it happens */
	}
	else if ((ob->lay & scene->lay) && (base->lay & scene->lay)) {
		/* pass */
	}
	else if ((ob->lay & scene->lay) == 0 && (base->lay & scene->lay) == 0) {
		/* pass */
	}
	else {
		DAG_relations_tag_update(bmain);
	}

	DAG_id_type_tag(bmain, ID_OB);
}

static void rna_Object_layer_update(Main *bmain, Scene *scene, PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;
	Base *base;

	base = scene ? BKE_scene_base_find(scene, ob) : NULL;
	if (!base)
		return;

	SWAP(unsigned int, base->lay, ob->lay);

	rna_Object_layer_update__internal(bmain, scene, base, ob);
	ob->lay = base->lay;

	WM_main_add_notifier(NC_SCENE | ND_LAYER_CONTENT, scene);
}

/* The Scene of a base reached through scene.object_bases, NULL otherwise. */
static Scene *rna_Base_scene(PointerRNA *ptr)
{
	ID *id = ptr->id.data;
	return (id && GS(id->name) == ID_SCE) ? (Scene *)id : NULL;
}

static PointerRNA rna_Base_collection_get(PointerRNA *ptr)
{
	Scene *scene = rna_Base_scene(ptr);
	Base *base = (Base *)ptr->data;
	SceneCollection *sc = scene ? BKE_scene_collection_find(scene, base->collection_uid) : NULL;
	return rna_pointer_inherit_refine(ptr, &RNA_SceneCollection, sc);
}

static void rna_Base_collection_set(PointerRNA *ptr, PointerRNA value)
{
	Scene *scene = rna_Base_scene(ptr);
	Base *base = (Base *)ptr->data;
	SceneCollection *sc = (SceneCollection *)value.data;

	if (scene == NULL || (sc && BKE_scene_collection_find(scene, sc->uid) != sc)) {
		return;
	}
	base->collection_uid = sc ? sc->uid : 0;
}

static void rna_Base_collection_update(Main *bmain, Scene *UNUSED(scene), PointerRNA *ptr)
{
	Scene *scene = rna_Base_scene(ptr);
	if (scene && BKE_scene_collections_game_sync(scene)) {
		DAG_relations_tag_update(bmain);
		WM_main_add_notifier(NC_SCENE | ND_LAYER_CONTENT, scene);
	}
	WM_main_add_notifier(NC_SCENE | ND_OB_ACTIVE, scene);
}

static void rna_Base_layer_update(Main *bmain, Scene *scene, PointerRNA *ptr)
{
	Base *base = (Base *)ptr->data;
	Object *ob = (Object *)base->object;

	rna_Object_layer_update__internal(bmain, scene, base, ob);
	ob->lay = base->lay;

	WM_main_add_notifier(NC_SCENE | ND_LAYER_CONTENT, scene);
}

static void rna_Object_data_set(PointerRNA *ptr, PointerRNA value)
{
	Object *ob = (Object *)ptr->data;
	ID *id = value.data;

	if (ob->mode & OB_MODE_EDIT) {
		return;
	}

	/* assigning NULL only for empties */
	if ((id == NULL) && (ob->type != OB_EMPTY)) {
		return;
	}

	BLI_assert(BKE_id_is_in_gobal_main(&ob->id));
	BLI_assert(BKE_id_is_in_gobal_main(id));

	if (ob->type == OB_EMPTY) {
		if (ob->data) {
			id_us_min((ID *)ob->data);
			ob->data = NULL;
		}

		if (!id || GS(id->name) == ID_IM) {
			id_us_plus(id);
			ob->data = id;
		}
	}
	else if (ob->type == OB_MESH) {
		BKE_mesh_assign_object(G_MAIN, ob, (Mesh *)id);
	}
	else {
		if (ob->data) {
			id_us_min((ID *)ob->data);
		}

		/* no need to type-check here ID. this is done in the _typef() function */
		BLI_assert(OB_DATA_SUPPORT_ID(GS(id->name)));
		id_us_plus(id);

		ob->data = id;
		test_object_materials(G_MAIN, ob, id);

		if (GS(id->name) == ID_CU)
			BKE_curve_type_test(ob);
		else if (ob->type == OB_ARMATURE)
			BKE_pose_rebuild(ob, ob->data);
	}
}

static StructRNA *rna_Object_data_typef(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->data;

	/* keep in sync with OB_DATA_SUPPORT_ID() macro */
	switch (ob->type) {
		case OB_EMPTY: return &RNA_Image;
		case OB_MESH: return &RNA_Mesh;
		case OB_CURVE: return &RNA_Curve;
		case OB_SURF: return &RNA_Curve;
		case OB_FONT: return &RNA_Curve;
		case OB_MBALL: return &RNA_MetaBall;
		case OB_LAMP: return &RNA_Lamp;
		case OB_CAMERA: return &RNA_Camera;
		case OB_LATTICE: return &RNA_Lattice;
		case OB_ARMATURE: return &RNA_Armature;
		case OB_SPEAKER: return &RNA_Speaker;
		default: return &RNA_ID;
	}
}

static void rna_Object_parent_set(PointerRNA *ptr, PointerRNA value)
{
	Object *ob = (Object *)ptr->data;
	Object *par = (Object *)value.data;

	{
		ED_object_parent(ob, par, ob->partype, ob->parsubstr);
	}
}

static void rna_Object_parent_type_set(PointerRNA *ptr, int value)
{
	Object *ob = (Object *)ptr->data;

	ED_object_parent(ob, ob->parent, value, ob->parsubstr);
}

static const EnumPropertyItem *rna_Object_parent_type_itemf(bContext *UNUSED(C), PointerRNA *ptr,
                                                      PropertyRNA *UNUSED(prop), bool *r_free)
{
	Object *ob = (Object *)ptr->data;
	EnumPropertyItem *item = NULL;
	int totitem = 0;

	RNA_enum_items_add_value(&item, &totitem, parent_type_items, PAROBJECT);

	if (ob->parent) {
		Object *par = ob->parent;

		if (par->type == OB_LATTICE) {
			/* special hack: prevents this overriding others */
			RNA_enum_items_add_value(&item, &totitem, &parent_type_items[2], PARSKEL);
		}
		else if (par->type == OB_ARMATURE) {
			/* special hack: prevents this being overridden */
			RNA_enum_items_add_value(&item, &totitem, &parent_type_items[1], PARSKEL);
			RNA_enum_items_add_value(&item, &totitem, parent_type_items, PARBONE);
		}

		if (OB_TYPE_SUPPORT_PARVERT(par->type)) {
			RNA_enum_items_add_value(&item, &totitem, parent_type_items, PARVERT1);
			RNA_enum_items_add_value(&item, &totitem, parent_type_items, PARVERT3);
		}
	}

	RNA_enum_item_end(&item, &totitem);
	*r_free = true;

	return item;
}

static void rna_Object_empty_draw_type_set(PointerRNA *ptr, int value)
{
	Object *ob = (Object *)ptr->data;

	BKE_object_empty_draw_type_set(ob, value);
}

static const EnumPropertyItem *rna_Object_collision_bounds_itemf(bContext *UNUSED(C), PointerRNA *ptr,
                                                           PropertyRNA *UNUSED(prop), bool *r_free)
{
	Object *ob = (Object *)ptr->data;
	EnumPropertyItem *item = NULL;
	int totitem = 0;

	if (ob->body_type != OB_BODY_TYPE_CHARACTER) {
		RNA_enum_items_add_value(&item, &totitem, collision_bounds_items, OB_BOUND_TRIANGLE_MESH);
	}
	RNA_enum_items_add_value(&item, &totitem, collision_bounds_items, OB_BOUND_CONVEX_HULL);

	if (ob->body_type != OB_BODY_TYPE_SOFT) {
		RNA_enum_items_add_value(&item, &totitem, collision_bounds_items, OB_BOUND_CONE);
		RNA_enum_items_add_value(&item, &totitem, collision_bounds_items, OB_BOUND_CYLINDER);
		RNA_enum_items_add_value(&item, &totitem, collision_bounds_items, OB_BOUND_SPHERE);
		RNA_enum_items_add_value(&item, &totitem, collision_bounds_items, OB_BOUND_BOX);
		if (ob->type == OB_MESH && ob->body_type != OB_BODY_TYPE_CHARACTER) {
			RNA_enum_items_add_value(&item, &totitem, collision_bounds_items, OB_BOUND_ORIENTED_BOX);
		}
		RNA_enum_items_add_value(&item, &totitem, collision_bounds_items, OB_BOUND_CAPSULE);
		RNA_enum_items_add_value(&item, &totitem, collision_bounds_items, OB_BOUND_EMPTY);
	}

	RNA_enum_item_end(&item, &totitem);
	*r_free = true;

	return item;
}

static void rna_Object_parent_bone_set(PointerRNA *ptr, const char *value)
{
	Object *ob = (Object *)ptr->data;

	ED_object_parent(ob, ob->parent, ob->partype, value);
}

static void rna_Object_dup_group_set(PointerRNA *ptr, PointerRNA value)
{
	Object *ob = (Object *)ptr->data;
	Group *grp = (Group *)value.data;

	/* must not let this be set if the object belongs in this group already,
	 * thus causing a cycle/infinite-recursion leading to crashes on load [#25298]
	 */
	if (BKE_group_object_exists(grp, ob) == 0) {
		id_us_min(&ob->dup_group->id);
		ob->dup_group = grp;
		id_us_plus(&ob->dup_group->id);
	}
	else {
		BKE_report(NULL, RPT_ERROR,
		           "Cannot set dupli-group as object belongs in group being instanced, thus causing a cycle");
	}
}

static void rna_VertexGroup_name_set(PointerRNA *ptr, const char *value)
{
	Object *ob = (Object *)ptr->id.data;
	bDeformGroup *dg = (bDeformGroup *)ptr->data;
	BLI_strncpy_utf8(dg->name, value, sizeof(dg->name));
	defgroup_unique_name(dg, ob);
}

static int rna_VertexGroup_index_get(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;

	return BLI_findindex(&ob->defbase, ptr->data);
}

static PointerRNA rna_Object_active_vertex_group_get(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;
	return rna_pointer_inherit_refine(ptr, &RNA_VertexGroup, BLI_findlink(&ob->defbase, ob->actdef - 1));
}

static int rna_Object_active_vertex_group_index_get(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;
	return ob->actdef - 1;
}

static void rna_Object_active_vertex_group_index_set(PointerRNA *ptr, int value)
{
	Object *ob = (Object *)ptr->id.data;
	ob->actdef = value + 1;
}

static void rna_Object_active_vertex_group_index_range(PointerRNA *ptr, int *min, int *max,
                                                       int *UNUSED(softmin), int *UNUSED(softmax))
{
	Object *ob = (Object *)ptr->id.data;

	*min = 0;
	*max = max_ii(0, BLI_listbase_count(&ob->defbase) - 1);
}

void rna_object_vgroup_name_index_get(PointerRNA *ptr, char *value, int index)
{
	Object *ob = (Object *)ptr->id.data;
	bDeformGroup *dg;

	dg = BLI_findlink(&ob->defbase, index - 1);

	if (dg) BLI_strncpy(value, dg->name, sizeof(dg->name));
	else value[0] = '\0';
}

int rna_object_vgroup_name_index_length(PointerRNA *ptr, int index)
{
	Object *ob = (Object *)ptr->id.data;
	bDeformGroup *dg;

	dg = BLI_findlink(&ob->defbase, index - 1);
	return (dg) ? strlen(dg->name) : 0;
}

void rna_object_vgroup_name_index_set(PointerRNA *ptr, const char *value, short *index)
{
	Object *ob = (Object *)ptr->id.data;
	*index = defgroup_name_index(ob, value) + 1;
}

void rna_object_vgroup_name_set(PointerRNA *ptr, const char *value, char *result, int maxlen)
{
	Object *ob = (Object *)ptr->id.data;
	bDeformGroup *dg = defgroup_find_name(ob, value);
	if (dg) {
		BLI_strncpy(result, value, maxlen); /* no need for BLI_strncpy_utf8, since this matches an existing group */
		return;
	}

	result[0] = '\0';
}

void rna_object_uvlayer_name_set(PointerRNA *ptr, const char *value, char *result, int maxlen)
{
	Object *ob = (Object *)ptr->id.data;
	Mesh *me;
	CustomDataLayer *layer;
	int a;

	if (ob->type == OB_MESH && ob->data) {
		me = (Mesh *)ob->data;

		for (a = 0; a < me->pdata.totlayer; a++) {
			layer = &me->pdata.layers[a];

			if (layer->type == CD_MTEXPOLY && STREQ(layer->name, value)) {
				BLI_strncpy(result, value, maxlen);
				return;
			}
		}
	}

	result[0] = '\0';
}

void rna_object_vcollayer_name_set(PointerRNA *ptr, const char *value, char *result, int maxlen)
{
	Object *ob = (Object *)ptr->id.data;
	Mesh *me;
	CustomDataLayer *layer;
	int a;

	if (ob->type == OB_MESH && ob->data) {
		me = (Mesh *)ob->data;

		for (a = 0; a < me->fdata.totlayer; a++) {
			layer = &me->fdata.layers[a];

			if (layer->type == CD_MCOL && STREQ(layer->name, value)) {
				BLI_strncpy(result, value, maxlen);
				return;
			}
		}
	}

	result[0] = '\0';
}

static int rna_Object_active_material_index_get(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;
	return MAX2(ob->actcol - 1, 0);
}

static void rna_Object_active_material_index_set(PointerRNA *ptr, int value)
{
	Object *ob = (Object *)ptr->id.data;
	ob->actcol = value + 1;

	if (ob->type == OB_MESH) {
		Mesh *me = ob->data;

		if (me->edit_btmesh)
			me->edit_btmesh->mat_nr = value;
	}
}

static void rna_Object_active_material_index_range(PointerRNA *ptr, int *min, int *max,
                                                   int *UNUSED(softmin), int *UNUSED(softmax))
{
	Object *ob = (Object *)ptr->id.data;
	*min = 0;
	*max = max_ii(ob->totcol - 1, 0);
}

/* returns active base material */
static PointerRNA rna_Object_active_material_get(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;
	Material *ma;

	ma = (ob->totcol) ? give_current_material(ob, ob->actcol) : NULL;
	return rna_pointer_inherit_refine(ptr, &RNA_Material, ma);
}

static void rna_Object_active_material_set(PointerRNA *ptr, PointerRNA value)
{
	Object *ob = (Object *)ptr->id.data;

	DAG_id_tag_update(value.data, 0);
	BLI_assert(BKE_id_is_in_gobal_main(&ob->id));
	BLI_assert(BKE_id_is_in_gobal_main(value.data));
	assign_material(G_MAIN, ob, value.data, ob->actcol, BKE_MAT_ASSIGN_EXISTING);
}

static int rna_Object_active_material_editable(PointerRNA *ptr, const char **UNUSED(r_info))
{
	Object *ob = (Object *)ptr->id.data;
	bool is_editable;

	if ((ob->matbits == NULL) || (ob->actcol == 0) || ob->matbits[ob->actcol - 1]) {
		is_editable = !ID_IS_LINKED(ob);
	}
	else {
		is_editable = ob->data ? !ID_IS_LINKED(ob->data) : false;
	}

	return is_editable ? PROP_EDITABLE : 0;
}


static void rna_Object_active_particle_system_index_range(PointerRNA *ptr, int *min, int *max,
                                                          int *UNUSED(softmin), int *UNUSED(softmax))
{
	Object *ob = (Object *)ptr->id.data;
	*min = 0;
	*max = max_ii(0, BLI_listbase_count(&ob->particlesystem) - 1);
}

static int rna_Object_active_particle_system_index_get(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;
	return psys_get_current_num(ob);
}

static void rna_Object_active_particle_system_index_set(PointerRNA *ptr, int value)
{
	Object *ob = (Object *)ptr->id.data;
	psys_set_current_num(ob, value);
}

static void rna_Object_particle_update(Main *bmain, Scene *scene, PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;

	PE_current_changed(bmain, scene, ob);
}

/* rotation - axis-angle */
static void rna_Object_rotation_axis_angle_get(PointerRNA *ptr, float *value)
{
	Object *ob = ptr->data;

	/* for now, assume that rotation mode is axis-angle */
	value[0] = ob->rotAngle;
	copy_v3_v3(&value[1], ob->rotAxis);
}

/* rotation - axis-angle */
static void rna_Object_rotation_axis_angle_set(PointerRNA *ptr, const float *value)
{
	Object *ob = ptr->data;

	/* for now, assume that rotation mode is axis-angle */
	ob->rotAngle = value[0];
	copy_v3_v3(ob->rotAxis, &value[1]);

	/* TODO: validate axis? */
}

static void rna_Object_rotation_mode_set(PointerRNA *ptr, int value)
{
	Object *ob = ptr->data;

	/* use API Method for conversions... */
	BKE_rotMode_change_values(ob->quat, ob->rot, ob->rotAxis, &ob->rotAngle, ob->rotmode, (short)value);

	/* finally, set the new rotation type */
	ob->rotmode = value;
}

static void rna_Object_dimensions_get(PointerRNA *ptr, float *value)
{
	Object *ob = ptr->data;
	BKE_object_dimensions_get(ob, value);
}

static void rna_Object_dimensions_set(PointerRNA *ptr, const float *value)
{
	Object *ob = ptr->data;
	BKE_object_dimensions_set(ob, value);
}

static int rna_Object_location_editable(PointerRNA *ptr, int index)
{
	Object *ob = (Object *)ptr->data;

	/* only if the axis in question is locked, not editable... */
	if ((index == 0) && (ob->protectflag & OB_LOCK_LOCX))
		return 0;
	else if ((index == 1) && (ob->protectflag & OB_LOCK_LOCY))
		return 0;
	else if ((index == 2) && (ob->protectflag & OB_LOCK_LOCZ))
		return 0;
	else
		return PROP_EDITABLE;
}

static int rna_Object_scale_editable(PointerRNA *ptr, int index)
{
	Object *ob = (Object *)ptr->data;

	/* only if the axis in question is locked, not editable... */
	if ((index == 0) && (ob->protectflag & OB_LOCK_SCALEX))
		return 0;
	else if ((index == 1) && (ob->protectflag & OB_LOCK_SCALEY))
		return 0;
	else if ((index == 2) && (ob->protectflag & OB_LOCK_SCALEZ))
		return 0;
	else
		return PROP_EDITABLE;
}

static int rna_Object_rotation_euler_editable(PointerRNA *ptr, int index)
{
	Object *ob = (Object *)ptr->data;

	/* only if the axis in question is locked, not editable... */
	if ((index == 0) && (ob->protectflag & OB_LOCK_ROTX))
		return 0;
	else if ((index == 1) && (ob->protectflag & OB_LOCK_ROTY))
		return 0;
	else if ((index == 2) && (ob->protectflag & OB_LOCK_ROTZ))
		return 0;
	else
		return PROP_EDITABLE;
}

static int rna_Object_rotation_4d_editable(PointerRNA *ptr, int index)
{
	Object *ob = (Object *)ptr->data;

	/* only consider locks if locking components individually... */
	if (ob->protectflag & OB_LOCK_ROT4D) {
		/* only if the axis in question is locked, not editable... */
		if ((index == 0) && (ob->protectflag & OB_LOCK_ROTW))
			return 0;
		else if ((index == 1) && (ob->protectflag & OB_LOCK_ROTX))
			return 0;
		else if ((index == 2) && (ob->protectflag & OB_LOCK_ROTY))
			return 0;
		else if ((index == 3) && (ob->protectflag & OB_LOCK_ROTZ))
			return 0;
	}

	return PROP_EDITABLE;
}


static PointerRNA rna_MaterialSlot_material_get(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;
	Material *ma;
	int index = (Material **)ptr->data - ob->mat;

	ma = give_current_material(ob, index + 1);
	return rna_pointer_inherit_refine(ptr, &RNA_Material, ma);
}

static void rna_MaterialSlot_material_set(PointerRNA *ptr, PointerRNA value)
{
	Object *ob = (Object *)ptr->id.data;
	int index = (Material **)ptr->data - ob->mat;

	BLI_assert(BKE_id_is_in_gobal_main(&ob->id));
	BLI_assert(BKE_id_is_in_gobal_main(value.data));
	assign_material(G_MAIN, ob, value.data, index + 1, BKE_MAT_ASSIGN_EXISTING);
}

static int rna_MaterialSlot_link_get(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;
	int index = (Material **)ptr->data - ob->mat;

	return ob->matbits[index] != 0;
}

static void rna_MaterialSlot_link_set(PointerRNA *ptr, int value)
{
	Object *ob = (Object *)ptr->id.data;
	int index = (Material **)ptr->data - ob->mat;

	if (value) {
		ob->matbits[index] = 1;
		/* ob->colbits |= (1 << index); */ /* DEPRECATED */
	}
	else {
		ob->matbits[index] = 0;
		/* ob->colbits &= ~(1 << index); */ /* DEPRECATED */
	}
}

static int rna_MaterialSlot_name_length(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;
	Material *ma;
	int index = (Material **)ptr->data - ob->mat;

	ma = give_current_material(ob, index + 1);

	if (ma)
		return strlen(ma->id.name + 2);

	return 0;
}

static void rna_MaterialSlot_name_get(PointerRNA *ptr, char *str)
{
	Object *ob = (Object *)ptr->id.data;
	Material *ma;
	int index = (Material **)ptr->data - ob->mat;

	ma = give_current_material(ob, index + 1);

	if (ma)
		strcpy(str, ma->id.name + 2);
	else
		str[0] = '\0';
}

static void rna_MaterialSlot_update(Main *bmain, Scene *scene, PointerRNA *ptr)
{
	rna_Object_internal_update(bmain, scene, ptr);

	WM_main_add_notifier(NC_OBJECT | ND_OB_SHADING, ptr->id.data);
	WM_main_add_notifier(NC_MATERIAL | ND_SHADING_LINKS, NULL);
	DAG_relations_tag_update(bmain);
}

static char *rna_MaterialSlot_path(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;
	int index = (Material **)ptr->data - ob->mat;

	/* from armature... */
	return BLI_sprintfN("material_slots[%d]", index);
}

/* Game load mode: OB_TASK_CONVERT (with the scene), none (on demand), OB_TASK_EDITOR_ONLY. */
static int rna_Object_game_load_mode_get(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->data;
	if (ob->gameflag & OB_TASK_EDITOR_ONLY) {
		return OB_TASK_EDITOR_ONLY;
	}
	if (ob->gameflag & OB_TASK_LIBRARY) {
		return OB_TASK_LIBRARY;
	}
	return ob->gameflag & OB_TASK_CONVERT;
}

static void rna_Object_game_load_mode_set(PointerRNA *ptr, int value)
{
	Object *ob = (Object *)ptr->data;
	ob->gameflag &= ~(OB_TASK_CONVERT | OB_TASK_EDITOR_ONLY | OB_TASK_LIBRARY);
	ob->gameflag |= value & (OB_TASK_CONVERT | OB_TASK_EDITOR_ONLY | OB_TASK_LIBRARY);
}

static void rna_Object_convert_object_set(PointerRNA *ptr, int value)
{
	Object *ob = (Object *)ptr->data;
	if (value) {
		rna_Object_game_load_mode_set(ptr, OB_TASK_CONVERT);
	}
	else {
		ob->gameflag &= ~OB_TASK_CONVERT;
	}
}

/* why does this have to be so complicated?, can't all this crap be
 * moved to in BGE conversion function? - Campbell *
 *
 * logic from check_body_type()
 *  */
static int rna_GameObjectSettings_physics_type_get(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;

	/* determine the body_type setting based on flags */
	if (!(ob->gameflag & OB_COLLISION)) {
		if (ob->gameflag & OB_OCCLUDER) {
			ob->body_type = OB_BODY_TYPE_OCCLUDER;
		}
		else if (ob->gameflag & OB_NAVMESH) {
			ob->body_type = OB_BODY_TYPE_NAVMESH;
		}
		else {
			ob->body_type = OB_BODY_TYPE_NO_COLLISION;
		}
	}
	else if (ob->gameflag & OB_CHARACTER) {
		ob->body_type = OB_BODY_TYPE_CHARACTER;
	}
	else if (ob->gameflag & OB_SENSOR) {
		ob->body_type = OB_BODY_TYPE_SENSOR;
	}
	else if (!(ob->gameflag & OB_DYNAMIC)) {
		ob->body_type = OB_BODY_TYPE_STATIC;
	}
	else if (!(ob->gameflag & (OB_RIGID_BODY | OB_SOFT_BODY))) {
		ob->body_type = OB_BODY_TYPE_DYNAMIC;
	}
	else if (ob->gameflag & OB_RIGID_BODY) {
		ob->body_type = OB_BODY_TYPE_RIGID;
	}
	else {
		ob->body_type = OB_BODY_TYPE_SOFT;
		/* create the structure here because we display soft body buttons in the main panel */
		if (!ob->bsoft)
			ob->bsoft = bsbNew();
	}

	return ob->body_type;
}

static void rna_GameObjectSettings_physics_type_set(PointerRNA *ptr, int value)
{
	Object *ob = (Object *)ptr->id.data;
	const int gameflag_prev = ob->gameflag;
	ob->body_type = value;

	switch (ob->body_type) {
		case OB_BODY_TYPE_SENSOR:
			ob->gameflag |= OB_SENSOR | OB_COLLISION;
			ob->gameflag &= ~(OB_OCCLUDER | OB_CHARACTER | OB_DYNAMIC | OB_RIGID_BODY | OB_SOFT_BODY | OB_ACTOR |
			                  OB_ANISOTROPIC_FRICTION | OB_DO_FH | OB_ROT_FH | OB_COLLISION_RESPONSE | OB_NAVMESH);
			break;
		case OB_BODY_TYPE_OCCLUDER:
			ob->gameflag |= OB_OCCLUDER;
			ob->gameflag &= ~(OB_SENSOR | OB_RIGID_BODY | OB_SOFT_BODY | OB_COLLISION | OB_CHARACTER | OB_DYNAMIC | OB_NAVMESH);
			break;
		case OB_BODY_TYPE_NAVMESH:
			ob->gameflag |= OB_NAVMESH;
			ob->gameflag &= ~(OB_SENSOR | OB_RIGID_BODY | OB_SOFT_BODY | OB_COLLISION | OB_CHARACTER | OB_DYNAMIC | OB_OCCLUDER);

			if (ob->type == OB_MESH) {
				/* could be moved into mesh UI but for now ensure mesh data layer */
				BKE_mesh_ensure_navmesh(ob->data);
			}

			break;
		case OB_BODY_TYPE_NO_COLLISION:
			ob->gameflag &= ~(OB_SENSOR | OB_RIGID_BODY | OB_SOFT_BODY | OB_COLLISION | OB_CHARACTER | OB_OCCLUDER | OB_DYNAMIC | OB_NAVMESH);
			break;
		case OB_BODY_TYPE_CHARACTER:
			ob->gameflag |= OB_COLLISION | OB_CHARACTER;
			ob->gameflag &= ~(OB_SENSOR | OB_OCCLUDER | OB_DYNAMIC | OB_RIGID_BODY | OB_SOFT_BODY | OB_ACTOR |
			                  OB_ANISOTROPIC_FRICTION | OB_DO_FH | OB_ROT_FH | OB_COLLISION_RESPONSE | OB_NAVMESH);
			/* When we switch to character physics and the collision bounds is set to triangle mesh
			 * we have to change collision bounds because triangle mesh is not supported by Characters */
			if ((ob->gameflag & OB_BOUNDS) && ob->collision_boundtype == OB_BOUND_TRIANGLE_MESH) {
				ob->boundtype = ob->collision_boundtype = OB_BOUND_BOX;
			}
			break;
		case OB_BODY_TYPE_STATIC:
			ob->gameflag |= OB_COLLISION;
			ob->gameflag &= ~(OB_DYNAMIC | OB_RIGID_BODY | OB_SOFT_BODY | OB_OCCLUDER | OB_CHARACTER | OB_SENSOR | OB_NAVMESH);
			break;
		case OB_BODY_TYPE_DYNAMIC:
			ob->gameflag |= OB_COLLISION | OB_DYNAMIC | OB_ACTOR;
			ob->gameflag &= ~(OB_RIGID_BODY | OB_SOFT_BODY | OB_OCCLUDER | OB_CHARACTER | OB_SENSOR | OB_NAVMESH);
			break;
		case OB_BODY_TYPE_RIGID:
			ob->gameflag |= OB_COLLISION | OB_DYNAMIC | OB_RIGID_BODY | OB_ACTOR;
			ob->gameflag &= ~(OB_SOFT_BODY | OB_OCCLUDER | OB_CHARACTER | OB_SENSOR | OB_NAVMESH);
			break;
		default:
		case OB_BODY_TYPE_SOFT:
			ob->gameflag |= OB_COLLISION | OB_DYNAMIC | OB_SOFT_BODY | OB_ACTOR;
			ob->gameflag &= ~(OB_RIGID_BODY | OB_OCCLUDER | OB_CHARACTER | OB_SENSOR | OB_NAVMESH);

			/* assume triangle mesh, if no bounds chosen for soft body */
			if ((ob->gameflag & OB_BOUNDS) && (ob->boundtype < OB_BOUND_TRIANGLE_MESH)) {
				ob->boundtype = OB_BOUND_TRIANGLE_MESH;
			}
			/* create a BulletSoftBody structure if not already existing */
			if (!ob->bsoft)
				ob->bsoft = bsbNew();
			break;
	}

	if ((gameflag_prev & OB_NAVMESH) != (ob->gameflag & OB_NAVMESH)) {
		if (ob->type == OB_MESH) {
			/* this is needed to refresh the derived meshes draw func */
			DAG_id_tag_update(ptr->id.data, OB_RECALC_DATA);
		}
	}

	WM_main_add_notifier(NC_OBJECT | ND_DRAW, ptr->id.data);
}

static PointerRNA rna_Object_active_particle_system_get(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;
	ParticleSystem *psys = psys_get_current(ob);
	return rna_pointer_inherit_refine(ptr, &RNA_ParticleSystem, psys);
}

static PointerRNA rna_Object_game_settings_get(PointerRNA *ptr)
{
	return rna_pointer_inherit_refine(ptr, &RNA_GameObjectSettings, ptr->id.data);
}


static unsigned int rna_Object_layer_validate__internal(const bool *values, unsigned int lay)
{
	int i, tot = 0;

	/* ensure we always have some layer selected */
	for (i = 0; i < 20; i++)
		if (values[i])
			tot++;

	if (tot == 0)
		return 0;

	for (i = 0; i < 20; i++) {
		if (values[i]) lay |=  (1 << i);
		else           lay &= ~(1 << i);
	}

	return lay;
}

static void rna_Object_layer_set(PointerRNA *ptr, const bool *values)
{
	Object *ob = (Object *)ptr->data;
	unsigned int lay;

	lay = rna_Object_layer_validate__internal(values, ob->lay);
	if (lay)
		ob->lay = lay;
}

static void rna_Base_layer_set(PointerRNA *ptr, const bool *values)
{
	Base *base = (Base *)ptr->data;

	unsigned int lay;
	lay = rna_Object_layer_validate__internal(values, base->lay);
	if (lay)
		base->lay = lay;

	/* rna_Base_layer_update updates the objects layer */
}

static void rna_GameObjectSettings_state_get(PointerRNA *ptr, bool *values)
{
	Object *ob = (Object *)ptr->data;
	int i;
	int all_states = (ob->scaflag & OB_ALLSTATE) ? 1 : 0;

	memset(values, 0, sizeof(bool) * OB_MAX_STATES);
	for (i = 0; i < OB_MAX_STATES; i++) {
		values[i] = (ob->state & (1 << i)) ? 1 : 0 | all_states;
	}
}

static void rna_GameObjectSettings_state_set(PointerRNA *ptr, const bool *values)
{
	Object *ob = (Object *)ptr->data;
	int i, tot = 0;

	/* ensure we always have some state selected */
	for (i = 0; i < OB_MAX_STATES; i++)
		if (values[i])
			tot++;

	if (tot == 0)
		return;

	for (i = 0; i < OB_MAX_STATES; i++) {
		if (values[i]) ob->state |= (1 << i);
		else ob->state &= ~(1 << i);
	}
}

static void rna_GameObjectSettings_state_names_begin(CollectionPropertyIterator *iter, PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->data;
	rna_iterator_array_begin(iter, (void *)ob->state_names, sizeof(ob->state_names[0]), ARRAY_SIZE(ob->state_names), 0, NULL);
}

static int rna_GameStateName_index_get(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;
	return (int)(((char *)ptr->data - (char *)ob->state_names) / sizeof(ob->state_names[0]));
}

static void rna_GameStateName_name_get(PointerRNA *ptr, char *value)
{
	strcpy(value, (char *)ptr->data);
}

static int rna_GameStateName_name_length(PointerRNA *ptr)
{
	return strlen((char *)ptr->data);
}

static void rna_GameStateName_name_set(PointerRNA *ptr, const char *value)
{
	BLI_strncpy_utf8((char *)ptr->data, value, 32);
}

/* gives every brick of the object that uses group 'from' the group 'to' ("" takes them out of the group) */
static void rna_object_brick_group_rename(Object *ob, const char *from, const char *to)
{
	bSensor *sens;
	bController *cont;
	bActuator *act;

	for (sens = ob->sensors.first; sens; sens = sens->next) {
		if (STREQ(sens->group, from)) BLI_strncpy(sens->group, to, sizeof(sens->group));
	}
	for (cont = ob->controllers.first; cont; cont = cont->next) {
		if (STREQ(cont->group, from)) BLI_strncpy(cont->group, to, sizeof(cont->group));
	}
	for (act = ob->actuators.first; act; act = act->next) {
		if (STREQ(act->group, from)) BLI_strncpy(act->group, to, sizeof(act->group));
	}
}

static void rna_LogicBrickGroup_name_set(PointerRNA *ptr, const char *value)
{
	Object *ob = (Object *)ptr->id.data;
	bLogicBrickGroup *group = (bLogicBrickGroup *)ptr->data;
	char old[sizeof(group->name)];

	BLI_strncpy(old, group->name, sizeof(old));
	BLI_strncpy_utf8(group->name, value, sizeof(group->name));
	BLI_uniquename(&ob->brick_groups, group, "Group", '.', offsetof(bLogicBrickGroup, name),
	               sizeof(group->name));
	if (old[0]) {
		rna_object_brick_group_rename(ob, old, group->name);
	}
}

static bLogicBrickGroup *rna_LogicBrickGroups_new(Object *ob, const char *name)
{
	bLogicBrickGroup *group = MEM_callocN(sizeof(bLogicBrickGroup), "bLogicBrickGroup");

	BLI_strncpy_utf8(group->name, name[0] ? name : "Group", sizeof(group->name));
	BLI_addtail(&ob->brick_groups, group);
	BLI_uniquename(&ob->brick_groups, group, "Group", '.', offsetof(bLogicBrickGroup, name),
	               sizeof(group->name));
	WM_main_add_notifier(NC_LOGIC, NULL);
	return group;
}

static void rna_LogicBrickGroups_remove(Object *ob, ReportList *reports, PointerRNA *group_ptr)
{
	bLogicBrickGroup *group = group_ptr->data;

	if (BLI_findindex(&ob->brick_groups, group) == -1) {
		BKE_reportf(reports, RPT_ERROR, "Brick group '%s' not found in object '%s'", group->name, ob->id.name + 2);
		return;
	}
	/* the bricks stay, out of the group */
	rna_object_brick_group_rename(ob, group->name, "");
	BLI_freelinkN(&ob->brick_groups, group);
	RNA_POINTER_INVALIDATE(group_ptr);
	WM_main_add_notifier(NC_LOGIC, NULL);
}

static void rna_GameObjectSettings_used_state_get(PointerRNA *ptr, bool *values)
{
	Object *ob = (Object *)ptr->data;
	bController *cont;

	memset(values, 0, sizeof(bool) * OB_MAX_STATES);
	for (cont = ob->controllers.first; cont; cont = cont->next) {
		int i;

		for (i = 0; i < OB_MAX_STATES; i++) {
			if (cont->state_mask & (1 << i))
				values[i] = 1;
		}
	}
}

static void rna_GameObjectSettings_col_group_get(PointerRNA *ptr, bool *values)
{
	Object *ob = (Object *)ptr->data;
	int i;

	for (i = 0; i < OB_MAX_COL_MASKS; i++) {
		values[i] = (ob->col_group & (1 << i)) != 0;
	}
}

static void rna_GameObjectSettings_col_group_set(PointerRNA *ptr, const bool *values)
{
	Object *ob = (Object *)ptr->data;
	int i, tot = 0;

	/* ensure we always have some group selected */
	for (i = 0; i < OB_MAX_COL_MASKS; i++)
		if (values[i])
			tot++;

	if (tot == 0)
		return;

	for (i = 0; i < OB_MAX_COL_MASKS; i++) {
		if (values[i]) ob->col_group |=  (1 << i);
		else           ob->col_group &= ~(1 << i);
	}
}

static void rna_GameObjectSettings_col_mask_get(PointerRNA *ptr, bool *values)
{
	Object *ob = (Object *)ptr->data;
	int i;

	for (i = 0; i < OB_MAX_COL_MASKS; i++) {
		values[i] = (ob->col_mask & (1 << i)) != 0;
	}
}

static void rna_GameObjectSettings_col_mask_set(PointerRNA *ptr, const bool *values)
{
	Object *ob = (Object *)ptr->data;
	int i, tot = 0;

	/* ensure we always have some mask selected */
	for (i = 0; i < OB_MAX_COL_MASKS; i++)
		if (values[i])
			tot++;

	if (tot == 0)
		return;

	for (i = 0; i < OB_MAX_COL_MASKS; i++) {
		if (values[i]) ob->col_mask |=  (1 << i);
		else           ob->col_mask &= ~(1 << i);
	}
}


static void rna_Object_active_shape_key_index_range(PointerRNA *ptr, int *min, int *max,
                                                    int *UNUSED(softmin), int *UNUSED(softmax))
{
	Object *ob = (Object *)ptr->id.data;
	Key *key = BKE_key_from_object(ob);

	*min = 0;
	if (key) {
		*max = BLI_listbase_count(&key->block) - 1;
		if (*max < 0) *max = 0;
	}
	else {
		*max = 0;
	}
}

static int rna_Object_active_shape_key_index_get(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;

	return MAX2(ob->shapenr - 1, 0);
}

static void rna_Object_active_shape_key_index_set(PointerRNA *ptr, int value)
{
	Object *ob = (Object *)ptr->id.data;

	ob->shapenr = value + 1;
}

static PointerRNA rna_Object_active_shape_key_get(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;
	Key *key = BKE_key_from_object(ob);
	KeyBlock *kb;
	PointerRNA keyptr;

	if (key == NULL)
		return PointerRNA_NULL;

	kb = BLI_findlink(&key->block, ob->shapenr - 1);
	RNA_pointer_create((ID *)key, &RNA_ShapeKey, kb, &keyptr);
	return keyptr;
}

static PointerRNA rna_Object_field_get(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;

	/* weak */
	if (!ob->pd)
		ob->pd = BKE_partdeflect_new(0);

	return rna_pointer_inherit_refine(ptr, &RNA_FieldSettings, ob->pd);
}

static PointerRNA rna_Object_collision_get(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;

	if (ob->type != OB_MESH)
		return PointerRNA_NULL;

	/* weak */
	if (!ob->pd)
		ob->pd = BKE_partdeflect_new(0);

	return rna_pointer_inherit_refine(ptr, &RNA_CollisionSettings, ob->pd);
}

static PointerRNA rna_Object_active_constraint_get(PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;
	bConstraint *con = BKE_constraints_active_get(&ob->constraints);
	return rna_pointer_inherit_refine(ptr, &RNA_Constraint, con);
}

static void rna_Object_active_constraint_set(PointerRNA *ptr, PointerRNA value)
{
	Object *ob = (Object *)ptr->id.data;
	BKE_constraints_active_set(&ob->constraints, (bConstraint *)value.data);
}

static bConstraint *rna_Object_constraints_new(Object *object, Main *bmain, int type)
{
	bConstraint *new_con = BKE_constraint_add_for_object(object, NULL, type);

	ED_object_constraint_tag_update(bmain, object, new_con);
	WM_main_add_notifier(NC_OBJECT | ND_CONSTRAINT | NA_ADDED, object);

	return new_con;
}

static void rna_Object_constraints_remove(Object *object, Main *bmain, ReportList *reports, PointerRNA *con_ptr)
{
	bConstraint *con = con_ptr->data;
	if (BLI_findindex(&object->constraints, con) == -1) {
		BKE_reportf(reports, RPT_ERROR, "Constraint '%s' not found in object '%s'", con->name, object->id.name + 2);
		return;
	}

	BKE_constraint_remove(&object->constraints, con);
	RNA_POINTER_INVALIDATE(con_ptr);

	ED_object_constraint_update(bmain, object);
	ED_object_constraint_set_active(object, NULL);
	WM_main_add_notifier(NC_OBJECT | ND_CONSTRAINT | NA_REMOVED, object);
}

static void rna_Object_constraints_clear(Object *object, Main *bmain)
{
	BKE_constraints_free(&object->constraints);

	ED_object_constraint_update(bmain, object);
	ED_object_constraint_set_active(object, NULL);

	WM_main_add_notifier(NC_OBJECT | ND_CONSTRAINT | NA_REMOVED, object);
}

static ModifierData *rna_Object_modifier_new(Object *object, bContext *C, ReportList *reports,
                                             const char *name, int type)
{
	return ED_object_modifier_add(reports, CTX_data_main(C), CTX_data_scene(C), object, name, type);
}

static void rna_Object_modifier_remove(Object *object, bContext *C, ReportList *reports, PointerRNA *md_ptr)
{
	ModifierData *md = md_ptr->data;
	if (ED_object_modifier_remove(reports, CTX_data_main(C), object, md) == false) {
		/* error is already set */
		return;
	}

	RNA_POINTER_INVALIDATE(md_ptr);

	WM_main_add_notifier(NC_OBJECT | ND_MODIFIER | NA_REMOVED, object);
}

static void rna_Object_modifier_clear(Object *object, bContext *C)
{
	ED_object_modifier_clear(CTX_data_main(C), object);

	WM_main_add_notifier(NC_OBJECT | ND_MODIFIER | NA_REMOVED, object);
}

static PythonComponent *rna_GameObjectSettings_components_new(Object *object, bContext *C, ReportList *reports,
                                                              const char *import)
{
	char buf[FILE_MAX];
	PythonComponent *pycomp;

	BLI_strncpy(buf, import, sizeof(buf));
	pycomp = BKE_python_component_new(buf, reports, C);

	if (!pycomp) {
		return NULL;
	}

	BLI_addtail(&object->components, pycomp);
	BKE_python_component_attached(object, pycomp);
	WM_main_add_notifier(NC_LOGIC, NULL);

	return pycomp;
}

static void rna_GameObjectSettings_components_remove(Object *object, ReportList *reports, PointerRNA *comp_ptr)
{
	PythonComponent *pycomp = comp_ptr->data;

	if (BLI_findindex(&object->components, pycomp) == -1) {
		BKE_reportf(reports, RPT_ERROR, "Component '%s' not found in object '%s'", pycomp->name, object->id.name + 2);
		return;
	}

	BLI_remlink(&object->components, pycomp);
	BKE_python_component_free(pycomp);
	RNA_POINTER_INVALIDATE(comp_ptr);

	WM_main_add_notifier(NC_LOGIC, NULL);
}

static void rna_Object_boundbox_get(PointerRNA *ptr, float *values)
{
	Object *ob = (Object *)ptr->id.data;
	BoundBox *bb = BKE_object_boundbox_get(ob);
	if (bb) {
		memcpy(values, bb->vec, sizeof(bb->vec));
	}
	else {
		copy_vn_fl(values, sizeof(bb->vec) / sizeof(float), 0.0f);
	}

}

static bDeformGroup *rna_Object_vgroup_new(Object *ob, const char *name)
{
	bDeformGroup *defgroup = BKE_object_defgroup_add_name(ob, name);

	WM_main_add_notifier(NC_OBJECT | ND_DRAW, ob);

	return defgroup;
}

static void rna_Object_vgroup_remove(Object *ob, ReportList *reports, PointerRNA *defgroup_ptr)
{
	bDeformGroup *defgroup = defgroup_ptr->data;
	if (BLI_findindex(&ob->defbase, defgroup) == -1) {
		BKE_reportf(reports, RPT_ERROR, "DeformGroup '%s' not in object '%s'", defgroup->name, ob->id.name + 2);
		return;
	}

	BKE_object_defgroup_remove(ob, defgroup);
	RNA_POINTER_INVALIDATE(defgroup_ptr);

	WM_main_add_notifier(NC_OBJECT | ND_DRAW, ob);
}

static void rna_Object_vgroup_clear(Object *ob)
{
	BKE_object_defgroup_remove_all(ob);

	WM_main_add_notifier(NC_OBJECT | ND_DRAW, ob);
}

static void rna_VertexGroup_vertex_add(ID *id, bDeformGroup *def, ReportList *reports, int index_len,
                                       int *index, float weight, int assignmode)
{
	Object *ob = (Object *)id;

	if (BKE_object_is_in_editmode_vgroup(ob)) {
		BKE_report(reports, RPT_ERROR, "VertexGroup.add(): cannot be called while object is in edit mode");
		return;
	}

	while (index_len--)
		ED_vgroup_vert_add(ob, def, *index++, weight, assignmode);  /* XXX, not efficient calling within loop*/

	WM_main_add_notifier(NC_GEOM | ND_DATA, (ID *)ob->data);
}

static void rna_VertexGroup_vertex_remove(ID *id, bDeformGroup *dg, ReportList *reports, int index_len, int *index)
{
	Object *ob = (Object *)id;

	if (BKE_object_is_in_editmode_vgroup(ob)) {
		BKE_report(reports, RPT_ERROR, "VertexGroup.remove(): cannot be called while object is in edit mode");
		return;
	}

	while (index_len--)
		ED_vgroup_vert_remove(ob, dg, *index++);

	WM_main_add_notifier(NC_GEOM | ND_DATA, (ID *)ob->data);
}

static float rna_VertexGroup_weight(ID *id, bDeformGroup *dg, ReportList *reports, int index)
{
	float weight = ED_vgroup_vert_weight((Object *)id, dg, index);

	if (weight < 0) {
		BKE_report(reports, RPT_ERROR, "Vertex not in group");
	}
	return weight;
}

/* generic poll functions */
bool rna_Lattice_object_poll(PointerRNA *UNUSED(ptr), PointerRNA value)
{
	return ((Object *)value.id.data)->type == OB_LATTICE;
}

bool rna_Curve_object_poll(PointerRNA *UNUSED(ptr), PointerRNA value)
{
	return ((Object *)value.id.data)->type == OB_CURVE;
}

bool rna_Armature_object_poll(PointerRNA *UNUSED(ptr), PointerRNA value)
{
	return ((Object *)value.id.data)->type == OB_ARMATURE;
}

bool rna_Mesh_object_poll(PointerRNA *UNUSED(ptr), PointerRNA value)
{
	return ((Object *)value.id.data)->type == OB_MESH;
}

bool rna_Camera_object_poll(PointerRNA *UNUSED(ptr), PointerRNA value)
{
	return ((Object *)value.id.data)->type == OB_CAMERA;
}

bool rna_Lamp_object_poll(PointerRNA *UNUSED(ptr), PointerRNA value)
{
	return ((Object *)value.id.data)->type == OB_LAMP;
}

int rna_DupliObject_index_get(PointerRNA *ptr)
{
	DupliObject *dob = (DupliObject *)ptr->data;
	return dob->persistent_id[0];
}

bool rna_Object_use_dynamic_topology_sculpting_get(PointerRNA *ptr)
{
	SculptSession *ss = ((Object *)ptr->id.data)->sculpt;
	return (ss && ss->bm);
}

static void rna_Object_lod_distance_update(Main *UNUSED(bmain), Scene *UNUSED(scene), PointerRNA *ptr)
{
	Object *ob = (Object *)ptr->id.data;

#ifdef WITH_GAMEENGINE
	BKE_object_lod_sort(ob);
#else
	(void)ob;
#endif
}
#else

static void rna_def_vertex_group(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;
	FunctionRNA *func;
	PropertyRNA *parm;

	static const EnumPropertyItem assign_mode_items[] = {
		{WEIGHT_REPLACE,  "REPLACE",  0, "Replace",  "Replace"},
		{WEIGHT_ADD,      "ADD",      0, "Add",      "Add"},
		{WEIGHT_SUBTRACT, "SUBTRACT", 0, "Subtract", "Subtract"},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "VertexGroup", NULL);
	RNA_def_struct_sdna(srna, "bDeformGroup");
	RNA_def_struct_ui_text(srna, "Vertex Group", "Group of vertices, used for armature deform and other purposes");
	RNA_def_struct_ui_icon(srna, ICON_GROUP_VERTEX);

	prop = RNA_def_property(srna, "name", PROP_STRING, PROP_NONE);
	RNA_def_property_ui_text(prop, "Name", "Vertex group name");
	RNA_def_struct_name_property(srna, prop);
	RNA_def_property_string_funcs(prop, NULL, NULL, "rna_VertexGroup_name_set");
	/* update data because modifiers may use [#24761] */
	RNA_def_property_update(prop, NC_GEOM | ND_DATA | NA_RENAME, "rna_Object_internal_update_data");

	prop = RNA_def_property(srna, "lock_weight", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_ui_text(prop, "", "Maintain the relative weights for the group");
	RNA_def_property_boolean_sdna(prop, NULL, "flag", 0);
	/* update data because modifiers may use [#24761] */
	RNA_def_property_update(prop, NC_GEOM | ND_DATA | NA_RENAME, "rna_Object_internal_update_data");

	prop = RNA_def_property(srna, "index", PROP_INT, PROP_UNSIGNED);
	RNA_def_property_clear_flag(prop, PROP_EDITABLE);
	RNA_def_property_int_funcs(prop, "rna_VertexGroup_index_get", NULL, NULL);
	RNA_def_property_ui_text(prop, "Index", "Index number of the vertex group");

	func = RNA_def_function(srna, "add", "rna_VertexGroup_vertex_add");
	RNA_def_function_ui_description(func, "Add vertices to the group");
	RNA_def_function_flag(func, FUNC_USE_REPORTS | FUNC_USE_SELF_ID);
	/* TODO, see how array size of 0 works, this shouldnt be used */
	parm = RNA_def_int_array(func, "index", 1, NULL, 0, 0, "", "Index List", 0, 0);
	RNA_def_parameter_flags(parm, PROP_DYNAMIC, PARM_REQUIRED);
	parm = RNA_def_float(func, "weight", 0, 0.0f, 1.0f, "", "Vertex weight", 0.0f, 1.0f);
	RNA_def_parameter_flags(parm, 0, PARM_REQUIRED);
	parm = RNA_def_enum(func, "type", assign_mode_items, 0, "", "Vertex assign mode");
	RNA_def_parameter_flags(parm, 0, PARM_REQUIRED);

	func = RNA_def_function(srna, "remove", "rna_VertexGroup_vertex_remove");
	RNA_def_function_ui_description(func, "Remove a vertex from the group");
	RNA_def_function_flag(func, FUNC_USE_REPORTS | FUNC_USE_SELF_ID);
	/* TODO, see how array size of 0 works, this shouldnt be used */
	parm = RNA_def_int_array(func, "index", 1, NULL, 0, 0, "", "Index List", 0, 0);
	RNA_def_parameter_flags(parm, PROP_DYNAMIC, PARM_REQUIRED);

	func = RNA_def_function(srna, "weight", "rna_VertexGroup_weight");
	RNA_def_function_ui_description(func, "Get a vertex weight from the group");
	RNA_def_function_flag(func, FUNC_USE_REPORTS | FUNC_USE_SELF_ID);
	parm = RNA_def_int(func, "index", 0, 0, INT_MAX, "Index", "The index of the vertex", 0, INT_MAX);
	RNA_def_parameter_flags(parm, 0, PARM_REQUIRED);
	parm = RNA_def_float(func, "weight", 0, 0.0f, 1.0f, "", "Vertex weight", 0.0f, 1.0f);
	RNA_def_function_return(func, parm);
}

static void rna_def_material_slot(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem link_items[] = {
		{1, "OBJECT", 0, "Object", ""},
		{0, "DATA", 0, "Data", ""},
		{0, NULL, 0, NULL, NULL}
	};

	/* NOTE: there is no MaterialSlot equivalent in DNA, so the internal
	 * pointer data points to ob->mat + index, and we manually implement
	 * get/set for the properties. */

	srna = RNA_def_struct(brna, "MaterialSlot", NULL);
	RNA_def_struct_ui_text(srna, "Material Slot", "Material slot in an object");
	RNA_def_struct_ui_icon(srna, ICON_MATERIAL_DATA);

	prop = RNA_def_property(srna, "material", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "Material");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_pointer_funcs(prop, "rna_MaterialSlot_material_get", "rna_MaterialSlot_material_set", NULL, NULL);
	RNA_def_property_ui_text(prop, "Material", "Material data-block used by this material slot");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_MaterialSlot_update");

	prop = RNA_def_property(srna, "link", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_items(prop, link_items);
	RNA_def_property_enum_funcs(prop, "rna_MaterialSlot_link_get", "rna_MaterialSlot_link_set", NULL);
	RNA_def_property_ui_text(prop, "Link", "Link material to object or the object's data");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_MaterialSlot_update");

	prop = RNA_def_property(srna, "name", PROP_STRING, PROP_NONE);
	RNA_def_property_string_funcs(prop, "rna_MaterialSlot_name_get", "rna_MaterialSlot_name_length", NULL);
	RNA_def_property_ui_text(prop, "Name", "Material slot name");
	RNA_def_property_clear_flag(prop, PROP_EDITABLE);
	RNA_def_struct_name_property(srna, prop);

	RNA_def_struct_path_func(srna, "rna_MaterialSlot_path");
}

static void rna_def_game_object_activity_culling(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	srna = RNA_def_struct(brna, "ObjectActivityCulling", NULL);
	RNA_def_struct_sdna(srna, "ObjectActivityCulling");
	RNA_def_struct_nested(brna, srna, "Object");
	RNA_def_struct_ui_text(srna, "Object Activity Culling", "Object activity culling info");

	prop = RNA_def_property(srna, "physics_radius", PROP_FLOAT, PROP_DISTANCE);
	RNA_def_property_float_sdna(prop, NULL, "physicsRadius");
	RNA_def_property_range(prop, 0.0, FLT_MAX);
	RNA_def_property_ui_text(prop, "Physics Radius", "Distance to begin suspend physics of this object");

	prop = RNA_def_property(srna, "logic_radius", PROP_FLOAT, PROP_DISTANCE);
	RNA_def_property_float_sdna(prop, NULL, "logicRadius");
	RNA_def_property_range(prop, 0.0, FLT_MAX);
	RNA_def_property_ui_text(prop, "Logic Radius", "Distance to begin suspend logic and animation of this object");

	prop = RNA_def_property(srna, "use_physics", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flags", OB_ACTIVITY_PHYSICS);
	RNA_def_property_ui_text(prop, "Cull Physics", "Suspend physics of this object by its distance to nearest camera");

	prop = RNA_def_property(srna, "sleep_velocity", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flags", OB_ACTIVITY_PHYSICS_SLEEPVELOCITY);
	RNA_def_property_boolean_default(prop, true);
	RNA_def_property_ui_text(prop, "Cull Physics Velocity", "Stop physics after the object stops");

	prop = RNA_def_property(srna, "use_logic", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flags", OB_ACTIVITY_LOGIC);
	RNA_def_property_ui_text(prop, "Cull Logic", "Suspend logic and animation of this object by its distance to nearest camera");

	prop = RNA_def_property(srna, "activity_components", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flags", OB_ACTIVITY_LOGIC_COMPONENTS);
	RNA_def_property_boolean_default(prop, true);
	RNA_def_property_ui_text(prop, "Cull Activity Components", "No Suspend execution of object components");

}

static void rna_def_game_state_name(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	srna = RNA_def_struct(brna, "GameStateName", NULL);
	RNA_def_struct_ui_text(srna, "Game State Name", "User name of one logic state");

	prop = RNA_def_property(srna, "index", PROP_INT, PROP_UNSIGNED);
	RNA_def_property_clear_flag(prop, PROP_EDITABLE);
	RNA_def_property_int_funcs(prop, "rna_GameStateName_index_get", NULL, NULL);
	RNA_def_property_ui_text(prop, "Index", "State index (0-29)");

	prop = RNA_def_property(srna, "name", PROP_STRING, PROP_NONE);
	RNA_def_property_string_funcs(prop, "rna_GameStateName_name_get", "rna_GameStateName_name_length",
	                              "rna_GameStateName_name_set");
	RNA_def_property_string_maxlength(prop, 32);
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE);
	RNA_def_property_ui_text(prop, "Name", "State name");
	RNA_def_struct_name_property(srna, prop);
	RNA_def_property_update(prop, NC_LOGIC, NULL);
}

static void rna_def_logic_brick_group(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;
	FunctionRNA *func;
	PropertyRNA *parm;

	srna = RNA_def_struct(brna, "LogicBrickGroup", NULL);
	RNA_def_struct_sdna(srna, "bLogicBrickGroup");
	RNA_def_struct_ui_text(srna, "Logic Brick Group", "Group offered by the group field of the logic bricks");

	prop = RNA_def_property(srna, "name", PROP_STRING, PROP_NONE);
	RNA_def_property_string_funcs(prop, NULL, NULL, "rna_LogicBrickGroup_name_set");
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE);
	RNA_def_property_ui_text(prop, "Name", "Group name (renaming it renames the group of its bricks)");
	RNA_def_struct_name_property(srna, prop);
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	srna = RNA_def_struct(brna, "LogicBrickGroups", NULL);
	RNA_def_struct_sdna(srna, "Object");
	RNA_def_struct_ui_text(srna, "Logic Brick Groups", "Brick groups of the object");

	func = RNA_def_function(srna, "new", "rna_LogicBrickGroups_new");
	RNA_def_function_ui_description(func, "Add a brick group (the name is made unique)");
	parm = RNA_def_string(func, "name", "Group", 32, "", "Group name");
	parm = RNA_def_pointer(func, "group", "LogicBrickGroup", "", "New group");
	RNA_def_function_return(func, parm);

	func = RNA_def_function(srna, "remove", "rna_LogicBrickGroups_remove");
	RNA_def_function_ui_description(func, "Remove a brick group; its bricks stay, without a group");
	RNA_def_function_flag(func, FUNC_USE_REPORTS);
	parm = RNA_def_pointer(func, "group", "LogicBrickGroup", "", "Group to remove");
	RNA_def_parameter_flags(parm, PROP_NEVER_NULL, PARM_REQUIRED | PARM_RNAPTR);
	RNA_def_parameter_clear_flags(parm, PROP_THICK_WRAP, 0);
}

/* object.game.components */
static void rna_def_object_game_components(BlenderRNA *brna, PropertyRNA *cprop)
{
	StructRNA *srna;
	FunctionRNA *func;
	PropertyRNA *parm;

	RNA_def_property_srna(cprop, "GameObjectComponents");
	srna = RNA_def_struct(brna, "GameObjectComponents", NULL);
	RNA_def_struct_sdna(srna, "Object");
	RNA_def_struct_ui_text(srna, "Game Object Components", "Collection of python components");

	func = RNA_def_function(srna, "new", "rna_GameObjectSettings_components_new");
	RNA_def_function_flag(func, FUNC_USE_CONTEXT | FUNC_USE_REPORTS);
	RNA_def_function_ui_description(func, "Add a python component to the object (no need to make it active)");
	parm = RNA_def_string(func, "component_name", NULL, FILE_MAX, "Component",
	                      "The component class name with module (module.ComponentName)");
	RNA_def_parameter_flags(parm, 0, PARM_REQUIRED);
	parm = RNA_def_pointer(func, "component", "PythonComponent", "", "Newly added component");
	RNA_def_function_return(func, parm);

	func = RNA_def_function(srna, "remove", "rna_GameObjectSettings_components_remove");
	RNA_def_function_flag(func, FUNC_USE_REPORTS);
	RNA_def_function_ui_description(func, "Remove a python component from the object");
	parm = RNA_def_pointer(func, "component", "PythonComponent", "", "Component to remove");
	RNA_def_parameter_flags(parm, PROP_NEVER_NULL, PARM_REQUIRED | PARM_RNAPTR);
	RNA_def_parameter_clear_flags(parm, PROP_THICK_WRAP, 0);
}

static void rna_def_object_game_settings(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem body_type_items[] = {
		{OB_BODY_TYPE_NO_COLLISION, "NO_COLLISION", ICON_X, "No Collision", "Disable collision for this object"},
		{OB_BODY_TYPE_STATIC, "STATIC", ICON_VIEW3D, "Static", "Stationary object"},
		{OB_BODY_TYPE_DYNAMIC, "DYNAMIC", ICON_VIEW3D, "Dynamic", "Linear physics"},
		{OB_BODY_TYPE_RIGID, "RIGID_BODY", ICON_VIEW3D, "Rigid Body", "Linear and angular physics"},
		{OB_BODY_TYPE_SOFT, "SOFT_BODY", ICON_SNAP_VOLUME, "Soft Body", "Soft body"},
		{OB_BODY_TYPE_OCCLUDER, "OCCLUDER", ICON_RESTRICT_RENDER_ON, "Occluder", "Occluder for optimizing scene rendering"},
		{OB_BODY_TYPE_SENSOR, "SENSOR", ICON_RESTRICT_VIEW_OFF, "Sensor",
		                      "Collision Sensor, detects static and dynamic objects but not the other "
		                      "collision sensor objects"},
		{OB_BODY_TYPE_NAVMESH, "NAVMESH", ICON_GHOST_ENABLED, "Navigation Mesh", "Navigation mesh"},
		{OB_BODY_TYPE_CHARACTER, "CHARACTER", ICON_POSE_HLT, "Character",
		                         "Simple kinematic physics appropriate for game characters"},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "GameObjectSettings", NULL);
	RNA_def_struct_sdna(srna, "Object");
	RNA_def_struct_nested(brna, srna, "Object");
	RNA_def_struct_ui_text(srna, "Game Object Settings", "Game engine related settings for the object");
	RNA_def_struct_ui_icon(srna, ICON_GAME);

	/* logic */

	prop = RNA_def_property(srna, "sensors", PROP_COLLECTION, PROP_NONE);
	RNA_def_property_struct_type(prop, "Sensor");
	RNA_def_property_ui_text(prop, "Sensors", "Game engine sensor to detect events");

	prop = RNA_def_property(srna, "controllers", PROP_COLLECTION, PROP_NONE);
	RNA_def_property_struct_type(prop, "Controller");
	RNA_def_property_ui_text(prop, "Controllers",
	                         "Game engine controllers to process events, connecting sensors to actuators");

	prop = RNA_def_property(srna, "actuators", PROP_COLLECTION, PROP_NONE);
	RNA_def_property_struct_type(prop, "Actuator");
	RNA_def_property_ui_text(prop, "Actuators", "Game engine actuators to act on events");

	prop = RNA_def_property(srna, "properties", PROP_COLLECTION, PROP_NONE);
	RNA_def_property_collection_sdna(prop, NULL, "prop", NULL);
	RNA_def_property_struct_type(prop, "GameProperty"); /* rna_property.c */
	RNA_def_property_ui_text(prop, "Properties", "Game engine properties");

	prop = RNA_def_property(srna, "components", PROP_COLLECTION, PROP_NONE);
	RNA_def_property_collection_sdna(prop, NULL, "components", NULL);
	RNA_def_property_struct_type(prop, "PythonComponent"); /* rna_python_component.c */
	RNA_def_property_ui_text(prop, "Components", "Game engine components");
	rna_def_object_game_components(brna, prop);

	prop = RNA_def_property(srna, "show_sensors", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "scaflag", OB_SHOWSENS);
	RNA_def_property_ui_text(prop, "Show Sensors", "Shows sensors for this object in the user interface");

	prop = RNA_def_property(srna, "show_controllers", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "scaflag", OB_SHOWCONT);
	RNA_def_property_ui_text(prop, "Show Controllers", "Shows controllers for this object in the user interface");

	prop = RNA_def_property(srna, "show_actuators", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "scaflag", OB_SHOWACT);
	RNA_def_property_ui_text(prop, "Show Actuators", "Shows actuators for this object in the user interface");

	/* physics */

	prop = RNA_def_property(srna, "physics_type", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "body_type");
	RNA_def_property_enum_items(prop, body_type_items);
	RNA_def_property_enum_default(prop, OB_BODY_TYPE_STATIC);
	RNA_def_property_enum_funcs(prop, "rna_GameObjectSettings_physics_type_get",
	                            "rna_GameObjectSettings_physics_type_set", NULL);
	RNA_def_property_ui_text(prop, "Physics Type", "Select the type of physical representation");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_occlude_culling", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag", OB_OCCLUDER);
	RNA_def_property_ui_text(prop, "Occluder",
	                          "Also use this object's geometry as an occluder for occlusion culling, on top of "
	                          "its normal Physics Type (e.g. Static collision keeps working). Independent from "
	                          "Physics Type = Occluder, which replaces collision instead of adding to it");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "use_actor", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag", OB_ACTOR);
	RNA_def_property_ui_text(prop, "Actor", "Object is detected by the Near and Radar sensor");

	prop = RNA_def_property(srna, "use_ghost", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag", OB_GHOST);
	RNA_def_property_ui_text(prop, "Ghost", "Object does not react to collisions, like a ghost");

	prop = RNA_def_property(srna, "is_vehicle", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag2", OB_VEHICLE);
	RNA_def_property_boolean_funcs(prop, NULL, "rna_GameObjectSettings_is_vehicle_set");
	RNA_def_property_ui_text(prop, "Vehicle",
	                          "Mark this object as a vehicle chassis; its Vehicle Wheels list identifies the "
	                          "wheel objects. Native marker only, physical setup still happens through the "
	                          "vehicle wrapper/preset at runtime");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	/* Native destruction / explosive, see RangeDestructionSettings and RangeExplosiveSettings. */
	prop = RNA_def_property(srna, "use_destruction", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag2", OB_DESTRUCTIBLE);
	RNA_def_property_boolean_funcs(prop, NULL, "rna_GameObjectSettings_use_destruction_set");
	RNA_def_property_ui_text(prop, "Destruction",
	                         "Break into the pre-fractured Fragments group on a strong hit or explosion");
	RNA_def_property_update(prop, NC_OBJECT, NULL);

	prop = RNA_def_property(srna, "destruction", PROP_POINTER, PROP_NONE);
	RNA_def_property_flag(prop, PROP_NEVER_NULL);
	RNA_def_property_pointer_sdna(prop, NULL, "destruction");
	RNA_def_property_struct_type(prop, "RangeDestructionSettings");
	RNA_def_property_ui_text(prop, "Destruction Settings", "");

	prop = RNA_def_property(srna, "network", PROP_POINTER, PROP_NONE);
	RNA_def_property_flag(prop, PROP_NEVER_NULL);
	RNA_def_property_pointer_sdna(prop, NULL, "net");
	RNA_def_property_struct_type(prop, "RangeNetObjectSettings");
	RNA_def_property_ui_text(prop, "Network Settings", "");

	prop = RNA_def_property(srna, "use_explosive", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag2", OB_EXPLOSIVE);
	RNA_def_property_boolean_funcs(prop, NULL, "rna_GameObjectSettings_use_explosive_set");
	RNA_def_property_ui_text(prop, "Explosive",
	                         "Explode (fuse, impact, chain reaction or Python) with a radial impulse");
	RNA_def_property_update(prop, NC_OBJECT, NULL);

	prop = RNA_def_property(srna, "explosive", PROP_POINTER, PROP_NONE);
	RNA_def_property_flag(prop, PROP_NEVER_NULL);
	RNA_def_property_pointer_sdna(prop, NULL, "explosive");
	RNA_def_property_struct_type(prop, "RangeExplosiveSettings");
	RNA_def_property_ui_text(prop, "Explosive Settings", "");

	prop = RNA_def_property(srna, "use_deform", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag2", OB_DEFORMABLE);
	RNA_def_property_boolean_funcs(prop, NULL, "rna_GameObjectSettings_use_deform_set");
	RNA_def_property_ui_text(prop, "Deformation",
	                         "Dent the mesh around the contact point on strong hits and explosions");
	RNA_def_property_update(prop, NC_OBJECT, NULL);

	prop = RNA_def_property(srna, "deform", PROP_POINTER, PROP_NONE);
	RNA_def_property_flag(prop, PROP_NEVER_NULL);
	RNA_def_property_pointer_sdna(prop, NULL, "deform");
	RNA_def_property_struct_type(prop, "RangeDeformSettings");
	RNA_def_property_ui_text(prop, "Deformation Settings", "");

	prop = RNA_def_property(srna, "mass", PROP_FLOAT, PROP_NONE);
	RNA_def_property_range(prop, 0.01, 1000000.0);
	RNA_def_property_float_default(prop, 1.0f);
	RNA_def_property_ui_text(prop, "Mass", "Mass of the object");

	prop = RNA_def_property(srna, "radius", PROP_FLOAT, PROP_NONE | PROP_UNIT_LENGTH);
	RNA_def_property_float_sdna(prop, NULL, "inertia");
	RNA_def_property_range(prop, 0.01f, FLT_MAX);
	RNA_def_property_ui_range(prop, 0.01f, 10.0f, 1, 3);
	RNA_def_property_float_default(prop, 1.0f);
	RNA_def_property_ui_text(prop, "Radius", "Radius of bounding sphere and material physics");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "use_sleep", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag", OB_COLLISION_RESPONSE);
	RNA_def_property_ui_text(prop, "No Sleeping", "Disable auto (de)activation in physics simulation");

	prop = RNA_def_property(srna, "damping", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "damping");
	RNA_def_property_range(prop, 0.0, 1.0);
	RNA_def_property_float_default(prop, 0.04f);
	RNA_def_property_ui_text(prop, "Damping", "General movement damping");

	prop = RNA_def_property(srna, "rotation_damping", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "rdamping");
	RNA_def_property_range(prop, 0.0, 1.0);
	RNA_def_property_float_default(prop, 0.1f);
	RNA_def_property_ui_text(prop, "Rotation Damping", "General rotation damping");

	prop = RNA_def_property(srna, "velocity_min", PROP_FLOAT, PROP_DISTANCE);
	RNA_def_property_float_sdna(prop, NULL, "min_vel");
	RNA_def_property_range(prop, 0.0, 1000.0);
	RNA_def_property_ui_text(prop, "Velocity Min", "Clamp velocity to this minimum speed (except when totally still), "
	                         "in distance per second");

	prop = RNA_def_property(srna, "velocity_max", PROP_FLOAT, PROP_DISTANCE);
	RNA_def_property_float_sdna(prop, NULL, "max_vel");
	RNA_def_property_range(prop, 0.0, 1000.0);
	RNA_def_property_ui_text(prop, "Velocity Max", "Clamp velocity to this maximum speed, "
	                         "in distance per second");

	prop = RNA_def_property(srna, "angular_velocity_min", PROP_FLOAT, PROP_ANGLE);
	RNA_def_property_float_sdna(prop, NULL, "min_angvel");
	RNA_def_property_range(prop, 0.0, 1000.0);
	RNA_def_property_ui_text(prop, "Angular Velocity Min",
	                         "Clamp angular velocity to this minimum speed (except when totally still), "
	                         "in angle per second");

	prop = RNA_def_property(srna, "angular_velocity_max", PROP_FLOAT, PROP_ANGLE);
	RNA_def_property_float_sdna(prop, NULL, "max_angvel");
	RNA_def_property_range(prop, 0.0, 1000.0);
	RNA_def_property_ui_text(prop, "Angular Velocity Max", "Clamp angular velocity to this maximum speed, "
	                         "in angle per second");

	/* Character physics */
	prop = RNA_def_property(srna, "step_height", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "step_height");
	RNA_def_property_range(prop, 0.01, 1.0);
	RNA_def_property_float_default(prop, 0.15f);
	RNA_def_property_ui_text(prop, "Step Height", "Maximum height of steps the character can run over");

	prop = RNA_def_property(srna, "jump_speed", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "jump_speed");
	RNA_def_property_range(prop, 0.0, 1000.0);
	RNA_def_property_float_default(prop, 10.0f);
	RNA_def_property_ui_text(prop, "Jump Force", "Upward velocity applied to the character when jumping");

	prop = RNA_def_property(srna, "fall_speed", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "fall_speed");
	RNA_def_property_range(prop, 0.0, 1000.0);
	RNA_def_property_float_default(prop, 55.0f);
	RNA_def_property_ui_text(prop, "Fall Speed Max", "Maximum speed at which the character will fall");

	prop = RNA_def_property(srna, "max_slope", PROP_FLOAT, PROP_ANGLE);
	RNA_def_property_float_sdna(prop, NULL, "max_slope");
	RNA_def_property_range(prop, 0.0, M_PI_2);
	RNA_def_property_float_default(prop, M_PI_2);
	RNA_def_property_ui_text(prop, "Max Slope", "Maximum slope angle which the character will climb");

	prop = RNA_def_property(srna, "jump_max", PROP_INT, PROP_NONE);
	RNA_def_property_int_sdna(prop, NULL, "max_jumps");
	RNA_def_property_range(prop, 1, CHAR_MAX);
	RNA_def_property_ui_range(prop, 1, 10, 1, 1);
	RNA_def_property_int_default(prop, 1);
	RNA_def_property_ui_text(prop, "Max Jumps",
	                         "The maximum number of jumps the character can make before it hits the ground");

	prop = RNA_def_property(srna, "smooth_movement", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "smooth_movement");
	RNA_def_property_range(prop, 0, 1.0f);
	RNA_def_property_float_default(prop, 0);
	RNA_def_property_ui_text(prop, "Smooth Movement", "Smooth character movement");

	prop = RNA_def_property(srna, "jump_direction", PROP_FLOAT, PROP_XYZ);
	RNA_def_property_float_sdna(prop, NULL, "jump_direction");
	RNA_def_property_range(prop, -1.0f, 1.0f);
	RNA_def_property_float_default(prop, 0);
	RNA_def_property_ui_text(prop, "Jump Direction", "Character jump direction");

	prop = RNA_def_property(srna, "crouch_height", PROP_FLOAT, PROP_FACTOR);
	RNA_def_property_float_sdna(prop, NULL, "crouch_height");
	RNA_def_property_range(prop, 0.1f, 1.0f);
	RNA_def_property_float_default(prop, 0.5f);
	RNA_def_property_ui_text(prop, "Crouch Height",
	                         "Collision height when crouching, as a fraction of the standing height "
	                         "(the top of the shape shrinks, the feet stay on the ground)");

	prop = RNA_def_property(srna, "crawl_height", PROP_FLOAT, PROP_FACTOR);
	RNA_def_property_float_sdna(prop, NULL, "crawl_height");
	RNA_def_property_range(prop, 0.05f, 1.0f);
	RNA_def_property_float_default(prop, 0.3f);
	RNA_def_property_ui_text(prop, "Crawl Height",
	                         "Collision height when crawling (shape lies down along the object's Y axis), "
	                         "as a fraction of the standing height");

	{
		static EnumPropertyItem crawl_axis_items[] = {
			{OB_CRAWL_AXIS_POS_Y, "POS_Y", 0, "+Y", ""},
			{OB_CRAWL_AXIS_NEG_Y, "NEG_Y", 0, "-Y", ""},
			{OB_CRAWL_AXIS_POS_X, "POS_X", 0, "+X", ""},
			{OB_CRAWL_AXIS_NEG_X, "NEG_X", 0, "-X", ""},
			{0, NULL, 0, NULL, NULL}
		};
		prop = RNA_def_property(srna, "crawl_axis", PROP_ENUM, PROP_NONE);
		RNA_def_property_enum_sdna(prop, NULL, "crawl_axis");
		RNA_def_property_enum_items(prop, crawl_axis_items);
		RNA_def_property_ui_text(prop, "Crawl Front",
		                         "Front of the character (local axis): when crawling the body lies down "
		                         "from the feet towards this side");
	}

	prop = RNA_def_property(srna, "jump_tuck", PROP_FLOAT, PROP_FACTOR);
	RNA_def_property_float_sdna(prop, NULL, "jump_tuck");
	RNA_def_property_range(prop, 0.0f, 0.9f);
	RNA_def_property_float_default(prop, 0.3f);
	RNA_def_property_ui_text(prop, "Jump Tuck",
	                         "Part of the height removed from the bottom while rising in a jump (legs pulled up)");

	prop = RNA_def_property(srna, "crouch_speed", PROP_FLOAT, PROP_FACTOR);
	RNA_def_property_float_sdna(prop, NULL, "crouch_speed");
	RNA_def_property_range(prop, 0.0f, 2.0f);
	RNA_def_property_ui_range(prop, 0.0f, 1.0f, 1, 2);
	RNA_def_property_float_default(prop, 0.5f);
	RNA_def_property_ui_text(prop, "Crouch Speed", "Walk speed while crouched (1 = same as standing)");

	prop = RNA_def_property(srna, "crawl_speed", PROP_FLOAT, PROP_FACTOR);
	RNA_def_property_float_sdna(prop, NULL, "crawl_speed");
	RNA_def_property_range(prop, 0.0f, 2.0f);
	RNA_def_property_ui_range(prop, 0.0f, 1.0f, 1, 2);
	RNA_def_property_float_default(prop, 0.3f);
	RNA_def_property_ui_text(prop, "Crawl Speed", "Walk speed while crawling (1 = same as standing)");

	prop = RNA_def_property(srna, "run_speed", PROP_FLOAT, PROP_FACTOR);
	RNA_def_property_float_sdna(prop, NULL, "run_speed");
	RNA_def_property_range(prop, 1.0f, 10.0f);
	RNA_def_property_ui_range(prop, 1.0f, 4.0f, 1, 2);
	RNA_def_property_float_default(prop, 1.8f);
	RNA_def_property_ui_text(prop, "Run Speed", "Walk speed while running, standing only (1 = same as walking)");

	prop = RNA_def_property(srna, "use_auto_crouch", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "posture_flag", OB_POSTURE_AUTO_CROUCH);
	RNA_def_property_ui_text(prop, "Auto Crouch",
	                         "Crouch by itself when walking under something too low to pass standing");

	prop = RNA_def_property(srna, "use_face_movement", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "posture_flag", OB_POSTURE_FACE_MOVE);
	RNA_def_property_ui_text(prop, "Face Movement",
	                         "Turn the character smoothly towards where it walks (front = Crawl Front axis); "
	                         "use world/camera directions in the Motion actuator, not Local");

	prop = RNA_def_property(srna, "posture_property", PROP_STRING, PROP_NONE);
	RNA_def_property_string_sdna(prop, NULL, "posture_prop");
	RNA_def_property_ui_text(prop, "Posture Property",
	                         "Game property kept up to date with the posture: STAND, CROUCH, CRAWL, JUMP_TUCK or RUN "
	                         "(created if missing; use a Property sensor to switch animations)");

	prop = RNA_def_property(srna, "use_jump_tuck", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "posture_flag", OB_POSTURE_JUMP_TUCK);
	RNA_def_property_ui_text(prop, "Jump Tuck", "Pull the bottom of the collision shape up while rising in a jump");

	/* Collision Masks */
	prop = RNA_def_property(srna, "collision_group", PROP_BOOLEAN, PROP_LAYER_MEMBER);
	RNA_def_property_boolean_sdna(prop, NULL, "col_group", 1);
	RNA_def_property_array(prop, OB_MAX_COL_MASKS);
	RNA_def_property_ui_text(prop, "Collision Group", "The collision group of the object");
	RNA_def_property_boolean_funcs(prop, "rna_GameObjectSettings_col_group_get", "rna_GameObjectSettings_col_group_set");

	prop = RNA_def_property(srna, "collision_mask", PROP_BOOLEAN, PROP_LAYER_MEMBER);
	RNA_def_property_boolean_sdna(prop, NULL, "col_mask", 1);
	RNA_def_property_array(prop, OB_MAX_COL_MASKS);
	RNA_def_property_ui_text(prop, "Collision Mask", "The groups this object can collide with");
	RNA_def_property_boolean_funcs(prop, "rna_GameObjectSettings_col_mask_get", "rna_GameObjectSettings_col_mask_set");

	/* lock position */
	prop = RNA_def_property(srna, "lock_location_x", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag2", OB_LOCK_RIGID_BODY_X_AXIS);
	RNA_def_property_ui_text(prop, "Lock X Axis", "Disable simulation of linear motion along the X axis");

	prop = RNA_def_property(srna, "lock_location_y", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag2", OB_LOCK_RIGID_BODY_Y_AXIS);
	RNA_def_property_ui_text(prop, "Lock Y Axis", "Disable simulation of linear motion along the Y axis");

	prop = RNA_def_property(srna, "lock_location_z", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag2", OB_LOCK_RIGID_BODY_Z_AXIS);
	RNA_def_property_ui_text(prop, "Lock Z Axis", "Disable simulation of linear motion along the Z axis");


	/* lock rotation */
	prop = RNA_def_property(srna, "lock_rotation_x", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag2", OB_LOCK_RIGID_BODY_X_ROT_AXIS);
	RNA_def_property_ui_text(prop, "Lock X Rotation Axis", "Disable simulation of angular motion along the X axis");

	prop = RNA_def_property(srna, "lock_rotation_y", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag2", OB_LOCK_RIGID_BODY_Y_ROT_AXIS);
	RNA_def_property_ui_text(prop, "Lock Y Rotation Axis", "Disable simulation of angular motion along the Y axis");

	prop = RNA_def_property(srna, "lock_rotation_z", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag2", OB_LOCK_RIGID_BODY_Z_ROT_AXIS);
	RNA_def_property_ui_text(prop, "Lock Z Rotation Axis", "Disable simulation of angular motion along the Z axis");

	prop = RNA_def_property(srna, "predefined_bound", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "Mesh");
	RNA_def_property_pointer_sdna(prop, NULL, "gamePredefinedBound");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Predefined Bound", "Predefined mesh bounding volume used when Auto Update Bound is disable");


	prop = RNA_def_property(srna, "use_physics_fh", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag", OB_DO_FH);
	RNA_def_property_ui_text(prop, "Use Force Field", "React to force field physics settings");

	prop = RNA_def_property(srna, "use_rotate_from_normal", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag", OB_ROT_FH);
	RNA_def_property_ui_text(prop, "Rotate From Normal",
	                         "Use face normal to rotate object, so that it points away from the surface");

	prop = RNA_def_property(srna, "form_factor", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "formfactor");
	RNA_def_property_range(prop, 0.0, 1000.0);
	RNA_def_property_float_default(prop, 0.4f);
	RNA_def_property_ui_text(prop, "Form Factor", "Form factor scales the inertia tensor");

	prop = RNA_def_property(srna, "use_anisotropic_friction", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag", OB_ANISOTROPIC_FRICTION);
	RNA_def_property_ui_text(prop, "Anisotropic Friction", "Enable anisotropic friction");

	prop = RNA_def_property(srna, "friction_coefficients", PROP_FLOAT, PROP_XYZ);
	RNA_def_property_float_sdna(prop, NULL, "anisotropicFriction");
	RNA_def_property_range(prop, 0.0, 1.0);
	RNA_def_property_ui_text(prop, "Friction Coefficients",
	                         "Relative friction coefficients in the in the X, Y and Z directions, "
	                         "when anisotropic friction is enabled");

	prop = RNA_def_property(srna, "use_collision_bounds", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag", OB_BOUNDS);
	RNA_def_property_ui_text(prop, "Use Collision Bounds", "Specify a collision bounds type other than the default");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "collision_bounds_type", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "collision_boundtype");
	RNA_def_property_enum_items(prop, collision_bounds_items);
	RNA_def_property_enum_funcs(prop, NULL, NULL, "rna_Object_collision_bounds_itemf");
	RNA_def_property_ui_text(prop, "Collision Shape",  "Select the collision shape that better fits the object");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "collision_bound", PROP_POINTER, PROP_NONE);
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Collider Object", "Use an object as a collision box, leave empty to calculate the triangle mesh for this object");

	prop = RNA_def_property(srna, "use_collision_compound", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag", OB_CHILD);
	RNA_def_property_ui_text(prop, "Collision Compound", "Add children to form a compound collision object");

	prop = RNA_def_property(srna, "collision_margin", PROP_FLOAT, PROP_NONE | PROP_UNIT_LENGTH);
	RNA_def_property_float_sdna(prop, NULL, "margin");
	RNA_def_property_range(prop, 0.0, 1.0);
	RNA_def_property_float_default(prop, 0.04f);
	RNA_def_property_ui_text(prop, "Collision Margin",
	                         "Extra margin around object for collision detection, small amount required "
	                         "for stability. In most cases margin can be set to 0.0 for static/not moving objects."
							 "If you have jittering, decrease the margin");

	prop = RNA_def_property(srna, "soft_body", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "bsoft");
	RNA_def_property_ui_text(prop, "Soft Body Settings", "Settings for Bullet soft body simulation");

	prop = RNA_def_property(srna, "use_obstacle_create", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag", OB_HASOBSTACLE);
	RNA_def_property_ui_text(prop, "Create obstacle", "Create representation for obstacle simulation");

	prop = RNA_def_property(srna, "obstacle_radius", PROP_FLOAT, PROP_NONE | PROP_UNIT_LENGTH);
	RNA_def_property_float_sdna(prop, NULL, "obstacleRad");
	RNA_def_property_range(prop, 0.0, 1000.0);
	RNA_def_property_float_default(prop, 1.0f);
	RNA_def_property_ui_text(prop, "Obstacle Radius", "Radius of object representation in obstacle simulation");

	prop = RNA_def_property(srna, "friction", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "friction");
	RNA_def_property_range(prop, 0, 100);
	RNA_def_property_ui_text(prop, "Friction", "Coulomb friction coefficient, when inside the physics distance area");

	prop = RNA_def_property(srna, "rolling_friction", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "rolling_friction");
	RNA_def_property_range(prop, 0, 100);
	RNA_def_property_ui_text(prop, "Rolling Friction", "Coulomb friction coefficient of rounded shapes");

	prop = RNA_def_property(srna, "elasticity", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "reflect");
	RNA_def_property_range(prop, 0, 1);
	RNA_def_property_ui_text(prop, "Elasticity", "Elasticity of collisions");

	/* FH/Force Field Settings */
	prop = RNA_def_property(srna, "use_fh_normal", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "dynamode", OB_FH_NOR);
	RNA_def_property_ui_text(prop, "Align to Normal",
	                         "Align dynamic game objects along the surface normal, "
	                         "when inside the physics distance area");

	prop = RNA_def_property(srna, "fh_force", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "fh");
	RNA_def_property_range(prop, 0, 1);
	RNA_def_property_ui_range(prop, 0.0, 1.0, 10, 2);
	RNA_def_property_ui_text(prop, "Force", "Upward spring force, when inside the physics distance area");
	
	prop = RNA_def_property(srna, "fh_distance", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "fhdist");
	RNA_def_property_range(prop, 0, 20);
	RNA_def_property_ui_text(prop, "Distance", "Distance of the physics area");
	
	prop = RNA_def_property(srna, "fh_damping", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "xyfrict");
	RNA_def_property_range(prop, 0, 1);
	RNA_def_property_ui_text(prop, "Damping", "Damping of the spring force, when inside the physics distance area");
	
	/* state */

	prop = RNA_def_property(srna, "states_visible", PROP_BOOLEAN, PROP_LAYER_MEMBER);
	RNA_def_property_boolean_sdna(prop, NULL, "state", 1);
	RNA_def_property_array(prop, OB_MAX_STATES);
	RNA_def_property_ui_text(prop, "State", "State determining which controllers are displayed");
	RNA_def_property_boolean_funcs(prop, "rna_GameObjectSettings_state_get", "rna_GameObjectSettings_state_set");

	prop = RNA_def_property(srna, "state_names", PROP_COLLECTION, PROP_NONE);
	RNA_def_property_struct_type(prop, "GameStateName");
	RNA_def_property_collection_funcs(prop, "rna_GameObjectSettings_state_names_begin", "rna_iterator_array_next",
	                                  "rna_iterator_array_end", "rna_iterator_array_get", NULL, NULL, NULL, NULL);
	RNA_def_property_ui_text(prop, "State Names", "User names of the 30 logic states");

	prop = RNA_def_property(srna, "brick_groups", PROP_COLLECTION, PROP_NONE);
	RNA_def_property_collection_sdna(prop, NULL, "brick_groups", NULL);
	RNA_def_property_struct_type(prop, "LogicBrickGroup");
	RNA_def_property_srna(prop, "LogicBrickGroups");
	RNA_def_property_ui_text(prop, "Brick Groups", "Groups offered by the group field of the logic bricks");

	prop = RNA_def_property(srna, "active_brick_group_index", PROP_INT, PROP_UNSIGNED);
	RNA_def_property_int_sdna(prop, NULL, "actbrickgroup");
	RNA_def_property_ui_text(prop, "Active Brick Group", "Brick group selected in the list");

	prop = RNA_def_property(srna, "used_states", PROP_BOOLEAN, PROP_LAYER_MEMBER);
	RNA_def_property_array(prop, OB_MAX_STATES);
	RNA_def_property_ui_text(prop, "Used State", "States which are being used by controllers");
	RNA_def_property_clear_flag(prop, PROP_EDITABLE);
	RNA_def_property_boolean_funcs(prop, "rna_GameObjectSettings_used_state_get", NULL);

	prop = RNA_def_property(srna, "states_initial", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "init_state", 1);
	RNA_def_property_array(prop, OB_MAX_STATES);
	RNA_def_property_ui_text(prop, "Initial State", "Initial state when the game starts");

	prop = RNA_def_property(srna, "show_debug_state", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "scaflag", OB_DEBUGSTATE);
	RNA_def_property_ui_text(prop, "Debug State", "Print state debug info in the game engine");
	RNA_def_property_ui_icon(prop, ICON_INFO, 0);

	prop = RNA_def_property(srna, "use_all_states", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "scaflag", OB_ALLSTATE);
	RNA_def_property_ui_text(prop, "All", "Set all state bits");

	prop = RNA_def_property(srna, "show_state_panel", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "scaflag", OB_SHOWSTATE);
	RNA_def_property_ui_text(prop, "States", "Show state panel");
	RNA_def_property_ui_icon(prop, ICON_RIGHTARROW, 1);

	/* activity culling */
	prop = RNA_def_property(srna, "activity_culling", PROP_POINTER, PROP_NONE);
	RNA_def_property_flag(prop, PROP_NEVER_NULL);
	RNA_def_property_pointer_sdna(prop, NULL, "activityCulling");
	RNA_def_property_struct_type(prop, "ObjectActivityCulling");
	RNA_def_property_ui_text(prop, "Object Activity Culling", "");

	rna_def_game_object_activity_culling(brna);
}

static void rna_def_object_constraints(BlenderRNA *brna, PropertyRNA *cprop)
{
	StructRNA *srna;
	PropertyRNA *prop;

	FunctionRNA *func;
	PropertyRNA *parm;

	RNA_def_property_srna(cprop, "ObjectConstraints");
	srna = RNA_def_struct(brna, "ObjectConstraints", NULL);
	RNA_def_struct_sdna(srna, "Object");
	RNA_def_struct_ui_text(srna, "Object Constraints", "Collection of object constraints");


	/* Collection active property */
	prop = RNA_def_property(srna, "active", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "Constraint");
	RNA_def_property_pointer_funcs(prop, "rna_Object_active_constraint_get",
	                               "rna_Object_active_constraint_set", NULL, NULL);
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Active Constraint", "Active Object constraint");


	/* Constraint collection */
	func = RNA_def_function(srna, "new", "rna_Object_constraints_new");
	RNA_def_function_ui_description(func, "Add a new constraint to this object");
	RNA_def_function_flag(func, FUNC_USE_MAIN);
	/* object to add */
	parm = RNA_def_enum(func, "type", rna_enum_constraint_type_items, 1, "", "Constraint type to add");
	RNA_def_parameter_flags(parm, 0, PARM_REQUIRED);
	/* return type */
	parm = RNA_def_pointer(func, "constraint", "Constraint", "", "New constraint");
	RNA_def_function_return(func, parm);

	func = RNA_def_function(srna, "remove", "rna_Object_constraints_remove");
	RNA_def_function_ui_description(func, "Remove a constraint from this object");
	RNA_def_function_flag(func, FUNC_USE_MAIN | FUNC_USE_REPORTS);
	/* constraint to remove */
	parm = RNA_def_pointer(func, "constraint", "Constraint", "", "Removed constraint");
	RNA_def_parameter_flags(parm, PROP_NEVER_NULL, PARM_REQUIRED | PARM_RNAPTR);
	RNA_def_parameter_clear_flags(parm, PROP_THICK_WRAP, 0);

	func = RNA_def_function(srna, "clear", "rna_Object_constraints_clear");
	RNA_def_function_flag(func, FUNC_USE_MAIN);
	RNA_def_function_ui_description(func, "Remove all constraint from this object");
}

/* object.modifiers */
static void rna_def_object_modifiers(BlenderRNA *brna, PropertyRNA *cprop)
{
	StructRNA *srna;

	FunctionRNA *func;
	PropertyRNA *parm;

	RNA_def_property_srna(cprop, "ObjectModifiers");
	srna = RNA_def_struct(brna, "ObjectModifiers", NULL);
	RNA_def_struct_sdna(srna, "Object");
	RNA_def_struct_ui_text(srna, "Object Modifiers", "Collection of object modifiers");

#if 0
	prop = RNA_def_property(srna, "active", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "EditBone");
	RNA_def_property_pointer_sdna(prop, NULL, "act_edbone");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Active EditBone", "Armatures active edit bone");
	/*RNA_def_property_update(prop, 0, "rna_Armature_act_editbone_update"); */
	RNA_def_property_pointer_funcs(prop, NULL, "rna_Armature_act_edit_bone_set", NULL, NULL);

	/* todo, redraw */
/*		RNA_def_property_collection_active(prop, prop_act); */
#endif

	/* add modifier */
	func = RNA_def_function(srna, "new", "rna_Object_modifier_new");
	RNA_def_function_flag(func, FUNC_USE_CONTEXT | FUNC_USE_REPORTS);
	RNA_def_function_ui_description(func, "Add a new modifier");
	parm = RNA_def_string(func, "name", "Name", 0, "", "New name for the modifier");
	RNA_def_parameter_flags(parm, 0, PARM_REQUIRED);
	/* modifier to add */
	parm = RNA_def_enum(func, "type", rna_enum_object_modifier_type_items, 1, "", "Modifier type to add");
	RNA_def_parameter_flags(parm, 0, PARM_REQUIRED);
	/* return type */
	parm = RNA_def_pointer(func, "modifier", "Modifier", "", "Newly created modifier");
	RNA_def_function_return(func, parm);

	/* remove modifier */
	func = RNA_def_function(srna, "remove", "rna_Object_modifier_remove");
	RNA_def_function_flag(func, FUNC_USE_CONTEXT | FUNC_USE_REPORTS);
	RNA_def_function_ui_description(func, "Remove an existing modifier from the object");
	/* modifier to remove */
	parm = RNA_def_pointer(func, "modifier", "Modifier", "", "Modifier to remove");
	RNA_def_parameter_flags(parm, PROP_NEVER_NULL, PARM_REQUIRED | PARM_RNAPTR);
	RNA_def_parameter_clear_flags(parm, PROP_THICK_WRAP, 0);

	/* clear all modifiers */
	func = RNA_def_function(srna, "clear", "rna_Object_modifier_clear");
	RNA_def_function_flag(func, FUNC_USE_CONTEXT);
	RNA_def_function_ui_description(func, "Remove all modifiers from the object");
}

/* object.particle_systems */
static void rna_def_object_particle_systems(BlenderRNA *brna, PropertyRNA *cprop)
{
	StructRNA *srna;

	PropertyRNA *prop;

	/* FunctionRNA *func; */
	/* PropertyRNA *parm; */

	RNA_def_property_srna(cprop, "ParticleSystems");
	srna = RNA_def_struct(brna, "ParticleSystems", NULL);
	RNA_def_struct_sdna(srna, "Object");
	RNA_def_struct_ui_text(srna, "Particle Systems", "Collection of particle systems");

	prop = RNA_def_property(srna, "active", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "ParticleSystem");
	RNA_def_property_pointer_funcs(prop, "rna_Object_active_particle_system_get", NULL, NULL, NULL);
	RNA_def_property_ui_text(prop, "Active Particle System", "Active particle system being displayed");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "active_index", PROP_INT, PROP_UNSIGNED);
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE);
	RNA_def_property_int_funcs(prop, "rna_Object_active_particle_system_index_get",
	                           "rna_Object_active_particle_system_index_set",
	                           "rna_Object_active_particle_system_index_range");
	RNA_def_property_ui_text(prop, "Active Particle System Index", "Index of active particle system slot");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_particle_update");
}


/* object.vertex_groups */
static void rna_def_object_vertex_groups(BlenderRNA *brna, PropertyRNA *cprop)
{
	StructRNA *srna;

	PropertyRNA *prop;

	FunctionRNA *func;
	PropertyRNA *parm;

	RNA_def_property_srna(cprop, "VertexGroups");
	srna = RNA_def_struct(brna, "VertexGroups", NULL);
	RNA_def_struct_sdna(srna, "Object");
	RNA_def_struct_ui_text(srna, "Vertex Groups", "Collection of vertex groups");

	prop = RNA_def_property(srna, "active", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "VertexGroup");
	RNA_def_property_pointer_funcs(prop, "rna_Object_active_vertex_group_get",
	                               "rna_Object_active_vertex_group_set", NULL, NULL);
	RNA_def_property_ui_text(prop, "Active Vertex Group", "Vertex groups of the object");
	RNA_def_property_update(prop, NC_GEOM | ND_DATA, "rna_Object_internal_update_data");

	prop = RNA_def_property(srna, "active_index", PROP_INT, PROP_UNSIGNED);
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE);
	RNA_def_property_int_sdna(prop, NULL, "actdef");
	RNA_def_property_int_funcs(prop, "rna_Object_active_vertex_group_index_get",
	                           "rna_Object_active_vertex_group_index_set",
	                           "rna_Object_active_vertex_group_index_range");
	RNA_def_property_ui_text(prop, "Active Vertex Group Index", "Active index in vertex group array");
	RNA_def_property_update(prop, NC_GEOM | ND_DATA, "rna_Object_internal_update_data");

	/* vertex groups */ /* add_vertex_group */
	func = RNA_def_function(srna, "new", "rna_Object_vgroup_new");
	RNA_def_function_ui_description(func, "Add vertex group to object");
	RNA_def_string(func, "name", "Group", 0, "", "Vertex group name"); /* optional */
	parm = RNA_def_pointer(func, "group", "VertexGroup", "", "New vertex group");
	RNA_def_function_return(func, parm);

	func = RNA_def_function(srna, "remove", "rna_Object_vgroup_remove");
	RNA_def_function_flag(func, FUNC_USE_REPORTS);
	RNA_def_function_ui_description(func, "Delete vertex group from object");
	parm = RNA_def_pointer(func, "group", "VertexGroup", "", "Vertex group to remove");
	RNA_def_parameter_flags(parm, PROP_NEVER_NULL, PARM_REQUIRED | PARM_RNAPTR);
	RNA_def_parameter_clear_flags(parm, PROP_THICK_WRAP, 0);

	func = RNA_def_function(srna, "clear", "rna_Object_vgroup_clear");
	RNA_def_function_ui_description(func, "Delete all vertex groups from object");
}


static void rna_def_object_lodlevel(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	srna = RNA_def_struct(brna, "LodLevel", NULL);
	RNA_def_struct_sdna(srna, "LodLevel");

	prop = RNA_def_property(srna, "distance", PROP_FLOAT, PROP_DISTANCE);
	RNA_def_property_float_sdna(prop, NULL, "distance");
	RNA_def_property_range(prop, 0.0, FLT_MAX);
	RNA_def_property_ui_text(prop, "Distance", "Distance to begin using this level of detail");
	RNA_def_property_update(prop, NC_OBJECT | ND_LOD, "rna_Object_lod_distance_update");

	prop = RNA_def_property(srna, "object_hysteresis_percentage", PROP_INT, PROP_PERCENTAGE);
	RNA_def_property_int_sdna(prop, NULL, "obhysteresis");
	RNA_def_property_range(prop, 0, 100);
	RNA_def_property_ui_range(prop, 0, 100, 10, 1);
	RNA_def_property_ui_text(prop, "Hysteresis %",
	                         "Minimum distance change required to transition to the previous level of detail");
	RNA_def_property_update(prop, NC_OBJECT | ND_LOD, NULL);

	prop = RNA_def_property(srna, "object", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "source");
	RNA_def_property_struct_type(prop, "Object");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Object", "Object to use for this level of detail");
	RNA_def_property_update(prop, NC_OBJECT | ND_LOD, NULL);

	prop = RNA_def_property(srna, "use_mesh", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flags", OB_LOD_USE_MESH);
	RNA_def_property_ui_text(prop, "Use Mesh", "Use the mesh from this object at this level of detail");
	RNA_def_property_ui_icon(prop, ICON_MESH_DATA, 0);
	RNA_def_property_update(prop, NC_OBJECT | ND_LOD, NULL);

	prop = RNA_def_property(srna, "use_material", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flags", OB_LOD_USE_MAT);
	RNA_def_property_ui_text(prop, "Use Material", "Use the material from this object at this level of detail");
	RNA_def_property_ui_icon(prop, ICON_MATERIAL, 0);
	RNA_def_property_update(prop, NC_OBJECT | ND_LOD, NULL);

	prop = RNA_def_property(srna, "use_object_hysteresis", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flags", OB_LOD_USE_HYST);
	RNA_def_property_ui_text(prop, "Hysteresis Override", "Override LoD Hysteresis scene setting for this LoD level");
	RNA_def_property_update(prop, NC_OBJECT | ND_LOD, NULL);

	prop = RNA_def_property(srna, "use_invisible_mesh", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flags", OB_LOD_USE_INVISIBLE);
	RNA_def_property_ui_text(prop, "Invisible", "When the object reaches this lodlevel it will no longer render");
	RNA_def_property_ui_icon(prop, ICON_RESTRICT_RENDER_OFF, 0);
	RNA_def_property_update(prop, NC_OBJECT | ND_LOD, NULL);

	prop = RNA_def_property(srna, "use_billboard", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flags", OB_LOD_USE_BILLBOARD);
	RNA_def_property_ui_text(prop, "Billboard", "Flat impostor: this level's mesh turns around Z to face the camera. Cheapest (one texture read per pixel), best for trees and foliage seen from the side; looks flat from above");
	RNA_def_property_update(prop, NC_OBJECT | ND_LOD, NULL);

	prop = RNA_def_property(srna, "use_atlas", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flags", OB_LOD_USE_ATLAS);
	RNA_def_property_ui_text(prop, "Multi-Angle Atlas",
	                          "Billboard texture is a grid of views around Z; pick the cell matching the camera angle each frame");
	RNA_def_property_update(prop, NC_OBJECT | ND_LOD, NULL);

	prop = RNA_def_property(srna, "atlas_columns", PROP_INT, PROP_NONE);
	RNA_def_property_int_sdna(prop, NULL, "atlas_cols");
	RNA_def_property_range(prop, 1, 16);
	RNA_def_property_ui_text(prop, "Atlas Columns", "Number of columns in the multi-angle impostor atlas");
	RNA_def_property_update(prop, NC_OBJECT | ND_LOD, NULL);

	prop = RNA_def_property(srna, "atlas_rows", PROP_INT, PROP_NONE);
	RNA_def_property_int_sdna(prop, NULL, "atlas_rows");
	RNA_def_property_range(prop, 1, 16);
	RNA_def_property_ui_text(prop, "Atlas Rows", "Number of rows in the multi-angle impostor atlas");
	RNA_def_property_update(prop, NC_OBJECT | ND_LOD, NULL);
}

static void rna_def_object_wheel_settings(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	srna = RNA_def_struct(brna, "VehicleWheel", NULL);
	RNA_def_struct_sdna(srna, "bWheelSettings");
	RNA_def_struct_ui_text(srna, "Vehicle Wheel", "Object reference used as a wheel by a vehicle chassis");

	prop = RNA_def_property(srna, "object", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "ob");
	RNA_def_property_struct_type(prop, "Object");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Object", "Object to use as this wheel");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "radius", PROP_FLOAT, PROP_DISTANCE);
	RNA_def_property_range(prop, 0.0f, FLT_MAX);
	RNA_def_property_ui_range(prop, 0.0f, 2.0f, 1, 3);
	RNA_def_property_float_default(prop, 0.3f);
	RNA_def_property_ui_text(prop, "Radius",
	                          "Wheel radius; 0 auto-detects from the wheel object's mesh bounds");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "suspension_rest_length", PROP_FLOAT, PROP_DISTANCE);
	RNA_def_property_range(prop, 0.0f, FLT_MAX);
	RNA_def_property_ui_range(prop, 0.0f, 1.0f, 1, 3);
	RNA_def_property_float_default(prop, 0.3f);
	RNA_def_property_ui_text(prop, "Suspension Rest Length",
	                          "Suspension rest length for this wheel; 0 uses the default (0.3m)");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "has_steering", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "has_steering", 1);
	RNA_def_property_ui_text(prop, "Steering", "This wheel responds to steering input");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "has_drive", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "has_drive", 1);
	RNA_def_property_ui_text(prop, "Drive",
	                          "This wheel receives engine force (used by game logic, e.g. Drive Type FWD/RWD/AWD "
	                          "and the handbrake); has no effect on the physics engine by itself");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "show_expanded", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flags", WHEEL_SHOW_EXPANDED);
	RNA_def_property_ui_text(prop, "Expanded", "Show this wheel's tuning fields in the user interface");
	RNA_def_property_ui_icon(prop, ICON_TRIA_RIGHT, 1);
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "suspension_stiffness", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "suspension_stiffness");
	RNA_def_property_range(prop, 0.0f, FLT_MAX);
	RNA_def_property_ui_range(prop, 0.0f, 50.0f, 1, 2);
	RNA_def_property_float_default(prop, 5.88f);
	RNA_def_property_ui_text(prop, "Stiffness",
	                          "Suspension spring stiffness for this wheel; 0 uses the default (5.88)");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "suspension_damping", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "suspension_damping");
	RNA_def_property_range(prop, 0.0f, FLT_MAX);
	RNA_def_property_ui_range(prop, 0.0f, 3.0f, 1, 2);
	RNA_def_property_float_default(prop, 0.88f);
	RNA_def_property_ui_text(prop, "Damping",
	                          "Suspension damping relaxation for this wheel; 0 uses the default (0.88)");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "suspension_compression", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "suspension_compression");
	RNA_def_property_range(prop, 0.0f, FLT_MAX);
	RNA_def_property_ui_range(prop, 0.0f, 3.0f, 1, 2);
	RNA_def_property_float_default(prop, 0.83f);
	RNA_def_property_ui_text(prop, "Compression",
	                          "Suspension damping compression for this wheel; 0 uses the default (0.83)");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "friction", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "friction");
	RNA_def_property_range(prop, 0.0f, FLT_MAX);
	RNA_def_property_ui_range(prop, 0.0f, 20.0f, 1, 2);
	RNA_def_property_float_default(prop, 10.5f);
	RNA_def_property_ui_text(prop, "Friction",
	                          "Tire friction slip for this wheel; 0 uses the default (10.5)");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "roll_influence", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "roll_influence");
	RNA_def_property_range(prop, 0.0f, FLT_MAX);
	RNA_def_property_ui_range(prop, 0.0f, 1.0f, 1, 2);
	RNA_def_property_float_default(prop, 0.1f);
	RNA_def_property_ui_text(prop, "Roll Influence",
	                          "How much this wheel reduces chassis roll; 0 uses the default (0.1)");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "max_suspension_travel", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "max_suspension_travel_cm");
	RNA_def_property_range(prop, 0.0f, FLT_MAX);
	RNA_def_property_ui_range(prop, 0.0f, 100.0f, 1, 2);
	RNA_def_property_float_default(prop, 500.0f);
	RNA_def_property_ui_text(prop, "Max Suspension Travel",
	                          "Maximum suspension travel, in centimeters, for this wheel; 0 uses the default (500)");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "max_suspension_force", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "max_suspension_force");
	RNA_def_property_range(prop, 0.0f, FLT_MAX);
	RNA_def_property_ui_range(prop, 0.0f, 20000.0f, 10, 0);
	RNA_def_property_float_default(prop, 6000.0f);
	RNA_def_property_ui_text(prop, "Max Suspension Force",
	                          "Maximum force the suspension can apply for this wheel; 0 uses the default (6000)");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);
}

static void rna_def_object_gear_ratio(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	srna = RNA_def_struct(brna, "VehicleGear", NULL);
	RNA_def_struct_sdna(srna, "bGearRatio");
	RNA_def_struct_ui_text(srna, "Vehicle Gear", "One gear ratio slot in a vehicle chassis's gearbox");

	prop = RNA_def_property(srna, "ratio", PROP_FLOAT, PROP_NONE);
	RNA_def_property_range(prop, -FLT_MAX, FLT_MAX);
	RNA_def_property_ui_range(prop, -5.0f, 5.0f, 1, 2);
	RNA_def_property_float_default(prop, 1.0f);
	RNA_def_property_ui_text(prop, "Ratio",
	                          "Gear ratio applied to engine torque; negative is reverse gear");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);
}

static void rna_def_object_animation_event(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	/* Animation Event */
	srna = RNA_def_struct(brna, "AnimationEvent", NULL);
	RNA_def_struct_sdna(srna, "AnimationEvent");

	prop = RNA_def_property(srna, "show_expanded", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ANIMEVENT_SHOW);
	RNA_def_property_ui_text(prop, "Expanded", "Set expanded in the user interface");
	RNA_def_property_ui_icon(prop, ICON_TRIA_RIGHT, 1);
	RNA_def_property_update(prop, NC_OBJECT, NULL);

	prop = RNA_def_property(srna, "anim", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "action");
	RNA_def_property_struct_type(prop, "Action");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Animation", "Animation Target");
	RNA_def_property_update(prop, NC_OBJECT, NULL);

	prop = RNA_def_property(srna, "eventcall", PROP_STRING, PROP_NONE);
	RNA_def_property_ui_text(prop, "Animation Event", "Function that should be called if any trigger triggered (component.module)");
	RNA_def_property_update(prop, NC_OBJECT, NULL);

	prop = RNA_def_property(srna, "triggers", PROP_COLLECTION, PROP_NONE);
	RNA_def_property_struct_type(prop, "AnimationEventTrigger");
	RNA_def_property_ui_text(prop, "", "");
	RNA_def_property_update(prop, NC_OBJECT, NULL);
}

static void rna_def_object_animation_event_trigger(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	/* Animation Event Trigger */
	srna = RNA_def_struct(brna, "AnimationEventTrigger", NULL);
	RNA_def_struct_sdna(srna, "AnimationEventTrigger");

	prop = RNA_def_property(srna, "frame", PROP_INT, PROP_NONE);
	RNA_def_property_ui_text(prop, "Animation Trigger Frame", "Frame where the trigger should be triggered");
	RNA_def_property_update(prop, NC_OBJECT, NULL);

	prop = RNA_def_property(srna, "custom_arg", PROP_STRING, PROP_NONE);
	RNA_def_property_ui_text(prop, "Custom Argument", "Add a custom argument to use in conjunction with the function ex: def function_name(object, argument)");
	RNA_def_property_update(prop, NC_OBJECT, NULL);
}

static void rna_def_object(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem up_items[] = {
		{OB_POSX, "X", 0, "X", ""},
		{OB_POSY, "Y", 0, "Y", ""},
		{OB_POSZ, "Z", 0, "Z", ""},
		{0, NULL, 0, NULL, NULL}
	};

	static const EnumPropertyItem drawtype_items[] = {
		{OB_BOUNDBOX, "BOUNDS", 0, "Bounds", "Draw the bounds of the object"},
		{OB_WIRE, "WIRE", 0, "Wire", "Draw the object as a wireframe"},
		{OB_SOLID, "SOLID", 0, "Solid", "Draw the object as a solid (if solid drawing is enabled in the viewport)"},
		{OB_TEXTURE, "TEXTURED", 0, "Textured",
		             "Draw the object with textures (if textures are enabled in the viewport)"},
		{0, NULL, 0, NULL, NULL}
	};

	static const EnumPropertyItem boundtype_items[] = {
		{OB_BOUND_BOX, "BOX", 0, "Box", "Draw bounds as box"},
		{OB_BOUND_SPHERE, "SPHERE", 0, "Sphere", "Draw bounds as sphere"},
		{OB_BOUND_CYLINDER, "CYLINDER", 0, "Cylinder", "Draw bounds as cylinder"},
		{OB_BOUND_CONE, "CONE", 0, "Cone", "Draw bounds as cone"},
		{OB_BOUND_CAPSULE, "CAPSULE", 0, "Capsule", "Draw bounds as capsule"},
		{0, NULL, 0, NULL, NULL}
	};


	/* XXX: this RNA enum define is currently duplicated for objects,
	 *      since there is some text here which is not applicable */
	static const EnumPropertyItem prop_rotmode_items[] = {
		{ROT_MODE_QUAT, "QUATERNION", 0, "Quaternion (WXYZ)", "No Gimbal Lock"},
		{ROT_MODE_XYZ, "XYZ", 0, "XYZ Euler", "XYZ Rotation Order - prone to Gimbal Lock (default)"},
		{ROT_MODE_XZY, "XZY", 0, "XZY Euler", "XZY Rotation Order - prone to Gimbal Lock"},
		{ROT_MODE_YXZ, "YXZ", 0, "YXZ Euler", "YXZ Rotation Order - prone to Gimbal Lock"},
		{ROT_MODE_YZX, "YZX", 0, "YZX Euler", "YZX Rotation Order - prone to Gimbal Lock"},
		{ROT_MODE_ZXY, "ZXY", 0, "ZXY Euler", "ZXY Rotation Order - prone to Gimbal Lock"},
		{ROT_MODE_ZYX, "ZYX", 0, "ZYX Euler", "ZYX Rotation Order - prone to Gimbal Lock"},
		{ROT_MODE_AXISANGLE, "AXIS_ANGLE", 0, "Axis Angle",
		                     "Axis Angle (W+XYZ), defines a rotation around some axis defined by 3D-Vector"},
		{0, NULL, 0, NULL, NULL}
	};

	static float default_quat[4] = {1, 0, 0, 0};    /* default quaternion values */
	static float default_axisAngle[4] = {0, 0, 1, 0};   /* default axis-angle rotation values */
	static float default_scale[3] = {1, 1, 1}; /* default scale values */
	static int boundbox_dimsize[] = {8, 3};

	srna = RNA_def_struct(brna, "Object", "ID");
	RNA_def_struct_ui_text(srna, "Object", "Object data-block defining an object in a scene");
	RNA_def_struct_clear_flag(srna, STRUCT_ID_REFCOUNT);
	RNA_def_struct_ui_icon(srna, ICON_OBJECT_DATA);

	prop = RNA_def_property(srna, "data", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "ID");
	RNA_def_property_pointer_funcs(prop, NULL, "rna_Object_data_set", "rna_Object_data_typef", NULL);
	RNA_def_property_flag(prop, PROP_EDITABLE | PROP_NEVER_UNLINK);
	RNA_def_property_ui_text(prop, "Data", "Object data");
	RNA_def_property_update(prop, 0, "rna_Object_internal_update_data");

	prop = RNA_def_property(srna, "type", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "type");
	RNA_def_property_enum_items(prop, rna_enum_object_type_items);
	RNA_def_property_clear_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Type", "Type of Object");

	prop = RNA_def_property(srna, "mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "mode");
	RNA_def_property_enum_items(prop, rna_enum_object_mode_items);
	RNA_def_property_clear_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Mode", "Object interaction mode");

	prop = RNA_def_property(srna, "layers", PROP_BOOLEAN, PROP_LAYER_MEMBER);
	RNA_def_property_boolean_sdna(prop, NULL, "lay", 1);
	RNA_def_property_array(prop, 20);
	RNA_def_property_ui_text(prop, "Layers", "Layers the object is on");
	RNA_def_property_boolean_funcs(prop, NULL, "rna_Object_layer_set");
	RNA_def_property_flag(prop, PROP_LIB_EXCEPTION);
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_layer_update");
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE);

	prop = RNA_def_property(srna, "layers_local_view", PROP_BOOLEAN, PROP_LAYER_MEMBER);
	RNA_def_property_boolean_sdna(prop, NULL, "lay", 0x01000000);
	RNA_def_property_array(prop, 8);
	RNA_def_property_clear_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Local View Layers", "3D local view layers the object is on");

	prop = RNA_def_property(srna, "select", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", SELECT);
	RNA_def_property_ui_text(prop, "Select", "Object selection state");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_select_update");

	/* for data access */
	prop = RNA_def_property(srna, "bound_box", PROP_FLOAT, PROP_NONE);
	RNA_def_property_multi_array(prop, 2, boundbox_dimsize);
	RNA_def_property_clear_flag(prop, PROP_EDITABLE);
	RNA_def_property_float_funcs(prop, "rna_Object_boundbox_get", NULL, NULL);
	RNA_def_property_ui_text(prop, "Bounding Box",
	                         "Object's bounding box in object-space coordinates, all values are -1.0 when "
	                         "not available");

	/* parent */
	prop = RNA_def_property(srna, "parent", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_funcs(prop, NULL, "rna_Object_parent_set", NULL, NULL);
	RNA_def_property_flag(prop, PROP_EDITABLE | PROP_ID_SELF_CHECK);
	RNA_def_property_ui_text(prop, "Parent", "Parent Object");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_dependency_update");

	prop = RNA_def_property(srna, "parent_type", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_bitflag_sdna(prop, NULL, "partype");
	RNA_def_property_enum_items(prop, parent_type_items);
	RNA_def_property_enum_funcs(prop, NULL, "rna_Object_parent_type_set", "rna_Object_parent_type_itemf");
	RNA_def_property_ui_text(prop, "Parent Type", "Type of parent relation");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_dependency_update");

	prop = RNA_def_property(srna, "parent_vertices", PROP_INT, PROP_UNSIGNED);
	RNA_def_property_int_sdna(prop, NULL, "par1");
	RNA_def_property_array(prop, 3);
	RNA_def_property_ui_text(prop, "Parent Vertices", "Indices of vertices in case of a vertex parenting relation");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_internal_update");

	prop = RNA_def_property(srna, "parent_bone", PROP_STRING, PROP_NONE);
	RNA_def_property_string_sdna(prop, NULL, "parsubstr");
	RNA_def_property_string_funcs(prop, NULL, NULL, "rna_Object_parent_bone_set");
	RNA_def_property_ui_text(prop, "Parent Bone", "Name of parent bone in case of a bone parenting relation");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_dependency_update");

	/* Track and Up flags */
	/* XXX: these have been saved here for a bit longer (after old track was removed),
	 *      since some other tools still refer to this */
	prop = RNA_def_property(srna, "track_axis", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "trackflag");
	RNA_def_property_enum_items(prop, rna_enum_object_axis_items);
	RNA_def_property_ui_text(prop, "Track Axis",
	                         "Axis that points in 'forward' direction (applies to DupliFrame when "
	                         "parent 'Follow' is enabled)");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_internal_update");

	prop = RNA_def_property(srna, "up_axis", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "upflag");
	RNA_def_property_enum_items(prop, up_items);
	RNA_def_property_ui_text(prop, "Up Axis",
	                         "Axis that points in the upward direction (applies to DupliFrame when "
	                         "parent 'Follow' is enabled)");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_internal_update");

	/* proxy */
	prop = RNA_def_property(srna, "proxy", PROP_POINTER, PROP_NONE);
	RNA_def_property_ui_text(prop, "Proxy", "Library object this proxy object controls");

	prop = RNA_def_property(srna, "proxy_group", PROP_POINTER, PROP_NONE);
	RNA_def_property_ui_text(prop, "Proxy Group", "Library group duplicator object this proxy object controls");

	/* materials */
	prop = RNA_def_property(srna, "material_slots", PROP_COLLECTION, PROP_NONE);
	RNA_def_property_collection_sdna(prop, NULL, "mat", "totcol");
	RNA_def_property_struct_type(prop, "MaterialSlot");
	/* don't dereference pointer! */
	RNA_def_property_collection_funcs(prop, NULL, NULL, NULL, "rna_iterator_array_get", NULL, NULL, NULL, NULL);
	RNA_def_property_ui_text(prop, "Material Slots", "Material slots in the object");

	prop = RNA_def_property(srna, "active_material", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "Material");
	RNA_def_property_pointer_funcs(prop, "rna_Object_active_material_get",
	                               "rna_Object_active_material_set", NULL, NULL);
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_editable_func(prop, "rna_Object_active_material_editable");
	RNA_def_property_ui_text(prop, "Active Material", "Active material being displayed");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_MaterialSlot_update");

	prop = RNA_def_property(srna, "active_material_index", PROP_INT, PROP_UNSIGNED);
	RNA_def_property_int_sdna(prop, NULL, "actcol");
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE);
	RNA_def_property_int_funcs(prop, "rna_Object_active_material_index_get", "rna_Object_active_material_index_set",
	                           "rna_Object_active_material_index_range");
	RNA_def_property_ui_text(prop, "Active Material Index", "Index of active material slot");
	RNA_def_property_update(prop, NC_MATERIAL | ND_SHADING_LINKS, NULL);

	/* transform */
	prop = RNA_def_property(srna, "location", PROP_FLOAT, PROP_TRANSLATION);
	RNA_def_property_float_sdna(prop, NULL, "loc");
	RNA_def_property_editable_array_func(prop, "rna_Object_location_editable");
	RNA_def_property_ui_text(prop, "Location", "Location of the object");
	RNA_def_property_ui_range(prop, -FLT_MAX, FLT_MAX, 1, RNA_TRANSLATION_PREC_DEFAULT);
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, "rna_Object_internal_update");

	prop = RNA_def_property(srna, "rotation_quaternion", PROP_FLOAT, PROP_QUATERNION);
	RNA_def_property_float_sdna(prop, NULL, "quat");
	RNA_def_property_editable_array_func(prop, "rna_Object_rotation_4d_editable");
	RNA_def_property_float_array_default(prop, default_quat);
	RNA_def_property_ui_text(prop, "Quaternion Rotation", "Rotation in Quaternions");
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, "rna_Object_internal_update");

	/* XXX: for axis-angle, it would have been nice to have 2 separate fields for UI purposes, but
	 * having a single one is better for Keyframing and other property-management situations...
	 */
	prop = RNA_def_property(srna, "rotation_axis_angle", PROP_FLOAT, PROP_AXISANGLE);
	RNA_def_property_array(prop, 4);
	RNA_def_property_float_funcs(prop, "rna_Object_rotation_axis_angle_get",
	                             "rna_Object_rotation_axis_angle_set", NULL);
	RNA_def_property_editable_array_func(prop, "rna_Object_rotation_4d_editable");
	RNA_def_property_float_array_default(prop, default_axisAngle);
	RNA_def_property_ui_text(prop, "Axis-Angle Rotation", "Angle of Rotation for Axis-Angle rotation representation");
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, "rna_Object_internal_update");

	prop = RNA_def_property(srna, "rotation_euler", PROP_FLOAT, PROP_EULER);
	RNA_def_property_float_sdna(prop, NULL, "rot");
	RNA_def_property_editable_array_func(prop, "rna_Object_rotation_euler_editable");
	RNA_def_property_ui_text(prop, "Euler Rotation", "Rotation in Eulers");
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, "rna_Object_internal_update");

	prop = RNA_def_property(srna, "rotation_mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "rotmode");
	RNA_def_property_enum_items(prop, prop_rotmode_items); /* XXX move to using a single define of this someday */
	RNA_def_property_enum_funcs(prop, NULL, "rna_Object_rotation_mode_set", NULL);
	RNA_def_property_ui_text(prop, "Rotation Mode", "");
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, "rna_Object_internal_update");

	prop = RNA_def_property(srna, "scale", PROP_FLOAT, PROP_XYZ);
	RNA_def_property_float_sdna(prop, NULL, "size");
	RNA_def_property_flag(prop, PROP_PROPORTIONAL);
	RNA_def_property_editable_array_func(prop, "rna_Object_scale_editable");
	RNA_def_property_ui_range(prop, -FLT_MAX, FLT_MAX, 1, 3);
	RNA_def_property_float_array_default(prop, default_scale);
	RNA_def_property_ui_text(prop, "Scale", "Scaling of the object");
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, "rna_Object_internal_update");

	prop = RNA_def_property(srna, "dimensions", PROP_FLOAT, PROP_XYZ_LENGTH);
	RNA_def_property_array(prop, 3);
	/* only for the transform-panel and conflicts with animating scale */
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE);
	RNA_def_property_float_funcs(prop, "rna_Object_dimensions_get", "rna_Object_dimensions_set", NULL);
	RNA_def_property_ui_range(prop, 0.0f, FLT_MAX, 1, RNA_TRANSLATION_PREC_DEFAULT);
	RNA_def_property_ui_text(prop, "Dimensions", "Absolute bounding box dimensions of the object");
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, "rna_Object_internal_update");


	/* delta transforms */
	prop = RNA_def_property(srna, "delta_location", PROP_FLOAT, PROP_TRANSLATION);
	RNA_def_property_float_sdna(prop, NULL, "dloc");
	RNA_def_property_ui_text(prop, "Delta Location", "Extra translation added to the location of the object");
	RNA_def_property_ui_range(prop, -FLT_MAX, FLT_MAX, 1, RNA_TRANSLATION_PREC_DEFAULT);
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, "rna_Object_internal_update");

	prop = RNA_def_property(srna, "delta_rotation_euler", PROP_FLOAT, PROP_EULER);
	RNA_def_property_float_sdna(prop, NULL, "drot");
	RNA_def_property_ui_text(prop, "Delta Rotation (Euler)",
	                         "Extra rotation added to the rotation of the object (when using Euler rotations)");
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, "rna_Object_internal_update");

	prop = RNA_def_property(srna, "delta_rotation_quaternion", PROP_FLOAT, PROP_QUATERNION);
	RNA_def_property_float_sdna(prop, NULL, "dquat");
	RNA_def_property_float_array_default(prop, default_quat);
	RNA_def_property_ui_text(prop, "Delta Rotation (Quaternion)",
	                         "Extra rotation added to the rotation of the object (when using Quaternion rotations)");
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, "rna_Object_internal_update");

#if 0 /* XXX not supported well yet... */
	prop = RNA_def_property(srna, "delta_rotation_axis_angle", PROP_FLOAT, PROP_AXISANGLE);
	/* FIXME: this is not a single field any more! (drotAxis and drotAngle) */
	RNA_def_property_float_sdna(prop, NULL, "dquat");
	RNA_def_property_float_array_default(prop, default_axisAngle);
	RNA_def_property_ui_text(prop, "Delta Rotation (Axis Angle)",
	                         "Extra rotation added to the rotation of the object (when using Axis-Angle rotations)");
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, "rna_Object_internal_update");
#endif

	prop = RNA_def_property(srna, "delta_scale", PROP_FLOAT, PROP_XYZ);
	RNA_def_property_float_sdna(prop, NULL, "dscale");
	RNA_def_property_flag(prop, PROP_PROPORTIONAL);
	RNA_def_property_ui_range(prop, -FLT_MAX, FLT_MAX, 1, 3);
	RNA_def_property_float_array_default(prop, default_scale);
	RNA_def_property_ui_text(prop, "Delta Scale", "Extra scaling added to the scale of the object");
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, "rna_Object_internal_update");

	/* transform locks */
	prop = RNA_def_property(srna, "lock_location", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "protectflag", OB_LOCK_LOCX);
	RNA_def_property_array(prop, 3);
	RNA_def_property_ui_text(prop, "Lock Location", "Lock editing of location in the interface");
	RNA_def_property_ui_icon(prop, ICON_UNLOCKED, 1);
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, "rna_Object_internal_update");

	prop = RNA_def_property(srna, "lock_rotation", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "protectflag", OB_LOCK_ROTX);
	RNA_def_property_array(prop, 3);
	RNA_def_property_ui_text(prop, "Lock Rotation", "Lock editing of rotation in the interface");
	RNA_def_property_ui_icon(prop, ICON_UNLOCKED, 1);
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, "rna_Object_internal_update");

	/* XXX this is sub-optimal - it really should be included above,
	 *     but due to technical reasons we can't do this! */
	prop = RNA_def_property(srna, "lock_rotation_w", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "protectflag", OB_LOCK_ROTW);
	RNA_def_property_ui_icon(prop, ICON_UNLOCKED, 1);
	RNA_def_property_ui_text(prop, "Lock Rotation (4D Angle)",
	                         "Lock editing of 'angle' component of four-component rotations in the interface");
	/* XXX this needs a better name */
	prop = RNA_def_property(srna, "lock_rotations_4d", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "protectflag", OB_LOCK_ROT4D);
	RNA_def_property_ui_text(prop, "Lock Rotations (4D)",
	                         "Lock editing of four component rotations by components (instead of as Eulers)");

	prop = RNA_def_property(srna, "lock_scale", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "protectflag", OB_LOCK_SCALEX);
	RNA_def_property_array(prop, 3);
	RNA_def_property_ui_text(prop, "Lock Scale", "Lock editing of scale in the interface");
	RNA_def_property_ui_icon(prop, ICON_UNLOCKED, 1);
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, "rna_Object_internal_update");

	/* matrix */
	prop = RNA_def_property(srna, "matrix_world", PROP_FLOAT, PROP_MATRIX);
	RNA_def_property_float_sdna(prop, NULL, "obmat");
	RNA_def_property_multi_array(prop, 2, rna_matrix_dimsize_4x4);
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE);
	RNA_def_property_ui_text(prop, "Matrix World", "Worldspace transformation matrix");
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, "rna_Object_matrix_world_update");

	prop = RNA_def_property(srna, "matrix_local", PROP_FLOAT, PROP_MATRIX);
	RNA_def_property_multi_array(prop, 2, rna_matrix_dimsize_4x4);
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE);
	RNA_def_property_ui_text(prop, "Local Matrix", "Parent relative transformation matrix - "
	                         "WARNING: Only takes into account 'Object' parenting, so e.g. in case of bone parenting "
	                         "you get a matrix relative to the Armature object, not to the actual parent bone");
	RNA_def_property_float_funcs(prop, "rna_Object_matrix_local_get", "rna_Object_matrix_local_set", NULL);
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, NULL);

	prop = RNA_def_property(srna, "matrix_basis", PROP_FLOAT, PROP_MATRIX);
	RNA_def_property_multi_array(prop, 2, rna_matrix_dimsize_4x4);
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE);
	RNA_def_property_ui_text(prop, "Input Matrix",
	                         "Matrix access to location, rotation and scale (including deltas), "
	                         "before constraints and parenting are applied");
	RNA_def_property_float_funcs(prop, "rna_Object_matrix_basis_get", "rna_Object_matrix_basis_set", NULL);
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, "rna_Object_internal_update");

	/*parent_inverse*/
	prop = RNA_def_property(srna, "matrix_parent_inverse", PROP_FLOAT, PROP_MATRIX);
	RNA_def_property_float_sdna(prop, NULL, "parentinv");
	RNA_def_property_multi_array(prop, 2, rna_matrix_dimsize_4x4);
	RNA_def_property_ui_text(prop, "Matrix", "Inverse of object's parent matrix at time of parenting");
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, "rna_Object_internal_update");

	/* modifiers */
	prop = RNA_def_property(srna, "modifiers", PROP_COLLECTION, PROP_NONE);
	RNA_def_property_struct_type(prop, "Modifier");
	RNA_def_property_ui_text(prop, "Modifiers", "Modifiers affecting the geometric data of the object");
	rna_def_object_modifiers(brna, prop);

	/* constraints */
	prop = RNA_def_property(srna, "constraints", PROP_COLLECTION, PROP_NONE);
	RNA_def_property_struct_type(prop, "Constraint");
	RNA_def_property_ui_text(prop, "Constraints", "Constraints affecting the transformation of the object");
/*	RNA_def_property_collection_funcs(prop, NULL, NULL, NULL, NULL, NULL, NULL, NULL, "constraints__add", "constraints__remove"); */
	rna_def_object_constraints(brna, prop);

	/* game engine */
	prop = RNA_def_property(srna, "game", PROP_POINTER, PROP_NONE);
	RNA_def_property_flag(prop, PROP_NEVER_NULL);
	RNA_def_property_struct_type(prop, "GameObjectSettings");
	RNA_def_property_pointer_funcs(prop, "rna_Object_game_settings_get", NULL, NULL, NULL);
	RNA_def_property_ui_text(prop, "Game Settings", "Game engine related settings for the object");

	/* GPU particle emitter -- top-level on Object (not GameObjectSettings) since
	 * properties_particle.py reads context.object.gpu_particles/use_gpu_particles directly. */
	prop = RNA_def_property(srna, "use_gpu_particles", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag2", OB_GPU_PARTICLES);
	RNA_def_property_ui_text(prop, "GPU Particles", "Emit GPU particles from this object");
	RNA_def_property_update(prop, NC_OBJECT, "rna_Object_use_gpu_particles_update");

	prop = RNA_def_property(srna, "use_gpu_particle_collider", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag2", OB_GPU_PARTICLE_COLLIDER);
	RNA_def_property_ui_text(prop, "GPU Particle Collider", "Include this object's depth in the Screen-Space collision pass for GPU particles");
	RNA_def_property_update(prop, NC_OBJECT, NULL);

	prop = RNA_def_property(srna, "use_start_asleep", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag2", OB_START_ASLEEP);
	RNA_def_property_ui_text(prop, "Start Asleep", "Start the game with this body asleep: it stays still and costs almost nothing until an awake body (e.g. a moving car) touches it, then it wakes up with normal physics (use for many breakable props like fences)");
	RNA_def_property_update(prop, NC_OBJECT, NULL);

	prop = RNA_def_property(srna, "use_legacy_capsule_height", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag2", OB_CAPSULE_LEGACY_HEIGHT);
	RNA_def_property_ui_text(prop, "Legacy Capsule Height", "No effect: the collision capsule always fits the mesh height, as in the Range Engine. Kept so that existing scripts keep working");
	RNA_def_property_update(prop, NC_OBJECT, NULL);

	prop = RNA_def_property(srna, "use_static_batch", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag2", OB_STATIC_BATCH);
	RNA_def_property_ui_text(prop, "Static Batch", "Merge this mesh at game start with the other Static Batch objects of the scene, drawing them together in fewer draw calls (only for objects that never move; Static or No Collision physics)");
	RNA_def_property_update(prop, NC_OBJECT, NULL);

	prop = RNA_def_property(srna, "use_force_dynamic_shadow", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag2", OB_FORCE_DYNAMIC_SHADOW);
	RNA_def_property_ui_text(prop, "Force Dynamic Shadow", "Always redraw this object's shadow every frame in the Sun static shadow cache, even though its Physics Type would normally classify it as static (use for scripted-moving static-physics objects, e.g. platforms)");
	RNA_def_property_update(prop, NC_OBJECT, NULL);

	prop = RNA_def_property(srna, "gpu_particles", PROP_POINTER, PROP_NONE);
	RNA_def_property_flag(prop, PROP_NEVER_NULL);
	RNA_def_property_pointer_sdna(prop, NULL, "gpu_particles");
	RNA_def_property_struct_type(prop, "RangeGPUParticleSettings");
	RNA_def_property_ui_text(prop, "GPU Particle Settings", "");

	/* Fase Q: second, independent GPU particle emitter drawn together with the one above. */
	prop = RNA_def_property(srna, "use_gpu_particles_mix", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag2", OB_GPU_PARTICLES_MIX);
	RNA_def_property_ui_text(prop, "Mix GPU Particles", "Emit a second GPU particle emitter from this object, mixed with the one above");
	RNA_def_property_update(prop, NC_OBJECT, "rna_Object_use_gpu_particles_update");

	prop = RNA_def_property(srna, "gpu_particles_mix", PROP_POINTER, PROP_NONE);
	RNA_def_property_flag(prop, PROP_NEVER_NULL);
	RNA_def_property_pointer_sdna(prop, NULL, "gpu_particles_mix");
	RNA_def_property_struct_type(prop, "RangeGPUParticleSettings");

	/* Native reverb area (Empty objects), see RangeReverbAreaSettings. */
	prop = RNA_def_property(srna, "use_reverb_area", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag2", OB_REVERB_AREA);
	RNA_def_property_ui_text(prop, "Reverb Area", "Apply reverb to 3D speakers while the active camera is inside this Empty");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_use_reverb_area_update");

	prop = RNA_def_property(srna, "reverb_area", PROP_POINTER, PROP_NONE);
	RNA_def_property_flag(prop, PROP_NEVER_NULL);
	RNA_def_property_pointer_sdna(prop, NULL, "reverb_area");
	RNA_def_property_struct_type(prop, "RangeReverbAreaSettings");
	RNA_def_property_ui_text(prop, "Reverb Area Settings", "");

	/* Lightning emitter (Empty objects), see RangeLightningSettings. */
	prop = RNA_def_property(srna, "use_lightning", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag2", OB_LIGHTNING);
	RNA_def_property_ui_text(prop, "Lightning", "Lightning strikes fall inside the area of this Empty");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_use_lightning_update");

	prop = RNA_def_property(srna, "lightning", PROP_POINTER, PROP_NONE);
	RNA_def_property_flag(prop, PROP_NEVER_NULL);
	RNA_def_property_pointer_sdna(prop, NULL, "lightning");
	RNA_def_property_struct_type(prop, "RangeLightningSettings");
	RNA_def_property_ui_text(prop, "Lightning Settings", "");
	RNA_def_property_ui_text(prop, "Mix GPU Particle Settings", "");

	/* vertex groups */
	prop = RNA_def_property(srna, "vertex_groups", PROP_COLLECTION, PROP_NONE);
	RNA_def_property_collection_sdna(prop, NULL, "defbase", NULL);
	RNA_def_property_struct_type(prop, "VertexGroup");
	RNA_def_property_ui_text(prop, "Vertex Groups", "Vertex groups of the object");
	rna_def_object_vertex_groups(brna, prop);

	/* empty */
	prop = RNA_def_property(srna, "empty_draw_type", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "empty_drawtype");
	RNA_def_property_enum_items(prop, rna_enum_object_empty_drawtype_items);
	RNA_def_property_enum_funcs(prop, NULL, "rna_Object_empty_draw_type_set", NULL);
	RNA_def_property_ui_text(prop, "Empty Display Type", "Viewport display style for empties");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "empty_draw_size", PROP_FLOAT, PROP_DISTANCE);
	RNA_def_property_float_sdna(prop, NULL, "empty_drawsize");
	RNA_def_property_range(prop, 0.0001f, 1000.0f);
	RNA_def_property_ui_range(prop, 0.01, 100, 1, 2);
	RNA_def_property_ui_text(prop, "Empty Display Size", "Size of display for empties in the viewport");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "empty_image_offset", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "ima_ofs");
	RNA_def_property_ui_text(prop, "Origin Offset", "Origin offset distance");
	RNA_def_property_ui_range(prop, -FLT_MAX, FLT_MAX, 0.1f, 2);
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "image_user", PROP_POINTER, PROP_NONE);
	RNA_def_property_flag(prop, PROP_NEVER_NULL);
	RNA_def_property_pointer_sdna(prop, NULL, "iuser");
	RNA_def_property_ui_text(prop, "Image User",
	                         "Parameters defining which layer, pass and frame of the image is displayed");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	/* render */
	prop = RNA_def_property(srna, "pass_index", PROP_INT, PROP_UNSIGNED);
	RNA_def_property_int_sdna(prop, NULL, "index");
	RNA_def_property_ui_text(prop, "Pass Index", "Index number for the \"Object Index\" render pass");
	RNA_def_property_update(prop, NC_OBJECT, "rna_Object_internal_update_draw");

	prop = RNA_def_property(srna, "water_volume_depth", PROP_FLOAT, PROP_DISTANCE);
	RNA_def_property_range(prop, 0.01f, 10000.0f);
	RNA_def_property_ui_text(prop, "Volume Depth", "Depth of this object's underwater volume below the surface");

	prop = RNA_def_property(srna, "color", PROP_FLOAT, PROP_COLOR);
	RNA_def_property_float_sdna(prop, NULL, "col");
	RNA_def_property_ui_text(prop, "Color", "Object color and alpha, used when faces have the ObColor mode enabled");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	/* physics */
	prop = RNA_def_property(srna, "field", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "pd");
	RNA_def_property_struct_type(prop, "FieldSettings");
	RNA_def_property_pointer_funcs(prop, "rna_Object_field_get", NULL, NULL, NULL);
	RNA_def_property_ui_text(prop, "Field Settings", "Settings for using the object as a field in physics simulation");

	prop = RNA_def_property(srna, "collision", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "pd");
	RNA_def_property_struct_type(prop, "CollisionSettings");
	RNA_def_property_pointer_funcs(prop, "rna_Object_collision_get", NULL, NULL, NULL);
	RNA_def_property_ui_text(prop, "Collision Settings",
	                         "Settings for using the object as a collider in physics simulation");

	prop = RNA_def_property(srna, "soft_body", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "soft");
	RNA_def_property_struct_type(prop, "SoftBodySettings");
	RNA_def_property_ui_text(prop, "Soft Body Settings", "Settings for soft body simulation");

	prop = RNA_def_property(srna, "particle_systems", PROP_COLLECTION, PROP_NONE);
	RNA_def_property_collection_sdna(prop, NULL, "particlesystem", NULL);
	RNA_def_property_struct_type(prop, "ParticleSystem");
	RNA_def_property_ui_text(prop, "Particle Systems", "Particle systems emitted from the object");
	rna_def_object_particle_systems(brna, prop);


	prop = RNA_def_property(srna, "rigid_body", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "rigidbody_object");
	RNA_def_property_struct_type(prop, "RigidBodyObject");
	RNA_def_property_ui_text(prop, "Rigid Body Settings", "Settings for rigid body simulation");

	prop = RNA_def_property(srna, "rigid_body_constraint", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "rigidbody_constraint");
	RNA_def_property_struct_type(prop, "RigidBodyConstraint");
	RNA_def_property_ui_text(prop, "Rigid Body Constraint", "Constraint constraining rigid bodies");

	/* restrict */
	prop = RNA_def_property(srna, "hide", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "restrictflag", OB_RESTRICT_VIEW);
	RNA_def_property_ui_text(prop, "Restrict View", "Restrict visibility in the viewport");
	RNA_def_property_ui_icon(prop, ICON_RESTRICT_VIEW_OFF, 1);
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_hide_update");

	prop = RNA_def_property(srna, "hide_select", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "restrictflag", OB_RESTRICT_SELECT);
	RNA_def_property_ui_text(prop, "Restrict Select", "Restrict selection in the viewport");
	RNA_def_property_ui_icon(prop, ICON_RESTRICT_SELECT_OFF, 1);
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "hide_render", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "restrictflag", OB_RESTRICT_RENDER);
	RNA_def_property_ui_text(prop, "Restrict Render", "Restrict renderability");
	RNA_def_property_ui_icon(prop, ICON_RESTRICT_RENDER_OFF, 1);
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_hide_update");

	/* anim */
	rna_def_animdata_common(srna);

	rna_def_animviz_common(srna);
	rna_def_motionpath_common(srna);

	/* slow parenting */
	/* XXX: evil old crap */
	prop = RNA_def_property(srna, "use_slow_parent", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "partype", PARSLOW);
	RNA_def_property_ui_text(prop, "Slow Parent",
	                         "Create a delay in the parent relationship (beware: this isn't renderfarm "
	                         "safe and may be invalid after jumping around the timeline)");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_internal_update");

	prop = RNA_def_property(srna, "slow_parent_offset", PROP_FLOAT, PROP_NONE | PROP_UNIT_TIME);
	RNA_def_property_float_sdna(prop, NULL, "sf");
	RNA_def_property_range(prop, MINAFRAMEF, MAXFRAMEF);
	RNA_def_property_ui_text(prop, "Slow Parent Offset", "Delay in the parent relationship");
	RNA_def_property_update(prop, NC_OBJECT | ND_TRANSFORM, "rna_Object_internal_update");

	/* depsgraph hack */
	prop = RNA_def_property(srna, "use_extra_recalc_object", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "depsflag", OB_DEPS_EXTRA_OB_RECALC);
	RNA_def_property_ui_text(prop, "Extra Object Update", "Refresh this object again on frame changes, dependency graph hack");

	prop = RNA_def_property(srna, "use_extra_recalc_data", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "depsflag", OB_DEPS_EXTRA_DATA_RECALC);
	RNA_def_property_ui_text(prop, "Extra Data Update", "Refresh this object's data again on frame changes, dependency graph hack");

	/* duplicates */
	prop = RNA_def_property(srna, "dupli_type", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_bitflag_sdna(prop, NULL, "transflag");
	RNA_def_property_enum_items(prop, dupli_items);
	RNA_def_property_ui_text(prop, "Dupli Type", "If not None, object duplication method to use");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_dependency_update");

	prop = RNA_def_property(srna, "use_dupli_frames_speed", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_negative_sdna(prop, NULL, "transflag", OB_DUPLINOSPEED);
	RNA_def_property_ui_text(prop, "Dupli Frames Speed",
	                         "Set dupliframes to use the current frame instead of parent curve's evaluation time");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_internal_update");

	prop = RNA_def_property(srna, "use_dupli_vertices_rotation", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "transflag", OB_DUPLIROT);
	RNA_def_property_ui_text(prop, "Dupli Verts Rotation", "Rotate dupli according to vertex normal");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "use_dupli_faces_scale", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "transflag", OB_DUPLIFACES_SCALE);
	RNA_def_property_ui_text(prop, "Dupli Faces Inherit Scale", "Scale dupli based on face size");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_internal_update");

	prop = RNA_def_property(srna, "dupli_faces_scale", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "dupfacesca");
	RNA_def_property_range(prop, 0.001f, 10000.0f);
	RNA_def_property_ui_text(prop, "Dupli Faces Scale", "Scale the DupliFace objects");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_internal_update");

	prop = RNA_def_property(srna, "dupli_group", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "dup_group");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_pointer_funcs(prop, NULL, "rna_Object_dup_group_set", NULL, NULL);
	RNA_def_property_ui_text(prop, "Dupli Group", "Instance an existing group");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_dependency_update");

	prop = RNA_def_property(srna, "dupli_frames_start", PROP_INT, PROP_NONE | PROP_UNIT_TIME);
	RNA_def_property_int_sdna(prop, NULL, "dupsta");
	RNA_def_property_range(prop, MINAFRAME, MAXFRAME);
	RNA_def_property_ui_text(prop, "Dupli Frames Start", "Start frame for DupliFrames");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_internal_update");

	prop = RNA_def_property(srna, "dupli_frames_end", PROP_INT, PROP_NONE | PROP_UNIT_TIME);
	RNA_def_property_int_sdna(prop, NULL, "dupend");
	RNA_def_property_range(prop, MINAFRAME, MAXFRAME);
	RNA_def_property_ui_text(prop, "Dupli Frames End", "End frame for DupliFrames");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_internal_update");

	prop = RNA_def_property(srna, "dupli_frames_on", PROP_INT, PROP_NONE | PROP_UNIT_TIME);
	RNA_def_property_int_sdna(prop, NULL, "dupon");
	RNA_def_property_range(prop, 1, MAXFRAME);
	RNA_def_property_ui_range(prop, 1, 1500, 1, -1);
	RNA_def_property_ui_text(prop, "Dupli Frames On", "Number of frames to use between DupOff frames");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_internal_update");

	prop = RNA_def_property(srna, "dupli_frames_off", PROP_INT, PROP_NONE | PROP_UNIT_TIME);
	RNA_def_property_int_sdna(prop, NULL, "dupoff");
	RNA_def_property_range(prop, 0, MAXFRAME);
	RNA_def_property_ui_range(prop, 0, 1500, 1, -1);
	RNA_def_property_ui_text(prop, "Dupli Frames Off", "Recurring frames to exclude from the Dupliframes");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_internal_update");

	prop = RNA_def_property(srna, "dupli_list", PROP_COLLECTION, PROP_NONE);
	RNA_def_property_collection_sdna(prop, NULL, "duplilist", NULL);
	RNA_def_property_struct_type(prop, "DupliObject");
	RNA_def_property_ui_text(prop, "Dupli list", "Object duplis");

	prop = RNA_def_property(srna, "is_duplicator", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "transflag", OB_DUPLI);
	RNA_def_property_clear_flag(prop, PROP_EDITABLE);

	/* drawing */
	prop = RNA_def_property(srna, "draw_type", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "dt");
	RNA_def_property_enum_items(prop, drawtype_items);
	RNA_def_property_ui_text(prop, "Maximum Draw Type",  "Maximum draw type to display object with in viewport");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Object_internal_update");

	prop = RNA_def_property(srna, "show_bounds", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "dtx", OB_DRAWBOUNDOX);
	RNA_def_property_ui_text(prop, "Draw Bounds", "Display the object's bounds");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "draw_bounds_type", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "boundtype");
	RNA_def_property_enum_items(prop, boundtype_items);
	RNA_def_property_ui_text(prop, "Draw Bounds Type", "Object boundary display type");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "show_name", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "dtx", OB_DRAWNAME);
	RNA_def_property_ui_text(prop, "Draw Name", "Display the object's name");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "show_axis", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "dtx", OB_AXIS);
	RNA_def_property_ui_text(prop, "Draw Axes", "Display the object's origin and axes");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "show_texture_space", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "dtx", OB_TEXSPACE);
	RNA_def_property_ui_text(prop, "Draw Texture Space", "Display the object's texture space");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "show_wire", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "dtx", OB_DRAWWIRE);
	RNA_def_property_ui_text(prop, "Draw Wire", "Add the object's wireframe over solid drawing");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "show_all_edges", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "dtx", OB_DRAW_ALL_EDGES);
	RNA_def_property_ui_text(prop, "Draw All Edges", "Display all edges for mesh objects");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "show_transparent", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "dtx", OB_DRAWTRANSP);
	RNA_def_property_ui_text(prop, "Draw Transparent",
	                         "Display material transparency in the object (unsupported for duplicator drawing)");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "show_x_ray", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "dtx", OB_DRAWXRAY);
	RNA_def_property_ui_text(prop, "X-Ray",
	                         "Make the object draw in front of others (unsupported for duplicator drawing)");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	/* Grease Pencil */
	prop = RNA_def_property(srna, "grease_pencil", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "gpd");
	RNA_def_property_struct_type(prop, "GreasePencil");
	RNA_def_property_flag(prop, PROP_EDITABLE | PROP_ID_REFCOUNT);
	RNA_def_property_ui_text(prop, "Grease Pencil Data", "Grease Pencil data-block");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	/* pose */
	prop = RNA_def_property(srna, "pose_library", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "poselib");
	RNA_def_property_struct_type(prop, "Action");
	RNA_def_property_flag(prop, PROP_EDITABLE | PROP_ID_REFCOUNT);
	RNA_def_property_ui_text(prop, "Pose Library", "Action used as a pose library for armatures");

	prop = RNA_def_property(srna, "pose", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "pose");
	RNA_def_property_struct_type(prop, "Pose");
	RNA_def_property_ui_text(prop, "Pose", "Current pose for armatures");

	/* shape keys */
	prop = RNA_def_property(srna, "show_only_shape_key", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "shapeflag", OB_SHAPE_LOCK);
	RNA_def_property_ui_text(prop, "Shape Key Lock", "Always show the current Shape for this Object");
	RNA_def_property_ui_icon(prop, ICON_UNPINNED, 1);
	RNA_def_property_update(prop, 0, "rna_Object_internal_update_data");

	prop = RNA_def_property(srna, "use_shape_key_edit_mode", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "shapeflag", OB_SHAPE_EDIT_MODE);
	RNA_def_property_ui_text(prop, "Shape Key Edit Mode", "Apply shape keys in edit mode (for Meshes only)");
	RNA_def_property_ui_icon(prop, ICON_EDITMODE_HLT, 0);
	RNA_def_property_update(prop, 0, "rna_Object_internal_update_data");

	prop = RNA_def_property(srna, "active_shape_key", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "ShapeKey");
	RNA_def_property_pointer_funcs(prop, "rna_Object_active_shape_key_get", NULL, NULL, NULL);
	RNA_def_property_ui_text(prop, "Active Shape Key", "Current shape key");

	prop = RNA_def_property(srna, "active_shape_key_index", PROP_INT, PROP_NONE);
	RNA_def_property_int_sdna(prop, NULL, "shapenr");
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE); /* XXX this is really unpredictable... */
	RNA_def_property_int_funcs(prop, "rna_Object_active_shape_key_index_get", "rna_Object_active_shape_key_index_set",
	                           "rna_Object_active_shape_key_index_range");
	RNA_def_property_ui_text(prop, "Active Shape Key Index", "Current shape key index");
	RNA_def_property_update(prop, 0, "rna_Object_active_shape_update");

	/* sculpt */
	prop = RNA_def_property(srna, "use_dynamic_topology_sculpting", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_funcs(prop, "rna_Object_use_dynamic_topology_sculpting_get", NULL);
	RNA_def_property_clear_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Dynamic Topology Sculpting", NULL);

	/* Levels of Detail */
	prop = RNA_def_property(srna, "lod_levels", PROP_COLLECTION, PROP_NONE);
	RNA_def_property_collection_sdna(prop, NULL, "lodlevels", NULL);
	RNA_def_property_struct_type(prop, "LodLevel");
	RNA_def_property_ui_text(prop, "Level of Detail Levels", "A collection of detail levels to automatically switch between");
	RNA_def_property_update(prop, NC_OBJECT | ND_LOD, NULL);

	prop = RNA_def_property(srna, "lod_factor", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "lodfactor");
	RNA_def_property_range(prop, 0.0f, FLT_MAX);
	RNA_def_property_float_default(prop, 1.0f);
	RNA_def_property_ui_text(prop, "Level of Detail Distance Factor", "The factor applied to distance computed in Lod");
	RNA_def_property_update(prop, NC_OBJECT | ND_LOD, NULL);

	/* Vehicle wheels */
	prop = RNA_def_property(srna, "vehicle_wheels", PROP_COLLECTION, PROP_NONE);
	RNA_def_property_collection_sdna(prop, NULL, "vehicle_wheels", NULL);
	RNA_def_property_struct_type(prop, "VehicleWheel");
	RNA_def_property_ui_text(prop, "Vehicle Wheels",
	                          "Objects used as wheels when this object is marked as a vehicle chassis "
	                          "(Physics > Vehicle)");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "vehicle_ray_cast_mask", PROP_INT, PROP_UNSIGNED);
	RNA_def_property_int_sdna(prop, NULL, "vehicle_ray_cast_mask");
	RNA_def_property_range(prop, 0, 32767);
	RNA_def_property_ui_text(prop, "Ray Cast Mask",
	                          "Collision mask used by this vehicle's suspension raycasts; 0 uses the default "
	                          "(all layers). Lower to keep the wheels from raycasting against their own "
	                          "chassis or each other");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "vehicle_steering_wheel", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "vehicle_steering_wheel");
	RNA_def_property_struct_type(prop, "Object");
	RNA_def_property_flag(prop, PROP_EDITABLE | PROP_ID_SELF_CHECK);
	RNA_def_property_ui_text(prop, "Steering Wheel",
	                          "Optional child object rotated by game logic to visually match the current "
	                          "steering value; native reference only, the rotation itself is applied by "
	                          "game logic, not by the physics engine");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "vehicle_max_torque", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "vehicle_max_torque");
	RNA_def_property_range(prop, 0.0f, FLT_MAX);
	RNA_def_property_ui_range(prop, 0.0f, 1000.0f, 10, 1);
	RNA_def_property_float_default(prop, 320.0f);
	RNA_def_property_ui_text(prop, "Max Torque",
	                          "Max engine torque in Nm at the crankshaft (e.g. ~175 for a 1.8 engine); 0 uses "
	                          "game logic's legacy fixed force. Consumed by game logic (not the physics "
	                          "engine): wheel force = torque x gear x final drive / wheel radius");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "vehicle_max_rpm", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "vehicle_max_rpm");
	RNA_def_property_range(prop, 0.0f, FLT_MAX);
	RNA_def_property_ui_range(prop, 0.0f, 12000.0f, 100, 0);
	RNA_def_property_float_default(prop, 6000.0f);
	RNA_def_property_ui_text(prop, "Max RPM",
	                          "Arcade-feel max simulated engine RPM; 0 uses game logic's built-in "
	                          "default. Consumed by game logic (not the physics engine) to scale applied "
	                          "engine force");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "gearbox_type", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "gearbox_type");
	RNA_def_property_enum_items(prop, gearbox_type_items);
	RNA_def_property_ui_text(prop, "Gearbox Type",
	                          "How game logic selects a gear from vehicle_gears; consumed by game logic, "
	                          "not the physics engine");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	/* Vehicle gears */
	prop = RNA_def_property(srna, "vehicle_gears", PROP_COLLECTION, PROP_NONE);
	RNA_def_property_collection_sdna(prop, NULL, "vehicle_gears", NULL);
	RNA_def_property_struct_type(prop, "VehicleGear");
	RNA_def_property_ui_text(prop, "Vehicle Gears",
	                          "Gear ratios for this vehicle chassis's gearbox (Physics > Vehicle)");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "vehicle_com_offset", PROP_FLOAT, PROP_XYZ);
	RNA_def_property_float_sdna(prop, NULL, "vehicle_com_offset");
	RNA_def_property_array(prop, 3);
	RNA_def_property_ui_range(prop, -10.0f, 10.0f, 1, 3);
	RNA_def_property_ui_text(prop, "Center of Mass Offset",
	                          "Local-space offset applied to the chassis center of mass; non-zero values "
	                          "wrap the chassis collision shape in a compound shape at conversion time. "
	                          "Zero (default) leaves the chassis shape untouched");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	prop = RNA_def_property(srna, "use_lod_physics", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag", OB_LOD_UPDATE_PHYSICS);
	RNA_def_property_ui_text(prop, "LOD physics update", "Update LOD physics shape in the same time than render shape");

	/* Game Object Tasks */
	prop = RNA_def_property(srna, "convert_object", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "gameflag", OB_TASK_CONVERT);
	RNA_def_property_boolean_funcs(prop, NULL, "rna_Object_convert_object_set");
	RNA_def_property_ui_text(prop, "Load with Scene", "Creates this object in the game when its scene loads. When disabled the object (and its children) is left out: no render, logic or physics. A script can still create it later with scene.convertObject(), e.g. only the racers picked in a menu, or it can stay an editor-only helper");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	static const EnumPropertyItem game_load_mode_items[] = {
		{OB_TASK_CONVERT, "SCENE", 0, "With Scene", "Created in the game when its scene loads"},
		{0, "ON_DEMAND", 0, "On Demand", "Left out at load; a script creates it with scene.convertObject()"},
		{OB_TASK_EDITOR_ONLY, "EDITOR_ONLY", 0, "Editor Only",
		 "Never created in the game, not even by scene.convertObject(): a helper for the editor"},
		{OB_TASK_LIBRARY, "LIBRARY", ICON_MEMORY, "Game Library",
		 "Loaded once when the game starts and kept for the whole game: Add Object and scene.addObject() "
		 "of any scene find it, without converting it again"},
		{0, NULL, 0, NULL, NULL}
	};
	prop = RNA_def_property(srna, "game_load_mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_items(prop, game_load_mode_items);
	RNA_def_property_enum_funcs(prop, "rna_Object_game_load_mode_get", "rna_Object_game_load_mode_set", NULL);
	RNA_def_property_ui_text(prop, "Load Mode", "When the game creates this object; its children follow it");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, NULL);

	/* Animation Event */
	prop = RNA_def_property(srna, "anim_events", PROP_COLLECTION, PROP_NONE);
	RNA_def_property_collection_sdna(prop, NULL, "animevents", NULL);
	RNA_def_property_struct_type(prop, "AnimationEvent");
	RNA_def_property_ui_text(prop, "Animation Events", "Animation events list of the object, capable of calling a python call or logic bricks sensor at the trigger moment of the animation");
	RNA_def_property_update(prop, NC_OBJECT, NULL);

	RNA_api_object(srna);
}

static void rna_def_dupli_object(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	srna = RNA_def_struct(brna, "DupliObject", NULL);
	RNA_def_struct_sdna(srna, "DupliObject");
	RNA_def_struct_ui_text(srna, "Object Duplicate", "An object duplicate");
	/* RNA_def_struct_ui_icon(srna, ICON_OBJECT_DATA); */

	prop = RNA_def_property(srna, "object", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "ob");
	/* RNA_def_property_pointer_funcs(prop, "rna_DupliObject_object_get", NULL, NULL, NULL); */
	RNA_def_property_ui_text(prop, "Object", "Object being duplicated");

	prop = RNA_def_property(srna, "matrix", PROP_FLOAT, PROP_MATRIX);
	RNA_def_property_float_sdna(prop, NULL, "mat");
	RNA_def_property_multi_array(prop, 2, rna_matrix_dimsize_4x4);
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE | PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Object Duplicate Matrix", "Object duplicate transformation matrix");

	prop = RNA_def_property(srna, "hide", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "no_draw", 0);
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE | PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Hide", "Don't show dupli object in viewport or render");

	prop = RNA_def_property(srna, "index", PROP_INT, PROP_NONE);
	RNA_def_property_int_funcs(prop, "rna_DupliObject_index_get", NULL, NULL);
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE | PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Index", "Index in the lowest-level dupli list");

	prop = RNA_def_property(srna, "persistent_id", PROP_INT, PROP_NONE);
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE | PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Persistent ID", "Persistent identifier for inter-frame matching of objects with motion blur");

	prop = RNA_def_property(srna, "particle_system", PROP_POINTER, PROP_NONE);
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE | PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Particle System", "Particle system that this dupli object was instanced from");

	prop = RNA_def_property(srna, "orco", PROP_FLOAT, PROP_TRANSLATION);
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE | PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Generated Coordinates", "Generated coordinates in parent object space");

	prop = RNA_def_property(srna, "uv", PROP_FLOAT, PROP_NONE);
	RNA_def_property_array(prop, 2);
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE | PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "UV Coordinates", "UV coordinates in parent object space");

	prop = RNA_def_property(srna, "type", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_items(prop, dupli_items);
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE | PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Dupli Type", "Duplicator type that generated this dupli object");

	prop = RNA_def_property(srna, "random_id", PROP_INT, PROP_UNSIGNED);
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE | PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Dupli random id", "Random id for this dupli object");
}

static void rna_def_object_base(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	srna = RNA_def_struct(brna, "ObjectBase", NULL);
	RNA_def_struct_sdna(srna, "Base");
	RNA_def_struct_ui_text(srna, "Object Base", "An object instance in a scene");
	RNA_def_struct_ui_icon(srna, ICON_OBJECT_DATA);

	prop = RNA_def_property(srna, "object", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "object");
	RNA_def_property_ui_text(prop, "Object", "Object this base links to");

	/* same as object layer */
	prop = RNA_def_property(srna, "layers", PROP_BOOLEAN, PROP_LAYER_MEMBER);
	RNA_def_property_boolean_sdna(prop, NULL, "lay", 1);
	RNA_def_property_array(prop, 20);
	RNA_def_property_ui_text(prop, "Layers", "Layers the object base is on");
	RNA_def_property_boolean_funcs(prop, NULL, "rna_Base_layer_set");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Base_layer_update");

	prop = RNA_def_property(srna, "layers_local_view", PROP_BOOLEAN, PROP_LAYER_MEMBER);
	RNA_def_property_boolean_sdna(prop, NULL, "lay", 0x01000000);
	RNA_def_property_array(prop, 8);
	RNA_def_property_clear_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Local View Layers", "3D local view layers the object base is on");

	prop = RNA_def_property(srna, "select", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", BA_SELECT);
	RNA_def_property_ui_text(prop, "Select", "Object base selection state");
	RNA_def_property_update(prop, NC_OBJECT | ND_DRAW, "rna_Base_select_update");

	prop = RNA_def_property(srna, "collection", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "SceneCollection");
	RNA_def_property_pointer_funcs(prop, "rna_Base_collection_get", "rna_Base_collection_set", NULL, NULL);
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Collection",
	                         "Outliner collection of the object in this scene (None for the top level), "
	                         "only through scene.object_bases");
	RNA_def_property_update(prop, 0, "rna_Base_collection_update");

	RNA_api_object_base(srna);
}

void RNA_def_object(BlenderRNA *brna)
{
	rna_def_object(brna);

	RNA_define_animate_sdna(false);
	rna_def_game_state_name(brna);
	rna_def_logic_brick_group(brna);
	rna_def_object_game_settings(brna);
	rna_def_object_base(brna);
	rna_def_vertex_group(brna);
	rna_def_material_slot(brna);
	rna_def_dupli_object(brna);
	RNA_define_animate_sdna(true);
	rna_def_object_lodlevel(brna);
	rna_def_object_wheel_settings(brna);
	rna_def_object_gear_ratio(brna);
	rna_def_object_animation_event(brna);
	rna_def_object_animation_event_trigger(brna);
}

#endif
