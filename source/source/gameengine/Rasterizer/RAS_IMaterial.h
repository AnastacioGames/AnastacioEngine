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

/** \file RAS_IMaterial.h
 *  \ingroup bgerast
 */

#ifndef __RAS_IPOLYGONMATERIAL_H__
#define __RAS_IPOLYGONMATERIAL_H__

#include "RAS_Texture.h"
#include "RAS_Mesh.h"
#include "RAS_AttributeArray.h"
#include "RAS_InstancingBuffer.h"

#include "CM_Update.h"

#include <string>
#include <map>
#include <vector>

class RAS_Rasterizer;
class RAS_MeshSlot;
class SCA_IScene;
struct Material;
struct Scene;
struct GameSettings;

/**
 * Polygon Material on which the material buckets are sorted
 */
class RAS_IMaterial : public CM_UpdateServer<RAS_IMaterial>
{
public:
	enum Props
	{
		RAS_MULTILIGHT = (1 << 1),
		RAS_CASTSHADOW = (1 << 4),
		RAS_ONLYSHADOW = (1 << 5),
	};

	enum RasterizerModes
	{
		RAS_ZSORT = (1 << 0),
		RAS_ALPHA = (1 << 1),
		RAS_DEPTH_ALPHA = (1 << 2),
		RAS_ALPHA_SHADOW = (1 << 3),
		RAS_WIRE = (1 << 4),
		RAS_POINTS = (1 << 5),
		RAS_TEXT = (1 << 6),
		RAS_TWOSIDED = (1 << 7),
		RAS_VISIBLE = (1 << 8),
		RAS_COLLIDER = (1 << 9),
		/// Alpha blended caster drawn in the shadow color pass instead of the depth pass.
		RAS_COLOR_SHADOW = (1 << 10),
		/// Clip / Alpha-to-Coverage: the shader discards fragments, so it is kept out of the depth pre-pass.
		RAS_CUTOUT = (1 << 11),
		/// Clip material whose shader stops after its alpha in the depth pre-pass (GPU_material_cutout_prepass).
		RAS_CUTOUT_PREPASS = (1 << 12)
	};

	enum DrawingModes
	{
		RAS_NORMAL,
		RAS_BILLBOARD,
		RAS_HALO,
		RAS_SHADOW
	};

	enum UpdateFlags
	{
		ATTRIBUTES_MODIFIED = (1 << 0),
		SHADER_MODIFIED = (1 << 1)
	};

protected:
	std::string m_name; // also needed for collisionsensor
	int m_drawingMode;
	int m_alphablend;
	float m_zoffset;
	int m_rasMode;
	unsigned int m_flag;
	short m_passIndex;

	RAS_Texture *m_textures[RAS_Texture::MaxUnits];

public:
	RAS_IMaterial(const std::string& name);

	virtual ~RAS_IMaterial();

	/// Prepare the material data for rendering.
	virtual void Prepare(RAS_Rasterizer *rasty) = 0;
	virtual void Activate(RAS_Rasterizer *rasty) = 0;
	virtual void Desactivate(RAS_Rasterizer *rasty) = 0;
	virtual void ActivateInstancing(RAS_Rasterizer *rasty, RAS_InstancingBuffer *buffer) = 0;
	/// Lamps (by the layer of the client object) and baked probe grid of an instanced draw (every frame).
	virtual void ActivateInstancingLights(RAS_Rasterizer *rasty, const mt::mat3x4& camtrans,
	                                      const std::vector<RAS_MeshSlot *>& slots)
	{
	}
	virtual void ActivateMeshUser(RAS_MeshUser *meshUser, RAS_Rasterizer *rasty, const mt::mat3x4& camtrans) = 0;
	/** Re-upload the per-object model matrix uniform after RAS_Rasterizer::GetTransform() has
	 * adjusted it (e.g. RAS_HALO/RAS_BILLBOARD camera-facing rotation). Needed because that
	 * adjusted matrix is otherwise only applied through the legacy fixed-function matrix stack
	 * (RAS_Rasterizer::MultMatrix), which is a no-op under WITH_GL_PROFILE_CORE. Default no-op
	 * for materials that don't bind an object matrix uniform of their own (e.g. text). */
	virtual void UpdateObjectMatrix(RAS_MeshUser *, RAS_Rasterizer *, const float[16]) {}

	bool IsAlpha() const;
	bool IsAlphaDepth() const;
	bool IsZSort() const;
	bool IsWire() const;
	bool IsHaloPoints() const;
	bool IsText() const;
	bool IsCullFace() const;
	bool IsTwoSided() const;
	bool IsVisible() const;
	bool IsCollider() const;
	int GetDrawingMode() const;
	int GetAlphaBlend() const;
	float GetZOffset() const;
	virtual std::string GetName();
	unsigned int GetFlag() const;
	bool IsAlphaShadow() const;
	bool IsCutout() const;
	bool IsCutoutPrepass() const;
	bool IsColorShadow() const;
	bool CastsShadows() const;
	bool OnlyShadow() const;
	short GetPassIndex() const;
	RAS_Texture *GetTexture(unsigned int index);

	virtual const std::string GetTextureName() const = 0;
	virtual Material *GetBlenderMaterial() const = 0;
	virtual Scene *GetBlenderScene() const = 0;
	virtual SCA_IScene *GetScene() const = 0;
	virtual bool UseInstancing() const = 0;
	/// The variance shadow override can't follow this surface: draw it with its own shader.
	virtual bool CastsOwnVarianceShadow() const { return false; }
	virtual void ReloadMaterial() = 0;
	virtual void GetRGBAColor(unsigned char *rgba) const;
	virtual bool UsesLighting() const;

	virtual void UpdateIPO(const mt::vec4 &rgba, const mt::vec3 &specrgb, float hard, float spec, float ref,
						   float emit, float ambient, float alpha, float specalpha, float roughness_bsdf, float metallic_bsdf) = 0;

	virtual const RAS_AttributeArray::AttribList GetAttribs(const RAS_Mesh::LayersInfo& layersInfo) const = 0;
	/// Return attributes category used for instancing, this value tell what attributes must be updated.
	virtual RAS_InstancingBuffer::Attrib GetInstancingAttribs() const = 0;

	/**
	 * \return the equivalent drawing mode for the material settings (equivalent to old TexFace tface->mode).
	 */
	int ConvertFaceMode(struct GameSettings *game) const;
};

#endif  /* __RAS_IPOLYGONMATERIAL_H__ */
