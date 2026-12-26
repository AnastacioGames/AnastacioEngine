/*
 * ***** BEGIN GPL LICENSE BLOCK *****
 *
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
 * The Original Code is Copyright (C) 2001-2002 by NaN Holding BV.
 * All rights reserved.
 *
 * The Original Code is: all of this file.
 *
 * Contributor(s): none yet.
 *
 * ***** END GPL LICENSE BLOCK *****
 */

/** \file gameengine/Converter/BL_ArmatureObject.cpp
 *  \ingroup bgeconv
 */

#include "MEM_guardedalloc.h"
#include "BLI_listbase.h"
#include "BLI_math.h"
#include "BLI_ghash.h"
#include "BKE_action.h"
#include "BKE_armature.h"
#include "BKE_object.h"
#include "BKE_library.h"
#include "BKE_global.h"
#include "BKE_constraint.h"
#include "DNA_armature_types.h"
#include "DNA_actuator_types.h"
#include "RNA_access.h"

extern "C" {
#  include "BKE_animsys.h"
}

#include "BL_ArmatureObject.h"
#include "BL_ActionActuator.h"
#include "BL_Action.h"
#include "BL_SceneConverter.h"
#include "KX_Globals.h"
#include "KX_KetsjiEngine.h"

#include "RAS_DebugDraw.h"

#include "EXP_ListWrapper.h"

#include "CM_Message.h"

/**
 * Move here pose function for game engine so that we can mix with GE objects
 * Principle is as follow:
 * Use Blender structures so that BKE_pose_where_is can be used unchanged
 * Copy the constraint so that they can be enabled/disabled/added/removed at runtime
 * Don't copy the constraints for the pose used by the Action actuator, it does not need them.
 * Scan the constraint structures so that the KX equivalent of target objects are identified and
 * stored in separate list.
 * When it is about to evaluate the pose, set the KX object position in the obmat of the corresponding
 * Blender objects and restore after the evaluation.
 */
static void game_copy_pose(bPose **dst, bPose *src, int copy_constraint)
{
	/* The game engine copies the current armature pose and then swaps
	 * the object pose pointer. this makes it possible to change poses
	 * without affecting the original blender data. */

	if (!src) {
		*dst = nullptr;
		return;
	}
	else if (*dst == src) {
		CM_Warning("game_copy_pose source and target are the same");
		*dst = nullptr;
		return;
	}

	bPose *out = (bPose *)MEM_dupallocN(src);
	out->chanhash = nullptr;
	out->agroups.first = out->agroups.last = nullptr;
	out->ikdata = nullptr;
	out->ikparam = MEM_dupallocN(src->ikparam);
	out->flag |= POSE_GAME_ENGINE;
	BLI_duplicatelist(&out->chanbase, &src->chanbase);

	/* remap pointers */
	GHash *ghash = BLI_ghash_new(BLI_ghashutil_ptrhash, BLI_ghashutil_ptrcmp, "game_copy_pose gh");

	bPoseChannel *pchan = (bPoseChannel *)src->chanbase.first;
	bPoseChannel *outpchan = (bPoseChannel *)out->chanbase.first;
	for (; pchan; pchan = pchan->next, outpchan = outpchan->next) {
		BLI_ghash_insert(ghash, pchan, outpchan);
	}

	for (pchan = (bPoseChannel *)out->chanbase.first; pchan; pchan = pchan->next) {
		pchan->parent = (bPoseChannel *)BLI_ghash_lookup(ghash, pchan->parent);
		pchan->child = (bPoseChannel *)BLI_ghash_lookup(ghash, pchan->child);

		if (copy_constraint) {
			ListBase listb;
			// copy all constraint for backward compatibility
			// BKE_constraints_copy nullptrs listb, no need to make extern for this operation.
			BKE_constraints_copy(&listb, &pchan->constraints, false);
			pchan->constraints = listb;
		}
		else {
			BLI_listbase_clear(&pchan->constraints);
		}

		if (pchan->custom) {
			id_us_plus(&pchan->custom->id);
		}

		// fails to link, props are not used in the BGE yet.
#if 0
		if (pchan->prop) {
			pchan->prop = IDP_CopyProperty(pchan->prop);
		}
#endif
		pchan->prop = nullptr;
	}

	BLI_ghash_free(ghash, nullptr, nullptr);
	// set acceleration structure for channel lookup
	BKE_pose_channels_hash_make(out);
	*dst = out;
}

// Only allowed for Poses with identical channels.
static void game_blend_poses(bPose *dst, bPose *src, float srcweight, short mode)
{
	float dstweight;

	if (mode == BL_Action::ACT_BLEND_BLEND) {
		dstweight = 1.0f - srcweight;
	}
	else if (mode == BL_Action::ACT_BLEND_ADD) {
		dstweight = 1.0f;
	}
	else {
		dstweight = 1.0f;
	}

	bPoseChannel *schan = (bPoseChannel *)src->chanbase.first;
	for (bPoseChannel *dchan = (bPoseChannel *)dst->chanbase.first; dchan; dchan = (bPoseChannel *)dchan->next, schan = (bPoseChannel *)schan->next) {
		// always blend on all channels since we don't know which one has been set
		/* quat interpolation done separate */
		if (schan->rotmode == ROT_MODE_QUAT) {
			float dquat[4], squat[4];

			copy_qt_qt(dquat, dchan->quat);
			copy_qt_qt(squat, schan->quat);
			// Normalize quaternions so that interpolation/multiplication result is correct.
			normalize_qt(dquat);
			normalize_qt(squat);

			if (mode == BL_Action::ACT_BLEND_BLEND) {
				interp_qt_qtqt(dchan->quat, dquat, squat, srcweight);
			}
			else {
				mul_fac_qt_fl(squat, srcweight);
				mul_qt_qtqt(dchan->quat, dquat, squat);
			}

			normalize_qt(dchan->quat);
		}

		for (unsigned short i = 0; i < 3; i++) {
			/* blending for loc and scale are pretty self-explanatory... */
			dchan->loc[i] = (dchan->loc[i] * dstweight) + (schan->loc[i] * srcweight);
			dchan->size[i] = 1.0f + ((dchan->size[i] - 1.0f) * dstweight) +
									((schan->size[i] - 1.0f) * srcweight);

			/* euler-rotation interpolation done here instead... */
			// FIXME: are these results decent?
			if (schan->rotmode) {
				dchan->eul[i] = (dchan->eul[i] * dstweight) + (schan->eul[i] * srcweight);
			}
		}
		for (bConstraint *dcon = (bConstraint *)dchan->constraints.first, 
						 *scon = (bConstraint *)schan->constraints.first;
		     dcon && scon;
		     dcon = dcon->next, scon = scon->next)
		{
			/* no 'add' option for constraint blending */
			dcon->enforce = dcon->enforce * (1.0f - srcweight) + scon->enforce * srcweight;
		}
	}

	/* this pose is now in src time */
	dst->ctime = src->ctime;
}

/* Game copy of an armature object and its armature data. It stays out of G.main: there each copy
 * paid the unique-name search of new_id over every object of the game (~1 ms with ~5000 objects)
 * and, in an async LibLoad, the conversion thread changed G.main lists at the same time as the
 * main thread. Like the old copy made in G.main, it is local and keeps no user of the source data. */
static ID *CopyGameArmatureID(const ID *id)
{
	ID *copy = nullptr;
	BKE_id_copy_ex(G.main, id, &copy, LIB_ID_CREATE_NO_MAIN | LIB_ID_CREATE_NO_USER_REFCOUNT, false);
	copy->lib = nullptr;
	copy->tag &= ~(LIB_TAG_INDIRECT | LIB_TAG_EXTERN);
	return copy;
}

/* The AnimData copy (actions, NLA strips) adds users even with LIB_ID_CREATE_NO_USER_REFCOUNT:
 * release them with the AnimData, as the old free in G.main did, before freeing the copy. */
static void FreeGameArmatureID(ID *id)
{
	/* The copied logic bricks took no user of their action or sound (NO_USER_REFCOUNT), but freeing
	 * an actuator always releases one: forget the pointers so the source data keeps its users. */
	if (GS(id->name) == ID_OB) {
		for (bActuator *act = (bActuator *)((Object *)id)->actuators.first; act; act = act->next) {
			if (act->data && act->type == ACT_ACTION) {
				((bActionActuator *)act->data)->act = nullptr;
			}
			else if (act->data && act->type == ACT_SOUND) {
				((bSoundActuator *)act->data)->sound = nullptr;
			}
		}
	}
	BKE_animdata_free(id, true);
	BKE_id_free(nullptr, id);
}

static Object *CopyGameArmature(const Object *ob)
{
	Object *copy = (Object *)CopyGameArmatureID(&ob->id);
	copy->data = CopyGameArmatureID((const ID *)ob->data);
	return copy;
}

BL_ArmatureObject::BL_ArmatureObject(void *sgReplicationInfo,
                                     SG_Callbacks callbacks,
                                     Object *armature,
                                     Scene *scene)
	:KX_GameObject(sgReplicationInfo, callbacks),
	m_scene(scene),
	m_lastframe(0.0),
	m_poseCache{nullptr, nullptr},
	m_cachedPose(nullptr),
	m_drawDebug(false),
	m_lastapplyframe(0.0),
	m_cullSkipFrames(0),
	m_posedOnce(false),
	m_boneRotOffsetsDirty(false)
{
	m_controlledConstraints = new EXP_ListValue<BL_ArmatureConstraint>();

	// Keep a copy of the original armature so we can fix drivers later
	m_origObjArma = armature;
	/* An armature never evaluated in Blender (e.g. created by a script in a scene that was not
	 * active when the file was saved) has no pose yet: build it like the depsgraph would. */
	if (!armature->pose) {
		BKE_pose_rebuild(armature, (bArmature *)armature->data);
	}
	m_objArma = CopyGameArmature(armature);
	// need this to get iTaSC working ok in the BGE
	m_objArma->pose->flag |= POSE_GAME_ENGINE;
	memcpy(m_obmat, m_objArma->obmat, sizeof(m_obmat));

	LoadChannels();
}

BL_ArmatureObject::~BL_ArmatureObject()
{
	m_poseChannels->Release();
	m_controlledConstraints->Release();
	animsys_pose_cache_free(&m_poseCache);

	if (m_objArma) {
		FreeGameArmatureID((ID *)m_objArma->data);
		// Avoid freeing m_objArma accessing the freed data.
		m_objArma->data = nullptr;
		FreeGameArmatureID(&m_objArma->id);
	}
}

void BL_ArmatureObject::LoadConstraints(BL_SceneConverter& converter)
{
	// first delete any existing constraint (should not have any)
	m_controlledConstraints->ReleaseAndRemoveAll();

	// list all the constraint and convert them to BL_ArmatureConstraint
	// get the persistent pose structure

	// and locate the constraint
	for (bPoseChannel *pchan = (bPoseChannel *)m_objArma->pose->chanbase.first; pchan; pchan = pchan->next) {
		for (bConstraint *pcon = (bConstraint *)pchan->constraints.first; pcon; pcon = pcon->next) {
			if (pcon->flag & CONSTRAINT_DISABLE) {
				continue;
			}
			// which constraint should we support?
			switch (pcon->type) {
				case CONSTRAINT_TYPE_TRACKTO:
				case CONSTRAINT_TYPE_DAMPTRACK:
				case CONSTRAINT_TYPE_KINEMATIC:
				case CONSTRAINT_TYPE_ROTLIKE:
				case CONSTRAINT_TYPE_LOCLIKE:
				case CONSTRAINT_TYPE_MINMAX:
				case CONSTRAINT_TYPE_SIZELIKE:
				case CONSTRAINT_TYPE_LOCKTRACK:
				case CONSTRAINT_TYPE_STRETCHTO:
				case CONSTRAINT_TYPE_CLAMPTO:
				case CONSTRAINT_TYPE_TRANSFORM:
				case CONSTRAINT_TYPE_DISTLIMIT:
				case CONSTRAINT_TYPE_TRANSLIKE:
				{
					const bConstraintTypeInfo *cti = BKE_constraint_typeinfo_get(pcon);
					KX_GameObject *gametarget = nullptr;
					KX_GameObject *gamesubtarget = nullptr;
					if (cti && cti->get_constraint_targets) {
						ListBase listb = { nullptr, nullptr };
						cti->get_constraint_targets(pcon, &listb);
						if (listb.first) {
							bConstraintTarget *target = (bConstraintTarget *)listb.first;
							if (target->tar && target->tar != m_objArma) {
								// only remember external objects, self target is handled automatically
								gametarget = converter.FindGameObject(target->tar);
							}
							if (target->next != nullptr) {
								// secondary target
								target = target->next;
								if (target->tar && target->tar != m_objArma) {
									// only track external object
									gamesubtarget = converter.FindGameObject(target->tar);
								}
							}
						}
						if (cti->flush_constraint_targets) {
							cti->flush_constraint_targets(pcon, &listb, 1);
						}
					}
					BL_ArmatureConstraint *constraint = new BL_ArmatureConstraint(this, pchan, pcon, gametarget, gamesubtarget);
					m_controlledConstraints->Add(constraint);
				}
			}
		}
	}
}

size_t BL_ArmatureObject::GetConstraintNumber() const
{
	return m_controlledConstraints->GetCount();
}

BL_ArmatureConstraint *BL_ArmatureObject::GetConstraint(const std::string& posechannel, const std::string& constraintname)
{
	return m_controlledConstraints->FindIf(
		[&posechannel, &constraintname](BL_ArmatureConstraint *constraint) {
		return constraint->Match(posechannel, constraintname);
	});
}

BL_ArmatureConstraint *BL_ArmatureObject::GetConstraint(const std::string& posechannelconstraint)
{
	return static_cast<BL_ArmatureConstraint *>(m_controlledConstraints->FindValue(posechannelconstraint));
}

BL_ArmatureConstraint *BL_ArmatureObject::GetConstraint(int index)
{
	return static_cast<BL_ArmatureConstraint *>(m_controlledConstraints->GetValue(index));
}

/* this function is called to populate the m_poseChannels list */
void BL_ArmatureObject::LoadChannels()
{
	m_poseChannels = new EXP_ListValue<BL_ArmatureChannel>();
	for (bPoseChannel *pchan = (bPoseChannel *)m_objArma->pose->chanbase.first; pchan; pchan = (bPoseChannel *)pchan->next) {
		BL_ArmatureChannel *channel = new BL_ArmatureChannel(this, pchan);
		m_poseChannels->Add(channel);
	}
}

size_t BL_ArmatureObject::GetChannelNumber() const
{
	return m_poseChannels->GetCount();
}

BL_ArmatureChannel *BL_ArmatureObject::GetChannel(bPoseChannel *pchan)
{
	return m_poseChannels->FindIf([&pchan](BL_ArmatureChannel *channel) {
		return channel->m_posechannel == pchan;
	});
}

BL_ArmatureChannel *BL_ArmatureObject::GetChannel(const std::string& str)
{
	return static_cast<BL_ArmatureChannel *>(m_poseChannels->FindValue(str));
}

BL_ArmatureChannel *BL_ArmatureObject::GetChannel(int index)
{
	if (index < 0 || index >= m_poseChannels->GetCount()) {
		return nullptr;
	}
	return static_cast<BL_ArmatureChannel *>(m_poseChannels->GetValue(index));
}

EXP_Value *BL_ArmatureObject::GetReplica()
{
	BL_ArmatureObject *replica = new BL_ArmatureObject(*this);
	replica->ProcessReplica();
	return replica;
}

void BL_ArmatureObject::ProcessReplica()
{
	KX_GameObject::ProcessReplica();

	// Replicate each constraints.
	m_controlledConstraints = static_cast<EXP_ListValue<BL_ArmatureConstraint> *>(m_controlledConstraints->GetReplica());

	m_objArma = CopyGameArmature(m_objArma);
	// The bindings belong to the original: forget them without freeing.
	BLI_listbase_clear(&m_poseCache);
	m_cachedPose = nullptr;

	LoadChannels();
	// A new copy (addObject) has new child meshes, still culled until the first render.
	m_posedOnce = false;
}

int BL_ArmatureObject::GetGameObjectType() const
{
	return OBJ_ARMATURE;
}

void BL_ArmatureObject::ReParentLogic()
{
	for (BL_ArmatureConstraint *constraint : m_controlledConstraints) {
		constraint->ReParent(this);
	}
	KX_GameObject::ReParentLogic();
}

void BL_ArmatureObject::Relink(std::map<SCA_IObject *, SCA_IObject *>& obj_map)
{
	for (BL_ArmatureConstraint *constraint : m_controlledConstraints) {
		constraint->Relink(obj_map);
	}
	KX_GameObject::Relink(obj_map);
}

bool BL_ArmatureObject::UnlinkObject(SCA_IObject *clientobj)
{
	// clientobj is being deleted, make sure we don't hold any reference to it
	bool res = false;
	for (BL_ArmatureConstraint *constraint : m_controlledConstraints) {
		res |= constraint->UnlinkObject(clientobj);
	}
	return res;
}

void BL_ArmatureObject::ApplyPose() // TODO: bouger dans SetPoseByAction ?
{
	if (m_lastapplyframe != m_lastframe) {
		// update the constraint if any, first put them all off so that only the active ones will be updated
		for (BL_ArmatureConstraint *constraint : m_controlledConstraints) {
			constraint->UpdateTarget();
		}
		// update ourself
		UpdateBlenderObjectMatrix(m_objArma);
		BKE_pose_where_is(m_scene, m_objArma);
		// restore ourself
		memcpy(m_objArma->obmat, m_obmat, sizeof(m_obmat)); // TODO: Pourquoi restorer ?
		m_lastapplyframe = m_lastframe;
	}
}

static void pchan_get_quat(const bPoseChannel *pchan, float r_quat[4])
{
	if (pchan->rotmode == ROT_MODE_QUAT) {
		normalize_qt_qt(r_quat, pchan->quat);
	}
	else if (pchan->rotmode == ROT_MODE_AXISANGLE) {
		axis_angle_to_quat(r_quat, pchan->rotAxis, pchan->rotAngle);
	}
	else {
		eulO_to_quat(r_quat, pchan->eul, pchan->rotmode);
	}
}

static void pchan_set_quat(bPoseChannel *pchan, const float quat[4])
{
	if (pchan->rotmode == ROT_MODE_QUAT) {
		copy_qt_qt(pchan->quat, quat);
	}
	else if (pchan->rotmode == ROT_MODE_AXISANGLE) {
		quat_to_axis_angle(pchan->rotAxis, &pchan->rotAngle, quat);
	}
	else {
		quat_to_eulO(pchan->eul, pchan->rotmode, quat);
	}
}

void BL_ArmatureObject::RestoreBoneRotationBases()
{
	// Undo last frame's offset before the actions run: an action that blends or adds onto the
	// current pose would otherwise start from the turned bone and the turn would pile up (the
	// pilot head spun all the way around).
	for (std::pair<const std::string, BoneRotationOffset>& item : m_boneRotOffsets) {
		BoneRotationOffset& o = item.second;
		if (!o.hasWritten) {
			continue;
		}
		bPoseChannel *pchan = BKE_pose_channel_find_name(m_objArma->pose, item.first.c_str());
		if (!pchan) {
			continue;
		}
		float cur[4];
		pchan_get_quat(pchan, cur);
		if (equals_v4v4(cur, o.written)) {
			pchan_set_quat(pchan, o.base);
		}
	}
}

void BL_ArmatureObject::ApplyBoneRotationOffsets(double curtime)
{
	if (m_boneRotOffsets.empty() && !m_boneRotOffsetsDirty) {
		return;
	}
	bool changed = m_boneRotOffsetsDirty;
	m_boneRotOffsetsDirty = false;

	for (std::pair<const std::string, BoneRotationOffset>& item : m_boneRotOffsets) {
		bPoseChannel *pchan = BKE_pose_channel_find_name(m_objArma->pose, item.first.c_str());
		if (!pchan) {
			continue;
		}
		BoneRotationOffset& o = item.second;
		float cur[4];
		pchan_get_quat(pchan, cur);
		// The channel still holds what we wrote: no action touched it, keep the old base.
		if (!(o.hasWritten && equals_v4v4(cur, o.written))) {
			copy_qt_qt(o.base, cur);
		}
		float out[4];
		mul_qt_qtqt(out, o.base, o.offset);
		pchan_set_quat(pchan, out);
		float readback[4];
		pchan_get_quat(pchan, readback);
		if (!o.hasWritten || !equals_v4v4(readback, o.written)) {
			changed = true;
		}
		copy_qt_qt(o.written, readback);
		o.hasWritten = true;
	}

	if (changed) {
		UpdateTimestep(curtime);
	}
}

void BL_ArmatureObject::SetPoseByAction(bAction *action, float localtime)
{
	PointerRNA ptrrna;
	RNA_id_pointer_create(&m_objArma->id, &ptrrna);

	/* RANGE_ANIM_NOBIND=1 keeps the uncached path, to compare both. */
	static const bool noCache = (getenv("RANGE_ANIM_NOBIND") != nullptr);
	bPose *pose = m_objArma->pose;
	if (noCache || !pose || (pose->flag & POSE_RECALC)) {
		animsys_pose_cache_free(&m_poseCache);
		animsys_evaluate_action(&ptrrna, action, nullptr, localtime);
		return;
	}
	if (pose != m_cachedPose) {
		animsys_pose_cache_free(&m_poseCache);
		m_cachedPose = pose;
	}

	animsys_evaluate_action_pose_cached(&ptrrna, action, localtime, &m_poseCache);
}

void BL_ArmatureObject::BlendInPose(bPose *blend_pose, float weight, short mode)
{
	game_blend_poses(m_objArma->pose, blend_pose, weight, mode);
}

bool BL_ArmatureObject::UpdateTimestep(double curtime)
{
	if (curtime != m_lastframe) {
		/* Compute the timestep for the underlying IK algorithm,
		 * in the GE, we use ctime to store the timestep.
		 */
		m_objArma->pose->ctime = (float)(curtime - m_lastframe);
		m_lastframe = curtime;

		// Bone children used to reschedule themselves forever because the relation had
		// no way to know whether this pose would advance. The timestep is that signal:
		// wake only those children when an action, constraint actuator or Python update()
		// actually requests a new pose.
		for (SG_Node *child : GetNode()->GetChildren()) {
			SG_ParentRelation *relation = child->GetParentRelation();
			if (relation && relation->NeedsParentUpdate()) {
				child->SetModified();
			}
		}
	}

	return false;
}

Object *BL_ArmatureObject::GetArmatureObject()
{
	return m_objArma;
}
Object *BL_ArmatureObject::GetOrigArmatureObject()
{
	return m_origObjArma;
}

int BL_ArmatureObject::GetVertDeformType() const
{
	return ((bArmature *)m_objArma->data)->gevertdeformer;
}

int BL_ArmatureObject::GetCullingMethod() const
{
	return ((bArmature*)m_objArma->data)->gearmculling;
}

/* Keep this short: if a culled armature stays frozen too long, an action that moves a limb back
 * into view (without the root itself moving) could never un-cull it, since the AABB it's tested
 * against follows the last applied pose (see KX_Scene.cpp, anim_needs_update). */
static const unsigned short CULL_SKIP_FORCE_INTERVAL = 15;

bool BL_ArmatureObject::TickCullSkip()
{
	/* Child meshes of a just added armature count as culled until the first render tests them:
	 * without this the first frame skipped the pose and drew the rest pose (T) for one frame. */
	if (!m_posedOnce) {
		return true;
	}
	if (++m_cullSkipFrames >= CULL_SKIP_FORCE_INTERVAL) {
		m_cullSkipFrames = 0;
		return true;
	}
	return false;
}

void BL_ArmatureObject::ResetCullSkip()
{
	m_cullSkipFrames = 0;
	m_posedOnce = true;
}

void BL_ArmatureObject::GetPose(bPose **pose) const
{
	/* If the caller supplies a null pose, create a new one. */
	/* Otherwise, copy the armature's pose channels into the caller-supplied pose */

	if (!*pose) {
		/* probably not to good of an idea to
		 * duplicate everything, but it clears up
		 * a crash and memory leakage when
		 * &BL_ActionActuator::m_pose is freed
		 */
		game_copy_pose(pose, m_objArma->pose, 0);
	}
	else {
		if (*pose == m_objArma->pose) {
			// no need to copy if the pointers are the same
			return;
		}

		extract_pose_from_pose(*pose, m_objArma->pose);
	}
}

bPose *BL_ArmatureObject::GetPose() const
{
	return m_objArma->pose;
}

double BL_ArmatureObject::GetLastFrame()
{
	return m_lastframe;
}

bool BL_ArmatureObject::GetBoneTransform(Bone *bone, mt::mat3x4& trans)
{
	ApplyPose();
	bPoseChannel *pchan = BKE_pose_channel_find_name(m_objArma->pose, bone->name);
	if (pchan) {
		trans = mt::mat3x4(mt::vec3(pchan->pose_mat[0]), mt::vec3(pchan->pose_mat[1]),
		                   mt::vec3(pchan->pose_mat[2]), mt::vec3(pchan->pose_mat[3]));
	}

	return (pchan != nullptr);
}

bool BL_ArmatureObject::GetDrawDebug() const
{
	return m_drawDebug;
}

void BL_ArmatureObject::DrawDebug(RAS_DebugDraw& debugDraw)
{
	const mt::vec3& scale = NodeGetWorldScaling();
	const mt::mat3& rot = NodeGetWorldOrientation();
	const mt::vec3& pos = NodeGetWorldPosition();

	for (bPoseChannel *pchan = (bPoseChannel *)m_objArma->pose->chanbase.first; pchan; pchan = pchan->next) {
		mt::vec3 head = rot * (mt::vec3(pchan->pose_head) * scale) + pos;
		mt::vec3 tail = rot * (mt::vec3(pchan->pose_tail) * scale) + pos;
		debugDraw.DrawLine(tail, head, mt::vec4(1.0f, 0.0f, 0.0f, 1.0f));
	}
	m_drawDebug = false;
}

float BL_ArmatureObject::GetBoneLength(Bone *bone) const
{
	return (float)(mt::vec3(bone->head) - mt::vec3(bone->tail)).Length();
}

#ifdef WITH_PYTHON

// PYTHON

PyTypeObject BL_ArmatureObject::Type = {
	PyVarObject_HEAD_INIT(nullptr, 0)
	"BL_ArmatureObject",
	sizeof(EXP_PyObjectPlus_Proxy),
	0,
	py_base_dealloc,
	0,
	0,
	0,
	0,
	py_base_repr,
	0,
	&KX_GameObject::Sequence,
	&KX_GameObject::Mapping,
	0, 0, 0,
	nullptr,
	nullptr,
	0,
	Py_TPFLAGS_DEFAULT | Py_TPFLAGS_BASETYPE,
	0, 0, 0, 0, 0, 0, 0,
	Methods,
	0,
	0,
	&KX_GameObject::Type,
	0, 0, 0, 0, 0, 0,
	py_base_new
};

PyMethodDef BL_ArmatureObject::Methods[] = {
	EXP_PYMETHODTABLE_NOARGS(BL_ArmatureObject, update),
	EXP_PYMETHODTABLE_NOARGS(BL_ArmatureObject, draw),
	EXP_PYMETHODTABLE_VARARGS(BL_ArmatureObject, setBoneRotationOffset),
	EXP_PYMETHODTABLE_VARARGS(BL_ArmatureObject, clearBoneRotationOffset),
	{nullptr, nullptr} //Sentinel
};

PyAttributeDef BL_ArmatureObject::Attributes[] = {

	EXP_PYATTRIBUTE_RO_FUNCTION("constraints",       BL_ArmatureObject, pyattr_get_constraints),
	EXP_PYATTRIBUTE_RO_FUNCTION("channels",      BL_ArmatureObject, pyattr_get_channels),
	EXP_PYATTRIBUTE_NULL //Sentinel
};

PyObject *BL_ArmatureObject::pyattr_get_constraints(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
	BL_ArmatureObject *self = static_cast<BL_ArmatureObject *>(self_v);
	return self->m_controlledConstraints->GetProxy();
}

PyObject *BL_ArmatureObject::pyattr_get_channels(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
	BL_ArmatureObject *self = static_cast<BL_ArmatureObject *>(self_v);
	return self->m_poseChannels->GetProxy();
}

EXP_PYMETHODDEF_DOC_NOARGS(BL_ArmatureObject, update,
                           "update()\n"
                           "Make sure that the armature will be updated on next graphic frame.\n"
                           "This is automatically done if a KX_ArmatureActuator with mode run is active\n"
                           "or if an action is playing. This function is useful in other cases.\n")
{
	UpdateTimestep(KX_GetActiveEngine()->GetFrameTime());
	Py_RETURN_NONE;
}

EXP_PYMETHODDEF_DOC_NOARGS(BL_ArmatureObject, draw,
                           "Draw Debug Armature")
{
	/* Armature bones are updated later, so we only set to true a flag
	 * to request a debug draw later in ApplyPose after updating bones. */
	m_drawDebug = true;
	Py_RETURN_NONE;
}

EXP_PYMETHODDEF_DOC_VARARGS(BL_ArmatureObject, setBoneRotationOffset,
                            "setBoneRotationOffset(bone, rotation)\n"
                            "Extra rotation for a bone on top of the playing actions, in the bone's local space.\n"
                            "rotation: euler XYZ (3 floats, radians) or quaternion (4 floats, w x y z).\n"
                            "Stays until clearBoneRotationOffset().\n")
{
	const char *name;
	PyObject *pyrot;
	if (!PyArg_ParseTuple(args, "sO:setBoneRotationOffset", &name, &pyrot)) {
		return nullptr;
	}
	if (!BKE_pose_channel_find_name(m_objArma->pose, name)) {
		PyErr_Format(PyExc_ValueError, "setBoneRotationOffset: bone '%s' not found", name);
		return nullptr;
	}
	PyObject *seq = PySequence_Fast(pyrot, "setBoneRotationOffset: rotation must be a sequence");
	if (!seq) {
		return nullptr;
	}
	const Py_ssize_t n = PySequence_Fast_GET_SIZE(seq);
	float v[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	if (n != 3 && n != 4) {
		Py_DECREF(seq);
		PyErr_SetString(PyExc_ValueError, "setBoneRotationOffset: rotation needs 3 (euler) or 4 (quaternion) values");
		return nullptr;
	}
	for (Py_ssize_t i = 0; i < n; ++i) {
		v[i] = (float)PyFloat_AsDouble(PySequence_Fast_GET_ITEM(seq, i));
	}
	Py_DECREF(seq);
	if (PyErr_Occurred()) {
		return nullptr;
	}

	BoneRotationOffset& o = m_boneRotOffsets[name];
	if (n == 3) {
		eul_to_quat(o.offset, v);
	}
	else {
		normalize_qt_qt(o.offset, v);
	}
	m_boneRotOffsetsDirty = true;
	Py_RETURN_NONE;
}

EXP_PYMETHODDEF_DOC_VARARGS(BL_ArmatureObject, clearBoneRotationOffset,
                            "clearBoneRotationOffset(bone=None)\n"
                            "Removes the extra rotation of one bone, or of all bones.\n")
{
	const char *name = nullptr;
	if (!PyArg_ParseTuple(args, "|z:clearBoneRotationOffset", &name)) {
		return nullptr;
	}
	for (std::map<std::string, BoneRotationOffset>::iterator it = m_boneRotOffsets.begin(); it != m_boneRotOffsets.end();) {
		if (name && it->first != name) {
			++it;
			continue;
		}
		// No action rewrites the bone: put back the pose it had before the offset.
		bPoseChannel *pchan = BKE_pose_channel_find_name(m_objArma->pose, it->first.c_str());
		if (pchan && it->second.hasWritten) {
			float cur[4];
			pchan_get_quat(pchan, cur);
			if (equals_v4v4(cur, it->second.written)) {
				pchan_set_quat(pchan, it->second.base);
			}
		}
		it = m_boneRotOffsets.erase(it);
	}
	m_boneRotOffsetsDirty = true;
	Py_RETURN_NONE;
}

#endif // WITH_PYTHON
