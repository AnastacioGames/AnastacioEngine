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

/** \file RAS_BucketManager.h
 *  \ingroup bgerast
 */

#ifndef __RAS_BUCKETMANAGER_H__
#define __RAS_BUCKETMANAGER_H__

#include "RAS_MaterialBucket.h"

#include <vector>

class RAS_OffScreen;
class SCA_IScene;

class RAS_BucketManager : public mt::SimdClassAllocator
{
public:
	typedef std::vector<RAS_MaterialBucket *> BucketList;

	/** Set by the game engine around one camera's RAS_TEXTURED draw: called once after the solid
	 * buckets and before the alpha ones (world clouds drawn under the transparent objects).
	 * nullptr = nothing to do. hasAlpha: some transparent bucket is about to draw. */
	static void (*BeforeAlphaHook)(RAS_Rasterizer *rasty, RAS_OffScreen *offScreen, bool hasAlpha, void *data);
	static void *BeforeAlphaData;

	class SortedMeshSlot
	{
	public:
		/// depth
		float m_z;

		union {
			RAS_MeshSlot *m_ms;
			RAS_MeshSlotUpwardNode *m_node;
		};

		SortedMeshSlot() = default;
		SortedMeshSlot(RAS_MeshSlot *ms, const mt::vec3& pnorm);
		SortedMeshSlot(RAS_MeshSlotUpwardNode *node, const mt::vec3& pnorm);
	};

	struct backtofront
	{
		bool operator()(const SortedMeshSlot &a, const SortedMeshSlot &b);
	};
	struct fronttoback
	{
		bool operator()(const SortedMeshSlot &a, const SortedMeshSlot &b);
	};

protected:
	enum BucketType {
		SOLID_BUCKET = 0,
		ALPHA_BUCKET,
		SOLID_INSTANCING_BUCKET,
		ALPHA_INSTANCING_BUCKET,
		ALPHA_DEPTH_BUCKET,
		ALPHA_DEPTH_INSTANCING_BUCKET,
		/* Subset of ALPHA_DEPTH_BUCKET/ALPHA_DEPTH_INSTANCING_BUCKET restricted to true cutout
		 * materials (Clip/Alpha-to-Coverage). Used only to drive the Z-prepass, which writes
		 * real hardware depth per fragment -- safe for binary-alpha cutout materials, but wrong
		 * for smooth alpha-blended ones (see Renderbuckets()/FindBucket()). Kept separate from
		 * the broader ALPHA_DEPTH_BUCKET so the older soft-particle depth-texture trigger
		 * (UpdateGlobalDepthTexture(), which historically fires for ANY "Depth Transparency"
		 * material, cutout or not) keeps its original, wider behavior. */
		SOLID_SHADOW_BUCKET,
		ALPHA_SHADOW_BUCKET,
		SOLID_SHADOW_INSTANCING_BUCKET,
		ALPHA_SHADOW_INSTANCING_BUCKET,
		/* Alpha blended casters with Colored Shadows: kept out of the depth pass and drawn in the
		 * shadow color pass (RAS_Rasterizer::SetShadowColorPass) with their own shader. */
		COLOR_SHADOW_BUCKET,
		COLOR_SHADOW_INSTANCING_BUCKET,
		ALL_BUCKET,
		NUM_BUCKET_TYPE,
	};

	BucketList m_buckets[NUM_BUCKET_TYPE];
	/// Buckets with a visible mesh slot in the current pass (see RAS_MaterialBucket::MarkActive).
	BucketList m_activeBuckets;

	/// Scene option "Depth Pre-Pass": draw the solid buckets once with depth only before the color pass.
	bool m_depthPrepass = false;

	RAS_ManagerNodeData m_nodeData;
	RAS_ManagerDownwardNode m_downwardNode;
	RAS_ManagerUpwardNode m_upwardNode;

	struct TextData
	{
		RAS_MaterialBucket *m_bucket;
		RAS_DisplayArrayBucket *m_arrayBucket;
	} m_text;

public:

	/** Initialize bucket manager and create material bucket for the text material.
	 * \param textMaterial The material used to render texts.
	 */
	RAS_BucketManager(RAS_IMaterial *textMaterial);
	virtual ~RAS_BucketManager();

	void SetDepthPrepass(bool enable) { m_depthPrepass = enable; }

	void Renderbuckets(RAS_Rasterizer::DrawType drawingMode, const mt::mat3x4& cameratrans, RAS_Rasterizer *rasty,
			RAS_OffScreen *offScreen);

	RAS_MaterialBucket *FindBucket(RAS_IMaterial *material, bool &bucketCreated);
	RAS_DisplayArrayBucket *GetTextDisplayArrayBucket() const;

	/// True when some material casts a colored shadow (see COLOR_SHADOW_BUCKET).
	bool HasColorShadowBuckets() const;

	void ReloadMaterials(RAS_IMaterial *material = nullptr);

	// freeing scenes only
	void RemoveMaterial(RAS_IMaterial *mat);

	/// True when the bucket is drawn by this manager.
	bool Owns(const RAS_MaterialBucket *bucket) const;

	// for merging
	void Merge(RAS_BucketManager *other, SCA_IScene *scene);

private:
	void PrepareBuckets(RAS_Rasterizer *rasty, BucketType bucketType);
	/// Which Clip / Alpha-to-Coverage materials RenderBasicBuckets draws (depth pre-pass split).
	enum CutoutFilter {
		CUTOUT_ALL = 0,
		/// Pre-pass: every material except the cutouts that can not stop after their alpha.
		CUTOUT_PREPASS,
		/// Color pass: every material except the cutouts already in the pre-pass.
		CUTOUT_NOT_PREPASSED,
		/// Color pass of the cutouts in the pre-pass (GL_EQUAL, no alpha test).
		CUTOUT_ONLY_PREPASSED
	};
	void RenderBasicBuckets(RAS_Rasterizer *rasty, BucketType bucketType, CutoutFilter filter = CUTOUT_ALL);
	void RenderSortedBuckets(RAS_Rasterizer *rasty, BucketType bucketType);
};

#endif // __RAS_BUCKETMANAGER_H__
