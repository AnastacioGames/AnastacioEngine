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

/** \file BL_ArmatureObject.h
 *  \ingroup bgeconv
 */

#ifndef __BL_ARMATUREOBJECT_H__
#define __BL_ARMATUREOBJECT_H__

#include "KX_GameObject.h"

#include "DNA_listBase.h"
#include "BL_ArmatureConstraint.h"
#include "BL_ArmatureChannel.h"

#include <map>
#include <string>

struct bArmature;
struct Bone;
struct bPose;
struct bConstraint;
struct Object;
class RAS_DebugDraw;

class BL_ArmatureObject : public KX_GameObject
{
	Py_Header

protected:
	/// List element: BL_ArmatureConstraint.
	EXP_ListValue<BL_ArmatureConstraint> *m_controlledConstraints;
	/// List element: BL_ArmatureChannel.
	EXP_ListValue<BL_ArmatureChannel> *m_poseChannels;
	Object *m_objArma;
	Object *m_origObjArma;
	// Need for BKE_pose_where_is.
	Scene *m_scene;
	double m_lastframe;
	/** Pose bone bindings of the actions already played, see animsys_evaluate_action_pose_cached(). */
	ListBase m_poseCache;
	/** Pose the bindings point into. */
	const bPose *m_cachedPose;
	size_t m_constraintNumber;
	size_t m_channelNumber;
	/// Store the original armature object matrix.
	float m_obmat[4][4];
	/// Set to true to allow draw debug info for one frame, reset in DrawDebugArmature.
	bool m_drawDebug;

	double m_lastapplyframe;

	/// Consecutive frames skipped by anim_needs_update() (KX_Scene.cpp) while fully culled; forces
	/// a periodic full update so a frozen AABB can never hide the armature from view forever.
	unsigned short m_cullSkipFrames;
	/// False until the first pose update: anim_needs_update() must not skip it as culled.
	bool m_posedOnce;

	/// Extra rotation per bone (Python setBoneRotationOffset), applied after the actions and
	/// before the skinning. base/written let a frame without an action on the bone undo the
	/// previous offset instead of stacking it.
	struct BoneRotationOffset {
		float offset[4];
		float base[4];
		float written[4];
		bool hasWritten;
	};
	std::map<std::string, BoneRotationOffset> m_boneRotOffsets;
	bool m_boneRotOffsetsDirty;

public:
	BL_ArmatureObject(void *sgReplicationInfo,
	                  SG_Callbacks callbacks,
	                  Object *armature,
	                  Scene *scene);
	virtual ~BL_ArmatureObject();

	virtual EXP_Value *GetReplica();
	virtual void ProcessReplica();
	virtual int GetGameObjectType() const;
	virtual void ReParentLogic();
	virtual void Relink(std::map<SCA_IObject *, SCA_IObject *>& obj_map);
	virtual bool UnlinkObject(SCA_IObject *clientobj);

	double GetLastFrame();

	void GetPose(bPose **pose) const;
	/// Never edit this, only for accessing names.
	bPose *GetPose() const;
	void ApplyPose();
	void SetPoseByAction(bAction *action, float localtime);
	void BlendInPose(bPose *blend_pose, float weight, short mode);

	bool UpdateTimestep(double curtime);
	/// Applies the Python bone rotation offsets on top of the action pose (animation pass).
	void RestoreBoneRotationBases();
	void ApplyBoneRotationOffsets(double curtime);

	Object *GetArmatureObject();
	Object *GetOrigArmatureObject();
	int GetVertDeformType() const;
	int GetCullingMethod() const;
	/// Returns true (and resets the counter) once every CULL_SKIP_FORCE_INTERVAL calls.
	bool TickCullSkip();
	void ResetCullSkip();
	bool GetDrawDebug() const;
	void DrawDebug(RAS_DebugDraw& debugDraw);

	// for constraint python API
	void LoadConstraints(BL_SceneConverter& converter);
	size_t GetConstraintNumber() const;
	BL_ArmatureConstraint *GetConstraint(const std::string& posechannel, const std::string& constraint);
	BL_ArmatureConstraint *GetConstraint(const std::string& posechannelconstraint);
	BL_ArmatureConstraint *GetConstraint(int index);

	// for pose channel python API
	void LoadChannels();
	size_t GetChannelNumber() const;
	BL_ArmatureChannel *GetChannel(bPoseChannel *channel);
	BL_ArmatureChannel *GetChannel(const std::string& channel);
	BL_ArmatureChannel *GetChannel(int index);

	/// Retrieve the pose transform for the specified bone.
	/// Returns true on success.
	bool GetBoneTransform(Bone *bone, mt::mat3x4& trans);

	/// Returns the bone length.  The end of the bone is in the local y direction.
	float GetBoneLength(Bone *bone) const;

#ifdef WITH_PYTHON

	// PYTHON
	static PyObject *pyattr_get_constraints(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef);
	static PyObject *pyattr_get_channels(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef);
	EXP_PYMETHOD_DOC_NOARGS(BL_ArmatureObject, update);
	EXP_PYMETHOD_DOC_NOARGS(BL_ArmatureObject, draw);
	EXP_PYMETHOD_DOC_VARARGS(BL_ArmatureObject, setBoneRotationOffset);
	EXP_PYMETHOD_DOC_VARARGS(BL_ArmatureObject, clearBoneRotationOffset);

#endif  /* WITH_PYTHON */
};

#endif  /* __BL_ARMATUREOBJECT_H__ */
