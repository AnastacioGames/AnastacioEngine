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

/** \file blender/makesrna/intern/rna_actuator.c
 *  \ingroup RNA
 */


#include <stdlib.h>

#include "DNA_constraint_types.h"
#include "DNA_object_types.h"
#include "DNA_actuator_types.h"
#include "DNA_actuator_weather.h"
#include "DNA_scene_types.h" /* for MAXFRAME */

#include "BLI_math.h"
#include "BLI_string_utils.h"
#include "BLI_utildefines.h"

#include "BLT_translation.h"

#include "RNA_define.h"
#include "RNA_access.h"
#include "RNA_enum_types.h"

#include "rna_internal.h"

#include "WM_types.h"

/* Always keep in alphabetical order */
static const EnumPropertyItem actuator_type_items[] = {
	{ACT_ACTION, "ACTION", ICON_ACTION, "Action", ""},
	{ACT_ARMATURE, "ARMATURE", ICON_ARMATURE_DATA, "Armature", ""},
	{ACT_CAMERA, "CAMERA", ICON_CAMERA_DATA, "Camera", ""},
	{ACT_CONSTRAINT, "CONSTRAINT", ICON_CONSTRAINT, "Constraint", ""},
	{ACT_EDIT_OBJECT, "EDIT_OBJECT", ICON_OBJECT_DATAMODE, "Edit Object", ""},
	{ACT_2DFILTER, "FILTER_2D", ICON_IMAGE_RGB, "Filter 2D", ""},
	{ACT_GAME, "GAME", ICON_GAME, "Game", ""},
	{ACT_MESSAGE, "MESSAGE", ICON_TEXT, "Message", ""},
	{ACT_OBJECT, "MOTION", ICON_MAN_TRANS, "Motion", ""},
	{ACT_MOUSE, "MOUSE", ICON_RESTRICT_SELECT_OFF, "Mouse", ""},
	{ACT_PARENT, "PARENT", ICON_CONSTRAINT_BONE, "Parent", ""},
	{ACT_PROPERTY, "PROPERTY", ICON_BUTS, "Property", ""},
	{ACT_RANDOM, "RANDOM", ICON_RNDCURVE, "Random", ""},
	{ACT_SCENE, "SCENE", ICON_SCENE_DATA, "Scene", ""},
	{ACT_SOUND, "SOUND", ICON_SPEAKER, "Sound", ""},
	{ACT_STATE, "STATE", ICON_SPACE3, "State", ""},
	{ACT_STEERING, "STEERING", ICON_MOD_CURVE, "Steering", ""},
	{ACT_VIBRATION, "VIBRATION", ICON_FORCE_HARMONIC, "Vibration", ""},
	{ACT_VISIBILITY, "VISIBILITY", ICON_RESTRICT_VIEW_OFF, "Visibility", ""},
	{ACT_VIDEO, "VIDEO", ICON_FILE_MOVIE, "Video", ""},
	{ACT_VOICE, "VOICE", ICON_REC, "Voice", ""},
	{ACT_WAIT, "WAIT", ICON_TIME, "Wait", ""},
	{0, NULL, 0, NULL, NULL}
};

#ifdef RNA_RUNTIME

#include "BLI_string.h"

/* Voice actuator: the preset is kept as a name (VoiceFX), shown as a list. */
static const char *rna_voice_preset_names[] = {"NONE", "CHIPMUNK", "GIANT", "ROBOT", "RADIO", "ECHO", "CAVE", "REVERSE", NULL};

static int rna_VoiceActuator_preset_get(PointerRNA *ptr)
{
	bVoiceActuator *va = (bVoiceActuator *)(((bActuator *)ptr->data)->data);
	for (int i = 0; rna_voice_preset_names[i]; i++) {
		if (STREQ(va->preset, rna_voice_preset_names[i])) {
			return i;
		}
	}
	return 0;
}

static void rna_VoiceActuator_preset_set(PointerRNA *ptr, int value)
{
	bVoiceActuator *va = (bVoiceActuator *)(((bActuator *)ptr->data)->data);
	if (value >= 0 && value < (int)(ARRAY_SIZE(rna_voice_preset_names) - 1)) {
		BLI_strncpy(va->preset, rna_voice_preset_names[value], sizeof(va->preset));
	}
}

#include "BKE_sca.h"

#include "WM_api.h"

/* Logic Tree: brilho do brick disparado no jogo embutido (0 apagado, 1 aceso). */
static float rna_Actuator_debug_intensity_get(PointerRNA *ptr)
{
	return WM_logic_debug_intensity(ptr->data);
}

static int rna_Actuator_debug_count_get(PointerRNA *ptr)
{
	return WM_logic_debug_count(ptr->data);
}

static int rna_Actuator_debug_history_get_length(PointerRNA *ptr, int length[RNA_MAX_ARRAY_DIMENSION])
{
	length[0] = WM_logic_debug_history(ptr->data, NULL);
	return length[0];
}

static void rna_Actuator_debug_history_get(PointerRNA *ptr, float *values)
{
	WM_logic_debug_history(ptr->data, values);
}


static StructRNA *rna_Actuator_refine(struct PointerRNA *ptr)
{
	bActuator *actuator = (bActuator *)ptr->data;

	switch (actuator->type) {
		case ACT_ACTION:
			return &RNA_ActionActuator;
		case ACT_OBJECT:
			return &RNA_ObjectActuator;
		case ACT_CAMERA:
			return &RNA_CameraActuator;
		case ACT_SOUND:
			return &RNA_SoundActuator;
		case ACT_PROPERTY:
			return &RNA_PropertyActuator;
		case ACT_CONSTRAINT:
			return &RNA_ConstraintActuator;
		case ACT_EDIT_OBJECT:
			return &RNA_EditObjectActuator;
		case ACT_SCENE:
			return &RNA_SceneActuator;
		case ACT_RANDOM:
			return &RNA_RandomActuator;
		case ACT_MESSAGE:
			return &RNA_MessageActuator;
		case ACT_GAME:
			return &RNA_GameActuator;
		case ACT_VIBRATION:
			return &RNA_VibrationActuator;
		case ACT_VISIBILITY:
			return &RNA_VisibilityActuator;
		case ACT_WAIT:
			return &RNA_WaitActuator;
		case ACT_VIDEO:
			return &RNA_VideoActuator;
		case ACT_VOICE:
			return &RNA_VoiceActuator;
		case ACT_2DFILTER:
			return &RNA_Filter2DActuator;
		case ACT_PARENT:
			return &RNA_ParentActuator;
		case ACT_STATE:
			return &RNA_StateActuator;
		case ACT_ARMATURE:
			return &RNA_ArmatureActuator;
		case ACT_STEERING:
			return &RNA_SteeringActuator;
		case ACT_MOUSE:
			return &RNA_MouseActuator;
		default:
			return &RNA_Actuator;
	}
}

static void rna_Actuator_name_set(PointerRNA *ptr, const char *value)
{
	Object *ob = ptr->id.data;
	bActuator *act = ptr->data;
	BLI_strncpy_utf8(act->name, value, sizeof(act->name));
	BLI_uniquename(&ob->actuators, act, DATA_("Actuator"), '.', offsetof(bActuator, name), sizeof(act->name));
}

static void rna_Actuator_type_set(struct PointerRNA *ptr, int value)
{
	bActuator *act = (bActuator *)ptr->data;

	if (value != act->type) {
		act->type = value;
		init_actuator(act);
	}
}

static int rna_PropertyActuator_weather_category_get(PointerRNA *ptr)
{
	bActuator *act = (bActuator *)ptr->data;
	bPropertyActuator *pa = (bPropertyActuator *)act->data;
	const ActWeatherRuntimeInfo *info = act_weather_runtime_find(pa->runtime_property);

	/* A categoria segue o efeito gravado; runtime_enabled so vale enquanto
	 * runtime_property ainda nao e um efeito de clima. */
	if (info)
		return info->category;
	return (pa->runtime_enabled >= 0 && pa->runtime_enabled <= ACT_WEATHER_CAT_MAX) ? pa->runtime_enabled : 0;
}

static void rna_PropertyActuator_weather_category_set(PointerRNA *ptr, int value)
{
	bActuator *act = (bActuator *)ptr->data;
	bPropertyActuator *pa = (bPropertyActuator *)act->data;

	pa->runtime_enabled = value;
	pa->runtime_property = act_weather_category_default(value);
}

/* Efeito fora da categoria (arquivo antigo, modo trocado) mostra o liga/desliga dela. */
static int rna_PropertyActuator_weather_effect_get(PointerRNA *ptr)
{
	bActuator *act = (bActuator *)ptr->data;
	bPropertyActuator *pa = (bPropertyActuator *)act->data;
	const int category = rna_PropertyActuator_weather_category_get(ptr);
	const ActWeatherRuntimeInfo *info = act_weather_runtime_find(pa->runtime_property);

	if (info && info->category == category)
		return pa->runtime_property;
	return act_weather_category_default(category);
}

static void rna_PropertyActuator_weather_effect_set(PointerRNA *ptr, int value)
{
	bActuator *act = (bActuator *)ptr->data;
	bPropertyActuator *pa = (bPropertyActuator *)act->data;
	const ActWeatherRuntimeInfo *info = act_weather_runtime_find(value);

	pa->runtime_property = value;
	if (info)
		pa->runtime_enabled = info->category;
}

static void rna_ConstraintActuator_type_set(struct PointerRNA *ptr, int value)
{
	bActuator *act = (bActuator *)ptr->data;
	bConstraintActuator *ca = act->data;

	if (value != ca->type) {
		ca->type = value;
		switch (ca->type) {
			case ACT_CONST_TYPE_ORI:
				/* negative axis not supported in the orientation mode */
				if (ELEM(ca->mode, ACT_CONST_DIRNX, ACT_CONST_DIRNY, ACT_CONST_DIRNZ))
					ca->mode = ACT_CONST_NONE;
				break;

			case ACT_CONST_TYPE_LOC:
			case ACT_CONST_TYPE_DIST:
			case ACT_CONST_TYPE_FH:
			default:
				break;
		}
	}
}

static float rna_ConstraintActuator_limitmin_get(struct PointerRNA *ptr)
{
	bActuator *act = (bActuator *)ptr->data;
	bConstraintActuator *ca = act->data;
	float *fp;

	if (ca->flag & ACT_CONST_LOCX) fp = ca->minloc;
	else if (ca->flag & ACT_CONST_LOCY) fp = ca->minloc + 1;
	else if (ca->flag & ACT_CONST_LOCZ) fp = ca->minloc + 2;
	else if (ca->flag & ACT_CONST_ROTX) fp = ca->minrot;
	else if (ca->flag & ACT_CONST_ROTY) fp = ca->minrot + 1;
	else fp = ca->minrot + 2;

	return *fp;
}

static void rna_ConstraintActuator_limitmin_set(struct PointerRNA *ptr, float value)
{
	bActuator *act = (bActuator *)ptr->data;
	bConstraintActuator *ca = act->data;
	float *fp;

	if (ca->flag & ACT_CONST_LOCX) fp = ca->minloc;
	else if (ca->flag & ACT_CONST_LOCY) fp = ca->minloc + 1;
	else if (ca->flag & ACT_CONST_LOCZ) fp = ca->minloc + 2;
	else if (ca->flag & ACT_CONST_ROTX) fp = ca->minrot;
	else if (ca->flag & ACT_CONST_ROTY) fp = ca->minrot + 1;
	else fp = ca->minrot + 2;

	*fp = value;
}

static float rna_ConstraintActuator_limitmax_get(struct PointerRNA *ptr)
{
	bActuator *act = (bActuator *)ptr->data;
	bConstraintActuator *ca = act->data;
	float *fp;

	if (ca->flag & ACT_CONST_LOCX) fp = ca->maxloc;
	else if (ca->flag & ACT_CONST_LOCY) fp = ca->maxloc + 1;
	else if (ca->flag & ACT_CONST_LOCZ) fp = ca->maxloc + 2;
	else if (ca->flag & ACT_CONST_ROTX) fp = ca->maxrot;
	else if (ca->flag & ACT_CONST_ROTY) fp = ca->maxrot + 1;
	else fp = ca->maxrot + 2;

	return *fp;
}

static void rna_ConstraintActuator_limitmax_set(struct PointerRNA *ptr, float value)
{
	bActuator *act = (bActuator *)ptr->data;
	bConstraintActuator *ca = act->data;
	float *fp;

	if (ca->flag & ACT_CONST_LOCX) fp = ca->maxloc;
	else if (ca->flag & ACT_CONST_LOCY) fp = ca->maxloc + 1;
	else if (ca->flag & ACT_CONST_LOCZ) fp = ca->maxloc + 2;
	else if (ca->flag & ACT_CONST_ROTX) fp = ca->maxrot;
	else if (ca->flag & ACT_CONST_ROTY) fp = ca->maxrot + 1;
	else fp = ca->maxrot + 2;

	*fp = value;
}

static float rna_ConstraintActuator_distance_get(struct PointerRNA *ptr)
{
	bActuator *act = (bActuator *)ptr->data;
	bConstraintActuator *ca = act->data;
	float *fp;

	if (ca->mode & (ACT_CONST_DIRPX | ACT_CONST_DIRNX)) fp = ca->minloc;
	else if (ca->mode & (ACT_CONST_DIRPY | ACT_CONST_DIRNY)) fp = ca->minloc + 1;
	else fp = ca->minloc + 2;

	return *fp;
}

static void rna_ConstraintActuator_distance_set(struct PointerRNA *ptr, float value)
{
	bActuator *act = (bActuator *)ptr->data;
	bConstraintActuator *ca = act->data;
	float *fp;

	if (ca->mode & (ACT_CONST_DIRPX | ACT_CONST_DIRNX)) fp = ca->minloc;
	else if (ca->mode & (ACT_CONST_DIRPY | ACT_CONST_DIRNY)) fp = ca->minloc + 1;
	else fp = ca->minloc + 2;

	*fp = value;
}

static float rna_ConstraintActuator_range_get(struct PointerRNA *ptr)
{
	bActuator *act = (bActuator *)ptr->data;
	bConstraintActuator *ca = act->data;
	float *fp;

	if (ca->mode & (ACT_CONST_DIRPX | ACT_CONST_DIRNX)) fp = ca->maxloc;
	else if (ca->mode & (ACT_CONST_DIRPY | ACT_CONST_DIRNY)) fp = ca->maxloc + 1;
	else fp = ca->maxloc + 2;

	return *fp;
}

static void rna_ConstraintActuator_range_set(struct PointerRNA *ptr, float value)
{
	bActuator *act = (bActuator *)ptr->data;
	bConstraintActuator *ca = act->data;
	float *fp;

	if (ca->mode & (ACT_CONST_DIRPX | ACT_CONST_DIRNX)) fp = ca->maxloc;
	else if (ca->mode & (ACT_CONST_DIRPY | ACT_CONST_DIRNY)) fp = ca->maxloc + 1;
	else fp = ca->maxloc + 2;

	*fp = value;
}

static float rna_ConstraintActuator_fhheight_get(struct PointerRNA *ptr)
{
	bActuator *act = (bActuator *)ptr->data;
	bConstraintActuator *ca = act->data;
	float *fp;

	if (ca->mode & (ACT_CONST_DIRPX | ACT_CONST_DIRNX)) fp = ca->minloc;
	else if (ca->mode & (ACT_CONST_DIRPY | ACT_CONST_DIRNY)) fp = ca->minloc + 1;
	else fp = ca->minloc + 2;

	return *fp;
}

static void rna_ConstraintActuator_fhheight_set(struct PointerRNA *ptr, float value)
{
	bActuator *act = (bActuator *)ptr->data;
	bConstraintActuator *ca = act->data;
	float *fp;

	if (ca->mode & (ACT_CONST_DIRPX | ACT_CONST_DIRNX)) fp = ca->minloc;
	else if (ca->mode & (ACT_CONST_DIRPY | ACT_CONST_DIRNY)) fp = ca->minloc + 1;
	else fp = ca->minloc + 2;

	*fp = value;
}

static float rna_ConstraintActuator_spring_get(struct PointerRNA *ptr)
{
	bActuator *act = (bActuator *)ptr->data;
	bConstraintActuator *ca = act->data;
	float *fp;

	if (ca->mode & (ACT_CONST_DIRPX | ACT_CONST_DIRNX)) fp = ca->maxloc;
	else if (ca->mode & (ACT_CONST_DIRPY | ACT_CONST_DIRNY)) fp = ca->maxloc + 1;
	else fp = ca->maxloc + 2;

	return *fp;
}

static void rna_ConstraintActuator_spring_set(struct PointerRNA *ptr, float value)
{
	bActuator *act = (bActuator *)ptr->data;
	bConstraintActuator *ca = act->data;
	float *fp;

	if (ca->mode & (ACT_CONST_DIRPX | ACT_CONST_DIRNX)) fp = ca->maxloc;
	else if (ca->mode & (ACT_CONST_DIRPY | ACT_CONST_DIRNY)) fp = ca->maxloc + 1;
	else fp = ca->maxloc + 2;

	*fp = value;
}
/* ConstraintActuator uses the same property for Material and Property.
 * Therefore we need to clear the property when "use_material_detect" mode changes */
static void rna_Actuator_constraint_detect_material_set(struct PointerRNA *ptr, bool value)
{
	bActuator *act = (bActuator *)ptr->data;
	bConstraintActuator *ca = act->data;

	short old_value = (ca->flag & ACT_CONST_MATERIAL) ? 1 : 0;

	if (old_value != value) {
		ca->flag ^= ACT_CONST_MATERIAL;
		ca->matprop[0] = '\0';
	}
}

static void rna_ActionActuator_add_set(struct PointerRNA *ptr, bool value)
{
	bActuator *act = (bActuator *)ptr->data;
	bActionActuator *aa = act->data;

	if (value) {
		aa->flag &= ~ACT_IPOFORCE;
		aa->flag |= ACT_IPOADD;
	}
	else {
		aa->flag &= ~ACT_IPOADD;
	}
}

static void rna_ActionActuator_force_set(struct PointerRNA *ptr, bool value)
{
	bActuator *act = (bActuator *)ptr->data;
	bActionActuator *aa = act->data;

	if (value) {
		aa->flag &= ~ACT_IPOADD;
		aa->flag |= ACT_IPOFORCE;
	}
	else {
		aa->flag &= ~ACT_IPOFORCE;
	}
}

static void rna_ObjectActuator_type_set(struct PointerRNA *ptr, int value)
{
	bActuator *act = (bActuator *)ptr->data;
	bObjectActuator *oa = act->data;
	if (value != oa->type) {
		oa->type = value;
		switch (oa->type) {
			case ACT_OBJECT_NORMAL:
				memset(oa, 0, sizeof(bObjectActuator));
				oa->flag = ACT_FORCE_LOCAL | ACT_TORQUE_LOCAL | ACT_DLOC_LOCAL | ACT_DROT_LOCAL;
				oa->type = ACT_OBJECT_NORMAL;
				break;

			case ACT_OBJECT_SERVO:
				memset(oa, 0, sizeof(bObjectActuator));
				oa->flag = ACT_LIN_VEL_LOCAL;
				oa->type = ACT_OBJECT_SERVO;
				oa->forcerot[0] = 30.0f;
				oa->forcerot[1] = 0.5f;
				oa->forcerot[2] = 0.0f;
				break;

			case ACT_OBJECT_CHARACTER:
				memset(oa, 0, sizeof(bObjectActuator));
				oa->flag = ACT_DLOC_LOCAL | ACT_DROT_LOCAL;
				oa->type = ACT_OBJECT_CHARACTER;
				break;

			case ACT_OBJECT_NORMAL_SET:
				memset(oa, 0, sizeof(bObjectActuator));
				oa->flag = ACT_DLOC_LOCAL;
				oa->type = ACT_OBJECT_NORMAL_SET;
				break;
		}
	}
}

static void rna_ObjectActuator_integralcoefficient_set(struct PointerRNA *ptr, float value)
{
	bActuator *act = (bActuator *)ptr->data;
	bObjectActuator *oa = act->data;

	oa->forcerot[1] = value;
	oa->forcerot[0] = 60.0f * oa->forcerot[1];
}

static void rna_StateActuator_state_set(PointerRNA *ptr, const bool *values)
{
	bActuator *act = (bActuator *)ptr->data;
	bStateActuator *sa = act->data;

	int i, tot = 0;

	/* ensure we always have some state selected */
	for (i = 0; i < OB_MAX_STATES; i++)
		if (values[i])
			tot++;

	if (tot == 0)
		return;

	for (i = 0; i < OB_MAX_STATES; i++) {
		if (values[i]) sa->mask |= (1 << i);
		else sa->mask &= ~(1 << i);
	}
}

/* Always keep in alphabetical order */
const EnumPropertyItem *rna_Actuator_type_itemf(bContext *C, PointerRNA *ptr, PropertyRNA *UNUSED(prop), bool *r_free)
{
	EnumPropertyItem *item = NULL;
	Object *ob = NULL;
	int totitem = 0;

	if (ptr->type == &RNA_Actuator || RNA_struct_is_a(ptr->type, &RNA_Actuator)) {
		ob = (Object *)ptr->id.data;
	}
	else {
		/* can't use ob from ptr->id.data because that enum is also used by operators */
		ob = CTX_data_active_object(C);
	}

	if (ob != NULL) {
		if (ob->type == OB_ARMATURE) {
			RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_ARMATURE);
		}
	}

	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_ACTION);
	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_CAMERA);
	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_CONSTRAINT);
	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_EDIT_OBJECT);
	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_2DFILTER);
	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_GAME);
	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_MESSAGE);
	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_MOUSE);
	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_OBJECT);
	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_PARENT);
	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_PROPERTY);
	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_RANDOM);
	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_SCENE);
	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_STEERING);

	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_SOUND);
	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_STATE);
	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_VIBRATION);
	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_VIDEO);
	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_VISIBILITY);
	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_VOICE);
	RNA_enum_items_add_value(&item, &totitem, actuator_type_items, ACT_WAIT);

	rna_logic_type_items_icons(C, item, totitem);
	RNA_enum_item_end(&item, &totitem);
	*r_free = true;

	return item;
}

static void rna_Actuator_Armature_update(Main *UNUSED(bmain), Scene *UNUSED(scene), PointerRNA *ptr)
{
	bActuator *act = (bActuator *)ptr->data;
	bArmatureActuator *aa = act->data;
	Object *ob = (Object *)ptr->id.data;

	char *posechannel = aa->posechannel;
	char *constraint = aa->constraint;

	/* check that bone exist in the active object */
	if (ob->type == OB_ARMATURE && ob->pose) {
		bPoseChannel *pchan;
		bPose *pose = ob->pose;
		for (pchan = pose->chanbase.first; pchan; pchan = pchan->next) {
			if (STREQ(pchan->name, posechannel)) {
				/* found it, now look for constraint channel */
				bConstraint *con;
				for (con = pchan->constraints.first; con; con = con->next) {
					if (STREQ(con->name, constraint)) {
						/* found it, all ok */
						return;
					}
				}
				/* didn't find constraint, make empty */
				constraint[0] = 0;
				return;
			}
		}
	}
	/* didn't find any */
	posechannel[0] = 0;
	constraint[0] = 0;
}

static void rna_SteeringActuator_navmesh_set(PointerRNA *ptr, PointerRNA value)
{
	bActuator *act = (bActuator *)ptr->data;
	bSteeringActuator *sa = (bSteeringActuator *) act->data;

	Object *obj = value.data;
	if (obj && obj->body_type == OB_BODY_TYPE_NAVMESH)
		sa->navmesh = obj;
	else
		sa->navmesh = NULL;
}

/* note: the following set functions exists only to avoid id refcounting */
static void rna_Actuator_editobject_mesh_set(PointerRNA *ptr, PointerRNA value)
{
	bActuator *act = (bActuator *)ptr->data;
	bEditObjectActuator *eoa = (bEditObjectActuator *) act->data;

	eoa->me = value.data;
}

static void rna_SceneActuator_transition_set(PointerRNA *ptr, int value)
{
	bActuator *act = (bActuator *)ptr->data;
	bSceneActuator *sa = act->data;

	/* Actuators start (or were saved) without a duration; a zero chosen later is kept. */
	if (sa->transition == 0 && value != 0 && sa->transition_duration <= 0.0f) {
		sa->transition_duration = 1.0f;
	}
	sa->transition = value;
}

#else

static void rna_def_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;
	srna = RNA_def_struct(brna, "Actuator", NULL);
	RNA_def_struct_ui_text(srna, "Actuator", "Actuator to apply actions in the game engine");
	RNA_def_struct_sdna(srna, "bActuator");
	RNA_def_struct_refine_func(srna, "rna_Actuator_refine");

	prop = RNA_def_property(srna, "debug_intensity", PROP_FLOAT, PROP_FACTOR);
	RNA_def_property_clear_flag(prop, PROP_EDITABLE);
	RNA_def_property_float_funcs(prop, "rna_Actuator_debug_intensity_get", NULL, NULL);
	RNA_def_property_ui_text(prop, "Debug Intensity",
	                         "How lit the brick is while the game runs in the editor (1 just fired, 0 off)");

	prop = RNA_def_property(srna, "debug_count", PROP_INT, PROP_NONE);
	RNA_def_property_clear_flag(prop, PROP_EDITABLE);
	RNA_def_property_range(prop, -1, INT_MAX);
	RNA_def_property_int_funcs(prop, "rna_Actuator_debug_count_get", NULL, NULL);
	RNA_def_property_ui_text(prop, "Fire Count", "Times this brick fired in the last game run inside the editor (-1 = no game recorded)");

	prop = RNA_def_property(srna, "debug_history", PROP_FLOAT, PROP_NONE);
	RNA_def_property_flag(prop, PROP_DYNAMIC);
	RNA_def_property_multi_array(prop, 1, NULL);
	RNA_def_property_clear_flag(prop, PROP_EDITABLE);
	RNA_def_property_dynamic_array_funcs(prop, "rna_Actuator_debug_history_get_length");
	RNA_def_property_float_funcs(prop, "rna_Actuator_debug_history_get", NULL, NULL);
	RNA_def_property_ui_text(prop, "Fire History",
	                         "Start and end, in seconds since the game started, of each time the brick was lit (last 60 s)");

	prop = RNA_def_property(srna, "name", PROP_STRING, PROP_NONE);
	RNA_def_property_ui_text(prop, "Name", "");
	RNA_def_property_string_funcs(prop, NULL, NULL, "rna_Actuator_name_set");
	RNA_def_struct_name_property(srna, prop);

	prop = RNA_def_property(srna, "group", PROP_STRING, PROP_NONE);
	RNA_def_property_string_sdna(prop, NULL, "group");
	RNA_def_property_ui_text(prop, "Group", "Brick group shown as a collapsible header in the Logic Editor (empty = no group)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "show_group", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_SHOW_GROUP);
	RNA_def_property_ui_text(prop, "Show Group", "Show the group field of the brick");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "type", PROP_ENUM, PROP_NONE);
	RNA_def_property_clear_flag(prop, PROP_ANIMATABLE);
	RNA_def_property_enum_items(prop, actuator_type_items);
	RNA_def_property_enum_funcs(prop, NULL, "rna_Actuator_type_set", "rna_Actuator_type_itemf");
	RNA_def_property_ui_text(prop, "Type", "");

	prop = RNA_def_property(srna, "pin", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_PIN);
	RNA_def_property_ui_text(prop, "Pinned", "Display when not linked to a visible states controller");
	RNA_def_property_ui_icon(prop, ICON_UNPINNED, 1);
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "show_expanded", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_SHOW);
	RNA_def_property_ui_text(prop, "Expanded", "Set actuator expanded in the user interface");
	RNA_def_property_ui_icon(prop, ICON_TRIA_RIGHT, 1);

	prop = RNA_def_property(srna, "active", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_negative_sdna(prop, NULL, "flag", ACT_DEACTIVATE);
	RNA_def_property_ui_text(prop, "Active", "Set the active state of the actuator");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	RNA_api_actuator(srna);
}

static void rna_def_action_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem prop_type_items[] = {
		{ACT_ACTION_PLAY, "PLAY", 0, "Play", ""},
		{ACT_ACTION_PINGPONG, "PINGPONG", 0, "Ping Pong", ""},
		{ACT_ACTION_FLIPPER, "FLIPPER", 0, "Flipper", ""},
		{ACT_ACTION_LOOP_STOP, "LOOPSTOP", 0, "Loop Stop", ""},
		{ACT_ACTION_LOOP_END, "LOOPEND", 0, "Loop End", ""},
		{ACT_ACTION_FROM_PROP, "PROPERTY", 0, "Property", ""},
#ifdef __NLA_ACTION_BY_MOTION_ACTUATOR
		{ACT_ACTION_MOTION, "MOTION", 0, "Displacement", ""},
#endif
		{0, NULL, 0, NULL, NULL}
	};

	static const EnumPropertyItem prop_blend_items[] = {
	    {ACT_ACTION_BLEND, "BLEND", 0, "Blend", ""},
	    {ACT_ACTION_ADD, "ADD", 0, "Add", ""},
	    {0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "ActionActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Action Actuator", "Actuator to control the object movement");
	RNA_def_struct_sdna_from(srna, "bActionActuator", "data");

	prop = RNA_def_property(srna, "play_mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "type");
	RNA_def_property_enum_items(prop, prop_type_items);
	RNA_def_property_ui_text(prop, "Action Type", "Action playback type");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "action", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "act");
	RNA_def_property_struct_type(prop, "Action");
	RNA_def_property_flag(prop, PROP_EDITABLE | PROP_ID_REFCOUNT);
	RNA_def_property_ui_text(prop, "Action", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_continue_last_frame", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_negative_sdna(prop, NULL, "end_reset", 1);
	RNA_def_property_ui_text(prop, "Continue",
	                         "Restore last frame when switching on/off, otherwise play from the start each time");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "property", PROP_STRING, PROP_NONE);
	RNA_def_property_string_sdna(prop, NULL, "name");
	RNA_def_property_ui_text(prop, "Property", "Use this property to define the Action position");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "frame_start", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "sta");
	RNA_def_property_ui_range(prop, 0.0, MAXFRAME, 100, 2);
	RNA_def_property_ui_text(prop, "Start Frame", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "frame_end", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "end");
	RNA_def_property_ui_range(prop, 0.0, MAXFRAME, 100, 2);
	RNA_def_property_ui_text(prop, "End Frame", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "frame_blend_in", PROP_INT, PROP_NONE);
	RNA_def_property_int_sdna(prop, NULL, "blendin");
	RNA_def_property_range(prop, 0, 32767);
	RNA_def_property_ui_text(prop, "Blendin", "Number of frames of motion blending");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "priority", PROP_INT, PROP_NONE);
	RNA_def_property_range(prop, 0, 100);
	RNA_def_property_ui_text(prop, "Priority",
	                         "Execution priority - lower numbers will override actions with higher numbers "
	                         "(with 2 or more actions at once, the overriding channels must be lower in the stack)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "layer", PROP_INT, PROP_NONE);
	RNA_def_property_range(prop, 0, 32766); /* This should match BL_ActionManager::MAX_ACTION_LAYERS - 1 */
	RNA_def_property_ui_text(prop, "Layer", "The animation layer to play the action on");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "layer_weight", PROP_FLOAT, PROP_NONE);
	RNA_def_property_range(prop, 0.0, 1.0);
	RNA_def_property_ui_text(prop, "Layer Weight",
	                         "How much of the previous layer to blend into this one");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "frame_property", PROP_STRING, PROP_NONE);
	RNA_def_property_string_sdna(prop, NULL, "frameProp");
	RNA_def_property_ui_text(prop, "Frame Property", "Assign the action's current frame number to this property");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* booleans */
	prop = RNA_def_property(srna, "use_additive", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_IPOADD);
	RNA_def_property_boolean_funcs(prop, NULL, "rna_ActionActuator_add_set");
	RNA_def_property_ui_text(prop, "Add",
	                         "Action is added to the current loc/rot/scale in global or local coordinate according to "
	                         "Local flag");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_force", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_IPOFORCE);
	RNA_def_property_boolean_funcs(prop, NULL, "rna_ActionActuator_force_set");
	RNA_def_property_ui_text(prop, "Force",
	                         "Apply Action as a global or local force depending on the local option "
	                         "(dynamic objects only)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_children", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_IPOCHILD);
	RNA_def_property_ui_text(prop, "Child", "Also play each child object's own action (Blender 2.4x IPO Child option)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_local", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_IPOLOCAL);
	RNA_def_property_ui_text(prop, "L", "Let the Action act in local coordinates, used in Force and Add mode");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "blend_mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "blend_mode");
	RNA_def_property_enum_items(prop, prop_blend_items);
	RNA_def_property_ui_text(prop, "Blend Mode", "How this layer is blended with previous layers");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

#ifdef __NLA_ACTION_BY_MOTION_ACTUATOR
	prop = RNA_def_property(srna, "stride_length", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "stridelength");
	RNA_def_property_range(prop, 0.0, 2500.0);
	RNA_def_property_ui_text(prop, "Cycle", "Distance covered by a single cycle of the action");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
#endif
}

static void rna_def_object_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem prop_type_items[] = {
		{ACT_OBJECT_NORMAL, "OBJECT_NORMAL", 0, "Simple Motion", ""},
		{ACT_OBJECT_SERVO, "OBJECT_SERVO", 0, "Servo Control", ""},
		{ACT_OBJECT_CHARACTER, "OBJECT_CHARACTER", 0, "Character Motion", ""},
		{ACT_OBJECT_NORMAL_SET, "OBJECT_NORMAL_SET", 0, "Set Position", ""},
		{0, NULL, 0, NULL, NULL}
	};

	static EnumPropertyItem prop_servo_type_items[] = {
		{ACT_SERVO_LINEAR, "SERVO_LINEAR", 0, "Linear", ""},
		{ACT_SERVO_ANGULAR, "SERVO_ANGULAR", 0, "Angular", ""},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "ObjectActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Motion Actuator", "Actuator to control the object movement");
	RNA_def_struct_sdna_from(srna, "bObjectActuator", "data");


	prop = RNA_def_property(srna, "mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "type");
	RNA_def_property_enum_items(prop, prop_type_items);
	RNA_def_property_enum_funcs(prop, NULL, "rna_ObjectActuator_type_set", NULL);
	RNA_def_property_ui_text(prop, "Motion Type", "Specify the motion system");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "servo_mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "servotype");
	RNA_def_property_enum_items(prop, prop_servo_type_items);
	RNA_def_property_ui_text(prop, "Servo Type", "Specify the servo control system");
	
	prop = RNA_def_property(srna, "reference_object", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "Object");
	RNA_def_property_pointer_sdna(prop, NULL, "reference");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Reference Object",
	                         "Reference object for velocity calculation, leave empty for world reference");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "damping", PROP_INT, PROP_NONE);
	RNA_def_property_ui_range(prop, 0, 1000, 1, 1);
	RNA_def_property_ui_text(prop, "Damping Frames", "Number of frames to reach the target velocity");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "proportional_coefficient", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "forcerot[0]");
	RNA_def_property_ui_range(prop, 0.0, 200.0, 10, 2);
	RNA_def_property_ui_text(prop, "Proportional Coefficient", "Typical value is 60x integral coefficient");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "integral_coefficient", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "forcerot[1]");
	RNA_def_property_ui_range(prop, 0.0, 3.0, 10, 2);
	RNA_def_property_float_funcs(prop, NULL, "rna_ObjectActuator_integralcoefficient_set", NULL);
	RNA_def_property_ui_text(prop, "Integral Coefficient",
	                         "Low value (0.01) for slow response, high value (0.5) for fast response");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "derivate_coefficient", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "forcerot[2]");
	RNA_def_property_ui_range(prop, -100.0, 100.0, 10, 2);
	RNA_def_property_ui_text(prop, "Derivate Coefficient", "Not required, high values can cause instability");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* Servo Limit */
	prop = RNA_def_property(srna, "force_max_x", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "dloc[0]");
	RNA_def_property_ui_range(prop, -100.0, 100.0, 1, 2);
	RNA_def_property_ui_text(prop, "Max", "Upper limit for X force");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "force_min_x", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "drot[0]");
	RNA_def_property_ui_range(prop, -100.0, 100.0, 1, 2);
	RNA_def_property_ui_text(prop, "Min", "Lower limit for X force");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "force_max_y", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "dloc[1]");
	RNA_def_property_ui_range(prop, -100.0, 100.0, 1, 2);
	RNA_def_property_ui_text(prop, "Max", "Upper limit for Y force");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "force_min_y", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "drot[1]");
	RNA_def_property_ui_range(prop, -100.0, 100.0, 1, 2);
	RNA_def_property_ui_text(prop, "Min", "Lower limit for Y force");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "force_max_z", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "dloc[2]");
	RNA_def_property_ui_range(prop, -100.0, 100.0, 1, 2);
	RNA_def_property_ui_text(prop, "Max", "Upper limit for Z force");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "force_min_z", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "drot[2]");
	RNA_def_property_ui_range(prop, -100.0, 100.0, 1, 2);
	RNA_def_property_ui_text(prop, "Min", "Lower limit for Z force");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* floats 3 Arrays*/
	prop = RNA_def_property(srna, "offset_location", PROP_FLOAT, PROP_XYZ);
	RNA_def_property_float_sdna(prop, NULL, "dloc");
	RNA_def_property_array(prop, 3);
	RNA_def_property_ui_range(prop, -10000.0, 10000.0, 10, 2);
	RNA_def_property_ui_text(prop, "Loc", "Location");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "offset_rotation", PROP_FLOAT, PROP_EULER);
	RNA_def_property_float_sdna(prop, NULL, "drot");
	RNA_def_property_array(prop, 3);
	RNA_def_property_ui_range(prop, -10000.0, 10000.0, 10, 2);
	RNA_def_property_ui_text(prop, "Rot", "Rotation");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "force", PROP_FLOAT, PROP_XYZ);
	RNA_def_property_float_sdna(prop, NULL, "forceloc");
	RNA_def_property_array(prop, 3);
	RNA_def_property_ui_range(prop, -10000.0, 10000.0, 10, 2);
	RNA_def_property_ui_text(prop, "Force", "Force");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "torque", PROP_FLOAT, PROP_XYZ);
	RNA_def_property_float_sdna(prop, NULL, "forcerot");
	RNA_def_property_array(prop, 3);
	RNA_def_property_ui_range(prop, -10000.0, 10000.0, 10, 2);
	RNA_def_property_ui_text(prop, "Torque", "Torque");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "linear_velocity", PROP_FLOAT, PROP_XYZ);
	RNA_def_property_float_sdna(prop, NULL, "linearvelocity");
	RNA_def_property_array(prop, 3);
	RNA_def_property_ui_range(prop, -10000.0, 10000.0, 10, 2);
	RNA_def_property_ui_text(prop, "Linear Velocity",
	                         "Linear velocity (in Servo mode it sets the target relative linear velocity, it will be "
	                         "achieved by automatic application of force - Null velocity is a valid target)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "angular_velocity", PROP_FLOAT, PROP_XYZ);
	RNA_def_property_float_sdna(prop, NULL, "angularvelocity");
	RNA_def_property_array(prop, 3);
	RNA_def_property_ui_range(prop, -10000.0, 10000.0, 10, 2);
	RNA_def_property_ui_text(prop, "Angular Velocity", "Angular velocity");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* booleans */
	prop = RNA_def_property(srna, "use_local_location", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_DLOC_LOCAL);
	RNA_def_property_ui_text(prop, "L", "Location is defined in local coordinates");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_vr_gaze", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_DLOC_VR_GAZE);
	RNA_def_property_ui_text(prop, "VR Gaze",
	                         "Location follows the active camera's gaze on the ground plane "
	                         "(Y = forward, X = right, Z = up): walk where the player looks");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_vr_teleport", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_DLOC_VR_TELEPORT);
	RNA_def_property_ui_text(prop, "Teleport",
	                         "With VR Gaze, jump once to the looked-at ground point instead of walking there "
	                         "(no motion sickness); Loc Y becomes the maximum teleport distance in meters");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_local_rotation", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_DROT_LOCAL);
	RNA_def_property_ui_text(prop, "L", "Rotation is defined in local coordinates");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_local_force", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_FORCE_LOCAL);
	RNA_def_property_ui_text(prop, "L", "Force is defined in local coordinates");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_local_torque", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_TORQUE_LOCAL);
	RNA_def_property_ui_text(prop, "L", "Torque is defined in local coordinates");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_local_linear_velocity", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_LIN_VEL_LOCAL);
	RNA_def_property_ui_text(prop, "L", "Velocity is defined in local coordinates");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_local_angular_velocity", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_ANG_VEL_LOCAL);
	RNA_def_property_ui_text(prop, "L", "Angular velocity is defined in local coordinates");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_add_linear_velocity", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_ADD_LIN_VEL);
	RNA_def_property_ui_text(prop, "Add", "Toggles between ADD and SET linV");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_add_character_location", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_ADD_CHAR_LOC);
	RNA_def_property_ui_text(prop, "Add", "Toggle between ADD and SET character location");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_servo_limit_x", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_SERVO_LIMIT_X);
	RNA_def_property_ui_text(prop, "X", "Set limit to force/torque along the X axis");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_servo_limit_y", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_SERVO_LIMIT_Y);
	RNA_def_property_ui_text(prop, "Y", "Set limit to force/torque along the Y axis");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_servo_limit_z", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_SERVO_LIMIT_Z);
	RNA_def_property_ui_text(prop, "Z", "Set limit to force/torque along the Z axis");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "show_dynamics", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_OBJ_SHOW_DYNAMICS);
	RNA_def_property_ui_text(prop, "Dynamics", "Show force, torque and velocity of the motion");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_character_run", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_CHAR_RUN);
	RNA_def_property_ui_text(prop, "Run", "Run while active, using the Run Speed of the physics properties");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_character_jump", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_CHAR_JUMP);
	RNA_def_property_ui_text(prop, "Jump", "Make the character jump using the settings in the physics properties");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	{
		static EnumPropertyItem posture_items[] = {
			{ACT_CHAR_POSTURE_NONE, "NONE", 0, "Stand", "Keep the standing collision shape"},
			{ACT_CHAR_POSTURE_CROUCH, "CROUCH", 0, "Crouch", "Crouch while active, stand up when released (if there is room)"},
			{ACT_CHAR_POSTURE_CRAWL, "CRAWL", 0, "Crawl", "Lie down while active, stand up when released (if there is room)"},
			{0, NULL, 0, NULL, NULL}
		};
		prop = RNA_def_property(srna, "character_posture", PROP_ENUM, PROP_NONE);
		RNA_def_property_enum_sdna(prop, NULL, "posture");
		RNA_def_property_enum_items(prop, posture_items);
		RNA_def_property_ui_text(prop, "Posture", "Character posture while the actuator is active");
		RNA_def_property_update(prop, NC_LOGIC, NULL);
	}
}

static void rna_def_camera_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem prop_axis_items[] = {
		{OB_POSX, "POS_X", 0, "+X", "Camera tries to get behind the X axis"},
		{OB_POSY, "POS_Y", 0, "+Y", "Camera tries to get behind the Y axis"},
		{OB_NEGX, "NEG_X", 0, "-X", "Camera tries to get behind the -X axis"},
		{OB_NEGY, "NEG_Y", 0, "-Y", "Camera tries to get behind the -Y axis"},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "CameraActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Camera Actuator", "");
	RNA_def_struct_sdna_from(srna, "bCameraActuator", "data");

	prop = RNA_def_property(srna, "object", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "Object");
	RNA_def_property_pointer_sdna(prop, NULL, "ob");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Camera Object", "Look at this Object");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* floats */
	prop = RNA_def_property(srna, "height", PROP_FLOAT, PROP_NONE);
	RNA_def_property_ui_range(prop, 0.0, 20.0, 1, 2);
	RNA_def_property_ui_text(prop, "Height", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "min", PROP_FLOAT, PROP_NONE);
	RNA_def_property_ui_range(prop, 0.0, 20.0, 1, 2);
	RNA_def_property_ui_text(prop, "Min", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "max", PROP_FLOAT, PROP_NONE);
	RNA_def_property_ui_range(prop, 0.0, 20.0, 1, 2);
	RNA_def_property_ui_text(prop, "Max", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "damping", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "damping");
	RNA_def_property_range(prop, 0, 10.0);
	RNA_def_property_ui_range(prop, 0, 5.0, 1, 2);
	RNA_def_property_ui_text(prop, "Damping", "Strength of the constraint that drives the camera behind the target");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* +x/+y/-x/-y */
	prop = RNA_def_property(srna, "axis", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "axis");
	RNA_def_property_enum_items(prop, prop_axis_items);
	RNA_def_property_ui_text(prop, "Axis", "Axis the Camera will try to get behind");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
}

static void rna_def_sound_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem prop_type_items[] = {
		{ACT_SND_PLAY_STOP_SOUND, "PLAYSTOP", 0, "Play Stop", ""},
		{ACT_SND_PLAY_END_SOUND, "PLAYEND", 0, "Play End", ""},
		{ACT_SND_LOOP_STOP_SOUND, "LOOPSTOP", 0, "Loop Stop", ""},
		{ACT_SND_LOOP_END_SOUND, "LOOPEND", 0, "Loop End", ""},
		{ACT_SND_LOOP_BIDIRECTIONAL_SOUND, "LOOPBIDIRECTIONAL", 0, "Loop Bidirectional", ""},
		{ACT_SND_LOOP_BIDIRECTIONAL_STOP_SOUND, "LOOPBIDIRECTIONALSTOP", 0, "Loop Bidirectional Stop", ""},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "SoundActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Sound Actuator", "Actuator to handle sound");
	RNA_def_struct_sdna_from(srna, "bSoundActuator", "data");

	prop = RNA_def_property(srna, "sound", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "Sound");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_struct_ui_text(srna, "Sound", "Sound file");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "type");
	RNA_def_property_enum_items(prop, prop_type_items);
	RNA_def_property_ui_text(prop, "Play Mode", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "volume", PROP_FLOAT, PROP_NONE);
	RNA_def_property_ui_range(prop, 0.0, 1.0, 1, 2);
	RNA_def_property_range(prop, 0.0, 2.0);
	RNA_def_property_ui_text(prop, "Volume", "Initial volume of the sound");
	RNA_def_property_translation_context(prop, BLT_I18NCONTEXT_ID_SOUND);
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "pitch", PROP_FLOAT, PROP_NONE);
	RNA_def_property_ui_range(prop, -12.0, 12.0, 1, 2);
	RNA_def_property_ui_text(prop, "Pitch", "Pitch of the sound");
	RNA_def_property_translation_context(prop, BLT_I18NCONTEXT_ID_SOUND);
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* floats - 3D Parameters */
	prop = RNA_def_property(srna, "gain_3d_min", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "sound3D.min_gain");
	RNA_def_property_ui_range(prop, 0.0, 1.0, 1, 2);
	RNA_def_property_ui_text(prop, "Minimum Gain", "The minimum gain of the sound, no matter how far it is away");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "gain_3d_max", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "sound3D.max_gain");
	RNA_def_property_ui_range(prop, 0.0, 1.0, 1, 2);
	RNA_def_property_ui_text(prop, "Maximum Gain", "The maximum gain of the sound, no matter how near it is");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "distance_3d_reference", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "sound3D.reference_distance");
	RNA_def_property_ui_range(prop, 0.0, FLT_MAX, 1, 2);
	RNA_def_property_ui_text(prop, "Reference Distance", "The distance where the sound has a gain of 1.0");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "distance_3d_max", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "sound3D.max_distance");
	RNA_def_property_ui_range(prop, 0.0, FLT_MAX, 1, 2);
	RNA_def_property_ui_text(prop, "Maximum Distance", "The maximum distance at which you can hear the sound");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "rolloff_factor_3d", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "sound3D.rolloff_factor");
	RNA_def_property_ui_range(prop, 0.0, 5.0, 1, 2);
	RNA_def_property_ui_text(prop, "Rolloff", "The influence factor on volume depending on distance");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "cone_outer_gain_3d", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "sound3D.cone_outer_gain");
	RNA_def_property_ui_range(prop, 0.0, 1.0, 1, 2);
	RNA_def_property_ui_text(prop, "Cone Outer Gain",
	                         "The gain outside the outer cone (the gain in the outer cone will be interpolated "
	                         "between this value and the normal gain in the inner cone)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "cone_outer_angle_3d", PROP_FLOAT, PROP_ANGLE);
	RNA_def_property_float_sdna(prop, NULL, "sound3D.cone_outer_angle");
	RNA_def_property_ui_range(prop, 0.0, DEG2RADF(360.0f), 1, 2);
	RNA_def_property_ui_text(prop, "Cone Outer Angle", "The angle of the outer cone");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "cone_inner_angle_3d", PROP_FLOAT, PROP_ANGLE);
	RNA_def_property_float_sdna(prop, NULL, "sound3D.cone_inner_angle");
	RNA_def_property_ui_range(prop, 0.0, DEG2RADF(360.0f), 1, 2);
	RNA_def_property_ui_text(prop, "Cone Inner Angle", "The angle of the inner cone");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* booleans */
	prop = RNA_def_property(srna, "use_sound_3d", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_SND_3D_SOUND);
	RNA_def_property_ui_text(prop, "3D Sound", "Enable/Disable 3D Sound");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
}

static void rna_def_property_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;
	static const EnumPropertyItem actuator_mode_items[] = {
		{0, "NONE", 0, "None", "Normal object Game Property actuator"},
		{1, "RUNTIME_API", 0, "Use Runtime API", "Write an exposed runtime property"},
		{2, "WEATHER_EFFECTS", 0, "Weather Effects", "Change a World weather effect"},
		{3, "GLOBAL_PROPERTY", 0, "World Property", "Read/write a Game Property on the current World"},
		{0, NULL, 0, NULL, NULL}
	};
	static const EnumPropertyItem runtime_property_items[] = {
		{ACT_RUNTIME_PROP_LOCAL_POSITION, "LOCAL_POSITION", 0, "Local Position", "Object local position (Vector3)"},
		{ACT_RUNTIME_PROP_VISIBLE, "VISIBLE", 0, "Visible", "Object render visibility (Boolean)"},
		{ACT_RUNTIME_PROP_MASS, "MASS", 0, "Mass", "Dynamic physics mass (Float)"},
		{ACT_RUNTIME_PROP_LINEAR_VELOCITY, "LINEAR_VELOCITY", 0, "Linear Velocity", "Physics linear velocity (Vector3)"},
		{ACT_RUNTIME_PROP_ANGULAR_VELOCITY, "ANGULAR_VELOCITY", 0, "Angular Velocity", "Physics angular velocity (Vector3)"},
		{ACT_RUNTIME_PROP_GRAVITY, "GRAVITY", 0, "Gravity", "Physics gravity (Vector3)"},
		{ACT_RUNTIME_PROP_LOCAL_SCALE, "LOCAL_SCALE", 0, "Local Scale", "Object local scale (Vector3)"},
		{ACT_RUNTIME_PROP_WEATHER_RAIN_INTENSITY, "WEATHER_RAIN_INTENSITY", 0, "Rain Intensity", "World weather rain intensity"},
		{ACT_RUNTIME_PROP_WEATHER_RAIN_DENSITY, "WEATHER_RAIN_DENSITY", 0, "Rain Density", "World weather rain density"},
		{ACT_RUNTIME_PROP_WEATHER_RAIN_SPEED, "WEATHER_RAIN_SPEED", 0, "Rain Fall Speed", "World weather fall speed"},
		{ACT_RUNTIME_PROP_WEATHER_RAIN_WIND, "WEATHER_RAIN_WIND", 0, "Rain Wind", "World weather wind"},
		{ACT_RUNTIME_PROP_WEATHER_RAIN_DARKEN, "WEATHER_RAIN_DARKEN", 0, "Rain Darken", "World weather darken"},
		{ACT_RUNTIME_PROP_WEATHER_RIPPLE_INTENSITY, "WEATHER_RIPPLE_INTENSITY", 0, "Ripple Intensity", "World weather ripple intensity"},
		{ACT_RUNTIME_PROP_WEATHER_RAIN, "WEATHER_RAIN", 0, "Rain Enabled", "Enable or disable rain"},
		{ACT_RUNTIME_PROP_WEATHER_RIPPLES, "WEATHER_RIPPLES", 0, "Ripples Enabled", "Enable or disable rain ripples"},
		{0, NULL, 0, NULL, NULL}
	};
	static const EnumPropertyItem weather_effect_items[] = {
		{ACT_RUNTIME_PROP_WEATHER_RAIN, "WEATHER_RAIN", 0, "Rain Enabled", "Enable or disable rain"},
		{ACT_RUNTIME_PROP_WEATHER_RAIN_INTENSITY, "WEATHER_RAIN_INTENSITY", 0, "Intensity", "Rain intensity"},
		{ACT_RUNTIME_PROP_WEATHER_RAIN_SPEED, "WEATHER_RAIN_SPEED", 0, "Fall Speed", "Rain fall speed"},
		{ACT_RUNTIME_PROP_WEATHER_RAIN_DENSITY, "WEATHER_RAIN_DENSITY", 0, "Density", "Rain density (Classic style)"},
		{ACT_RUNTIME_PROP_WEATHER_RAIN_WIND, "WEATHER_RAIN_WIND", 0, "Wind", "Rain wind (Classic style)"},
		{ACT_RUNTIME_PROP_WEATHER_RAIN_STREAK_WIDTH, "WEATHER_RAIN_STREAK_WIDTH", 0, "Streak Width", "Rain streak width (Classic style)"},
		{ACT_RUNTIME_PROP_WEATHER_RAIN_DARKEN, "WEATHER_RAIN_DARKEN", 0, "Darken", "Scene darkening while raining"},
		{ACT_RUNTIME_PROP_WEATHER_DROPLETS, "WEATHER_DROPLETS", 0, "Droplets Enabled", "Enable or disable droplets on the camera"},
		{ACT_RUNTIME_PROP_WEATHER_RIPPLES, "WEATHER_RIPPLES", 0, "Ripples Enabled", "Enable or disable rain ripples"},
		{ACT_RUNTIME_PROP_WEATHER_RIPPLE_INTENSITY, "WEATHER_RIPPLE_INTENSITY", 0, "Ripple Intensity", "Rain ripple intensity"},
		{ACT_RUNTIME_PROP_WEATHER_RIPPLE_NORMAL, "WEATHER_RIPPLE_NORMAL", 0, "Ripple Normal", "Rain ripple normal strength"},
		{0, NULL, 0, NULL, NULL}
	};
	static const EnumPropertyItem weather_category_items[] = {
		{ACT_WEATHER_CAT_RAIN, "RAIN", 0, "Rain", "Rain, droplets and ripples settings"},
		{ACT_WEATHER_CAT_SPLASH, "SPLASH", 0, "Rain Splash", "Rain splash settings"},
		{ACT_WEATHER_CAT_AURA, "AURA", 0, "Rain Aura", "Rain aura settings"},
		{ACT_WEATHER_CAT_LIGHTNING, "LIGHTNING", 0, "Lightning", "Lightning settings"},
		{ACT_WEATHER_CAT_CLOUDS, "CLOUDS", 0, "Clouds", "Procedural cloud settings"},
		{ACT_WEATHER_CAT_LENS_FLARE, "LENS_FLARE", 0, "Lens Flare", "Lens flare settings"},
		{ACT_WEATHER_CAT_VCLOUDS, "VOLUMETRIC_CLOUDS", 0, "Clouds - Volumetric", "Volumetric cloud settings"},
		{ACT_WEATHER_CAT_MIST, "MIST", 0, "Fog / Mist", "World fog and mist settings"},
		{ACT_WEATHER_CAT_VFOG, "VOLUMETRIC_FOG", 0, "Fog - Volumetric", "Volumetric fog settings"},
		{ACT_WEATHER_CAT_EARTHQUAKE, "EARTHQUAKE", 0, "Earthquake", "Earthquake settings"},
		{0, NULL, 0, NULL, NULL}
	};
	static const EnumPropertyItem splash_effect_items[] = {
		{ACT_RUNTIME_PROP_WEATHER_SPLASH, "WEATHER_SPLASH", 0, "Splash Enabled", "Enable or disable rain splash"},
		{ACT_RUNTIME_PROP_WEATHER_SPLASH_SIZE, "WEATHER_SPLASH_SIZE", 0, "Size", "Splash size"},
		{ACT_RUNTIME_PROP_WEATHER_SPLASH_RATE, "WEATHER_SPLASH_RATE", 0, "Rate", "Splash rate"},
		{ACT_RUNTIME_PROP_WEATHER_SPLASH_INTENSITY, "WEATHER_SPLASH_INTENSITY", 0, "Intensity", "Splash intensity"},
		{ACT_RUNTIME_PROP_WEATHER_SPLASH_DISTANCE, "WEATHER_SPLASH_DISTANCE", 0, "Distance", "Splash distance"},
		{0, NULL, 0, NULL, NULL}
	};
	static const EnumPropertyItem aura_effect_items[] = {
		{ACT_RUNTIME_PROP_WEATHER_AURA, "WEATHER_AURA", 0, "Aura Enabled", "Enable or disable rain aura"},
		{ACT_RUNTIME_PROP_WEATHER_AURA_SIZE, "WEATHER_AURA_SIZE", 0, "Size", "Aura size"},
		{ACT_RUNTIME_PROP_WEATHER_AURA_RATE, "WEATHER_AURA_RATE", 0, "Rate", "Aura rate"},
		{ACT_RUNTIME_PROP_WEATHER_AURA_INTENSITY, "WEATHER_AURA_INTENSITY", 0, "Intensity", "Aura intensity"},
		{ACT_RUNTIME_PROP_WEATHER_AURA_DISTANCE, "WEATHER_AURA_DISTANCE", 0, "Distance", "Aura distance"},
		{0, NULL, 0, NULL, NULL}
	};
	static const EnumPropertyItem lightning_effect_items[] = {
		{ACT_RUNTIME_PROP_WEATHER_LIGHTNING, "WEATHER_LIGHTNING", 0, "Lightning Enabled", "Enable or disable automatic lightning"},
		{ACT_RUNTIME_PROP_WEATHER_LIGHTNING_RATE, "WEATHER_LIGHTNING_RATE", 0, "Per Minute", "Lightning strikes per minute"},
		{ACT_RUNTIME_PROP_WEATHER_LIGHTNING_INTENSITY, "WEATHER_LIGHTNING_INTENSITY", 0, "Intensity", "Lightning intensity"},
		{ACT_RUNTIME_PROP_WEATHER_LIGHTNING_DISTANCE, "WEATHER_LIGHTNING_DISTANCE", 0, "Distance", "Lightning distance"},
		{ACT_RUNTIME_PROP_WEATHER_LIGHTNING_WIDTH, "WEATHER_LIGHTNING_WIDTH", 0, "Width", "Lightning bolt width"},
		{0, NULL, 0, NULL, NULL}
	};
	static const EnumPropertyItem earthquake_effect_items[] = {
		{ACT_RUNTIME_PROP_WEATHER_EARTHQUAKE, "WEATHER_EARTHQUAKE", 0, "Earthquake Enabled", "Enable or disable the earthquake"},
		{ACT_RUNTIME_PROP_WEATHER_EARTHQUAKE_LEVEL, "WEATHER_EARTHQUAKE_LEVEL", 0, "Level", "Earthquake level, 0 (off) to 5"},
		{ACT_RUNTIME_PROP_WEATHER_EARTHQUAKE_SCALE, "WEATHER_EARTHQUAKE_SCALE", 0, "Scale", "Earthquake force multiplier"},
		{ACT_RUNTIME_PROP_WEATHER_EARTHQUAKE_CAMERA, "WEATHER_EARTHQUAKE_CAMERA", 0, "Camera Shake Scale", "Active camera shake"},
		{0, NULL, 0, NULL, NULL}
	};
	static const EnumPropertyItem cloud_effect_items[] = {
		{ACT_RUNTIME_PROP_WEATHER_CLOUDS, "WEATHER_CLOUDS", 0, "Clouds Enabled", "Enable or disable clouds"},
		{ACT_RUNTIME_PROP_WEATHER_CLOUD_COVERAGE, "WEATHER_CLOUD_COVERAGE", 0, "Coverage", "Amount of sky covered by clouds"},
		{ACT_RUNTIME_PROP_WEATHER_CLOUD_SCALE, "WEATHER_CLOUD_SCALE", 0, "Scale", "Cloud noise scale"},
		{ACT_RUNTIME_PROP_WEATHER_CLOUD_SPEED, "WEATHER_CLOUD_SPEED", 0, "Speed", "Cloud drift speed"},
		{ACT_RUNTIME_PROP_WEATHER_CLOUD_COLOR_R, "WEATHER_CLOUD_COLOR_R", 0, "Color Red", "Cloud color, red channel"},
		{ACT_RUNTIME_PROP_WEATHER_CLOUD_COLOR_G, "WEATHER_CLOUD_COLOR_G", 0, "Color Green", "Cloud color, green channel"},
		{ACT_RUNTIME_PROP_WEATHER_CLOUD_COLOR_B, "WEATHER_CLOUD_COLOR_B", 0, "Color Blue", "Cloud color, blue channel"},
		{ACT_RUNTIME_PROP_WEATHER_USE_SKY_LAYERS, "WEATHER_USE_SKY_LAYERS", 0, "Sky Layers Enabled", "Enable or disable the Sky Layers"},
		{0, NULL, 0, NULL, NULL}
	};
	static const EnumPropertyItem vfog_effect_items[] = {
		{ACT_RUNTIME_PROP_WEATHER_VFOG, "WEATHER_VFOG", 0, "Volumetric Fog Enabled", "Enable or disable volumetric fog"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_DENSITY, "WEATHER_VFOG_DENSITY", 0, "Density", "Fog density"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_BASE, "WEATHER_VFOG_BASE", 0, "Base Height", "Height where the fog is densest"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_FALLOFF, "WEATHER_VFOG_FALLOFF", 0, "Height Falloff", "How fast the fog thins with height"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_DISTANCE, "WEATHER_VFOG_DISTANCE", 0, "Distance", "Fog distance"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_EDGE, "WEATHER_VFOG_EDGE", 0, "Edge Softness", "Fog edge softness"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_ANISOTROPY, "WEATHER_VFOG_ANISOTROPY", 0, "Anisotropy", "Forward scattering of light in the fog"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_COLOR_R, "WEATHER_VFOG_COLOR_R", 0, "Color Red", "Fog color, red channel"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_COLOR_G, "WEATHER_VFOG_COLOR_G", 0, "Color Green", "Fog color, green channel"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_COLOR_B, "WEATHER_VFOG_COLOR_B", 0, "Color Blue", "Fog color, blue channel"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_AMBIENT, "WEATHER_VFOG_AMBIENT", 0, "Ambient", "Ambient light in the fog"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_NOISE_SCALE, "WEATHER_VFOG_NOISE_SCALE", 0, "Noise Scale", "Fog noise scale"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_NOISE_AMOUNT, "WEATHER_VFOG_NOISE_AMOUNT", 0, "Noise Amount", "Fog noise amount"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_SPEED, "WEATHER_VFOG_SPEED", 0, "Speed", "Fog drift speed"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_USE_WIND, "WEATHER_VFOG_USE_WIND", 0, "Wind Enabled", "Enable or disable the fog wind direction"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_WIND_DIRECTION, "WEATHER_VFOG_WIND_DIRECTION", 0, "Wind Direction", "Fog wind direction"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_USE_TIME_OF_DAY, "WEATHER_VFOG_USE_TIME_OF_DAY", 0, "Time of Day Enabled", "Enable or disable the fog following the time of day"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_MORNING_BOOST, "WEATHER_VFOG_MORNING_BOOST", 0, "Morning Boost", "Extra fog in the morning"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_SUN_INTENSITY, "WEATHER_VFOG_SUN_INTENSITY", 0, "Sun Intensity", "Sun light in the fog"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_USE_SUN_SHAFTS, "WEATHER_VFOG_USE_SUN_SHAFTS", 0, "Sun Shafts Enabled", "Enable or disable sun shafts in the fog"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_USE_LAMPS, "WEATHER_VFOG_USE_LAMPS", 0, "Lamps Enabled", "Enable or disable lamps lighting the fog"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_LIGHT_INTENSITY, "WEATHER_VFOG_LIGHT_INTENSITY", 0, "Lamp Intensity", "Lamp light in the fog"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_USE_SHAFTS, "WEATHER_VFOG_USE_SHAFTS", 0, "Lamp Shafts Enabled", "Enable or disable lamp shafts in the fog"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_SHAFT_INTENSITY, "WEATHER_VFOG_SHAFT_INTENSITY", 0, "Shaft Intensity", "Light shaft intensity"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_VOLUMES_ONLY, "WEATHER_VFOG_VOLUMES_ONLY", 0, "Volumes Only", "Enable or disable fog only inside Fog Volumes"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_USE_LAYER, "WEATHER_VFOG_USE_LAYER", 0, "Fog Layer Enabled", "Enable or disable the fog layer"},
		{ACT_RUNTIME_PROP_WEATHER_VFOG_USE_REACH_CLOUDS, "WEATHER_VFOG_USE_REACH_CLOUDS", 0, "Reach Clouds Enabled", "Enable or disable the fog reaching the clouds"},
		{0, NULL, 0, NULL, NULL}
	};
	static const EnumPropertyItem vcloud_effect_items[] = {
		{ACT_RUNTIME_PROP_WEATHER_USE_VOLUMETRIC_CLOUDS, "WEATHER_USE_VOLUMETRIC_CLOUDS", 0, "Volumetric Clouds Enabled", "Enable or disable volumetric clouds"},
		{ACT_RUNTIME_PROP_WEATHER_VCLOUD_COVERAGE, "WEATHER_VCLOUD_COVERAGE", 0, "Coverage", "Amount of sky covered by volumetric clouds"},
		{ACT_RUNTIME_PROP_WEATHER_VCLOUD_SCALE, "WEATHER_VCLOUD_SCALE", 0, "Scale", "Volumetric cloud scale"},
		{ACT_RUNTIME_PROP_WEATHER_VCLOUD_SPEED, "WEATHER_VCLOUD_SPEED", 0, "Speed", "Volumetric cloud drift speed"},
		{ACT_RUNTIME_PROP_WEATHER_VCLOUD_ALTITUDE, "WEATHER_VCLOUD_ALTITUDE", 0, "Altitude", "Volumetric cloud altitude"},
		{ACT_RUNTIME_PROP_WEATHER_VCLOUD_THICKNESS, "WEATHER_VCLOUD_THICKNESS", 0, "Thickness", "Volumetric cloud layer thickness"},
		{ACT_RUNTIME_PROP_WEATHER_VCLOUD_DENSITY, "WEATHER_VCLOUD_DENSITY", 0, "Density", "Volumetric cloud density"},
		{ACT_RUNTIME_PROP_WEATHER_VCLOUD_DETAIL_SCALE, "WEATHER_VCLOUD_DETAIL_SCALE", 0, "Detail Scale", "Volumetric cloud detail scale"},
		{ACT_RUNTIME_PROP_WEATHER_VCLOUD_SILVER_INTENSITY, "WEATHER_VCLOUD_SILVER_INTENSITY", 0, "Silver Lining", "Silver lining intensity"},
		{ACT_RUNTIME_PROP_WEATHER_VCLOUD_SHADOW_ENABLE, "WEATHER_VCLOUD_SHADOW_ENABLE", 0, "Shadows Enabled", "Enable or disable volumetric cloud shadows"},
		{ACT_RUNTIME_PROP_WEATHER_VCLOUD_SHADOW_STRENGTH, "WEATHER_VCLOUD_SHADOW_STRENGTH", 0, "Shadow Strength", "Volumetric cloud shadow strength"},
		{0, NULL, 0, NULL, NULL}
	};
	static const EnumPropertyItem lens_flare_effect_items[] = {
		{ACT_RUNTIME_PROP_WEATHER_LENS_FLARE, "WEATHER_LENS_FLARE", 0, "Lens Flare Enabled", "Enable or disable lens flare"},
		{ACT_RUNTIME_PROP_WEATHER_FLARE_SCALE, "WEATHER_FLARE_SCALE", 0, "Scale", "Lens flare scale"},
		{ACT_RUNTIME_PROP_WEATHER_FLARE_INTENSITY, "WEATHER_FLARE_INTENSITY", 0, "Intensity", "Lens flare intensity"},
		{0, NULL, 0, NULL, NULL}
	};
	static const EnumPropertyItem mist_effect_items[] = {
		{ACT_RUNTIME_PROP_WEATHER_MIST, "WEATHER_MIST", 0, "Fog / Mist Enabled", "Enable or disable world fog"},
		{ACT_RUNTIME_PROP_WEATHER_MIST_INTENSITY, "WEATHER_MIST_INTENSITY", 0, "Intensity", "Fog intensity"},
		{ACT_RUNTIME_PROP_WEATHER_MIST_START, "WEATHER_MIST_START", 0, "Start", "Fog start distance"},
		{ACT_RUNTIME_PROP_WEATHER_MIST_DEPTH, "WEATHER_MIST_DEPTH", 0, "Depth", "Fog depth distance"},
		{ACT_RUNTIME_PROP_WEATHER_MIST_HEIGHT, "WEATHER_MIST_HEIGHT", 0, "Height", "Fog height"},
		{ACT_RUNTIME_PROP_WEATHER_MIST_DENSITY, "WEATHER_MIST_DENSITY", 0, "Density", "Fog density"},
		{0, NULL, 0, NULL, NULL}
	};

	static const EnumPropertyItem prop_type_items[] = {
		{ACT_PROP_ASSIGN, "ASSIGN", 0, "Assign", ""},
		{ACT_PROP_ADD, "ADD", 0, "Add", ""},
		{ACT_PROP_COPY, "COPY", 0, "Copy", ""},
		{ACT_PROP_TOGGLE, "TOGGLE", 0, "Toggle", "For bool/int/float/timer properties only"},
		{ACT_PROP_LEVEL, "LEVEL", 0, "Level", "For bool/int/float/timer properties only"},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "PropertyActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Property Actuator", "Actuator to handle properties");
	RNA_def_struct_sdna_from(srna, "bPropertyActuator", "data");

	prop = RNA_def_property(srna, "actuator_mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "pad");
	RNA_def_property_enum_items(prop, actuator_mode_items);
	RNA_def_property_ui_text(prop, "Property Source", "Select which property system this actuator controls");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "weather_category", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "runtime_enabled");
	RNA_def_property_enum_funcs(prop, "rna_PropertyActuator_weather_category_get",
	                            "rna_PropertyActuator_weather_category_set", NULL);
	RNA_def_property_enum_items(prop, weather_category_items);
	RNA_def_property_ui_text(prop, "Weather Effect", "Select the weather effect to control");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "weather_effect", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "runtime_property");
	RNA_def_property_enum_funcs(prop, "rna_PropertyActuator_weather_effect_get",
	                            "rna_PropertyActuator_weather_effect_set", NULL);
	RNA_def_property_enum_items(prop, weather_effect_items);
	RNA_def_property_ui_text(prop, "Weather Effect", "Weather effect to write");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "cloud_effect", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "runtime_property");
	RNA_def_property_enum_funcs(prop, "rna_PropertyActuator_weather_effect_get",
	                            "rna_PropertyActuator_weather_effect_set", NULL);
	RNA_def_property_enum_items(prop, cloud_effect_items);
	RNA_def_property_ui_text(prop, "Cloud Property", "Cloud setting to write");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "lens_flare_effect", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "runtime_property");
	RNA_def_property_enum_funcs(prop, "rna_PropertyActuator_weather_effect_get",
	                            "rna_PropertyActuator_weather_effect_set", NULL);
	RNA_def_property_enum_items(prop, lens_flare_effect_items);
	RNA_def_property_ui_text(prop, "Lens Flare Property", "Lens flare setting to write");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "mist_effect", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "runtime_property");
	RNA_def_property_enum_funcs(prop, "rna_PropertyActuator_weather_effect_get",
	                            "rna_PropertyActuator_weather_effect_set", NULL);
	RNA_def_property_enum_items(prop, mist_effect_items);
	RNA_def_property_ui_text(prop, "Fog / Mist Property", "Fog or mist setting to write");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "splash_effect", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "runtime_property");
	RNA_def_property_enum_funcs(prop, "rna_PropertyActuator_weather_effect_get",
	                            "rna_PropertyActuator_weather_effect_set", NULL);
	RNA_def_property_enum_items(prop, splash_effect_items);
	RNA_def_property_ui_text(prop, "Splash Property", "Weather setting to write");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "aura_effect", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "runtime_property");
	RNA_def_property_enum_funcs(prop, "rna_PropertyActuator_weather_effect_get",
	                            "rna_PropertyActuator_weather_effect_set", NULL);
	RNA_def_property_enum_items(prop, aura_effect_items);
	RNA_def_property_ui_text(prop, "Aura Property", "Weather setting to write");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "lightning_effect", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "runtime_property");
	RNA_def_property_enum_funcs(prop, "rna_PropertyActuator_weather_effect_get",
	                            "rna_PropertyActuator_weather_effect_set", NULL);
	RNA_def_property_enum_items(prop, lightning_effect_items);
	RNA_def_property_ui_text(prop, "Lightning Property", "Weather setting to write");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "earthquake_effect", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "runtime_property");
	RNA_def_property_enum_funcs(prop, "rna_PropertyActuator_weather_effect_get",
	                            "rna_PropertyActuator_weather_effect_set", NULL);
	RNA_def_property_enum_items(prop, earthquake_effect_items);
	RNA_def_property_ui_text(prop, "Earthquake Property", "Weather setting to write");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "vfog_effect", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "runtime_property");
	RNA_def_property_enum_funcs(prop, "rna_PropertyActuator_weather_effect_get",
	                            "rna_PropertyActuator_weather_effect_set", NULL);
	RNA_def_property_enum_items(prop, vfog_effect_items);
	RNA_def_property_ui_text(prop, "Volumetric Fog Property", "Volumetric fog setting to write");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "vcloud_effect", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "runtime_property");
	RNA_def_property_enum_funcs(prop, "rna_PropertyActuator_weather_effect_get",
	                            "rna_PropertyActuator_weather_effect_set", NULL);
	RNA_def_property_enum_items(prop, vcloud_effect_items);
	RNA_def_property_ui_text(prop, "Volumetric Clouds Property", "Volumetric cloud setting to write");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_runtime_property", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "runtime_enabled", 1);
	RNA_def_property_ui_text(prop, "Use Runtime API", "Write an exposed runtime property instead of a Game Property");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "runtime_property", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "runtime_property");
	RNA_def_property_enum_items(prop, runtime_property_items);
	RNA_def_property_ui_text(prop, "Runtime Property", "Runtime property to write");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "runtime_value", PROP_FLOAT, PROP_XYZ);
	RNA_def_property_float_sdna(prop, NULL, "runtime_value");
	RNA_def_property_array(prop, 3);
	RNA_def_property_ui_text(prop, "Value", "Typed value written to the runtime property");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "runtime_bool_value", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "runtime_bool_value", 1);
	RNA_def_property_ui_text(prop, "Value", "Boolean value written to the runtime property");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "type");
	RNA_def_property_enum_items(prop, prop_type_items);
	RNA_def_property_ui_text(prop, "Mode", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_world_property", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "use_world_property", 1);
	RNA_def_property_ui_text(prop, "World Property", "Read/write a Game Property on the current World instead of this Object");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "property", PROP_STRING, PROP_NONE);
	RNA_def_property_string_sdna(prop, NULL, "name");
	RNA_def_property_ui_text(prop, "Property", "The name of the property");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "value", PROP_STRING, PROP_NONE);
	RNA_def_property_ui_text(prop, "Value", "The name of the property or the value to use (use \"\" around strings)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* Copy Mode */
	prop = RNA_def_property(srna, "object", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "Object");
	RNA_def_property_pointer_sdna(prop, NULL, "ob");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Object", "Copy from this Object");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/*XXX add even magic'er property lookup (need to look for the property list of the target object) */
	prop = RNA_def_property(srna, "object_property", PROP_STRING, PROP_NONE);
	RNA_def_property_string_sdna(prop, NULL, "value");
	RNA_def_property_ui_text(prop, "Property Name", "Copy this property");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
}

static void rna_def_constraint_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem prop_type_items[] = {
		{ACT_CONST_TYPE_LOC, "LOC", 0, "Location Constraint", ""},
		{ACT_CONST_TYPE_DIST, "DIST", 0, "Distance Constraint", ""},
		{ACT_CONST_TYPE_ORI, "ORI", 0, "Orientation Constraint", ""},
		{ACT_CONST_TYPE_FH, "FH", 0, "Force Field Constraint", ""},
		{0, NULL, 0, NULL, NULL}
	};

	static const EnumPropertyItem prop_limit_items[] = {
		{ACT_CONST_NONE, "NONE", 0, "None", ""},
		{ACT_CONST_LOCX, "LOCX", 0, "Loc X", ""},
		{ACT_CONST_LOCY, "LOCY", 0, "Loc Y", ""},
		{ACT_CONST_LOCZ, "LOCZ", 0, "Loc Z", ""},
		{0, NULL, 0, NULL, NULL}
	};

	static const EnumPropertyItem prop_direction_items[] = {
		{ACT_CONST_NONE, "NONE", 0, "None", ""},
		{ACT_CONST_DIRPX, "DIRPX", 0, "X axis", ""},
		{ACT_CONST_DIRPY, "DIRPY", 0, "Y axis", ""},
		{ACT_CONST_DIRPZ, "DIRPZ", 0, "Z axis", ""},
		{ACT_CONST_DIRNX, "DIRNX", 0, "-X axis", ""},
		{ACT_CONST_DIRNY, "DIRNY", 0, "-Y axis", ""},
		{ACT_CONST_DIRNZ, "DIRNZ", 0, "-Z axis", ""},
		{0, NULL, 0, NULL, NULL}
	};

	static const EnumPropertyItem prop_direction_pos_items[] = {
		{ACT_CONST_NONE, "NONE", 0, "None", ""},
		{ACT_CONST_DIRPX, "DIRPX", 0, "X axis", ""},
		{ACT_CONST_DIRPY, "DIRPY", 0, "Y axis", ""},
		{ACT_CONST_DIRPZ, "DIRPZ", 0, "Z axis", ""},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "ConstraintActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Constraint Actuator", "Actuator to handle Constraints");
	RNA_def_struct_sdna_from(srna, "bConstraintActuator", "data");

	prop = RNA_def_property(srna, "mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "type");
	RNA_def_property_enum_items(prop, prop_type_items);
	RNA_def_property_enum_funcs(prop, NULL, "rna_ConstraintActuator_type_set", NULL);
	RNA_def_property_ui_text(prop, "Constraints Mode", "The type of the constraint");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "limit", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "flag");
	RNA_def_property_enum_items(prop, prop_limit_items);
	RNA_def_property_ui_text(prop, "Limit", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "direction", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "mode");
	RNA_def_property_enum_items(prop, prop_direction_items);
	RNA_def_property_ui_text(prop, "Direction", "Direction of the ray");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "direction_axis", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "mode");
	RNA_def_property_enum_items(prop, prop_direction_items);
	RNA_def_property_ui_text(prop, "Direction", "Select the axis to be aligned along the reference direction");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* ACT_CONST_TYPE_LOC */
	prop = RNA_def_property(srna, "limit_min", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_funcs(prop, "rna_ConstraintActuator_limitmin_get",
	                             "rna_ConstraintActuator_limitmin_set", NULL);
	RNA_def_property_ui_range(prop, -2000.f, 2000.f, 1, 2);
	RNA_def_property_ui_text(prop, "Min", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "limit_max", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_funcs(prop, "rna_ConstraintActuator_limitmax_get",
	                             "rna_ConstraintActuator_limitmax_set", NULL);
	RNA_def_property_ui_range(prop, -2000.f, 2000.f, 1, 2);
	RNA_def_property_ui_text(prop, "Max", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "damping", PROP_INT, PROP_NONE);
	RNA_def_property_int_sdna(prop, NULL, "damp");
	RNA_def_property_ui_range(prop, 0, 100, 1, 1);
	RNA_def_property_ui_text(prop, "Damping", "Damping factor: time constant (in frame) of low pass filter");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* ACT_CONST_TYPE_DIST */
	prop = RNA_def_property(srna, "range", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_funcs(prop, "rna_ConstraintActuator_range_get", "rna_ConstraintActuator_range_set", NULL);
	RNA_def_property_ui_range(prop, 0.f, 2000.f, 1, 2);
	RNA_def_property_ui_text(prop, "Range", "Maximum length of ray");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "distance", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_funcs(prop, "rna_ConstraintActuator_distance_get",
	                             "rna_ConstraintActuator_distance_set", NULL);
	RNA_def_property_ui_range(prop, -2000.f, 2000.f, 1, 2);
	RNA_def_property_ui_text(prop, "Distance", "Keep this distance to target");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/*XXX to use a pointer or add a material lookup */
	prop = RNA_def_property(srna, "material", PROP_STRING, PROP_NONE);
	RNA_def_property_string_sdna(prop, NULL, "matprop");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Material", "Ray detects only Objects with this material");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/*XXX add magic property lookup */
	prop = RNA_def_property(srna, "property", PROP_STRING, PROP_NONE);
	RNA_def_property_string_sdna(prop, NULL, "matprop");
	RNA_def_property_ui_text(prop, "Property", "Ray detects only Objects with this property");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "time", PROP_INT, PROP_NONE);
	RNA_def_property_ui_range(prop, 0, 1000, 1, 2);
	RNA_def_property_ui_text(prop, "Time", "Maximum activation time in frame, 0 for unlimited");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "damping_rotation", PROP_INT, PROP_NONE);
	RNA_def_property_int_sdna(prop, NULL, "rotdamp");
	RNA_def_property_ui_range(prop, 0, 100, 1, 1);
	RNA_def_property_ui_text(prop, "RotDamp", "Use a different damping for orientation");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* ACT_CONST_TYPE_ORI */
	prop = RNA_def_property(srna, "direction_axis_pos", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "mode");
	RNA_def_property_enum_items(prop, prop_direction_pos_items);
	RNA_def_property_ui_text(prop, "Direction", "Select the axis to be aligned along the reference direction");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "rotation_max", PROP_FLOAT, PROP_XYZ);
	RNA_def_property_float_sdna(prop, NULL, "maxrot");
	RNA_def_property_array(prop, 3);
	RNA_def_property_ui_range(prop, -2000.0, 2000.0, 10, 2);
	RNA_def_property_ui_text(prop, "Reference Direction", "Reference Direction");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "angle_min", PROP_FLOAT, PROP_ANGLE);
	RNA_def_property_float_sdna(prop, NULL, "minloc[0]");
	RNA_def_property_range(prop, 0.0f, DEG2RADF(180.0f));
	RNA_def_property_ui_text(prop, "Min Angle",
	                         "Minimum angle to maintain with target direction "
	                         "(no correction is done if angle with target direction is between min and max)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "angle_max", PROP_FLOAT, PROP_ANGLE);
	RNA_def_property_float_sdna(prop, NULL, "maxloc[0]");
	RNA_def_property_range(prop, 0.0f, DEG2RADF(180.0f));
	RNA_def_property_ui_text(prop, "Max Angle",
	                         "Maximum angle allowed with target direction "
	                         "(no correction is done if angle with target direction is between min and max)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* ACT_CONST_TYPE_FH */
	prop = RNA_def_property(srna, "fh_height", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_funcs(prop, "rna_ConstraintActuator_fhheight_get",
	                             "rna_ConstraintActuator_fhheight_set", NULL);
	RNA_def_property_ui_range(prop, 0.01, 2000.0, 10, 2);
	RNA_def_property_ui_text(prop, "Distance", "Height of the force field area");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "fh_force", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_funcs(prop, "rna_ConstraintActuator_spring_get", "rna_ConstraintActuator_spring_set", NULL);
	RNA_def_property_ui_range(prop, 0.0, 1.0, 10, 2);
	RNA_def_property_ui_text(prop, "Force", "Spring force within the force field area");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "fh_damping", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "maxrot[0]");
	RNA_def_property_ui_range(prop, 0.0, 1.0, 10, 2);
	RNA_def_property_ui_text(prop, "Damping", "Damping factor of the force field spring");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* booleans */
	prop = RNA_def_property(srna, "use_force_distance", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_CONST_DISTANCE);
	RNA_def_property_ui_text(prop, "Force Distance", "Force distance of object to point of impact of ray");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_local", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_CONST_LOCAL);
	RNA_def_property_ui_text(prop, "L", "Set ray along object's axis or global axis");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_normal", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_CONST_NORMAL);
	RNA_def_property_ui_text(prop, "N",
	                         "Set object axis along (local axis) or parallel (global axis) to the normal at "
	                         "hit position");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_persistent", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_CONST_PERMANENT);
	RNA_def_property_ui_text(prop, "PER", "Persistent actuator: stays active even if ray does not reach target");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/*XXX to use an enum instead of a flag if possible */
	prop = RNA_def_property(srna, "use_material_detect", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_CONST_MATERIAL);
	RNA_def_property_ui_text(prop, "M/P", "Detect material instead of property");
	RNA_def_property_boolean_funcs(prop, NULL, "rna_Actuator_constraint_detect_material_set");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_fh_paralel_axis", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_CONST_DOROTFH);
	RNA_def_property_ui_text(prop, "Rot Fh", "Keep object axis parallel to normal");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_fh_normal", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_CONST_NORMAL);
	RNA_def_property_ui_text(prop, "N", "Add a horizontal spring force on slopes");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
}

static void rna_def_edit_object_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem prop_dyn_items[] = {
		{ACT_EDOB_RESTORE_DYN, "RESTOREDYN", 0, "Restore Dynamics", ""},
		{ACT_EDOB_SUSPEND_DYN, "SUSPENDDYN", 0, "Suspend Dynamics", ""},
		{ACT_EDOB_ENABLE_RB, "ENABLERIGIDBODY", 0, "Enable Rigid Body", ""},
		{ACT_EDOB_DISABLE_RB, "DISABLERIGIDBODY", 0, "Disable Rigid Body", ""},
		{ACT_EDOB_SET_MASS, "SETMASS", 0, "Set Mass", ""},
		{ACT_EDOB_RESTORE_PHY, "RESTOREPHY", 0, "Restore Physics", ""},
		{ACT_EDOB_SUSPEND_PHY, "SUSPENDPHY", 0, "Suspend Physics", ""},
		{0, NULL, 0, NULL, NULL}
	};

	static const EnumPropertyItem prop_type_items[] = {
		{ACT_EDOB_ADD_OBJECT, "ADDOBJECT", 0, "Add Object", ""},
		{ACT_EDOB_END_OBJECT, "ENDOBJECT", 0, "End Object", ""},
		{ACT_EDOB_REPLACE_MESH, "REPLACEMESH", 0, "Replace Mesh", ""},
		{ACT_EDOB_TRACK_TO, "TRACKTO", 0, "Track to", ""},
		{ACT_EDOB_DYNAMICS, "DYNAMICS", 0, "Dynamics", ""},
		{ACT_EDOB_CHANGE_COLOR, "CHANGECOLOR", 0, "Change Color", ""},
		{ACT_EDOB_LIGHTNING_STRIKE, "LIGHTNINGSTRIKE", 0, "Lightning Strike", "A strike of this lightning emitter (Empty with Lightning enabled)"},
		{0, NULL, 0, NULL, NULL}
	};

	static const EnumPropertyItem prop_track_axis_items[] = {
		{ACT_TRACK_TRAXIS_X, "TRACKAXISX", 0, "X axis", ""},
		{ACT_TRACK_TRAXIS_Y, "TRACKAXISY", 0, "Y axis", ""},
		{ACT_TRACK_TRAXIS_Z, "TRACKAXISZ", 0, "Z axis", ""},
		{ACT_TRACK_TRAXIS_NEGX, "TRACKAXISNEGX", 0, "-X axis", ""},
		{ACT_TRACK_TRAXIS_NEGY, "TRACKAXISNEGY", 0, "-Y axis", ""},
		{ACT_TRACK_TRAXIS_NEGZ, "TRACKAXISNEGZ", 0, "-Z axis", ""},
		{0, NULL, 0, NULL, NULL}
	};

	static const EnumPropertyItem prop_up_axis_items[] = {
		{ACT_TRACK_UP_X, "UPAXISX", 0, "X axis", ""},
		{ACT_TRACK_UP_Y, "UPAXISY", 0, "Y axis", ""},
		{ACT_TRACK_UP_Z, "UPAXISZ", 0, "Z axis", ""},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "EditObjectActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Edit Object Actuator", "Actuator used to edit objects");
	RNA_def_struct_sdna_from(srna, "bEditObjectActuator", "data");

	prop = RNA_def_property(srna, "mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "type");
	RNA_def_property_enum_items(prop, prop_type_items);
	RNA_def_property_ui_text(prop, "Edit Object", "The mode of the actuator");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "dynamic_operation", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "dyn_operation");
	RNA_def_property_enum_items(prop, prop_dyn_items);
	RNA_def_property_ui_text(prop, "Dynamic Operation", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "up_axis", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "upflag");
	RNA_def_property_enum_items(prop, prop_up_axis_items);
	RNA_def_property_ui_text(prop, "Up Axis", "The axis that points upward");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "track_axis", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "trackflag");
	RNA_def_property_enum_items(prop, prop_track_axis_items);
	RNA_def_property_ui_text(prop, "Track Axis", "The axis that points to the target object");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "object", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "Object");
	RNA_def_property_pointer_sdna(prop, NULL, "ob");
	/* PROP_ID_REFCOUNT is required here: an AddObject target linked purely
	 * through the Outliner's External Files entry has no scene/other user,
	 * so without a refcounted pointer id->us stays 0 and write_libraries()
	 * (writefile.c) silently drops the linked object (and its library) from
	 * any saved copy of the file -- breaking the Standalone/"Start Game In
	 * Player" test even though the same in-memory pointer still works when
	 * testing with "P" inside the already-loaded editor session. */
	RNA_def_property_flag(prop, PROP_EDITABLE | PROP_ID_REFCOUNT);
	RNA_def_property_ui_text(prop, "Object", "Add this Object and all its children (can't be on a visible layer)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_object_from_property", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_EDOB_ADD_FROM_PROP);
	RNA_def_property_ui_text(prop, "From Property",
	                         "Get the name of the Object to add from a string property instead of the Object field");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_global_object_property", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_EDOB_ADD_PROP_GLOBAL);
	RNA_def_property_ui_text(prop, "World Property",
	                         "Read the property from the World Properties instead of this Object");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "object_property", PROP_STRING, PROP_NONE);
	RNA_def_property_string_sdna(prop, NULL, "name");
	RNA_def_property_ui_text(prop, "Property", "Name of the string property holding the name of the Object to add");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "track_object", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "Object");
	RNA_def_property_pointer_sdna(prop, NULL, "ob");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Object", "Track to this Object");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "mesh", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "Mesh");
	RNA_def_property_pointer_sdna(prop, NULL, "me");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Mesh",
	                         "Replace the existing, when left blank 'Phys' will remake the existing physics mesh");
	/* note: custom set function is ONLY to avoid rna setting a user for this. */
	RNA_def_property_pointer_funcs(prop, NULL, "rna_Actuator_editobject_mesh_set", NULL, NULL);
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "time", PROP_FLOAT, PROP_NONE);
	RNA_def_property_ui_range(prop, 0.0f, FLT_MAX, 1, 2);
	RNA_def_property_ui_text(prop, "Time", "Duration the new Object lives or the track takes");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "mass", PROP_FLOAT, PROP_NONE);
	RNA_def_property_ui_range(prop, 0, 10000, 1, 2);
	RNA_def_property_ui_text(prop, "Mass", "The mass of the object");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* floats 3 Arrays*/
	prop = RNA_def_property(srna, "linear_velocity", PROP_FLOAT, PROP_XYZ);
	RNA_def_property_float_sdna(prop, NULL, "linVelocity");
	RNA_def_property_array(prop, 3);
	RNA_def_property_ui_range(prop, -100.0, 100.0, 10, 2);
	RNA_def_property_ui_text(prop, "Linear Velocity", "Velocity upon creation");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "angular_velocity", PROP_FLOAT, PROP_XYZ);
	RNA_def_property_float_sdna(prop, NULL, "angVelocity");
	RNA_def_property_array(prop, 3);
	RNA_def_property_ui_range(prop, -10000.0, 10000.0, 10, 2);
	RNA_def_property_ui_text(prop, "Angular Velocity", "Angular velocity upon creation");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* booleans */
	prop = RNA_def_property(srna, "use_local_linear_velocity", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "localflag", ACT_EDOB_LOCAL_LINV);
	RNA_def_property_ui_text(prop, "L", "Apply the transformation locally");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_local_angular_velocity", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "localflag", ACT_EDOB_LOCAL_ANGV);
	RNA_def_property_ui_text(prop, "L", "Apply the rotation locally");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_replace_display_mesh", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_negative_sdna(prop, NULL, "flag", ACT_EDOB_REPLACE_MESH_NOGFX);
	RNA_def_property_ui_text(prop, "Gfx", "Replace the display mesh");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_lightning_flash_only", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_EDOB_LIGHTNING_FLASH_ONLY);
	RNA_def_property_ui_text(prop, "Flash Only", "A flash in the cloud, without a visible bolt");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_replace_physics_mesh", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_EDOB_REPLACE_MESH_PHYS);
	RNA_def_property_ui_text(prop, "Phys",
	                         "Replace the physics mesh (triangle bounds only - compound shapes not supported)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_3d_tracking", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_TRACK_3D);
	RNA_def_property_ui_text(prop, "3D", "Enable 3D tracking");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_lerp_col", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_ui_text(prop, "Use lerp",
							 "Using lerp on the color, this will make it turn to the target color slowly with positive pulses");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "lerp_col", PROP_FLOAT, PROP_NONE);
	RNA_def_property_ui_range(prop, 0.1f, 1.0f, 0.2f, 2);
	RNA_def_property_ui_text(prop, "Lerp", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "change_col", PROP_FLOAT, PROP_COLOR);
	RNA_def_property_ui_text(prop, "Color", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
}

static void rna_def_scene_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	/* Same order as the effect table of KX_SceneTransition. */
	static const EnumPropertyItem prop_transition_items[] = {
		{0, "NONE", 0, "None", "Replace the scene at once"},
		{1, "FADE", 0, "Fade", ""},
		{2, "CROSSFADE", 0, "Crossfade", ""},
		{3, "WIPE", 0, "Wipe", ""},
		{4, "SLIDE", 0, "Slide", ""},
		{5, "CIRCLE", 0, "Circle", ""},
		{6, "BLINDS", 0, "Blinds", ""},
		{7, "PIXELIZE", 0, "Pixelize", ""},
		{8, "DISSOLVE", 0, "Dissolve", ""},
		{9, "SWIRL", 0, "Swirl", ""},
		{10, "CLOCK", 0, "Clock", ""},
		{11, "ZOOM", 0, "Zoom", ""},
		{12, "GLITCH", 0, "Glitch", ""},
		{ACT_SCENE_TRANSITION_CUSTOM, "CUSTOM", 0, "Custom", "Effect written in GLSL in a text of this file"},
		{0, NULL, 0, NULL, NULL}
	};

	static const EnumPropertyItem prop_type_items[] = {
		{ACT_SCENE_RESTART, "RESTART", 0, "Restart", ""},
		{ACT_SCENE_SET, "SET", 0, "Set Scene", ""},
		{ACT_SCENE_CAMERA, "CAMERA", 0, "Set Camera", ""},
		{ACT_SCENE_ADD_FRONT, "ADDFRONT", 0, "Add Overlay Scene", ""},
		{ACT_SCENE_ADD_BACK, "ADDBACK", 0, "Add Background Scene", ""},
		{ACT_SCENE_REMOVE, "REMOVE", 0, "Remove Scene", ""},
		{ACT_SCENE_SUSPEND, "SUSPEND", 0, "Suspend Scene", ""},
		{ACT_SCENE_RESUME, "RESUME", 0, "Resume Scene", ""},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "SceneActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Scene Actuator", "");
	RNA_def_struct_sdna_from(srna, "bSceneActuator", "data");

	prop = RNA_def_property(srna, "mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "type");
	RNA_def_property_enum_items(prop, prop_type_items);
	RNA_def_property_ui_text(prop, "Mode", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "camera", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "Object");
	RNA_def_property_pointer_funcs(prop, NULL, NULL, NULL, "rna_Camera_object_poll");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Camera Object", "Set this Camera (leave empty to refer to self object)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "scene", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "Scene");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Scene", "Scene to be added/removed/paused/resumed");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_preload", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_SCENE_PRELOAD);
	RNA_def_property_ui_text(prop, "Preload",
	                         "Convert the scene ahead when the scene owning this actuator starts, so adding it later "
	                         "does not stall the game (uses memory until then)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_keep", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_SCENE_KEEP);
	RNA_def_property_ui_text(prop, "Keep",
	                         "Hide and pause the scene instead of destroying it: adding it again brings it back at once, "
	                         "in the state it was left (uses memory while hidden)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "transition", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "transition");
	RNA_def_property_enum_items(prop, prop_transition_items);
	RNA_def_property_enum_funcs(prop, NULL, "rna_SceneActuator_transition_set", NULL);
	RNA_def_property_ui_text(prop, "Transition", "Screen effect between the current scene and the new one");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "transition_text", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "transition_text");
	RNA_def_property_struct_type(prop, "Text");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Shader", "Text with the GLSL function vec4 transition(vec2 uv)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "transition_duration", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "transition_duration");
	RNA_def_property_range(prop, 0.0f, 60.0f);
	RNA_def_property_ui_range(prop, 0.1f, 10.0f, 10, 2);
	RNA_def_property_ui_text(prop, "Duration", "Duration of the transition in seconds, 0 replaces at once");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "transition_color", PROP_FLOAT, PROP_COLOR);
	RNA_def_property_float_sdna(prop, NULL, "transition_color");
	RNA_def_property_array(prop, 3);
	RNA_def_property_range(prop, 0.0f, 1.0f);
	RNA_def_property_ui_text(prop, "Color", "Color of the Fade transition, also given to Custom ones");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
}

static void rna_def_random_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem prop_distribution_items[] = {
		{ACT_RANDOM_BOOL_CONST, "BOOL_CONSTANT", 0, "Bool Constant", ""},
		{ACT_RANDOM_BOOL_UNIFORM, "BOOL_UNIFORM", 0, "Bool Uniform", ""},
		{ACT_RANDOM_BOOL_BERNOUILLI, "BOOL_BERNOUILLI", 0, "Bool Bernoulli", ""},
		{ACT_RANDOM_INT_CONST, "INT_CONSTANT", 0, "Int Constant", ""},
		{ACT_RANDOM_INT_UNIFORM, "INT_UNIFORM", 0, "Int Uniform", ""},
		{ACT_RANDOM_INT_POISSON, "INT_POISSON", 0, "Int Poisson", ""},
		{ACT_RANDOM_FLOAT_CONST, "FLOAT_CONSTANT", 0, "Float Constant", ""},
		{ACT_RANDOM_FLOAT_UNIFORM, "FLOAT_UNIFORM", 0, "Float Uniform", ""},
		{ACT_RANDOM_FLOAT_NORMAL, "FLOAT_NORMAL", 0, "Float Normal", ""},
		{ACT_RANDOM_FLOAT_NEGATIVE_EXPONENTIAL, "FLOAT_NEGATIVE_EXPONENTIAL", 0, "Float Neg. Exp.", ""},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "RandomActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Random Actuator", "");
	RNA_def_struct_sdna_from(srna, "bRandomActuator", "data");

	prop = RNA_def_property(srna, "seed", PROP_INT, PROP_NONE);
	RNA_def_property_ui_range(prop, 0, 1000, 1, 1);
	RNA_def_property_range(prop, 0, MAXFRAME);
	RNA_def_property_ui_text(prop, "Seed",
	                         "Initial seed of the random generator, use Python for more freedom "
	                         "(choose 0 for not random)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "property", PROP_STRING, PROP_NONE);
	RNA_def_property_string_sdna(prop, NULL, "propname");
	RNA_def_property_ui_text(prop, "Property", "Assign the random value to this property");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "distribution", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_items(prop, prop_distribution_items);
	RNA_def_property_ui_text(prop, "Distribution", "Choose the type of distribution");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* arguments for the distribution */
	/* int_arg_1, int_arg_2, float_arg_1, float_arg_2 */

	/* ACT_RANDOM_BOOL_CONST */
	prop = RNA_def_property(srna, "use_always_true", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "int_arg_1", 1);
	RNA_def_property_ui_text(prop, "Always True", "Always false or always true");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* ACT_RANDOM_BOOL_UNIFORM */
	/* label => "Choose between true and false, 50% chance each" */

	/* ACT_RANDOM_BOOL_BERNOUILLI */
	prop = RNA_def_property(srna, "chance", PROP_FLOAT, PROP_PERCENTAGE);
	RNA_def_property_float_sdna(prop, NULL, "float_arg_1");
	RNA_def_property_range(prop, 0.0, 1.0);
	RNA_def_property_ui_text(prop, "Chance", "Pick a number between 0 and 1, success if it's below this value");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* ACT_RANDOM_INT_CONST */
	prop = RNA_def_property(srna, "int_value", PROP_INT, PROP_NONE);
	RNA_def_property_int_sdna(prop, NULL, "int_arg_1");
	RNA_def_property_ui_range(prop, -1000, 1000, 1, 1);
	RNA_def_property_ui_text(prop, "Value", "Always return this number");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* ACT_RANDOM_INT_UNIFORM */
	prop = RNA_def_property(srna, "int_min", PROP_INT, PROP_NONE);
	RNA_def_property_int_sdna(prop, NULL, "int_arg_1");
	RNA_def_property_range(prop, -1000, 1000);
	RNA_def_property_ui_text(prop, "Min", "Choose a number from a range: lower boundary of the range");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "int_max", PROP_INT, PROP_NONE);
	RNA_def_property_int_sdna(prop, NULL, "int_arg_2");
	RNA_def_property_range(prop, -1000, 1000);
	RNA_def_property_ui_text(prop, "Max", "Choose a number from a range: upper boundary of the range");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* ACT_RANDOM_INT_POISSON */
	prop = RNA_def_property(srna, "int_mean", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "float_arg_1");
	RNA_def_property_range(prop, 0.01, 100.0);
	RNA_def_property_ui_text(prop, "Mean", "Expected mean value of the distribution");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* ACT_RANDOM_FLOAT_CONST */
	prop = RNA_def_property(srna, "float_value", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "float_arg_1");
	RNA_def_property_range(prop, 0.0, 1.0);
	RNA_def_property_ui_text(prop, "Value", "Always return this number");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* ACT_RANDOM_FLOAT_UNIFORM */
	prop = RNA_def_property(srna, "float_min", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "float_arg_1");
	RNA_def_property_range(prop, -1000.0, 1000.0);
	RNA_def_property_ui_text(prop, "Min", "Choose a number from a range: lower boundary of the range");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "float_max", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "float_arg_2");
	RNA_def_property_range(prop, -1000.0, 1000.0);
	RNA_def_property_ui_text(prop, "Max", "Choose a number from a range: upper boundary of the range");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* ACT_RANDOM_FLOAT_NORMAL */
	prop = RNA_def_property(srna, "float_mean", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "float_arg_1");
	RNA_def_property_range(prop, -1000.0, 1000.0);
	RNA_def_property_ui_text(prop, "Mean", "A normal distribution: mean of the distribution");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "standard_derivation", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "float_arg_2");
	RNA_def_property_range(prop, -1000.0, 1000.0);
	RNA_def_property_ui_text(prop, "SD", "A normal distribution: standard deviation of the distribution");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* ACT_RANDOM_FLOAT_NEGATIVE_EXPONENTIAL */
	prop = RNA_def_property(srna, "half_life_time", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "float_arg_1");
	RNA_def_property_range(prop, -1000.0, 1000.0);
	RNA_def_property_ui_text(prop, "Half-Life Time", "Negative exponential dropoff");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
}

static void rna_def_message_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem prop_body_type_items[] = {
		{ACT_MESG_MESG, "TEXT", 0, "Text", ""},
		{ACT_MESG_PROP, "PROPERTY", 0, "Property", ""},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "MessageActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Message Actuator", "");
	RNA_def_struct_sdna_from(srna, "bMessageActuator", "data");

	prop = RNA_def_property(srna, "to_property", PROP_STRING, PROP_NONE);
	RNA_def_property_string_sdna(prop, NULL, "toPropName");
	RNA_def_property_ui_text(prop, "To",
	                         "Optional, send message to objects with this name only, or empty to broadcast");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "subject", PROP_STRING, PROP_NONE);
	RNA_def_property_ui_text(prop, "Subject", "Optional, message subject (this is what can be filtered on)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "body_type", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "bodyType");
	RNA_def_property_enum_items(prop, prop_body_type_items);
	RNA_def_property_ui_text(prop, "Body", "Toggle message type: either Text or a PropertyName");

	/* ACT_MESG_MESG */
	prop = RNA_def_property(srna, "body_message", PROP_STRING, PROP_NONE);
	RNA_def_property_string_sdna(prop, NULL, "body");
	RNA_def_property_ui_text(prop, "Body", "Optional, message body Text");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* ACT_MESG_PROP */
	prop = RNA_def_property(srna, "body_property", PROP_STRING, PROP_NONE);
	RNA_def_property_string_sdna(prop, NULL, "body");
	RNA_def_property_ui_text(prop, "Prop Name", "The message body will be set by the Property Value");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
}

static void rna_def_game_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem prop_type_items[] = {
/*		{ACT_GAME_LOAD, "LOAD", 0, "Load Game", ""}, */
/*		{ACT_GAME_START, "START", 0, "Start Loaded Game", ""},	 */
/*		keeping the load/start hacky for compatibility with 2.49 */
/*		ideally we could use ACT_GAME_START again and do a do_version() */

		{ACT_GAME_LOAD, "START", 0, "Start Game From File", ""},
		{ACT_GAME_RESTART, "RESTART", 0, "Restart Game", ""},
		{ACT_GAME_QUIT, "QUIT", 0, "Quit Game", ""},
		{ACT_GAME_SAVECFG, "SAVECFG", 0, "Save bge.logic.globalDict", ""},
		{ACT_GAME_LOADCFG, "LOADCFG", 0, "Load bge.logic.globalDict", ""},
		{ACT_GAME_SCREENSHOT, "SCREENSHOT", 0, "Screenshot", ""},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "GameActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Game Actuator", "");
	RNA_def_struct_sdna_from(srna, "bGameActuator", "data");

	prop = RNA_def_property(srna, "mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "type");
	RNA_def_property_enum_items(prop, prop_type_items);
	RNA_def_property_ui_text(prop, "Game", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* ACT_GAME_LOAD */
	prop = RNA_def_property(srna, "filename", PROP_STRING, PROP_FILEPATH);
	RNA_def_property_ui_text(prop, "File",
	                         "The file to use, depending on the mode (e.g. the blend file to load or a destination "
	                         "for saving a screenshot) - use the \"//\" prefix for a relative path");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "saveloc", PROP_STRING, PROP_NONE);
	RNA_def_property_ui_text(prop, "Save Path",
	                         "The location where the file should be saved (always relative)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "extension_name", PROP_STRING, PROP_NONE);
	RNA_def_property_ui_text(prop, "Ext Name",
	                         "The name of the file extension (Default value is 'save') "
	                         "Example: SavedFile.save");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
	/*XXX to do: an operator that calls file_browse with relative_path on and blender filtering active */
}

static void rna_def_vibration_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static EnumPropertyItem prop_mode_items[] = {
		{ACT_VIBRATION_PLAY, "PLAY", 0, "Play", ""},
		{ACT_VIBRATION_STOP, "STOP", 0, "Stop", ""},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "VibrationActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Vibration Actuator", "Actuator to set vibration of a joystick");
	RNA_def_struct_sdna_from(srna, "bVibrationActuator", "data");

	prop = RNA_def_property(srna, "mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "mode");
	RNA_def_property_enum_items(prop, prop_mode_items);
	RNA_def_property_ui_text(prop, "Vibration Mode", "Joystick vibration mode");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "joy_index", PROP_INT, PROP_NONE);
	RNA_def_property_int_sdna(prop, NULL, "joyindex");
	RNA_def_property_range(prop, 0, 7);
	RNA_def_property_ui_text(prop, "JoyIndex", "Joystick index");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "joy_duration", PROP_INT, PROP_NONE);
	RNA_def_property_int_sdna(prop, NULL, "duration");
	RNA_def_property_range(prop, 0, INT_MAX);
	RNA_def_property_ui_text(prop, "Duration", "Joystick vibration duration");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "joy_strength_left", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "strength");
	RNA_def_property_range(prop, 0.0, 1.0);
	RNA_def_property_ui_text(prop, "Strength Low Freq", "Joystick vibration strength for low frequency motor");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "joy_strength_right", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "strength_right");
	RNA_def_property_range(prop, 0.0, 1.0);
	RNA_def_property_ui_text(prop, "Strength High Freq", "Joystick vibration strength for high frequency motor");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
}

static void rna_def_visibility_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	srna = RNA_def_struct(brna, "VisibilityActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Visibility Actuator", "Actuator to set visibility and occlusion of the object");
	RNA_def_struct_sdna_from(srna, "bVisibilityActuator", "data");

	prop = RNA_def_property(srna, "use_visible", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_negative_sdna(prop, NULL, "flag", ACT_VISIBILITY_INVISIBLE);
	RNA_def_property_ui_text(prop, "Visible",
	                         "Set the objects visible (initialized from the object render restriction toggle in "
	                         "physics button)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_occlusion", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_VISIBILITY_OCCLUSION);
	RNA_def_property_ui_text(prop, "Occlusion",
	                         "Set the object to occlude objects behind it (initialized from the object type in "
	                         "physics button)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "apply_to_children", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_VISIBILITY_RECURSIVE);
	RNA_def_property_ui_text(prop, "Children",
	                         "Set all the children of this object to the same visibility/occlusion recursively");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
}

static void rna_def_wait_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	srna = RNA_def_struct(brna, "WaitActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Wait Actuator",
	                       "Actuator that counts a time and finishes, to chain bricks with an Actuator sensor in "
	                       "Finished mode");
	RNA_def_struct_sdna_from(srna, "bWaitActuator", "data");

	prop = RNA_def_property(srna, "duration", PROP_FLOAT, PROP_NONE);
	RNA_def_property_range(prop, 0.0f, 100000.0f);
	RNA_def_property_ui_range(prop, 0.0f, 3600.0f, 10, 2);
	RNA_def_property_ui_text(prop, "Duration",
	                         "Seconds of simulation time to wait (the time scale affects it), "
	                         "zero finishes in the same tick");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_restart", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_WAIT_RESTART);
	RNA_def_property_ui_text(prop, "Restart",
	                         "A positive pulse while waiting starts the count again (otherwise it is ignored)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
}

static void rna_def_video_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem prop_mode_items[] = {
		{ACT_VIDEO_PLAY, "PLAY", 0, "Play", "Play the video; the actuator finishes when it ends (not when looping)"},
		{ACT_VIDEO_PAUSE, "PAUSE", 0, "Pause", "Pause where it is"},
		{ACT_VIDEO_TOGGLE, "TOGGLE", 0, "Play/Pause", "Pause a playing video, play a paused one"},
		{ACT_VIDEO_STOP, "STOP", 0, "Stop", "Stop and go back to the start (a fullscreen video is hidden)"},
		{ACT_VIDEO_RESTART, "RESTART", 0, "Restart", "Play from the start; finishes when the video ends"},
		{ACT_VIDEO_SEEK, "SEEK", 0, "Seek", "Jump to a time of the video"},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "VideoActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Video Actuator",
	                       "Controls the Video Player of an object (added in the Video Player panel)");
	RNA_def_struct_sdna_from(srna, "bVideoActuator", "data");

	prop = RNA_def_property(srna, "mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_items(prop, prop_mode_items);
	RNA_def_property_ui_text(prop, "Mode", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "object", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "Object");
	RNA_def_property_pointer_sdna(prop, NULL, "ob");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Object", "Object with the Video Player (empty: this object)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "seconds", PROP_FLOAT, PROP_NONE);
	RNA_def_property_range(prop, -100000.0f, 100000.0f);
	RNA_def_property_ui_range(prop, -3600.0f, 3600.0f, 100, 2);
	RNA_def_property_ui_text(prop, "Seconds", "Time to jump to (with Relative, seconds to move)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_relative", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_VIDEO_RELATIVE);
	RNA_def_property_ui_text(prop, "Relative", "Move from the current time (negative goes back)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
}

static void rna_def_voice_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem prop_mode_items[] = {
		{ACT_VOICE_RECORD, "RECORD", 0, "Record", "Record the microphone while the sensor is on (or until Max Seconds)"},
		{ACT_VOICE_PLAY, "PLAY", 0, "Play Recording", "Play the recording with the effect; finishes when it ends"},
		{ACT_VOICE_LIVE, "LIVE", 0, "Live", "Hear the microphone with the effect while the sensor is on (use headphones)"},
		{ACT_VOICE_STOP, "STOP", 0, "Stop", "Stop the live voice"},
		{ACT_VOICE_SAVE, "SAVE", 0, "Save WAV", "Save the recording as <name>.wav in the game folder (Web: saves)"},
		{0, NULL, 0, NULL, NULL}
	};

	/* Same order as rna_voice_preset_names. */
	static const EnumPropertyItem prop_preset_items[] = {
		{0, "NONE", 0, "None", "The voice as it is"},
		{1, "CHIPMUNK", 0, "Chipmunk", "Higher, faster voice"},
		{2, "GIANT", 0, "Giant", "Deep, slow voice"},
		{3, "ROBOT", 0, "Robot", "Metallic voice"},
		{4, "RADIO", 0, "Radio", "Thin voice, like a walkie-talkie"},
		{5, "ECHO", 0, "Echo", "Repeats fading away"},
		{6, "CAVE", 0, "Cave", "Many short echoes"},
		{7, "REVERSE", 0, "Reverse", "Backwards (recordings only)"},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "VoiceActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Voice Actuator", "Record the microphone and play voices with effects");
	RNA_def_struct_sdna_from(srna, "bVoiceActuator", "data");

	prop = RNA_def_property(srna, "mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_items(prop, prop_mode_items);
	RNA_def_property_ui_text(prop, "Mode", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "slot", PROP_STRING, PROP_NONE);
	RNA_def_property_string_default(prop, "voice");
	RNA_def_property_ui_text(prop, "Recording",
	                         "Name of the recording (the same names as Range.audio.recording())");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "effect", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_items(prop, prop_preset_items);
	RNA_def_property_enum_funcs(prop, "rna_VoiceActuator_preset_get", "rna_VoiceActuator_preset_set", NULL);
	RNA_def_property_ui_text(prop, "Effect", "Voice effect");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "amount", PROP_FLOAT, PROP_FACTOR);
	RNA_def_property_range(prop, 0.0f, 1.0f);
	RNA_def_property_float_default(prop, 1.0f);
	RNA_def_property_ui_text(prop, "Amount", "Strength of the effect");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "volume", PROP_FLOAT, PROP_NONE);
	RNA_def_property_range(prop, 0.0f, 4.0f);
	RNA_def_property_ui_range(prop, 0.0f, 2.0f, 10, 2);
	RNA_def_property_float_default(prop, 1.0f);
	RNA_def_property_ui_text(prop, "Volume", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "max_seconds", PROP_FLOAT, PROP_TIME);
	RNA_def_property_range(prop, 0.0f, 600.0f);
	RNA_def_property_ui_range(prop, 0.0f, 60.0f, 10, 1);
	RNA_def_property_ui_text(prop, "Max Seconds", "Record: stop by itself after this time (0: only when the sensor turns off)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_reverb", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_VOICE_REVERB);
	RNA_def_property_ui_text(prop, "Area Reverb", "Use the reverb of the area / World Sound");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
}

static void rna_def_twodfilter_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem prop_type_items[] = {
		{ACT_2DFILTER_ENABLED, "ENABLE", 0, "Enable Filter", ""},
		{ACT_2DFILTER_DISABLED, "DISABLE", 0, "Disable Filter", ""},
		{ACT_2DFILTER_NOFILTER, "REMOVE", 0, "Remove Filter", ""},
		{ACT_2DFILTER_MOTIONBLUR, "MOTIONBLUR", 0, "Motion Blur", ""},
		{ACT_2DFILTER_BLUR, "BLUR", 0, "Blur", ""},
		{ACT_2DFILTER_SHARPEN, "SHARPEN", 0, "Sharpen", ""},
		{ACT_2DFILTER_DILATION, "DILATION", 0, "Dilation", ""},
		{ACT_2DFILTER_EROSION, "EROSION", 0, "Erosion", ""},
		{ACT_2DFILTER_LAPLACIAN, "LAPLACIAN", 0, "Laplacian", ""},
		{ACT_2DFILTER_SOBEL, "SOBEL", 0, "Sobel", ""},
		{ACT_2DFILTER_PREWITT, "PREWITT", 0, "Prewitt", ""},
		{ACT_2DFILTER_GRAYSCALE, "GRAYSCALE", 0, "Gray Scale", ""},
		{ACT_2DFILTER_SEPIA, "SEPIA", 0, "Sepia", ""},
		{ACT_2DFILTER_INVERT, "INVERT", 0, "Invert", ""},
		{ACT_2DFILTER_OUTLINE, "OUTLINE", 0, "Outliner", ""},
		{ACT_2DFILTER_SSAO, "SSAO", 0, "Ambient Occlusion", "Screen-space ambient occlusion"},
		{ACT_2DFILTER_BLOOM, "BLOOM", 0, "Bloom", "Glow from bright areas"},
		{ACT_2DFILTER_TONEMAP, "TONEMAP", 0, "Tonemap", "HDR tone mapping"},
		{ACT_2DFILTER_LIGHTSCATTER, "LIGHTSCATTER", 0, "Light Scattering", "Volumetric light scattering"},
		{ACT_2DFILTER_SSR, "SSR", 0, "Screen Space Reflections", "Screen-space reflections"},
		{ACT_2DFILTER_FXAA, "FXAA", 0, "FXAA", "Fast approximate anti-aliasing"},
		{ACT_2DFILTER_CUSTOMFILTER, "CUSTOMFILTER", 0, "Custom Filter", ""},
/*		{ACT_2DFILTER_NUMBER_OF_FILTERS, "", 0, "Do not use it. Sentinel", ""}, */
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "Filter2DActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Filter 2D Actuator", "Actuator to apply screen graphic effects");
	RNA_def_struct_sdna_from(srna, "bTwoDFilterActuator", "data");

	prop = RNA_def_property(srna, "mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "type");
	RNA_def_property_enum_items(prop, prop_type_items);
	RNA_def_property_ui_text(prop, "Filter 2D Type", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "glsl_shader", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "text");
	RNA_def_property_struct_type(prop, "Text");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Script", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "filter_pass", PROP_INT, PROP_NONE);
	RNA_def_property_int_sdna(prop, NULL, "int_arg");
	RNA_def_property_ui_text(prop, "Pass Number", "Set filter order");
	RNA_def_property_range(prop, 0, 99); /*MAX_RENDER_PASS-1 */
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_mipmap", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "mipmap", 1);
	RNA_def_property_ui_text(prop, "Use MipMap", "Enable MipMap for rendered texture");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "motion_blur_factor", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "float_arg");
	RNA_def_property_ui_text(prop, "Value", "Motion blur factor");
	RNA_def_property_range(prop, 0.0, 1.0);
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* booleans */
	prop = RNA_def_property(srna, "use_motion_blur", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_negative_sdna(prop, NULL, "flag", 1);
	RNA_def_property_ui_text(prop, "Enable", "Enable/Disable Motion Blur");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
}

static void rna_def_parent_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem prop_type_items[] = {
		{ACT_PARENT_SET, "SETPARENT", 0, "Set Parent", ""},
		{ACT_PARENT_REMOVE, "REMOVEPARENT", 0, "Remove Parent", ""},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "ParentActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Parent Actuator", "");
	RNA_def_struct_sdna_from(srna, "bParentActuator", "data");

	prop = RNA_def_property(srna, "mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "type");
	RNA_def_property_enum_items(prop, prop_type_items);
	RNA_def_property_ui_text(prop, "Scene", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "object", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "Object");
	RNA_def_property_pointer_sdna(prop, NULL, "ob");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Parent Object", "Set this object as parent");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* booleans */
	prop = RNA_def_property(srna, "use_compound", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_negative_sdna(prop, NULL, "flag", ACT_PARENT_COMPOUND);
	RNA_def_property_ui_text(prop, "Compound",
	                         "Add this object shape to the parent shape "
	                         "(only if the parent shape is already compound)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_ghost", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_negative_sdna(prop, NULL, "flag", ACT_PARENT_GHOST);
	RNA_def_property_ui_text(prop, "Ghost", "Make this object ghost while parented");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
}

static void rna_def_state_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem prop_type_items[] = {
		{ACT_STATE_SET, "SET", 0, "Set State", ""},
		{ACT_STATE_ADD, "ADD", 0, "Add State", ""},
		{ACT_STATE_REMOVE, "REMOVE", 0, "Remove State", ""},
		{ACT_STATE_CHANGE, "CHANGE", 0, "Change State", ""},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "StateActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "State Actuator", "Actuator to handle states");
	RNA_def_struct_sdna_from(srna, "bStateActuator", "data");

	prop = RNA_def_property(srna, "operation", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "type");
	RNA_def_property_enum_items(prop, prop_type_items);
	RNA_def_property_ui_text(prop, "Operation", "Select the bit operation on object state mask");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "states", PROP_BOOLEAN, PROP_LAYER_MEMBER);
	RNA_def_property_boolean_sdna(prop, NULL, "mask", 1);
	RNA_def_property_array(prop, OB_MAX_STATES);
	RNA_def_property_ui_text(prop, "State", "");
	RNA_def_property_boolean_funcs(prop, NULL, "rna_StateActuator_state_set");
}

static void rna_def_armature_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem prop_type_items[] = {
		{ACT_ARM_RUN, "RUN", 0, "Run Armature", ""},
		{ACT_ARM_ENABLE, "ENABLE", 0, "Enable", ""},
		{ACT_ARM_DISABLE, "DISABLE", 0, "Disable", ""},
		{ACT_ARM_SETTARGET, "SETTARGET", 0, "Set Target", ""},
		{ACT_ARM_SETWEIGHT, "SETWEIGHT", 0, "Set Weight", ""},
		{ACT_ARM_SETINFLUENCE, "SETINFLUENCE", 0, "Set Influence", ""},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "ArmatureActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Armature Actuator", "");
	RNA_def_struct_sdna_from(srna, "bArmatureActuator", "data");

	prop = RNA_def_property(srna, "mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "type");
	RNA_def_property_enum_items(prop, prop_type_items);
	RNA_def_property_ui_text(prop, "Constraint Type", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "bone", PROP_STRING, PROP_NONE);
	RNA_def_property_string_sdna(prop, NULL, "posechannel");
	RNA_def_property_ui_text(prop, "Bone", "Bone on which the constraint is defined");
	RNA_def_property_update(prop, NC_LOGIC, "rna_Actuator_Armature_update");

	prop = RNA_def_property(srna, "constraint", PROP_STRING, PROP_NONE);
	RNA_def_property_string_sdna(prop, NULL, "constraint");
	RNA_def_property_ui_text(prop, "Constraint", "Name of the constraint to control");
	RNA_def_property_update(prop, NC_LOGIC, "rna_Actuator_Armature_update");

	prop = RNA_def_property(srna, "target", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "Object");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Target", "Set this object as the target of the constraint");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "secondary_target", PROP_POINTER, PROP_NONE);
	RNA_def_property_pointer_sdna(prop, NULL, "subtarget");
	RNA_def_property_struct_type(prop, "Object");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Secondary Target",
	                         "Set this object as the secondary target of the constraint "
	                         "(only IK polar target at the moment)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "weight", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "weight");
	RNA_def_property_range(prop, 0.0, 1.0);
	RNA_def_property_ui_text(prop, "Weight", "Weight of this constraint");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "influence", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "influence");
	RNA_def_property_range(prop, 0.0, 1.0);
	RNA_def_property_ui_text(prop, "Influence", "Influence of this constraint");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
}

static void rna_def_steering_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem prop_type_items[] = {
		{ACT_STEERING_SEEK, "SEEK", 0, "Seek", ""},
		{ACT_STEERING_FLEE, "FLEE", 0, "Flee", ""},
		{ACT_STEERING_PATHFOLLOWING, "PATHFOLLOWING", 0, "Path following", ""},
		{0, NULL, 0, NULL, NULL}
	};

	static const EnumPropertyItem facingaxis_items[] = {
		{1, "X", 0, "X", ""},
		{2, "Y", 0, "Y", ""},
		{3, "Z", 0, "Z", ""},
		{4, "NEG_X", 0, "-X", ""},
		{5, "NEG_Y", 0, "-Y", ""},
		{6, "NEG_Z", 0, "-Z", ""},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "SteeringActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Steering Actuator", "");
	RNA_def_struct_sdna_from(srna, "bSteeringActuator", "data");

	prop = RNA_def_property(srna, "mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "type");
	RNA_def_property_enum_items(prop, prop_type_items);
	RNA_def_property_ui_text(prop, "Behavior", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "velocity", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "velocity");
	RNA_def_property_range(prop, 0.0, 1000.0);
	RNA_def_property_ui_text(prop, "Velocity", "Velocity magnitude");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "acceleration", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "acceleration");
	RNA_def_property_range(prop, 0.0, 1000.0);
	RNA_def_property_ui_text(prop, "Acceleration", "Max acceleration");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "turn_speed", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "turnspeed");
	RNA_def_property_range(prop, 0.0, 720.0);
	RNA_def_property_ui_text(prop, "Turn Speed", "Max turn speed");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "distance", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "dist");
	RNA_def_property_range(prop, 0.0, 1000.0);
	RNA_def_property_ui_text(prop, "Dist", "Relax distance");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "target", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "Object");
	RNA_def_property_pointer_sdna(prop, NULL, "target");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Target Object", "Target object");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "self_terminated", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_STEERING_SELFTERMINATED);
	RNA_def_property_ui_text(prop, "Self Terminated", "Terminate when target is reached");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "show_visualization", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_STEERING_ENABLEVISUALIZATION);
	RNA_def_property_ui_text(prop, "Visualize", "Enable debug visualization for 'Path following'");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "update_period", PROP_INT, PROP_NONE);
	RNA_def_property_int_sdna(prop, NULL, "updateTime");
	RNA_def_property_ui_range(prop, -1, 100000, 1, 1);
	RNA_def_property_ui_text(prop, "Update period", "Path update period");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "navmesh", PROP_POINTER, PROP_NONE);
	RNA_def_property_struct_type(prop, "Object");
	RNA_def_property_pointer_sdna(prop, NULL, "navmesh");
	RNA_def_property_flag(prop, PROP_EDITABLE);
	RNA_def_property_ui_text(prop, "Navigation Mesh Object", "Navigation mesh");
	RNA_def_property_pointer_funcs(prop, NULL, "rna_SteeringActuator_navmesh_set", NULL, NULL);
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "facing", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_STEERING_AUTOMATICFACING);
	RNA_def_property_ui_text(prop, "Facing", "Enable automatic facing");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "facing_axis", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "facingaxis");
	RNA_def_property_enum_items(prop, facingaxis_items);
	RNA_def_property_ui_text(prop, "Axis", "Axis for automatic facing");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "normal_up", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_STEERING_NORMALUP);
	RNA_def_property_ui_text(prop, "N", "Use normal of the navmesh to set \"UP\" vector");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "lock_z_velocity", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_STEERING_LOCKZVEL);
	RNA_def_property_ui_text(prop, "Lock Z velocity", "Disable simulation of linear motion along Z axis");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
}

static void rna_def_mouse_actuator(BlenderRNA *brna)
{
	StructRNA *srna;
	PropertyRNA *prop;

	static const EnumPropertyItem prop_type_items[] = {
		{ACT_MOUSE_VISIBILITY, "VISIBILITY", 0, "Visibility", ""},
		{ACT_MOUSE_LOOK, "LOOK", 0, "Look", ""},
		{0, NULL, 0, NULL, NULL}
	};

	static const EnumPropertyItem prop_object_axis_items[] = {
		{ACT_MOUSE_OBJECT_AXIS_X, "OBJECT_AXIS_X", 0, "X Axis", ""},
		{ACT_MOUSE_OBJECT_AXIS_Y, "OBJECT_AXIS_Y", 0, "Y Axis", ""},
		{ACT_MOUSE_OBJECT_AXIS_Z, "OBJECT_AXIS_Z", 0, "Z Axis", ""},
		{0, NULL, 0, NULL, NULL}
	};

	srna = RNA_def_struct(brna, "MouseActuator", "Actuator");
	RNA_def_struct_ui_text(srna, "Mouse Actuator", "");
	RNA_def_struct_sdna_from(srna, "bMouseActuator", "data");

	prop = RNA_def_property(srna, "mode", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "type");
	RNA_def_property_enum_items(prop, prop_type_items);
	RNA_def_property_ui_text(prop, "Mode", "");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* Visibility */
	prop = RNA_def_property(srna, "visible", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_MOUSE_VISIBLE);
	RNA_def_property_ui_text(prop, "Visible", "Make mouse cursor visible");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	/* Mouse Look */
	prop = RNA_def_property(srna, "use_axis_x", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_MOUSE_USE_AXIS_X);
	RNA_def_property_ui_text(prop, "Use X Axis", "Calculate mouse movement on the X axis");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "use_axis_y", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_MOUSE_USE_AXIS_Y);
	RNA_def_property_ui_text(prop, "Use Y Axis", "Calculate mouse movement on the Y axis");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "reset_x", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_MOUSE_RESET_X);
	RNA_def_property_ui_text(prop, "Reset",
	                         "Reset the cursor's X position to the center of the screen space after calculating");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "reset_y", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_MOUSE_RESET_Y);
	RNA_def_property_ui_text(prop, "Reset",
	                         "Reset the cursor's Y position to the center of the screen space after calculating");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "local_x", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_MOUSE_LOCAL_X);
	RNA_def_property_ui_text(prop, "Local", "Apply rotation locally");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "local_y", PROP_BOOLEAN, PROP_NONE);
	RNA_def_property_boolean_sdna(prop, NULL, "flag", ACT_MOUSE_LOCAL_Y);
	RNA_def_property_ui_text(prop, "Local", "Apply rotation locally");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "threshold_x", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "threshold[0]");
	RNA_def_property_ui_range(prop, 0, 0.5, 1, 3);
	RNA_def_property_ui_text(prop, "Threshold", "Amount of X motion before mouse movement will register");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "threshold_y", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "threshold[1]");
	RNA_def_property_ui_range(prop, 0, 0.5, 1, 3);
	RNA_def_property_ui_text(prop, "Threshold", "Amount of Y motion before mouse movement will register");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "object_axis_x", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "object_axis[0]");
	RNA_def_property_enum_items(prop, prop_object_axis_items);
	RNA_def_property_ui_text(prop, "Object Axis", "Local object axis mouse movement in the X direction will apply to");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "object_axis_y", PROP_ENUM, PROP_NONE);
	RNA_def_property_enum_sdna(prop, NULL, "object_axis[1]");
	RNA_def_property_enum_items(prop, prop_object_axis_items);
	RNA_def_property_ui_text(prop, "Object Axis", "Local object axis mouse movement in the Y direction will apply to");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "sensitivity_x", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "sensitivity[0]");
	RNA_def_property_ui_range(prop, -100.0, 100.0, 0.2, 3);
	RNA_def_property_ui_text(prop, "Sensitivity", "Sensitivity of the X axis");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "sensitivity_y", PROP_FLOAT, PROP_NONE);
	RNA_def_property_float_sdna(prop, NULL, "sensitivity[1]");
	RNA_def_property_ui_range(prop, -100.0, 100.0, 0.2, 3);
	RNA_def_property_ui_text(prop, "Sensitivity", "Sensitivity of the Y axis");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "min_x", PROP_FLOAT, PROP_ANGLE);
	RNA_def_property_float_sdna(prop, NULL, "limit_x[0]");
	RNA_def_property_ui_range(prop, DEG2RADF(-3600.0f), 0.0, 9, 3);
	RNA_def_property_ui_text(prop, "Min", "Maximum negative rotation allowed by X mouse movement (0 for infinite)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "max_x", PROP_FLOAT, PROP_ANGLE);
	RNA_def_property_float_sdna(prop, NULL, "limit_x[1]");
	RNA_def_property_ui_range(prop, 0.0, DEG2RADF(3600.0f), 9, 3);
	RNA_def_property_ui_text(prop, "Max", "Maximum positive rotation allowed by X mouse movement (0 for infinite)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "min_y", PROP_FLOAT, PROP_ANGLE);
	RNA_def_property_float_sdna(prop, NULL, "limit_y[0]");
	RNA_def_property_ui_range(prop, DEG2RADF(-3600.0f), 0.0, 9, 3);
	RNA_def_property_ui_text(prop, "Min", "Maximum negative rotation allowed by Y mouse movement (0 for infinite)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);

	prop = RNA_def_property(srna, "max_y", PROP_FLOAT, PROP_ANGLE);
	RNA_def_property_float_sdna(prop, NULL, "limit_y[1]");
	RNA_def_property_ui_range(prop, 0.0, DEG2RADF(3600.0f), 9, 3);
	RNA_def_property_ui_text(prop, "Max", "Maximum positive rotation allowed by Y mouse movement (0 for infinite)");
	RNA_def_property_update(prop, NC_LOGIC, NULL);
}

void RNA_def_actuator(BlenderRNA *brna)
{
	rna_def_actuator(brna);

	rna_def_action_actuator(brna);
	rna_def_object_actuator(brna);
	rna_def_camera_actuator(brna);
	rna_def_sound_actuator(brna);
	rna_def_property_actuator(brna);
	rna_def_constraint_actuator(brna);
	rna_def_edit_object_actuator(brna);
	rna_def_scene_actuator(brna);
	rna_def_random_actuator(brna);
	rna_def_message_actuator(brna);
	rna_def_game_actuator(brna);
	rna_def_vibration_actuator(brna);
	rna_def_visibility_actuator(brna);
	rna_def_wait_actuator(brna);
	rna_def_video_actuator(brna);
	rna_def_voice_actuator(brna);
	rna_def_twodfilter_actuator(brna);
	rna_def_parent_actuator(brna);
	rna_def_state_actuator(brna);
	rna_def_armature_actuator(brna);
	rna_def_steering_actuator(brna);
	rna_def_mouse_actuator(brna);
}

#endif
