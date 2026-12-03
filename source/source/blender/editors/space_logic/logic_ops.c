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
 *
 * The Original Code is Copyright (C) 2009 Blender Foundation.
 * All rights reserved.
 */

/** \file blender/editors/space_logic/logic_ops.c
 *  \ingroup splogic
 */

#include <stddef.h>

#include "DNA_object_types.h"
#include "DNA_sensor_types.h"
#include "DNA_controller_types.h"
#include "DNA_actuator_types.h"
#include "DNA_scene_types.h"
#include "DNA_python_component_types.h"
#include "DNA_property_types.h"
#include "DNA_text_types.h"

#include "MEM_guardedalloc.h"

#include "BLI_blenlib.h"
#include "BLI_glsl_annotations.h"
#include "BLI_math.h"
#include "BLI_string_utils.h"
#include "BLI_utildefines.h"

#include "BLT_translation.h"

#include "BKE_context.h"
#include "BKE_main.h"
#include "BKE_sca.h"
#include "BKE_python_component.h"
#include "BKE_property.h"
#include "BKE_report.h"
#include "BKE_text.h"

#include "ED_logic.h"
#include "ED_object.h"
#include "ED_screen.h"

#include "RNA_access.h"
#include "RNA_define.h"
#include "RNA_enum_types.h"

#include "WM_api.h"
#include "WM_types.h"

#include "UI_interface.h"
#include "UI_view2d.h"

#include "logic_intern.h"

/* ************* Generic Operator Helpers ************* */
static bool edit_sensor_poll(bContext *C)
{
	PointerRNA ptr = CTX_data_pointer_get_type(C, "sensor", &RNA_Sensor);

	if (ptr.data && ID_IS_LINKED(ptr.id.data)) {
		return 0;
	}
	return 1;
}

static bool edit_controller_poll(bContext *C)
{
	PointerRNA ptr = CTX_data_pointer_get_type(C, "controller", &RNA_Controller);

	if (ptr.data && ID_IS_LINKED(ptr.id.data)) {
		return 0;
	}
	return 1;
}

static bool edit_actuator_poll(bContext *C)
{
	PointerRNA ptr = CTX_data_pointer_get_type(C, "actuator", &RNA_Actuator);

	if (ptr.data && ID_IS_LINKED(ptr.id.data)) {
		return 0;
	}
	return 1;
}

static void edit_sensor_properties(wmOperatorType *ot)
{
	RNA_def_string(ot->srna, "sensor", NULL, MAX_NAME, "Sensor", "Name of the sensor to edit");
	RNA_def_string(ot->srna, "object", NULL, MAX_NAME, "Object", "Name of the object the sensor belongs to");
}

static int edit_sensor_invoke_properties(bContext *C, wmOperator *op)
{
	PointerRNA ptr = CTX_data_pointer_get_type(C, "sensor", &RNA_Sensor);

	if (RNA_struct_property_is_set(op->ptr, "sensor") && RNA_struct_property_is_set(op->ptr, "object")) {
		return 1;
	}

	if (ptr.data) {
		bSensor *sens = ptr.data;
		Object *ob = ptr.id.data;

		RNA_string_set(op->ptr, "sensor", sens->name);
		RNA_string_set(op->ptr, "object", ob->id.name + 2);
		return 1;
	}

	return 0;
}

static Object *edit_object_property_get(bContext *C, wmOperator *op)
{
	char ob_name[MAX_NAME];
	Object *ob;

	RNA_string_get(op->ptr, "object", ob_name);

	/* if ob_name is valid try to find the object with this name
	 * otherwise gets the active object */
	if (*ob_name) {
		ob = BLI_findstring(&(CTX_data_main(C)->object), ob_name, offsetof(ID, name) + 2);
	}
	else {
		ob = ED_object_active_context(C);
	}

	return ob;
}

static bSensor *edit_sensor_property_get(bContext *C, wmOperator *op, Object **ob)
{
	char sensor_name[MAX_NAME];
	bSensor *sens;

	RNA_string_get(op->ptr, "sensor", sensor_name);

	*ob = edit_object_property_get(C, op);
	if (!*ob) {
		return NULL;
	}

	sens = BLI_findstring(&((*ob)->sensors), sensor_name, offsetof(bSensor, name));
	return sens;
}

static void edit_controller_properties(wmOperatorType *ot)
{
	RNA_def_string(ot->srna, "controller", NULL, MAX_NAME, "Controller", "Name of the controller to edit");
	RNA_def_string(ot->srna, "object", NULL, MAX_NAME, "Object", "Name of the object the controller belongs to");
}

static int edit_controller_invoke_properties(bContext *C, wmOperator *op)
{
	PointerRNA ptr = CTX_data_pointer_get_type(C, "controller", &RNA_Controller);

	if (RNA_struct_property_is_set(op->ptr, "controller") && RNA_struct_property_is_set(op->ptr, "object")) {
		return 1;
	}

	if (ptr.data) {
		bController *cont = ptr.data;
		Object *ob = ptr.id.data;

		RNA_string_set(op->ptr, "controller", cont->name);
		RNA_string_set(op->ptr, "object", ob->id.name + 2);
		return 1;
	}

	return 0;
}

static bController *edit_controller_property_get(bContext *C, wmOperator *op, Object **ob)
{
	char controller_name[MAX_NAME];
	bController *cont;

	RNA_string_get(op->ptr, "controller", controller_name);

	*ob = edit_object_property_get(C, op);
	if (!*ob) {
		return NULL;
	}

	cont = BLI_findstring(&((*ob)->controllers), controller_name, offsetof(bController, name));
	return cont;
}

static void edit_actuator_properties(wmOperatorType *ot)
{
	RNA_def_string(ot->srna, "actuator", NULL, MAX_NAME, "Actuator", "Name of the actuator to edit");
	RNA_def_string(ot->srna, "object", NULL, MAX_NAME, "Object", "Name of the object the actuator belongs to");
}

static int edit_actuator_invoke_properties(bContext *C, wmOperator *op)
{
	PointerRNA ptr = CTX_data_pointer_get_type(C, "actuator", &RNA_Actuator);

	if (RNA_struct_property_is_set(op->ptr, "actuator") && RNA_struct_property_is_set(op->ptr, "object")) {
		return 1;
	}

	if (ptr.data) {
		bActuator *act = ptr.data;
		Object *ob = ptr.id.data;

		RNA_string_set(op->ptr, "actuator", act->name);
		RNA_string_set(op->ptr, "object", ob->id.name + 2);
		return 1;
	}

	return 0;
}

static bActuator *edit_actuator_property_get(bContext *C, wmOperator *op, Object **ob)
{
	char actuator_name[MAX_NAME];
	bActuator *act;

	RNA_string_get(op->ptr, "actuator", actuator_name);

	*ob = edit_object_property_get(C, op);
	if (!*ob) { return NULL; }

	act = BLI_findstring(&((*ob)->actuators), actuator_name, offsetof(bActuator, name));
	return act;
}

static int logicbricks_move_property_get(wmOperator *op)
{
	int type = RNA_enum_get(op->ptr, "direction");

	if (type == 1) { return true; }
	else { return false; }
}

/* ************* Add/Remove Sensor Operator ************* */

static int sensor_remove_exec(bContext *C, wmOperator *op)
{
	Object *ob = NULL;
	bSensor *sens = edit_sensor_property_get(C, op, &ob);

	if (!sens) {
		return OPERATOR_CANCELLED;
	}

	BLI_remlink(&(ob->sensors), sens);
	free_sensor(sens);

	WM_event_add_notifier(C, NC_LOGIC, NULL);

	return OPERATOR_FINISHED;
}

static int sensor_remove_invoke(bContext *C, wmOperator *op, const wmEvent *UNUSED(event))
{
	if (edit_sensor_invoke_properties(C, op)) {
		return sensor_remove_exec(C, op);
	}
	else {
		return OPERATOR_CANCELLED;
	}
}

static void LOGIC_OT_sensor_remove(wmOperatorType *ot)
{
	ot->name = "Remove Sensor";
	ot->description = "Remove a sensor from the active object";
	ot->idname = "LOGIC_OT_sensor_remove";

	ot->invoke = sensor_remove_invoke;
	ot->exec = sensor_remove_exec;
	ot->poll = edit_sensor_poll;

	/* flags */
	ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO | OPTYPE_INTERNAL;
	edit_sensor_properties(ot);
}

static int sensor_add_exec(bContext *C, wmOperator *op)
{
	Object *ob;
	bSensor *sens;
	PointerRNA sens_ptr;
	PropertyRNA *prop;
	const char *sens_name;
	char name[MAX_NAME];
	int type = RNA_enum_get(op->ptr, "type");

	ob = edit_object_property_get(C, op);
	if (!ob) {
		return OPERATOR_CANCELLED;
	}

	sens = new_sensor(type);
	BLI_addtail(&(ob->sensors), sens);

	/* set the sensor name based on rna type enum */
	RNA_pointer_create((ID *)ob, &RNA_Sensor, sens, &sens_ptr);
	prop = RNA_struct_find_property(&sens_ptr, "type");

	RNA_string_get(op->ptr, "name", name);
	if (*name) {
		BLI_strncpy(sens->name, name, sizeof(sens->name));
	}
	else {
		RNA_property_enum_name(C, &sens_ptr, prop, RNA_property_enum_get(&sens_ptr, prop), &sens_name);
		BLI_strncpy(sens->name, sens_name, sizeof(sens->name));
	}

	BLI_uniquename(&ob->sensors, sens, DATA_("Sensor"), '.', offsetof(bSensor, name), sizeof(sens->name));
	ob->scaflag |= OB_SHOWSENS;

	WM_event_add_notifier(C, NC_LOGIC, NULL);

	return OPERATOR_FINISHED;
}

static void LOGIC_OT_sensor_add(wmOperatorType *ot)
{
	PropertyRNA *prop;

	/* identifiers */
	ot->name = "Add Sensor";
	ot->description = "Add a sensor to the active object";
	ot->idname = "LOGIC_OT_sensor_add";

	/* api callbacks */
	ot->invoke = WM_menu_invoke;
	ot->exec = sensor_add_exec;
	ot->poll = ED_operator_object_active_editable;

	/* flags */
	ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO | OPTYPE_INTERNAL;

	/* properties */
	ot->prop = prop = RNA_def_enum(ot->srna, "type", DummyRNA_NULL_items, SENS_ALWAYS, "Type", "Type of sensor to add");
	RNA_def_enum_funcs(prop, rna_Sensor_type_itemf);
	prop = RNA_def_string(ot->srna, "name", NULL, MAX_NAME, "Name", "Name of the Sensor to add");
	RNA_def_property_flag(prop, PROP_SKIP_SAVE);
	prop = RNA_def_string(ot->srna, "object", NULL, MAX_NAME, "Object", "Name of the Object to add the Sensor to");
	RNA_def_property_flag(prop, PROP_SKIP_SAVE);
}

/* ************* Add/Remove Controller Operator ************* */

static int controller_remove_exec(bContext *C, wmOperator *op)
{
	Object *ob = NULL;
	bController *cont = edit_controller_property_get(C, op, &ob);

	if (!cont) {
		return OPERATOR_CANCELLED;
	}

	BLI_remlink(&(ob->controllers), cont);
	unlink_controller(cont);
	free_controller(cont);

	WM_event_add_notifier(C, NC_LOGIC, NULL);

	return OPERATOR_FINISHED;
}

static int controller_remove_invoke(bContext *C, wmOperator *op, const wmEvent *UNUSED(event))
{
	if (edit_controller_invoke_properties(C, op)) {
		return controller_remove_exec(C, op);
	}
	else {
		return OPERATOR_CANCELLED;
	}
}

static void LOGIC_OT_controller_remove(wmOperatorType *ot)
{
	ot->name = "Remove Controller";
	ot->description = "Remove a controller from the active object";
	ot->idname = "LOGIC_OT_controller_remove";

	ot->invoke = controller_remove_invoke;
	ot->exec = controller_remove_exec;
	ot->poll = edit_controller_poll;

	/* flags */
	ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO | OPTYPE_INTERNAL;
	edit_controller_properties(ot);
}

static int controller_add_exec(bContext *C, wmOperator *op)
{
	Object *ob;
	bController *cont;
	PointerRNA cont_ptr;
	PropertyRNA *prop;
	const char *cont_name;
	int bit;
	char name[MAX_NAME];
	int type = RNA_enum_get(op->ptr, "type");

	ob = edit_object_property_get(C, op);
	if (!ob) {
		return OPERATOR_CANCELLED;
	}

	cont = new_controller(type);
	BLI_addtail(&(ob->controllers), cont);

	/* set the controller name based on rna type enum */
	RNA_pointer_create((ID *)ob, &RNA_Controller, cont, &cont_ptr);
	prop = RNA_struct_find_property(&cont_ptr, "type");

	RNA_string_get(op->ptr, "name", name);
	if (*name) {
		BLI_strncpy(cont->name, name, sizeof(cont->name));
	}
	else {
		RNA_property_enum_name(C, &cont_ptr, prop, RNA_property_enum_get(&cont_ptr, prop), &cont_name);
		BLI_strncpy(cont->name, cont_name, sizeof(cont->name));
	}

	BLI_uniquename(&ob->controllers, cont, DATA_("Controller"), '.', offsetof(bController, name), sizeof(cont->name));

	/* set the controller state mask from the current object state.
	 * A controller is always in a single state, so select the lowest bit set
	 * from the object state */
	for (bit = 0; bit < OB_MAX_STATES; bit++) {
		if (ob->state & (1 << bit)) {
			break;
		}
	}
	cont->state_mask = (1 << bit);
	if (cont->state_mask == 0) {
		/* shouldn't happen, object state is never 0 */
		cont->state_mask = 1;
	}

	ob->scaflag |= OB_SHOWCONT;

	WM_event_add_notifier(C, NC_LOGIC, NULL);

	return OPERATOR_FINISHED;
}

static void LOGIC_OT_controller_add(wmOperatorType *ot)
{
	PropertyRNA *prop;

	/* identifiers */
	ot->name = "Add Controller";
	ot->description = "Add a controller to the active object";
	ot->idname = "LOGIC_OT_controller_add";

	/* api callbacks */
	ot->invoke = WM_menu_invoke;
	ot->exec = controller_add_exec;
	ot->poll = ED_operator_object_active_editable;

	/* flags */
	ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO | OPTYPE_INTERNAL;

	/* properties */
	ot->prop = prop = RNA_def_enum(ot->srna, "type", rna_enum_controller_type_items, CONT_LOGIC_AND, "Type", "Type of controller to add");
	RNA_def_enum_funcs(prop, rna_Controller_type_itemf);
	prop = RNA_def_string(ot->srna, "name", NULL, MAX_NAME, "Name", "Name of the Controller to add");
	RNA_def_property_flag(prop, PROP_SKIP_SAVE);
	prop = RNA_def_string(ot->srna, "object", NULL, MAX_NAME, "Object", "Name of the Object to add the Controller to");
	RNA_def_property_flag(prop, PROP_SKIP_SAVE);
}

/* ************* Add/Remove Actuator Operator ************* */

static int actuator_remove_exec(bContext *C, wmOperator *op)
{
	Object *ob = NULL;
	bActuator *act = edit_actuator_property_get(C, op, &ob);

	if (!act)
		return OPERATOR_CANCELLED;

	BLI_remlink(&(ob->actuators), act);
	unlink_actuator(act);
	free_actuator(act);

	WM_event_add_notifier(C, NC_LOGIC, NULL);

	return OPERATOR_FINISHED;
}

static int actuator_remove_invoke(bContext *C, wmOperator *op, const wmEvent *UNUSED(event))
{
	if (edit_actuator_invoke_properties(C, op)) {
		return actuator_remove_exec(C, op);
	}
	else {
		return OPERATOR_CANCELLED;
	}
}

static void LOGIC_OT_actuator_remove(wmOperatorType *ot)
{
	ot->name = "Remove Actuator";
	ot->description = "Remove an actuator from the active object";
	ot->idname = "LOGIC_OT_actuator_remove";

	ot->invoke = actuator_remove_invoke;
	ot->exec = actuator_remove_exec;
	ot->poll = edit_actuator_poll;

	/* flags */
	ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO | OPTYPE_INTERNAL;
	edit_actuator_properties(ot);
}

/* ************* Custom 2D Filter uniforms ************* */

/* RAS_2DFilter sends int, float and bool game properties to uniforms. */
int logic_filter2d_prop_type(const GLSLUniform *uni)
{
	const char *glsltype = uni->type;
	if (STREQ(glsltype, "float")) return GPROP_FLOAT;
	if (STREQ(glsltype, "int")) return GPROP_INT;
	if (STREQ(glsltype, "bool")) return GPROP_BOOL;
	/* Object uniform: a String property with an object name; the game sends its screen position. */
	if (uni->ann.object && (STREQ(glsltype, "vec2") || STREQ(glsltype, "vec3") || STREQ(glsltype, "vec4"))) {
		return GPROP_STRING;
	}
	return -1;
}

int logic_filter2d_uniforms(Text *text, GLSLUniform *r_uniforms, char **r_code)
{
	GLSLUniform all[LOGIC_FILTER2D_MAX_UNIFORMS];
	int tot = 0;

	*r_code = text ? txt_to_buf(text) : NULL;
	if (!*r_code) {
		return 0;
	}
	const int totall = BLI_glsl_uniforms_find(*r_code, all, LOGIC_FILTER2D_MAX_UNIFORMS);
	for (int i = 0; i < totall; i++) {
		if (!STRPREFIX(all[i].name, "bgl_")) {
			r_uniforms[tot++] = all[i];
		}
	}
	return tot;
}

float logic_filter2d_default(const GLSLUniform *uni, int type)
{
	char choice[BLI_GLSL_CHOICE_BUF];
	float choice_default;

	if (type == GPROP_BOOL) {
		/* @default 1 / true-ish number turns it on; anything else is off. */
		return (uni->ann.totdefault == 1 && uni->ann.def[0] != 0.0f) ? 1.0f : 0.0f;
	}
	if (BLI_glsl_choice_build(&uni->ann, choice, &choice_default)) {
		return choice_default;
	}
	/* Only one scalar, and a whole number for an int (never rounded). */
	if (uni->ann.totdefault != 1 || (type == GPROP_INT && uni->ann.def[0] != floorf(uni->ann.def[0]))) {
		return 0.0f;
	}
	return uni->ann.def[0];
}

static void filter2d_property_create(Object *ob, const GLSLUniform *uni)
{
	const int type = logic_filter2d_prop_type(uni);
	const float value = logic_filter2d_default(uni, type);

	bProperty *prop = BKE_bproperty_new(type);
	BLI_strncpy(prop->name, uni->name, sizeof(prop->name));
	if (type == GPROP_FLOAT) {
		*((float *)&prop->data) = value;
	}
	else if (type != GPROP_STRING) { /* An Object uniform starts with no object picked. */
		prop->data = (int)value;
	}
	BLI_addtail(&ob->prop, prop);
}

static int filter2d_property_add_exec(bContext *C, wmOperator *op)
{
	Object *ob = NULL;
	bActuator *act = edit_actuator_property_get(C, op, &ob);
	char only[MAX_NAME];
	GLSLUniform uniforms[LOGIC_FILTER2D_MAX_UNIFORMS];
	char *code;
	int added = 0;

	if (!act || act->type != ACT_2DFILTER) {
		return OPERATOR_CANCELLED;
	}
	RNA_string_get(op->ptr, "uniform", only);

	const int tot = logic_filter2d_uniforms(((bTwoDFilterActuator *)act->data)->text, uniforms, &code);
	for (int i = 0; i < tot; i++) {
		if ((only[0] && !STREQ(only, uniforms[i].name)) || logic_filter2d_prop_type(&uniforms[i]) == -1 ||
		    BKE_bproperty_object_get(ob, uniforms[i].name))
		{
			continue;
		}
		filter2d_property_create(ob, &uniforms[i]);
		added++;
	}
	MEM_SAFE_FREE(code);

	if (!added) {
		return OPERATOR_CANCELLED;
	}
	WM_event_add_notifier(C, NC_LOGIC, NULL);
	return OPERATOR_FINISHED;
}

static int filter2d_property_add_invoke(bContext *C, wmOperator *op, const wmEvent *UNUSED(event))
{
	if (edit_actuator_invoke_properties(C, op)) {
		return filter2d_property_add_exec(C, op);
	}
	return OPERATOR_CANCELLED;
}

static void LOGIC_OT_filter2d_property_add(wmOperatorType *ot)
{
	ot->name = "Add Filter Property";
	ot->description = "Create the game property that feeds a uniform of the Custom 2D Filter, "
	                  "with the type and @default of the shader (all missing ones when no uniform is given)";
	ot->idname = "LOGIC_OT_filter2d_property_add";

	ot->invoke = filter2d_property_add_invoke;
	ot->exec = filter2d_property_add_exec;
	ot->poll = edit_actuator_poll;

	ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO | OPTYPE_INTERNAL;
	edit_actuator_properties(ot);
	RNA_def_string(ot->srna, "uniform", NULL, MAX_NAME, "Uniform", "Name of the uniform, empty for all missing ones");
}

static int actuator_add_exec(bContext *C, wmOperator *op)
{
	Object *ob;
	bActuator *act;
	PointerRNA act_ptr;
	PropertyRNA *prop;
	const char *act_name;
	char name[MAX_NAME];
	int type = RNA_enum_get(op->ptr, "type");

	ob = edit_object_property_get(C, op);
	if (!ob) {
		return OPERATOR_CANCELLED;
	}

	act = new_actuator(type);
	BLI_addtail(&(ob->actuators), act);

	/* set the actuator name based on rna type enum */
	RNA_pointer_create((ID *)ob, &RNA_Actuator, act, &act_ptr);
	prop = RNA_struct_find_property(&act_ptr, "type");

	RNA_string_get(op->ptr, "name", name);
	if (*name) {
		BLI_strncpy(act->name, name, sizeof(act->name));
	}
	else {
		RNA_property_enum_name(C, &act_ptr, prop, RNA_property_enum_get(&act_ptr, prop), &act_name);
		BLI_strncpy(act->name, act_name, sizeof(act->name));
	}

	BLI_uniquename(&ob->actuators, act, DATA_("Actuator"), '.', offsetof(bActuator, name), sizeof(act->name));
	ob->scaflag |= OB_SHOWACT;

	WM_event_add_notifier(C, NC_LOGIC, NULL);

	return OPERATOR_FINISHED;
}

static void LOGIC_OT_actuator_add(wmOperatorType *ot)
{
	PropertyRNA *prop;

	/* identifiers */
	ot->name = "Add Actuator";
	ot->description = "Add an actuator to the active object";
	ot->idname = "LOGIC_OT_actuator_add";

	/* api callbacks */
	ot->invoke = WM_menu_invoke;
	ot->exec = actuator_add_exec;
	ot->poll = ED_operator_object_active_editable;

	/* flags */
	ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO | OPTYPE_INTERNAL;

	/* properties */
	ot->prop = prop = RNA_def_enum(ot->srna, "type", DummyRNA_NULL_items, CONT_LOGIC_AND, "Type", "Type of actuator to add");
	RNA_def_enum_funcs(prop, rna_Actuator_type_itemf);
	prop = RNA_def_string(ot->srna, "name", NULL, MAX_NAME, "Name", "Name of the Actuator to add");
	RNA_def_property_flag(prop, PROP_SKIP_SAVE);
	prop = RNA_def_string(ot->srna, "object", NULL, MAX_NAME, "Object", "Name of the Object to add the Actuator to");
	RNA_def_property_flag(prop, PROP_SKIP_SAVE);
}

/* ************* Move Logic Bricks Operator ************* */
static const EnumPropertyItem logicbricks_move_direction[] = {
	{1, "UP", 0, "Move Up", ""},
	{2, "DOWN", 0, "Move Down", ""},
	{0, NULL, 0, NULL, NULL}
};


static int sensor_move_exec(bContext *C, wmOperator *op)
{
	Object *ob = NULL;
	bSensor *sens = edit_sensor_property_get(C, op, &ob);
	int move_up = logicbricks_move_property_get(op);

	if (!sens) {
		return OPERATOR_CANCELLED;
	}

	sca_move_sensor(sens, ob, move_up);

	WM_event_add_notifier(C, NC_LOGIC, NULL);

	return OPERATOR_FINISHED;
}

static int sensor_move_invoke(bContext *C, wmOperator *op, const wmEvent *UNUSED(event))
{
	if (edit_sensor_invoke_properties(C, op)) {
		return sensor_move_exec(C, op);
	}
	else {
		return OPERATOR_CANCELLED;
	}
}

static void LOGIC_OT_sensor_move(wmOperatorType *ot)
{
	/* identifiers */
	ot->name = "Move Sensor";
	ot->description = "Move Sensor";
	ot->idname = "LOGIC_OT_sensor_move";

	/* api callbacks */
	ot->invoke = sensor_move_invoke;
	ot->exec = sensor_move_exec;
	ot->poll = edit_sensor_poll;

	/* flags */
	ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO | OPTYPE_INTERNAL;

	/* properties */
	edit_sensor_properties(ot);
	RNA_def_enum(ot->srna, "direction", logicbricks_move_direction, 1, "Direction", "Move Up or Down");
}

static int controller_move_exec(bContext *C, wmOperator *op)
{
	Object *ob = NULL;
	bController *cont = edit_controller_property_get(C, op, &ob);
	int move_up = logicbricks_move_property_get(op);

	if (!cont) {
		return OPERATOR_CANCELLED;
	}

	sca_move_controller(cont, ob, move_up);

	WM_event_add_notifier(C, NC_LOGIC, NULL);

	return OPERATOR_FINISHED;
}

static int controller_move_invoke(bContext *C, wmOperator *op, const wmEvent *UNUSED(event))
{
	if (edit_controller_invoke_properties(C, op)) {
		return controller_move_exec(C, op);
	}
	else {
		return OPERATOR_CANCELLED;
	}
}

static void LOGIC_OT_controller_move(wmOperatorType *ot)
{
	/* identifiers */
	ot->name = "Move Controller";
	ot->description = "Move Controller";
	ot->idname = "LOGIC_OT_controller_move";

	/* api callbacks */
	ot->invoke = controller_move_invoke;
	ot->exec = controller_move_exec;
	ot->poll = edit_controller_poll;

	/* flags */
	ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO | OPTYPE_INTERNAL;

	/* properties */
	edit_controller_properties(ot);
	RNA_def_enum(ot->srna, "direction", logicbricks_move_direction, 1, "Direction", "Move Up or Down");
}

static int actuator_move_exec(bContext *C, wmOperator *op)
{
	Object *ob = NULL;
	bActuator *act = edit_actuator_property_get(C, op, &ob);
	int move_up = logicbricks_move_property_get(op);

	if (!act) {
		return OPERATOR_CANCELLED;
	}

	sca_move_actuator(act, ob, move_up);

	WM_event_add_notifier(C, NC_LOGIC, NULL);

	return OPERATOR_FINISHED;
}

static int actuator_move_invoke(bContext *C, wmOperator *op, const wmEvent *UNUSED(event))
{
	if (edit_actuator_invoke_properties(C, op)) {
		return actuator_move_exec(C, op);
	}
	else {
		return OPERATOR_CANCELLED;
	}
}

static void LOGIC_OT_actuator_move(wmOperatorType *ot)
{
	/* identifiers */
	ot->name = "Move Actuator";
	ot->description = "Move Actuator";
	ot->idname = "LOGIC_OT_actuator_move";

	/* api callbacks */
	ot->invoke = actuator_move_invoke;
	ot->exec = actuator_move_exec;
	ot->poll = edit_actuator_poll;

	/* flags */
	ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO | OPTYPE_INTERNAL;

	/* properties */
	edit_actuator_properties(ot);
	RNA_def_enum(ot->srna, "direction", logicbricks_move_direction, 1, "Direction", "Move Up or Down");
}

/* ************************ view ********************* */

static int logic_view_all_exec(bContext *C, wmOperator *op)
{
	ARegion *ar = CTX_wm_region(C);
	rctf cur_new = ar->v2d.tot;
	float aspect = BLI_rctf_size_y(&ar->v2d.cur) / BLI_rctf_size_x(&ar->v2d.cur);
	const int smooth_viewtx = WM_operator_smooth_viewtx_get(op);

	/* force the view2d code to zoom to width, not height */
	cur_new.ymin = cur_new.ymax - BLI_rctf_size_x(&cur_new) * aspect;

	UI_view2d_smooth_view(C, ar, &cur_new, smooth_viewtx);

	return OPERATOR_FINISHED;
}

static void LOGIC_OT_view_all(wmOperatorType *ot)
{
	/* identifiers */
	ot->name = "View All";
	ot->idname = "LOGIC_OT_view_all";
	ot->description = "Resize view so you can see all logic bricks";

	/* api callbacks */
	ot->exec = logic_view_all_exec;
	ot->poll = ED_operator_logic_active;

	/* flags */
	ot->flag = 0;
}

/* Component operators */
static int component_register_exec(bContext *C, wmOperator *op)
{
	PythonComponent *pycomp;
	Object *ob = CTX_data_active_object(C);
	char import[FILE_MAX];

	if (!ob) {
		return OPERATOR_CANCELLED;
	}

	RNA_string_get(op->ptr, "component_name", import);
	pycomp = BKE_python_component_new(import, op->reports, C);

	if(!pycomp) {
		return OPERATOR_CANCELLED;
	}

	BLI_addtail(&ob->components, pycomp);
	BKE_python_component_attached(ob, pycomp);
	WM_event_add_notifier(C, NC_LOGIC, NULL);

	return OPERATOR_FINISHED;
}

static int component_create_exec(bContext *C, wmOperator *op)
{
	PythonComponent *pycomp;
	Object *ob = CTX_data_active_object(C);
	char import[MAX_NAME];

	if (!ob) {
		return OPERATOR_CANCELLED;
	}

	RNA_string_get(op->ptr, "component_name", import);
	pycomp = BKE_python_component_create_file(import, op->reports, C);

	if(!pycomp) {
		return OPERATOR_CANCELLED;
	}

	BLI_addtail(&ob->components, pycomp);
	BKE_python_component_attached(ob, pycomp);
	WM_event_add_notifier(C, NC_LOGIC, NULL);

	return OPERATOR_FINISHED;
}

static int component_new_invoke(bContext *C, wmOperator *op, const wmEvent *UNUSED(event))
{
	/* Better for user feedback. */
	return WM_operator_props_dialog_popup(C, op, 15 * UI_UNIT_X, UI_UNIT_Y);
}

static void LOGIC_OT_python_component_register(wmOperatorType *ot)
{
	ot->name = "Add Python Component";
	ot->idname = "LOGIC_OT_python_component_register";
	ot->description = "Add a python component to the selected object";

	/* api callbacks */
	ot->exec = component_register_exec;
	ot->invoke = component_new_invoke;
	ot->poll = ED_operator_object_active_editable;

	/* flags */
	ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO;

	PropertyRNA *parm;
	parm = RNA_def_string(ot->srna, "component_name", "module.Component", FILE_MAX, "Component", "The component class name with module (module.ComponentName)");
	RNA_def_parameter_flags(parm, 0, PARM_REQUIRED);
}

static void LOGIC_OT_python_component_create(wmOperatorType *ot)
{
	ot->name = "Create Python Component";
	ot->idname = "LOGIC_OT_python_component_create";
	ot->description = "Create a python component to the selected object";

	/* api callbacks */
	ot->exec = component_create_exec;
	ot->invoke = component_new_invoke;
	ot->poll = ED_operator_object_active_editable;

	/* flags */
	ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO;

	PropertyRNA *parm;
	parm = RNA_def_string(ot->srna, "component_name", "module.Component", 64, "Component", "The component class name with module (module.ComponentName)");
	RNA_def_parameter_flags(parm, 0, PARM_REQUIRED);
}

static int component_remove_exec(bContext *C, wmOperator *op)
{
	Object *ob = CTX_data_active_object(C);
	PythonComponent *pc = NULL;
	int index = RNA_int_get(op->ptr, "index");

	if(!ob) {
		return OPERATOR_CANCELLED;
	}

	pc = BLI_findlink(&ob->components, index);

	if(!pc) {
		return OPERATOR_CANCELLED;
	}

	BLI_remlink(&ob->components, pc);
	BKE_python_component_free(pc);

	WM_event_add_notifier(C, NC_LOGIC, NULL);

	return OPERATOR_FINISHED;
}

static void LOGIC_OT_python_component_remove(wmOperatorType *ot)
{
	/* identifiers */
	ot->name = "Remove Component";
	ot->description = "Remove Component";
	ot->idname = "LOGIC_OT_python_component_remove";

	/* api callbacks */
	ot->exec = component_remove_exec;
	ot->poll = ED_operator_object_active_editable;

	/* flags */
	ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO;

	/* properties */
	RNA_def_int(ot->srna, "index", 0, 0, INT_MAX, "Index", "Component index to remove", 0, INT_MAX);
}

static int component_reload_exec(bContext *C, wmOperator *op)
{
	Object *ob = CTX_data_active_object(C);
	PythonComponent *pc = NULL;
	int index = RNA_int_get(op->ptr, "index");

	if(!ob) {
		return OPERATOR_CANCELLED;
	}

	pc = BLI_findlink(&ob->components, index);

	if(!pc) {
		return OPERATOR_CANCELLED;
	}

	/* Try to create a new component */
	BKE_python_component_reload(pc, op->reports, C);

	return OPERATOR_FINISHED;
}

static void LOGIC_OT_python_component_reload(wmOperatorType *ot)
{
	/* identifiers */
	ot->name = "Reload Component";
	ot->description = "Reload Component";
	ot->idname = "LOGIC_OT_python_component_reload";

	/* api callbacks */
	ot->exec = component_reload_exec;
	ot->poll = ED_operator_object_active_editable;

	/* flags */
	ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO;

	/* properties */
	RNA_def_int(ot->srna, "index", 0, 0, INT_MAX, "Index", "Component index to reload", 0, INT_MAX);
}

/* on_attach of the new script may fill fields, but must not overwrite the values
 * kept from the old one. Empty Object/Scene fields are left for it to fill. */
static void component_attach_keeping_values(Object *ob, PythonComponent *pc, const ListBase *old_props)
{
	ListBase kept;
	PythonComponentProperty *prop, *keep;

	BLI_duplicatelist(&kept, &pc->properties); /* Shallow: only scalar values are read. */
	BKE_python_component_attached(ob, pc);

	for (keep = kept.first; keep; keep = keep->next) {
		if (!BLI_findstring(old_props, keep->name, offsetof(PythonComponentProperty, name)) ||
		    (ELEM(keep->type, CPROP_TYPE_OBJECT, CPROP_TYPE_SCENE) && keep->strval[0] == '\0'))
		{
			continue;
		}
		prop = BLI_findstring(&pc->properties, keep->name, offsetof(PythonComponentProperty, name));
		if (prop && prop->type == keep->type) {
			prop->boolval = keep->boolval;
			prop->intval = keep->intval;
			prop->floatval = keep->floatval;
			prop->itemval = keep->itemval;
			BLI_strncpy(prop->strval, keep->strval, sizeof(prop->strval));
			copy_v4_v4(prop->vec, keep->vec);
		}
	}
	BLI_freelistN(&kept);
}

static int component_change_script_exec(bContext *C, wmOperator *op)
{
	Object *ob = CTX_data_active_object(C);
	PythonComponent *pc;
	char import[FILE_MAX];
	char old_module[sizeof(pc->module)], old_name[sizeof(pc->name)];
	char *classname;
	ListBase old_props;

	if (!ob) {
		return OPERATOR_CANCELLED;
	}

	pc = BLI_findlink(&ob->components, RNA_int_get(op->ptr, "index"));

	if (!pc) {
		return OPERATOR_CANCELLED;
	}

	RNA_string_get(op->ptr, "component_name", import);
	classname = strrchr(import, '.');

	if (!classname || classname == import || classname[1] == '\0') {
		BKE_report(op->reports, RPT_ERROR_INVALID_INPUT, "Expected module.ComponentName");
		return OPERATOR_CANCELLED;
	}
	*classname++ = '\0';

	BLI_strncpy(old_module, pc->module, sizeof(old_module));
	BLI_strncpy(old_name, pc->name, sizeof(old_name));
	BLI_strncpy(pc->module, import, sizeof(pc->module));
	BLI_strncpy(pc->name, classname, sizeof(pc->name));

	/* Only the names are needed; reload frees the original list items. */
	BLI_duplicatelist(&old_props, &pc->properties);

	/* Properties with the same name and type keep their values. */
	if (!BKE_python_component_reload(pc, op->reports, C)) {
		BLI_freelistN(&old_props);
		BLI_strncpy(pc->module, old_module, sizeof(pc->module));
		BLI_strncpy(pc->name, old_name, sizeof(pc->name));
		return OPERATOR_CANCELLED;
	}

	/* A different script: apply its "requires" and Editor.on_attach. */
	if (!STREQ(old_module, pc->module) || !STREQ(old_name, pc->name)) {
		component_attach_keeping_values(ob, pc, &old_props);
	}
	BLI_freelistN(&old_props);
	WM_event_add_notifier(C, NC_LOGIC, NULL);

	return OPERATOR_FINISHED;
}

static int component_change_script_invoke(bContext *C, wmOperator *op, const wmEvent *event)
{
	Object *ob = CTX_data_active_object(C);
	PythonComponent *pc = ob ? BLI_findlink(&ob->components, RNA_int_get(op->ptr, "index")) : NULL;
	char import[FILE_MAX];

	if (!pc) {
		return OPERATOR_CANCELLED;
	}

	BLI_snprintf(import, sizeof(import), "%s.%s", pc->module, pc->name);
	RNA_string_set(op->ptr, "component_name", import);

	return component_new_invoke(C, op, event);
}

static void LOGIC_OT_python_component_change_script(wmOperatorType *ot)
{
	PropertyRNA *prop;

	/* identifiers */
	ot->name = "Change Component Script";
	ot->description = "Point this component to another script, keeping the values of matching properties";
	ot->idname = "LOGIC_OT_python_component_change_script";

	/* api callbacks */
	ot->exec = component_change_script_exec;
	ot->invoke = component_change_script_invoke;
	ot->poll = ED_operator_object_active_editable;

	/* flags */
	ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO;

	/* properties */
	prop = RNA_def_int(ot->srna, "index", 0, 0, INT_MAX, "Index", "Component index to change", 0, INT_MAX);
	RNA_def_property_flag(prop, PROP_HIDDEN | PROP_SKIP_SAVE);
	prop = RNA_def_string(ot->srna, "component_name", "module.Component", FILE_MAX, "Component",
	                      "The component class name with module (module.ComponentName)");
	RNA_def_property_flag(prop, PROP_SKIP_SAVE);
}

static int component_move_up_exec(bContext* C, wmOperator* op)
{
	Object* ob = CTX_data_active_object(C);
	PythonComponent* p1, * p2 = NULL;
	int index = RNA_int_get(op->ptr, "index");

	if (!ob) {
		return OPERATOR_CANCELLED;
	}

	p1 = BLI_findlink(&ob->components, index);

	if (!p1 || index < 1) {
		return OPERATOR_CANCELLED;
	}

	p2 = BLI_findlink(&ob->components, index - 1);

	if (!p2) {
		return OPERATOR_CANCELLED;
	}

	BLI_listbase_swaplinks(&ob->components, p1, p2);

	WM_event_add_notifier(C, NC_LOGIC, NULL);

	return OPERATOR_FINISHED;
}

static bool component_move_up_poll(bContext* C)
{
	PointerRNA ptr = CTX_data_pointer_get_type(C, "component", &RNA_PythonComponent);
	Object* ob = CTX_data_active_object(C);

	if (!ob || ID_IS_LINKED(ob)) {
		return false;
	}

	// I believe this is for 3.0
	//if (ID_IS_OVERRIDE_LIBRARY(ob)) {
	//	CTX_wm_operator_poll_msg_set(
	//		C, "Cannot move component coming from linked data in a library override");
	//	return false;
	//}
	int count = BLI_listbase_count(&ob->components);
	int index = BLI_findindex(&ob->components, ptr.data);

	return index < count - 1;
}

static void LOGIC_OT_python_component_move_up(wmOperatorType* ot)
{
	/* identifiers */
	ot->name = "Move Component Up";
	ot->description = "Move Component Up";
	ot->idname = "LOGIC_OT_python_component_move_up";

	/* api callbacks */
	ot->exec = component_move_up_exec;
	ot->poll = component_move_up_poll;

	/* flags */
	ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO;

	/* properties */
	RNA_def_int(ot->srna, "index", 0, 0, INT_MAX, "Index", "Component index to move", 0, INT_MAX);
}

static bool component_move_down_poll(bContext* C)
{
	PointerRNA ptr = CTX_data_pointer_get_type(C, "component", &RNA_PythonComponent);
	Object* ob = CTX_data_active_object(C);

	if (!ob || ID_IS_LINKED(ob)) {
		return false;
	}

	//if (ID_IS_OVERRIDE_LIBRARY(ob)) {
	//	CTX_wm_operator_poll_msg_set(
	//		C, "Cannot move component coming from linked data in a library override");
	//	return false;
	//}

	int count = BLI_listbase_count(&ob->components);
	int index = BLI_findindex(&ob->components, ptr.data);

	return index < count - 1;
}

static int component_move_down_exec(bContext* C, wmOperator* op)
{
	Object* ob = CTX_data_active_object(C);
	PythonComponent* p1, * p2 = NULL;
	int index = RNA_int_get(op->ptr, "index");

	if (!ob) {
		return OPERATOR_CANCELLED;
	}

	p1 = BLI_findlink(&ob->components, index);

	if (!p1) {
		return OPERATOR_CANCELLED;
	}

	int count = BLI_listbase_count(&ob->components);

	if (index >= count - 1) {
		return OPERATOR_CANCELLED;
	}

	p2 = BLI_findlink(&ob->components, index + 1);

	if (!p2) {
		return OPERATOR_CANCELLED;
	}

	BLI_listbase_swaplinks(&ob->components, p1, p2);

	WM_event_add_notifier(C, NC_LOGIC, NULL);

	return OPERATOR_FINISHED;
}

static void LOGIC_OT_python_component_move_down(wmOperatorType* ot)
{
	/* identifiers */
	ot->name = "Move Component Down";
	ot->description = "Move Component Down";
	ot->idname = "LOGIC_OT_python_component_move_down";

	/* api callbacks */
	ot->exec = component_move_down_exec;
	ot->poll = component_move_down_poll;

	/* flags */
	ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO;

	/* properties */
	RNA_def_int(ot->srna, "index", 0, 0, INT_MAX, "Index", "Component index to move", 0, INT_MAX);
}

/* ************* "Then" Operator ************* */

/* actuators that report a completion (SCA_IActuator::SetEndReason) */
bool ED_logic_actuator_reports_finish(const bActuator *act)
{
	if (act->type == ACT_STEERING) {
		/* without Self Terminated it steers until a negative pulse */
		return act->data && (((bSteeringActuator *)act->data)->flag & ACT_STEERING_SELFTERMINATED);
	}
	if (act->type == ACT_VOICE) {
		/* Play finishes at the end of the recording; Record with Max Seconds when the time is up */
		return act->data && ELEM(((bVoiceActuator *)act->data)->mode, ACT_VOICE_PLAY, ACT_VOICE_RECORD);
	}
	return ELEM(act->type, ACT_WAIT, ACT_ACTION, ACT_SOUND, ACT_VIDEO);
}

static int actuator_then_exec(bContext *C, wmOperator *op)
{
	Object *ob = NULL;
	bActuator *act = edit_actuator_property_get(C, op, &ob);
	bSensor *sens;
	bActuatorSensor *as;
	bController *cont;
	int state_mask = 0;
	int bit;

	if (!act || !ED_logic_actuator_reports_finish(act)) {
		return OPERATOR_CANCELLED;
	}

	/* the new controller runs in the state of the controller that drives the actuator */
	for (cont = ob->controllers.first; cont && !state_mask; cont = cont->next) {
		for (int i = 0; i < cont->totlinks; i++) {
			if (cont->links[i] == act) {
				state_mask = cont->state_mask;
				break;
			}
		}
	}
	if (!state_mask) {
		for (bit = 0; bit < OB_MAX_STATES; bit++) {
			if (ob->state & (1 << bit)) {
				break;
			}
		}
		state_mask = (bit < OB_MAX_STATES) ? (1 << bit) : 1;
	}

	sens = new_sensor(SENS_ACTUATOR);
	as = sens->data;
	BLI_strncpy(as->name, act->name, sizeof(as->name));
	as->type = SENS_ACTUATOR_FINISHED;
	BLI_snprintf(sens->name, sizeof(sens->name), "%s %s", DATA_("Then"), act->name);
	BLI_addtail(&ob->sensors, sens);
	BLI_uniquename(&ob->sensors, sens, DATA_("Sensor"), '.', offsetof(bSensor, name), sizeof(sens->name));

	cont = new_controller(CONT_LOGIC_AND);
	BLI_strncpy(cont->name, sens->name, sizeof(cont->name));
	cont->state_mask = state_mask;
	BLI_addtail(&ob->controllers, cont);
	BLI_uniquename(&ob->controllers, cont, DATA_("Controller"), '.', offsetof(bController, name), sizeof(cont->name));

	link_logicbricks((void **)&cont, (void ***)&(sens->links), &sens->totlinks, sizeof(bController *));

	ob->scaflag |= OB_SHOWSENS | OB_SHOWCONT;

	WM_event_add_notifier(C, NC_LOGIC, NULL);

	return OPERATOR_FINISHED;
}

static int actuator_then_invoke(bContext *C, wmOperator *op, const wmEvent *UNUSED(event))
{
	if (edit_actuator_invoke_properties(C, op)) {
		return actuator_then_exec(C, op);
	}
	return OPERATOR_CANCELLED;
}

static void LOGIC_OT_actuator_then(wmOperatorType *ot)
{
	ot->name = "Then";
	ot->description = "Add an Actuator sensor in Finished mode for this actuator, linked to a new And controller: "
	                  "link the controller to the actuators that run when this one finishes";
	ot->idname = "LOGIC_OT_actuator_then";

	ot->invoke = actuator_then_invoke;
	ot->exec = actuator_then_exec;
	ot->poll = edit_actuator_poll;

	/* flags */
	ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO | OPTYPE_INTERNAL;
	edit_actuator_properties(ot);
}

/* ************************* */

void ED_operatortypes_logic(void)
{
	WM_operatortype_append(LOGIC_OT_sensor_remove);
	WM_operatortype_append(LOGIC_OT_sensor_add);
	WM_operatortype_append(LOGIC_OT_sensor_move);
	WM_operatortype_append(LOGIC_OT_controller_remove);
	WM_operatortype_append(LOGIC_OT_controller_add);
	WM_operatortype_append(LOGIC_OT_controller_move);
	WM_operatortype_append(LOGIC_OT_actuator_remove);
	WM_operatortype_append(LOGIC_OT_filter2d_property_add);
	WM_operatortype_append(LOGIC_OT_actuator_add);
	WM_operatortype_append(LOGIC_OT_actuator_move);
	WM_operatortype_append(LOGIC_OT_actuator_then);

	WM_operatortype_append(LOGIC_OT_python_component_register);
	WM_operatortype_append(LOGIC_OT_python_component_create);
	WM_operatortype_append(LOGIC_OT_python_component_remove);
	WM_operatortype_append(LOGIC_OT_python_component_reload);
	WM_operatortype_append(LOGIC_OT_python_component_change_script);
	WM_operatortype_append(LOGIC_OT_python_component_move_up);
	WM_operatortype_append(LOGIC_OT_python_component_move_down);
	WM_operatortype_append(LOGIC_OT_view_all);
}
