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

/** \file KX_WorldInfo.h
 *  \ingroup ketsji
 */

#ifndef __KX_WORLDINFO_H__
#define __KX_WORLDINFO_H__

#include "mathfu.h"
#include "EXP_Value.h"

#ifdef USE_MATHUTILS
void KX_WorldInfo_Mathutils_Callback_Init(void);
#endif

class RAS_Rasterizer;
class KX_LightObject;

struct Scene;
struct World;

class KX_WorldInfo : public EXP_Value, public mt::SimdClassAllocator
{
	Py_Header

	std::string m_name;
	Scene *m_scene;
	bool m_do_color_management;
	bool m_hasworld;
	bool m_hasmist;
	bool m_mistColorAuto; /* mist follows the horizon color */
	bool m_hasEnvLight;
	short m_misttype;
	short m_envLightColor;
	float m_miststart;
	float m_mistdistance;
	float m_mistheight;
	float m_mistdensity;
	float m_mistintensity;
	float m_range;
	float m_exposure;
	float m_envLightEnergy;
	float m_sunSize;
	mt::vec3 m_mistcolor;
	mt::vec4 m_horizoncolor;
	mt::vec4 m_zenithcolor;
	mt::vec3 m_ambientcolor;
	mt::vec3 m_con_mistcolor;
	mt::vec3 m_con_ambientcolor;
	/// Sky settings changed from Python: the world shader is rebuilt before the next background.
	bool m_skyDirty;
	/// Sky captured into a small cube map, bound as the probe of objects outside every probe:
	/// the shader then reads it instead of ray marching the atmosphere per pixel.
	struct GPUTexture *m_skyCube = nullptr;
	unsigned int m_skyCubeFbo = 0;
	double m_skyCubeTime = -1.0;
	bool m_skyCubeValid = false;
	int m_skyCubeSize = 0;
	/// Some sky setting changed during the game: the original World is restored at the end.
	bool m_skyChanged;
	struct SkySettings {
		short skytype, star_style, aurora_flag, aurora_colors;
		float moon_enabled, moon_size, moon_brightness;
		float atmo_intensity, atmo_rayleigh_col[3], atmo_rayleigh_density, atmo_mie_density, atmo_mie_g, atmo_altitude;
	} m_savedSky;
public:
	/**
	 * Mist options
	 */
	enum MistType {
		KX_MIST_QUADRATIC,
		KX_MIST_LINEAR,
		KX_MIST_INV_QUADRATIC,
	};

	KX_WorldInfo(Scene *blenderscene, World *blenderworld);
	~KX_WorldInfo();

	struct {
		mt::vec3 horizonColor;
		mt::vec3 zenithColor;

		float sun_size;

		// world sun
		float m_worldsun_rot[3];
		mt::vec3 m_worldsun_col;
		float m_worldsun_energy;
	} m_savedData;

	virtual std::string GetName();
	bool hasWorld();
	void setMistStart(float d);
	void setMistDistance(float d);
	void setMistIntensity(float intensity);
	void setExposure(float exposure);
	float getExposure() const
	{
		return m_exposure;
	}
	float getRange() const
	{
		return m_range;
	}
	const mt::vec4& getHorizonColor() const
	{
		return m_horizoncolor;
	}
	const mt::vec4& getZenithColor() const
	{
		return m_zenithcolor;
	}
	float getSunSize() const
	{
		return m_sunSize;
	}
	void setRange(float range);
	void setSunSize(float size)
	{
		m_sunSize = size;
	}
	void setMistColor(const mt::vec3& mistcolor);
	void setHorizonColor(const mt::vec4& horizoncolor);
	void setZenithColor(const mt::vec4& zenithcolor);
	void setAmbientColor(const mt::vec3& ambientcolor);
	void UpdateBackGround(RAS_Rasterizer *rasty, KX_LightObject *light);
	void UpdateWorldSettings(RAS_Rasterizer *rasty);
	bool SetWeatherRuntimeProperty(const char *identifier, float value, bool boolValue, bool useBool);
	bool GetWeatherRuntimeProperty(const char *identifier, float &value, bool &isBool);
	/** \param behindGeometry Drawn after the solid objects: only the pixels they left at the far
	 * depth (the full screen plane is at depth 1.0) run the sky shader. */
	void RenderBackground(RAS_Rasterizer *rasty, bool behindGeometry = false);
	/// The background is a shader, so it can wait for the solid objects (a solid color is a clear).
	bool CanDeferBackground();
	/// Recaptures the sky cube when due (a few times a second), before the camera passes.
	void UpdateSkyCube(RAS_Rasterizer *rasty);
	/// The sky cube for objects without a local probe, or nullptr (the shader samples the sky itself).
	struct GPUTexture *GetSkyCube(float *maxLod) const;
	bool UsesWorldShader() const;
	/// Sends the world shader to the driver (GPU_shader_prefetch pass), when the background uses one.
	void PrefetchShader();
	/// Builds the world shader now instead of at the first frame drawn.
	void PrepareShader();

#ifdef WITH_PYTHON
	/* shared World Properties dict (own.scene.world["key"]), values that don't convert to EXP_Value */
	PyObject *m_attr_dict;
	static PyMappingMethods Mapping;

	/* setWeather("rain_splash_size", 1.5): same names as the Property actuator ("weather." optional) */
	EXP_PYMETHOD_VARARGS(KX_WorldInfo, setWeather);
	EXP_PYMETHOD_VARARGS(KX_WorldInfo, getWeather);
	EXP_PYMETHOD_VARARGS(KX_WorldInfo, strikeLightning);

	/* attributes */
	static PyObject *pyattr_get_mist_typeconst(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef);
	static PyObject *pyattr_get_mist_color(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef);
	static int pyattr_set_mist_color(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef, PyObject *value);
	static PyObject *pyattr_get_horizon_color(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef);
	static int pyattr_set_horizon_color(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef, PyObject *value);
	static PyObject *pyattr_get_background_color(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef);
	static int pyattr_set_background_color(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef, PyObject *value);
	static PyObject *pyattr_get_zenith_color(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef);
	static int pyattr_set_zenith_color(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef, PyObject *value);
	static PyObject *pyattr_get_ambient_color(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef);
	static int pyattr_set_ambient_color(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef, PyObject *value);
	/* sky settings (World > Sky panel), one pair dispatched on the attribute name */
	static PyObject *pyattr_get_sky(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef);
	static int pyattr_set_sky(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef, PyObject *value);
	/* image environment (HDRI): rotation in radians around Z, strength; live uniforms, no shader rebuild */
	static PyObject *pyattr_get_environment(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef);
	static int pyattr_set_environment(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef, PyObject *value);
#endif
};

#endif  /* __KX_WORLDINFO_H__ */
