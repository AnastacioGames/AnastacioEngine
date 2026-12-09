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
 * ***** END GPL LICENSE BLOCK *****
 */

/** \file gameengine/Ketsji/BL_BlenderShader.cpp
 *  \ingroup ketsji
 */

#include "KX_RenderProfileSample.h"

#include "DNA_material_types.h"
#include "DNA_scene_types.h"

extern "C" {
#  include "BKE_node.h"
}
#include "BKE_scene.h"

#include "CM_WorkCounters.h"

#include "GPU_material.h"
#include "GPU_shader.h"
#include "GPU_render_profile.h"
#include "GPU_extensions.h"

#include "BL_BlenderShader.h"

#include "RAS_BucketManager.h"
#include "RAS_Mesh.h"
#include "RAS_MeshUser.h"
#include "RAS_MeshSlot.h"
#include "RAS_BoundingBox.h"
#include "RAS_Deformer.h"
#include "RAS_InstancingBuffer.h"
#include "RAS_Rasterizer.h"
#include "RAS_IMaterial.h"
#include "CM_Message.h"

#include "KX_DentDeformer.h"
#include "KX_GameObject.h"
#include "KX_Scene.h"
#include "KX_TextureRendererManager.h"
#include "KX_PlanarReflector.h"
#include "KX_ProbeVolume.h"

#include <algorithm>
#include <cstring>
#include <set>
#include <string>
#include <vector>

/* One warning per material when its node tree uses nodes the game does not support
 * (same rule as the alert badge of the node editor). Converted once, not per frame. */
static void warn_unsupported_nodes(Scene *scene, Material *ma)
{
	static std::set<std::string> warned;
	if (!ma || !ma->use_nodes || !ma->nodetree) {
		return;
	}
	char names[512];
	const bool use_new = GPU_material_blender_uses_pbr(scene, ma);
	if (BKE_node_tree_shader_unsupported_in_game(ma->nodetree, use_new, names, sizeof(names)) == 0) {
		return;
	}
	if (warned.insert(ma->id.name + 2).second) {
		CM_Warning("material \"" << (ma->id.name + 2) << "\": nodes not supported in the game, output ignored or zero: "
		           << names);
	}
}

BL_BlenderShader::BL_BlenderShader(KX_Scene *scene, struct Material *ma,
		CM_UpdateServer<RAS_IMaterial> *materialUpdateServer)
	:m_scene(scene),
	m_blenderScene(scene->GetBlenderScene()),
	m_mat(ma),
	m_alphaBlend(GPU_BLEND_SOLID),
	m_gpuMat(nullptr),
	m_materialUpdateServer(materialUpdateServer),
	m_skinningMismatchWarned(false)
{
	warn_unsupported_nodes(m_blenderScene, ma);
	ReloadMaterial();
}

BL_BlenderShader::~BL_BlenderShader()
{
}

const RAS_AttributeArray::AttribList BL_BlenderShader::GetAttribs(const RAS_Mesh::LayersInfo& layersInfo) const
{
	RAS_AttributeArray::AttribList attribs;
	GPUVertexAttribs gpuAttribs;
	GPU_material_vertex_attributes(m_gpuMat, &gpuAttribs);

	for (unsigned int i = 0; i < gpuAttribs.totlayer; ++i) {
		const int type = gpuAttribs.layer[i].type;
		const unsigned short glindex = gpuAttribs.layer[i].glindex;

		if (type == CD_MTFACE || type == CD_MCOL) {
			const char *attribname = gpuAttribs.layer[i].name;
			if (strlen(attribname) == 0) {
				// The color or uv layer is not specified, then use the active color or uv layer.
				if (type == CD_MTFACE) {
					attribs.push_back({glindex, RAS_AttributeArray::RAS_ATTRIB_UV, false, layersInfo.activeUv});
				}
				else {
					attribs.push_back({glindex, RAS_AttributeArray::RAS_ATTRIB_COLOR, false, layersInfo.activeColor});
				}
				continue;
			}

			// Like Blender, a layer name missing from the mesh falls back to the active layer.
			if (type == CD_MTFACE) {
				unsigned short index = layersInfo.activeUv;
				bool found = false;
				for (const RAS_Mesh::Layer& layer : layersInfo.uvLayers) {
					if (layer.name == attribname) {
						index = layer.index;
						found = true;
						break;
					}
				}
				/* Except the baked lightmap UV: a mesh outside the atlas gets no attribute (reads 0,0,
				 * an empty texel), so it keeps the probe/World ambient (see node_shader_gpu_lightmap). */
				if (!found && strcmp(attribname, "Lightmap") == 0) {
					continue;
				}
				attribs.push_back({glindex, RAS_AttributeArray::RAS_ATTRIB_UV, false, index});
			}
			else {
				unsigned short index = layersInfo.activeColor;
				for (const RAS_Mesh::Layer& layer : layersInfo.colorLayers) {
					if (layer.name == attribname) {
						index = layer.index;
						break;
					}
				}
				attribs.push_back({glindex, RAS_AttributeArray::RAS_ATTRIB_COLOR, false, index});
			}
		}
		else if (type == CD_TANGENT) {
			// The layer is the UV layer the tangents are computed from (see BL_ConvertDerivedMeshToArray).
			unsigned short index = layersInfo.activeUv;
			for (const RAS_Mesh::Layer& layer : layersInfo.uvLayers) {
				if (layer.name == gpuAttribs.layer[i].name) {
					index = layer.index;
					break;
				}
			}
			attribs.push_back({glindex, RAS_AttributeArray::RAS_ATTRIB_TANGENT, false, index});
		}
		else if (type == CD_ORCO) {
			attribs.push_back({glindex, RAS_AttributeArray::RAS_ATTRIB_POS, false, 0});
		}
		else if (type == CD_NORMAL) {
			attribs.push_back({glindex, RAS_AttributeArray::RAS_ATTRIB_NORM, false, 0});
		}
	}

	const int tessdirloc = GPU_material_tessellation_attrib_location(m_gpuMat);
	if (tessdirloc != -1) {
		attribs.push_back({(unsigned short)tessdirloc, RAS_AttributeArray::RAS_ATTRIB_TESS_DIR, false, 0});
	}

	if (GPU_material_use_skinning(m_gpuMat)) {
		int boneindexloc, boneweightloc;
		GPU_material_get_skinning_attrib_locations(m_gpuMat, &boneindexloc, &boneweightloc);

		if (boneindexloc != -1) {
			attribs.push_back({(unsigned short)boneindexloc, RAS_AttributeArray::RAS_ATTRIB_BONE_INDEX, false, 0});
		}
		if (boneweightloc != -1) {
			attribs.push_back({(unsigned short)boneweightloc, RAS_AttributeArray::RAS_ATTRIB_BONE_WEIGHT, false, 0});
		}

		/* Also at the fixed locations of the skinning shadow shader (GPU_SHADER_BLACK_SKINNING),
		 * which draws with this same VAO in the shadow pass. Skipped if the material uses them. */
		const bool overrideLocsFree = std::none_of(attribs.begin(), attribs.end(), [](const RAS_AttributeArray::Attrib& a) {
			return a.m_loc == GPU_SKINNING_OVERRIDE_BONE_INDEX_LOC || a.m_loc == GPU_SKINNING_OVERRIDE_BONE_WEIGHT_LOC;
		});
		if (overrideLocsFree && boneindexloc != -1 && boneweightloc != -1) {
			attribs.push_back({GPU_SKINNING_OVERRIDE_BONE_INDEX_LOC, RAS_AttributeArray::RAS_ATTRIB_BONE_INDEX, false, 0});
			attribs.push_back({GPU_SKINNING_OVERRIDE_BONE_WEIGHT_LOC, RAS_AttributeArray::RAS_ATTRIB_BONE_WEIGHT, false, 0});
		}
	}

	return attribs;
}

RAS_InstancingBuffer::Attrib BL_BlenderShader::GetInstancingAttribs() const
{
	GPUBuiltin builtins = GPU_get_material_builtins(m_gpuMat);

	RAS_InstancingBuffer::Attrib attrib = RAS_InstancingBuffer::DEFAULT_ATTRIBS;
	if (builtins & GPU_INSTANCING_COLOR) {
		attrib = (RAS_InstancingBuffer::Attrib)(attrib | RAS_InstancingBuffer::COLOR_ATTRIB);
	}
	if (builtins & GPU_INSTANCING_LAYER) {
		attrib = (RAS_InstancingBuffer::Attrib)(attrib | RAS_InstancingBuffer::LAYER_ATTRIB);
	}
	if (builtins & GPU_INSTANCING_INFO) {
		attrib = (RAS_InstancingBuffer::Attrib)(attrib | RAS_InstancingBuffer::INFO_ATTRIB);
	}

	return attrib;
}

bool BL_BlenderShader::UseTessellation() const
{
	return GPU_material_has_tessellation(m_gpuMat);
}

bool BL_BlenderShader::Ok() const
{
	return (m_gpuMat != nullptr);
}

void BL_BlenderShader::ReloadMaterial()
{
	// Force regenerating shader by deleting it.
	if (m_gpuMat) {
		// Only this scene's: other running scenes may use the same Material.
		GPU_material_free_scene(&m_mat->gpumaterial, m_blenderScene);
		GPU_material_free_scene(&m_mat->gpumaterialinstancing, m_blenderScene);
		GPU_material_free_scene(&m_mat->gpumaterialskinning, m_blenderScene);
	}

	m_gpuMat = (m_mat) ? GPU_material_from_blender(m_blenderScene, m_mat, false, UseInstancing(), UseSkinning()) : nullptr;
	// Load time, not the first draw: images of Material nodes are not in the material texture slots.
	GPU_material_load_images(m_gpuMat, 0.0, 1);

	// Also flag ATTRIBUTES_MODIFIED: GetInstancingAttribs() depends on m_gpuMat's builtins,
	// which just changed. Without this, RAS_DisplayArrayBucket keeps an instancing buffer
	// created before the GPU material was ready locked to DEFAULT_ATTRIBS (missing
	// color/layer/info) for its whole lifetime, same class of bug already fixed for
	// BL_Shader::LinkProgram() but missed here since node materials go through this class.
	m_materialUpdateServer->NotifyUpdate(RAS_IMaterial::SHADER_MODIFIED | RAS_IMaterial::ATTRIBUTES_MODIFIED);
}

void BL_BlenderShader::BindProg(RAS_Rasterizer *rasty)
{
	// Set before binding: instanced foliage uploads its wind distance during the bind.
	// Without an active camera there is no reference, so the distance limit is skipped.
	GPU_material_set_foliage_reference_position(m_gpuMat, m_scene->GetActiveCamera() ?
	                                            m_scene->GetOptimizationReferencePosition().Data() : nullptr);
	if (m_scene->GetActiveCamera()) {
		GPU_material_set_tessellation_camera(m_scene->GetOptimizationReferencePosition().Data());
	}
	GPU_material_bind(m_gpuMat, m_blenderScene->lay, rasty->GetTime(), 1,
					  rasty->GetViewMatrix().Data(), rasty->GetViewInvMatrix().Data(), nullptr, false,
					  rasty->GetProjectionMatrix().Data());
	CM_WorkCount(CM_WORK_PASS_UNIFORMS, GPU_pass_uniform_gl_calls_take());
}

void BL_BlenderShader::UnbindProg()
{
	GPU_material_unbind(m_gpuMat);
}

void BL_BlenderShader::UpdateLights(RAS_Rasterizer *rasty)
{
	GPU_material_update_lamps(m_gpuMat, rasty->GetViewMatrix().Data(), rasty->GetViewInvMatrix().Data());
}

void BL_BlenderShader::BindShadowLamps(RAS_Rasterizer *rasty)
{
	RANGE_RENDER_SAMPLE("draw.light_uniforms");
	/* Needs the program bound (glUniform*) and the per-object light set from ProcessLighting(),
	 * so it can't live in UpdateLights() which runs from Prepare() before BindProg(). */
	if (GPU_material_bound(m_gpuMat)) {
		RAS_Rasterizer::IncLightBindCount();
		/* In the shadow pass (Clip / vertex-code materials draw with their own shader) the lamp's
		 * depth texture is the render target: binding it as a sampler too is a feedback loop
		 * (undefined result: the whole scene came out shadowed, plus a GPU stall). A shadow caster
		 * needs no received shadows, so bind no lamps (samplers parked, shadows disabled). */
		static GPULamp * const no_lamps[GPU_MATERIAL_NUM_SHADOW_LAMPS] = {nullptr};
		{
			GPU_RenderProfileScope counterScope(GPU_RENDER_SHADOW);
			GPU_material_bind_shadow_lamps(m_gpuMat, (rasty->GetShadowMode() != RAS_Rasterizer::RAS_SHADOW_NONE) ?
			                               no_lamps : rasty->GetShadowLamps());
		}
		/* CORE (Web) has no gl_LightSource: upload the same per-slot light values as uniforms. */
		{
			GPU_RenderProfileScope counterScope(GPU_RENDER_LIGHTS);
			GPU_material_bind_scene_lights(m_gpuMat, rasty->GetSceneLights());
		}
		CM_WorkCount(CM_WORK_LIGHT_UNIFORMS, GPU_material_light_gl_calls_take());
	}
}

void BL_BlenderShader::Update(RAS_MeshUser *meshUser, short matPassIndex, RAS_Rasterizer *rasty)
{
	RANGE_RENDER_SAMPLE("draw.object_update");
	if (!GPU_material_bound(m_gpuMat)) {
		return;
	}

	UpdateObjectMatrix(meshUser, matPassIndex, rasty, (const float *)meshUser->GetMatrix().Data());

	if (GPU_material_use_skinning(m_gpuMat)) {
		GPU_RenderProfileScope counterScope(GPU_RENDER_SKINNING);
		const float *boneMatrices;
		int boneCount;
		RAS_Deformer *deformer = meshUser->GetDeformer();
		if (deformer && deformer->GetBoneMatrices(&boneMatrices, &boneCount)) {
			GPU_material_bind_bone_matrices(m_gpuMat, boneMatrices, boneCount);
			if (GPU_material_use_prev_bone_matrices(m_gpuMat)) {
				GPU_material_bind_prev_bone_matrices(m_gpuMat, meshUser->GetPreviousBones(boneMatrices, boneCount), boneCount);
			}
		}
		else {
			/* Material has "GPU Skinning" enabled but this object's armature isn't in the
			 * "RanGE GPU Skinning" deform mode, so no bone palette was ever computed for it.
			 * Bind identity matrices instead of leaving the uniform unset (which defaults to
			 * all-zero and collapses the mesh to the origin), and warn once so the mismatch
			 * gets noticed and fixed instead of silently rendering a broken mesh. */
			static const std::vector<float> identityPalette = []() {
				std::vector<float> mats(GPU_MAX_SKINNING_BONES * 16, 0.0f);
				for (int i = 0; i < GPU_MAX_SKINNING_BONES; ++i) {
					mats[i * 16 + 0] = mats[i * 16 + 5] = mats[i * 16 + 10] = mats[i * 16 + 15] = 1.0f;
				}
				return mats;
			}();
			GPU_material_bind_bone_matrices(m_gpuMat, identityPalette.data(), GPU_max_skinning_bones());
			if (GPU_material_use_prev_bone_matrices(m_gpuMat)) {
				GPU_material_bind_prev_bone_matrices(m_gpuMat, identityPalette.data(), GPU_max_skinning_bones());
			}

			if (!m_skinningMismatchWarned) {
				CM_Warning("material \"" << m_mat->id.name + 2 << "\" has \"GPU Skinning\" enabled, but a user of it "
						"has no GPU bone palette (armature not in the \"RanGE GPU Skinning\" deform mode, or too many bones for this GPU and skinned on the CPU); "
						"binding identity matrices to avoid a collapsed mesh");
				m_skinningMismatchWarned = true;
			}
		}
	}

	{
		GPU_RenderProfileScope counterScope(GPU_RENDER_PROBES);
		/* Local reflection probes around the object (blended near the edges), or none (World reflection). */
		KX_TextureRendererManager::ProbeSlot probes[2];
		float probeWeight2 = 0.0f;
		const mt::vec3 position = meshUser->GetMatrix().TranslationVector3D();
		const float pos[3] = {position.x, position.y, position.z};
		m_scene->GetTextureRendererManager()->FindProbe(pos, probes, &probeWeight2);
		if (!probes[0].cube) {
			/* Outside every probe: the cached sky cube, so the shader does not ray march the sky per pixel. */
			static const float zero[3] = {0.0f, 0.0f, 0.0f};
			float skyLod = 0.0f;
			GPUTexture *sky = m_scene->GetWorldInfo()->GetSkyCube(&skyLod);
			GPU_material_bind_probe(m_gpuMat, sky, skyLod, zero, -1.0f /* sky cube */, zero, nullptr);
		}
		else {
			GPU_material_bind_probe(m_gpuMat, probes[0].cube, probes[0].maxLod, probes[0].center, probes[0].radius, probes[0].box, probes[0].sh);
		}
		GPU_material_bind_probe2(m_gpuMat, probes[1].cube, probes[1].maxLod, probes[1].center, probes[1].radius, probes[1].box, probes[1].sh, probeWeight2);
		/* Probe Volume GI: the grid's diffuse replaces the probes' diffuse, per pixel from the atlas
		 * (desktop variant) or else from the SH9 at the object center. */
		KX_TextureRendererManager *trm = m_scene->GetTextureRendererManager();
		KX_ProbeVolume *volume = nullptr;
		// The object's world box picks the volume (a long wall whose origin sits outside it still gets it).
		mt::vec3 boxMin = position, boxMax = position;
		if (trm->HasProbeVolumes()) {
			if (RAS_BoundingBox *bbox = meshUser->GetBoundingBox()) {
				mt::vec3 lmin, lmax;
				bbox->GetAabb(lmin, lmax);
				const mt::mat4& m = meshUser->GetMatrix();
				for (int i = 0; i < 3; i++) {
					float lo = m(i, 3), hi = m(i, 3);
					for (int j = 0; j < 3; j++) {
						const float a = m(i, j) * lmin[j], b = m(i, j) * lmax[j];
						lo += std::min(a, b);
						hi += std::max(a, b);
					}
					boxMin[i] = lo;
					boxMax[i] = hi;
				}
			}
			volume = trm->FindProbeVolume(boxMin, boxMax);
		}
		const float gain = trm->GetProbeVolumeGain(volume);
		GPUTexture *atlas = (volume && GPU_material_use_probe_grid_atlas(m_gpuMat)) ? volume->GetAtlas() : nullptr;
		if (atlas) {
			const int *dims = volume->GetDims();
			GPU_material_bind_probe_grid_atlas(m_gpuMat, atlas, volume->GetMin().Data(), volume->GetMax().Data(), dims,
			                                   1.0f / (0.5f * volume->GetSpacing()), gain,
			                                   volume->GetSkyOcclusion());
			GPU_material_bind_probe_grid(m_gpuMat, nullptr, 0.0f);
		}
		else {
			GPU_material_bind_probe_grid_atlas(m_gpuMat, nullptr, nullptr, nullptr, nullptr, 0.0f, 1.0f, -1.0f);
			float gridSh[9][3];
			// Center of the object's box, clamped into the grid box when part of it is inside.
			mt::vec3 at = (boxMin + boxMax) * 0.5f;
			if (volume && volume->BoxOverlap(boxMin, boxMax) > 0.0f) {
				for (int i = 0; i < 3; i++) {
					at[i] = std::min(std::max(at[i], volume->GetMin()[i]), volume->GetMax()[i]);
				}
			}
			// A Range bake only lights the classic materials, per pixel.
			const float gridWeight = (volume && volume->GetSkyOcclusion() < 0.0f) ? volume->SampleSH(at, gridSh) : 0.0f;
			for (int k = 0; gridWeight > 0.0f && k < 9; k++) {
				for (int c = 0; c < 3; c++) {
					gridSh[k][c] *= gain;
				}
			}
			GPU_material_bind_probe_grid(m_gpuMat, gridSh, gridWeight);
		}

		/* Planar Reflection node: this object's own mirror (KX_PlanarReflector), not a cubemap probe.
		 * Skipped for materials that don't use the node (cheap flag check, no lookup). */
		if (GPU_material_use_planar_reflection(m_gpuMat)) {
			KX_GameObject *gameobj = KX_GameObject::GetClientObject((KX_ClientObjectInfo *)meshUser->GetClientObject());
			KX_PlanarReflector *reflector = gameobj ? m_scene->GetTextureRendererManager()->FindPlanarReflector(gameobj) : nullptr;
			GPU_material_bind_planar(m_gpuMat, reflector ? reflector->GetTexture() : nullptr,
			                          reflector ? (const float *)reflector->GetViewProjection().Data() : nullptr);
		}
	}

	m_alphaBlend = GPU_material_alpha_blend(m_gpuMat, meshUser->GetColor().Data());
}

void BL_BlenderShader::UpdateObjectMatrix(RAS_MeshUser *meshUser, short matPassIndex, RAS_Rasterizer *rasty, const float mat[16])
{
	RANGE_RENDER_SAMPLE("draw.object_uniforms");
	GPU_RenderProfileScope counterScope(GPU_RENDER_OBJECT);
	if (!GPU_material_bound(m_gpuMat)) {
		return;
	}

	const float (&obcol)[4] = meshUser->GetColor().Data();

	float objectInfo[3];
	if (GPU_get_material_builtins(m_gpuMat) & GPU_OBJECT_INFO) {
		objectInfo[0] = float(meshUser->GetPassIndex());
		objectInfo[1] = float(matPassIndex);
		objectInfo[2] = meshUser->GetRandom();
	}

	GPU_material_bind_uniforms(m_gpuMat, (float (*)[4])mat, rasty->GetViewMatrix().Data(),
			obcol, meshUser->GetLayer(), 1.0f, nullptr, objectInfo);

	/* TAA motion: the object's matrix of the previous frame. Static batches (vertices already in
	 * world space) and halo/billboard matrices get "no motion". */
	if (GPU_material_use_velocity(m_gpuMat)) {
		const bool own = !meshUser->GetBatchGroup() &&
		                 memcmp(meshUser->GetMatrix().Data(), mat, sizeof(float) * 16) == 0;
		GPU_material_bind_prev_object_matrix(m_gpuMat, own ? (const float (*)[4])meshUser->GetPreviousMatrix().Data() :
		                                                     (const float (*)[4])mat);
	}

	// Materials without a live Damage uniform do not need a deformer lookup.
	if (!GPU_material_use_damage(m_gpuMat)) {
		return;
	}

	// Damage node: hits of the object's dent deformer, none for the others.
	// The mesh user's own deformer: its client object is not always a KX_GameObject.
	GPU_RenderProfileScope damageScope(GPU_RENDER_DAMAGE);
	KX_DentDeformer *dent = dynamic_cast<KX_DentDeformer *>(meshUser->GetDeformer());
	if (dent) {
		GPU_material_bind_damage(m_gpuMat, dent->GetHits(), dent->GetHitStrengths(), dent->GetHitCount());
	}
	else {
		GPU_material_bind_damage(m_gpuMat, nullptr, nullptr, 0);
	}
}

void BL_BlenderShader::Prefetch(KX_Scene *scene, Material *ma, bool rebuild)
{
	// Same variant as UseSkinning() / UseInstancing().
	const bool skinning = (ma->shade_flag & MA_SKINNING) != 0;
	const bool instancing = GPU_instanced_drawing_support() && (ma->shade_flag & MA_INSTANCING) && !skinning;
	if (!rebuild && GPU_material_is_built(scene->GetBlenderScene(), ma, instancing, skinning)) {
		return;
	}
	GPU_material_prefetch(scene->GetBlenderScene(), ma, instancing, skinning);
}

bool BL_BlenderShader::UseInstancing() const
{
	// Combined instancing + per-instance bone palettes is unsupported; skinning wins.
	return (GPU_instanced_drawing_support() && (m_mat->shade_flag & MA_INSTANCING) && !UseSkinning());
}

bool BL_BlenderShader::UseSkinning() const
{
	return (m_mat->shade_flag & MA_SKINNING) != 0;
}

void BL_BlenderShader::ActivateInstancing(RAS_InstancingBuffer *buffer)
{
	GPU_material_bind_instancing_attrib(m_gpuMat, (void *)buffer->GetMatrixOffset(), (void *)buffer->GetPositionOffset(),
			(void *)buffer->GetColorOffset(), (void *)buffer->GetLayerOffset(), (void *)buffer->GetInfoOffset());
}

void BL_BlenderShader::BindInstancingProbeGrid(const std::vector<RAS_MeshSlot *>& slots)
{
	KX_TextureRendererManager *trm = m_scene->GetTextureRendererManager();
	if (!GPU_material_bound(m_gpuMat) || !GPU_material_use_probe_grid_atlas(m_gpuMat) || !trm->HasProbeVolumes()) {
		return;
	}
	std::vector<std::pair<KX_ProbeVolume *, int> > count;
	KX_ProbeVolume *volume = nullptr;
	int best = 0;
	for (RAS_MeshSlot *slot : slots) {
		const mt::vec3 position = slot->m_meshUser->GetMatrix().TranslationVector3D();
		KX_ProbeVolume *found = trm->FindProbeVolume(position, position);
		if (!found || found->GetSkyOcclusion() < 0.0f) {
			continue;
		}
		auto it = std::find_if(count.begin(), count.end(),
		                       [found](const std::pair<KX_ProbeVolume *, int>& item) { return item.first == found; });
		if (it == count.end()) {
			it = count.insert(count.end(), {found, 0});
		}
		if (++it->second > best) {
			best = it->second;
			volume = found;
		}
	}
	GPUTexture *atlas = volume ? volume->GetAtlas() : nullptr;
	if (atlas) {
		GPU_material_bind_probe_grid_atlas(m_gpuMat, atlas, volume->GetMin().Data(), volume->GetMax().Data(),
		                                   volume->GetDims(), 1.0f / (0.5f * volume->GetSpacing()),
		                                   trm->GetProbeVolumeGain(volume),
		                                   volume->GetSkyOcclusion());
	}
	else {
		GPU_material_bind_probe_grid_atlas(m_gpuMat, nullptr, nullptr, nullptr, nullptr, 0.0f, 1.0f, -1.0f);
	}
}

int BL_BlenderShader::GetAlphaBlend()
{
	return m_alphaBlend;
}
