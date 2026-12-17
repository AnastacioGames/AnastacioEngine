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
 * The Original Code is Copyright (C) 2026 by Range Engine.
 * All rights reserved.
 *
 * The Original Code is: all of this file.
 *
 * ***** END GPL LICENSE BLOCK *****
 */

/** \file RAS_ParticleShaderCache.cpp
 *  \ingroup bgerast
 */

#include "RAS_ParticleShaderCache.h"

#include "CM_Message.h"

#include "GPU_glew.h"
#include "RAS_WebGLCompat.h"

#include "DNA_object_types.h"

#include <map>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
/* Best-effort bridge to Module.onDiagnostic (version 1); never alters normal error handling. */
EM_JS(void, particle_shader_web_diagnostic,
      (const char *operation, const char *stage, const char *origin, const char *log),
      {
        if (typeof Module === 'undefined' || typeof Module.onDiagnostic !== 'function') return;
        try {
          Module.onDiagnostic({version: 1, category: 'shader', severity: 'error',
                               operation: UTF8ToString(operation), stage: UTF8ToString(stage),
                               origin: UTF8ToString(origin), log: UTF8ToString(log)});
        } catch (e) {}
      });
#endif

namespace {

const char *updateVertexSource =
	"#version 130\n"
	"in vec3 in_position;\n"
	"in vec3 in_velocity;\n"
	"in float in_age;\n"
	"out vec3 out_position;\n"
	"out vec3 out_velocity;\n"
	"out float out_age;\n"
	"uniform float u_deltaTime;\n"
	"uniform float u_lifetime;\n"
	"uniform float u_emitterRadius;\n"
	"uniform float u_velocityRandomness;\n"
	"uniform float u_time;\n"
	"uniform vec3 u_gravity;\n"
	"uniform vec3 u_emitterPos;\n"
	"uniform vec3 u_velocityBase;\n"
	// Fase G: opt-in directional cone emission. emissionAngle is a half-angle in degrees;
	// >= 180 keeps the original cube-jitter velocity randomization exactly as before.
	"uniform vec3 u_emissionDir;\n"
	"uniform float u_emissionAngle;\n"
	// Fase O: collision. 0 = None, 1 = Ground Plane, 2 = Screen-Space (depth buffer).
	"uniform int u_collisionMode;\n"
	"uniform float u_collisionHeight;\n"
	"uniform float u_collisionBounce;\n"
	"uniform float u_collisionFriction;\n"
	"uniform mat4 u_collisionViewProj;\n"
	"uniform sampler2D u_collisionDepthTex;\n"
	"uniform bool u_collisionDepthTexValid;\n"
	// Fase R: vortex/cone motion (tornado funnel). Reshapes XY every frame onto a rotating cone
	// around the emitter's vertical axis, independent of the gravity/velocity integration below.
	"uniform bool u_useVortex;\n"
	"uniform float u_vortexRotationSpeed;\n"
	"uniform float u_vortexRadiusTop;\n"
	"uniform float u_vortexHeight;\n"
	"uniform vec3 u_vortexAxis;\n"
	// Burst emission: dead particles stay dead (parked far below, age held at the lifetime)
	// until u_burstNow respawns the whole pool in the same frame.
	"uniform bool u_burstMode;\n"
	"uniform bool u_burstNow;\n"
	"uniform float u_drag;\n"
	"float hash(float n) {\n"
	"	return fract(sin(n) * 43758.5453123);\n"
	"}\n"
	"void main() {\n"
	// Never rasterized (GL_RASTERIZER_DISCARD), but Mesa refuses to link a GLSL 1.30 vertex
	// shader that does not write gl_Position, which disabled every emitter on Linux Intel/AMD.
	"	gl_Position = vec4(0.0, 0.0, 0.0, 1.0);\n"
	"	float age = in_age + u_deltaTime;\n"
	"	vec3 pos = in_position;\n"
	"	vec3 vel = in_velocity;\n"
	"	if (u_burstMode && !u_burstNow && age >= u_lifetime) {\n"
	"		out_position = vec3(0.0, 0.0, -10000.0);\n"
	"		out_velocity = vec3(0.0);\n"
	"		out_age = u_lifetime;\n"
	"		return;\n"
	"	}\n"
	"	if (u_burstMode ? u_burstNow : (age >= u_lifetime)) {\n"
	"		float seed = float(gl_VertexID) + u_time;\n"
	"		vec3 r = vec3(hash(seed), hash(seed + 1.0), hash(seed + 2.0)) * 2.0 - 1.0;\n"
	"		vec3 rv = vec3(hash(seed + 3.0), hash(seed + 4.0), hash(seed + 5.0)) * 2.0 - 1.0;\n"
	"		pos = u_emitterPos + r * u_emitterRadius;\n"
	"		if (u_emissionAngle >= 180.0) {\n"
	"			vel = u_velocityBase + rv * u_velocityRandomness;\n"
	"		} else {\n"
	// Uniform sampling within a cone of half-angle u_emissionAngle around u_emissionDir:
	// pick cos(theta) in [cos(maxAngle), 1] and a random azimuth, then rotate into an
	// orthonormal basis built from u_emissionDir.
	"			float a1 = hash(seed + 6.0);\n"
	"			float a2 = hash(seed + 7.0);\n"
	"			float cosMax = cos(radians(u_emissionAngle));\n"
	"			float cosTheta = mix(cosMax, 1.0, a1);\n"
	"			float sinTheta = sqrt(max(0.0, 1.0 - cosTheta * cosTheta));\n"
	"			float phi = 6.2831853 * a2;\n"
	"			vec3 fwd = normalize(u_emissionDir);\n"
	"			vec3 arbitrary = (abs(fwd.z) < 0.999) ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);\n"
	"			vec3 tangent = normalize(cross(arbitrary, fwd));\n"
	"			vec3 bitangent = cross(fwd, tangent);\n"
	"			vec3 coneDir = tangent * (sinTheta * cos(phi)) + bitangent * (sinTheta * sin(phi)) + fwd * cosTheta;\n"
	"			vel = u_velocityBase + coneDir * u_velocityRandomness;\n"
	"		}\n"
	// A burst with every particle at the same speed would be a thin shell; vary the speed so
	// the blast fills the sphere.
	"		if (u_burstMode) {\n"
	"			vel = u_velocityBase + (vel - u_velocityBase) * mix(0.3, 1.0, hash(seed + 8.0));\n"
	"		}\n"
	// Propagate the remainder instead of zeroing -- staggered particles cross the lifetime
	// threshold on different frames, so discarding the remainder would drift their phase apart.
	"		age = u_burstMode ? hash(seed + 9.0) * 0.04 * u_lifetime : mod(age, u_lifetime);\n"
	"	} else {\n"
	"		vel += u_gravity * u_deltaTime;\n"
	"		vel *= exp(-u_drag * u_deltaTime);\n"
	"		pos += vel * u_deltaTime;\n"
	"		if (u_useVortex) {\n"
	// Snap onto a cone around u_vortexAxis (world Z, or the object's Z with Use Object
	// Rotation): radius grows from u_emitterRadius at the base to u_vortexRadiusTop after
	// u_vortexHeight along the axis, and the angle keeps advancing every frame -- the distance
	// along the axis still comes from the normal gravity/velocity integration above.
	"			vec3 ax = u_vortexAxis;\n"
	"			vec3 ref = (abs(ax.z) < 0.999) ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);\n"
	"			vec3 bx = normalize(cross(ref, ax));\n"
	"			vec3 by = cross(ax, bx);\n"
	"			vec3 rel = pos - u_emitterPos;\n"
	"			float h = dot(rel, ax);\n"
	"			vec2 rel2 = vec2(dot(rel, bx), dot(rel, by));\n"
	"			float curRadius = length(rel2);\n"
	"			vec2 dir = (curRadius > 0.0001) ? rel2 / curRadius : vec2(1.0, 0.0);\n"
	"			float heightFrac = clamp(h / max(u_vortexHeight, 0.0001), 0.0, 1.0);\n"
	"			float targetRadius = mix(u_emitterRadius, u_vortexRadiusTop, heightFrac);\n"
	"			float ang = atan(dir.y, dir.x) + radians(u_vortexRotationSpeed) * u_deltaTime;\n"
	"			pos = u_emitterPos + ax * h + (bx * cos(ang) + by * sin(ang)) * targetRadius;\n"
	"		}\n"
	// Fase O: collision response. Purely kinematic (no Bullet, no particle-particle) --
	// see RAS_ParticleShaderCache.h and the collision plan doc for the accepted limitations.
	"		if (u_collisionMode == 1) {\n"
	"			if (pos.z < u_collisionHeight && vel.z < 0.0) {\n"
	"				pos.z = u_collisionHeight;\n"
	"				vel.xy *= u_collisionFriction;\n"
	"				vel.z = -vel.z * u_collisionBounce;\n"
	"				if (abs(vel.z) < 0.01) {\n"
	"					vel.z = 0.0;\n"
	"				}\n"
	"			}\n"
	"		} else if (u_collisionMode == 2 && u_collisionDepthTexValid) {\n"
	"			vec4 clip = u_collisionViewProj * vec4(pos, 1.0);\n"
	"			if (clip.w > 0.0) {\n"
	"				vec3 ndc = clip.xyz / clip.w;\n"
	"				vec2 uv = ndc.xy * 0.5 + 0.5;\n"
	"				if (uv.x >= 0.0 && uv.x <= 1.0 && uv.y >= 0.0 && uv.y <= 1.0) {\n"
	"					float sceneDepth = texture2D(u_collisionDepthTex, uv).r;\n"
	"					float particleDepth = ndc.z * 0.5 + 0.5;\n"
	// particleDepth >= sceneDepth means the particle's projected position is at or behind
	// (farther than) the nearest visible surface at that screen pixel -- treated as a hit.
	// No real surface normal is available from a single depth sample, so the response
	// approximates it as world-up -- good for dust/sparks over mostly-horizontal ground/floors
	// seen on screen, documented as inaccurate on steep surfaces.
	"					if (particleDepth >= sceneDepth) {\n"
	"						pos -= vel * u_deltaTime;\n"
	"						vel.xy *= u_collisionFriction;\n"
	"						vel.z = abs(vel.z) * u_collisionBounce;\n"
	"						if (abs(vel.z) < 0.01) {\n"
	"							vel.z = 0.0;\n"
	"						}\n"
	"					}\n"
	"				}\n"
	"			}\n"
	"		}\n"
	"	}\n"
	"	out_position = pos;\n"
	"	out_velocity = vel;\n"
	"	out_age = age;\n"
	"}\n";

// Billboard quad corners, offset in view space so the quad always faces the camera without
// needing separate camera right/up uniforms (in view space those axes are always X/Y).
const char *drawVertexSource =
	"#version 130\n"
	"#extension GL_ARB_draw_instanced : enable\n"
	"in vec2 in_corner;\n"
	"in vec3 in_particlePos;\n"
	"in float in_particleAge;\n"
	"out vec2 v_uv;\n"
	"out float v_alpha;\n"
	"out float v_lifeFrac;\n"
	"out vec3 v_viewPos;\n"
	// Per particle random 0..1 (its slot, stable over its life) so looks can vary each sprite.
	"out float v_seed;\n"
	"uniform mat4 u_view;\n"
	// Static (GPU_PARTICLE_EMIT_VERTICES) buffers store local positions placed by u_model and
	// never age; simulated buffers are already in world space and get an identity u_model.
	"uniform mat4 u_model;\n"
	"uniform bool u_static;\n"
	"uniform mat4 u_projection;\n"
	"uniform float u_lifetime;\n"
	"uniform float u_size;\n"
	"uniform float u_endSize;\n"
	"uniform sampler2D u_sizeCurveTex;\n"
	"uniform bool u_useSizeCurve;\n"
	"uniform int u_billboardMode;\n"
	"void main() {\n"
	// Dead particles (simulated, age past lifetime) would be rasterized at end size only to be
	// discarded in the fragment shader; push all 4 corners outside the clip volume instead.
	"	if (!u_static && in_particleAge >= u_lifetime) {\n"
	"		gl_Position = vec4(2.0, 2.0, 2.0, 1.0);\n"
	"		v_uv = in_corner;\n"
	"		v_alpha = 0.0;\n"
	"		v_lifeFrac = 1.0;\n"
	"		v_viewPos = vec3(0.0);\n"
	"		v_seed = 0.0;\n"
	"		return;\n"
	"	}\n"
	"	vec3 worldPos = (u_model * vec4(in_particlePos, 1.0)).xyz;\n"
	"	vec4 centerView = u_view * vec4(worldPos, 1.0);\n"
	"	v_viewPos = centerView.xyz;\n"
	"	float lifeFrac = u_static ? 0.0 : clamp(in_particleAge / u_lifetime, 0.0, 1.0);\n"
	"	float size;\n"
	"	if (u_useSizeCurve) {\n"
	"		size = texture2D(u_sizeCurveTex, vec2(lifeFrac, 0.5)).r;\n"
	"	} else {\n"
	"		size = mix(u_size, u_endSize, lifeFrac);\n"
	"	}\n"
	// Static sprites (road reflectors) would shrink below a pixel far away and flicker; keep a
	// minimum apparent size proportional to view distance.
	"	if (u_static) {\n"
	"		size = max(size, -centerView.z * 0.004);\n"
	"	}\n"
	// Distance LOD (perspective, simulated only): half-size on screen in NDC. Far sprites that
	// shrink under ~1 px only shimmer and still cost a quad each; fade them out between ~1.5 and
	// ~0.5 px (1080p) and skip the rasterization once invisible.
	"	float lodFade = 1.0;\n"
	"	if (!u_static && u_projection[3][3] == 0.0) {\n"
	"		float ndcSize = size * u_projection[1][1] / max(-centerView.z, 1e-4);\n"
	"		lodFade = smoothstep(0.0005, 0.0015, ndcSize);\n"
	"		if (lodFade <= 0.0) {\n"
	"			gl_Position = vec4(2.0, 2.0, 2.0, 1.0);\n"
	"			v_uv = in_corner;\n"
	"			v_alpha = 0.0;\n"
	"			v_lifeFrac = lifeFrac;\n"
	"			v_seed = 0.0;\n"
	"			return;\n"
	"		}\n"
	"	}\n"
	"	if (u_billboardMode == 1) {\n"
	"		vec3 worldRight = vec3(u_view[0][0], u_view[1][0], u_view[2][0]);\n"
	"		vec3 up = vec3(0.0, 0.0, 1.0);\n"
	"		vec3 rightRaw = worldRight - dot(worldRight, up) * up;\n"
	"		vec3 right = (dot(rightRaw, rightRaw) > 0.0001) ? normalize(rightRaw) : vec3(1.0, 0.0, 0.0);\n"
	"		vec3 offset = right * (in_corner.x * size) + up * (in_corner.y * size);\n"
	"		gl_Position = u_projection * u_view * vec4(worldPos + offset, 1.0);\n"
	"	} else if (u_billboardMode == 2) {\n"
	"		vec3 offset = vec3(-in_corner.x * size, in_corner.y * size, 0.0);\n"
	"		gl_Position = u_projection * u_view * vec4(worldPos + offset, 1.0);\n"
	"	} else {\n"
	"		vec4 viewPos = centerView;\n"
	"		viewPos.xy += in_corner * size;\n"
	"		gl_Position = u_projection * viewPos;\n"
	"	}\n"
	"	v_uv = in_corner;\n"
	"	v_lifeFrac = lifeFrac;\n"
	"#ifdef GL_ARB_draw_instanced\n"
	"	v_seed = fract(float(gl_InstanceIDARB) * 0.6180339 + 0.137);\n"
	"#else\n"
	"	v_seed = 0.5;\n"
	"#endif\n"
	// Fade in over the first 10% of life, fade out over the last 30% -- avoids a hard pop
	// on respawn/death.
	"	v_alpha = min(lifeFrac / 0.1, (1.0 - lifeFrac) / 0.3);\n"
	"	v_alpha = u_static ? 1.0 : clamp(v_alpha, 0.0, 1.0) * lodFade;\n"
	"}\n";

// Fase P: split into a fixed preamble (varyings/uniforms every draw fragment shader needs,
// custom or default) and a default main body, so RAS_ParticleShaderCache can splice in a
// user-supplied GLSL "main" (custom_frag_shader in DNA_object_types.h / KX_ParticleSystem's
// fragment_shader attribute) instead of drawFragmentDefaultMain -- same varyings/uniforms
// available either way, so a script can read v_uv/v_lifeFrac/v_alpha/u_color/u_endColor/... and
// must write `fragColor` (discard is allowed, e.g. for a non-round mask).
const char *drawFragmentPreamble =
	"#version 130\n"
	"in vec2 v_uv;\n"
	"in float v_alpha;\n"
	"in float v_lifeFrac;\n"
	// Particle center in view space (camera at origin looking down -Z).
	"in vec3 v_viewPos;\n"
	"in float v_seed;\n"
	"out vec4 fragColor;\n"
	"uniform vec4 u_color;\n"
	"uniform vec4 u_endColor;\n"
	"uniform sampler2D u_texture;\n"
	"uniform bool u_useTexture;\n"
	"uniform sampler2D u_colorCurveTex;\n"
	"uniform bool u_useColorCurve;\n"
	"uniform float u_time;\n"
	// Flipbook: the texture is an atlas of cols x rows frames played over the particle's life
	// (cycles times, optional random start per sprite), blending the two nearest frames.
	// cols * rows <= 1 = plain texture. Custom shaders can call particle_texture() too.
	"uniform vec4 u_flipbook;\n" // cols, rows, cycles over life, random start (0/1)
	"vec4 particle_texture(vec2 uv) {\n"
	"	float cols = max(u_flipbook.x, 1.0);\n"
	"	float rows = max(u_flipbook.y, 1.0);\n"
	"	float frames = cols * rows;\n"
	"	if (frames <= 1.0) {\n"
	"		return texture2D(u_texture, uv);\n"
	"	}\n"
	"	float f = v_lifeFrac * max(u_flipbook.z, 0.0) * frames + u_flipbook.w * floor(v_seed * frames);\n"
	"	float f0 = mod(floor(f), frames);\n"
	"	float f1 = mod(f0 + 1.0, frames);\n"
	"	vec2 cell = vec2(1.0 / cols, 1.0 / rows);\n"
	// Frame 0 is the top-left cell, as flipbook atlases are usually laid out.
	"	vec2 uv0 = (vec2(mod(f0, cols), rows - 1.0 - floor(f0 / cols)) + uv) * cell;\n"
	"	vec2 uv1 = (vec2(mod(f1, cols), rows - 1.0 - floor(f1 / cols)) + uv) * cell;\n"
	"	return mix(texture2D(u_texture, uv0), texture2D(u_texture, uv1), fract(f));\n"
	"}\n";

// Soft particles: compares this fragment's view distance with the scene depth snapshot (solid
// pass only, see RAS_Rasterizer::UpdateGlobalDepthTexture) and fades the sprite over
// u_softDistance in front of the geometry, so it never shows a straight cut where it crosses the
// ground or a wall. u_projZ = (P[2][2], P[3][2]) of a perspective projection.
const char *drawFragmentSoftMain =
	"uniform sampler2D u_softDepthTex;\n"
	"uniform bool u_softValid;\n"
	"uniform vec2 u_projZ;\n"
	"uniform float u_softDistance;\n"
	"uniform vec2 u_softOrigin;\n"
	"float particle_view_distance(float depth) {\n"
	"	return u_projZ.y / ((depth * 2.0 - 1.0) + u_projZ.x);\n"
	"}\n"
	"void main() {\n"
	"	particle_look_main();\n"
	"	if (u_softValid) {\n"
	"		vec2 uv = (gl_FragCoord.xy - u_softOrigin) / vec2(textureSize(u_softDepthTex, 0));\n"
	"		float scene = particle_view_distance(texture(u_softDepthTex, uv).r);\n"
	"		float frag = particle_view_distance(gl_FragCoord.z);\n"
	"		fragColor.a *= clamp((scene - frag) / u_softDistance, 0.0, 1.0);\n"
	"	}\n"
	"}\n";

const char *drawFragmentDefaultMain =
	"void main() {\n"
	"	vec4 baseColor;\n"
	"	if (u_useColorCurve) {\n"
	"		baseColor = texture2D(u_colorCurveTex, vec2(v_lifeFrac, 0.5));\n"
	"	} else {\n"
	"		baseColor = mix(u_color, u_endColor, v_lifeFrac);\n"
	"	}\n"
	"	vec3 rgb = baseColor.rgb;\n"
	"	float mask;\n"
	"	if (u_useTexture) {\n"
	// v_uv is in [-0.5, 0.5] (unit quad corners) -- shift to [0, 1] for sampling.
	"		vec4 texColor = particle_texture(v_uv + 0.5);\n"
	"		rgb *= texColor.rgb;\n"
	"		mask = texColor.a;\n"
	"	} else {\n"
	// Soft round sprite instead of a hard-edged square.
	"		float d = length(v_uv) * 2.0;\n"
	"		mask = smoothstep(1.0, 0.0, d);\n"
	"	}\n"
	"	float alpha = baseColor.a * mask * v_alpha;\n"
	"	if (alpha <= 0.001) {\n"
	"		discard;\n"
	"	}\n"
	"	fragColor = vec4(rgb, alpha);\n"
	"}\n";

// Fase Q: built-in looks baked into the engine, ported from the example .glsl scripts in
// projects-teste/shaders/particles/ (see that folder's README.md for the effect descriptions).
// Each is a full `void main()` body (same contract as a user-supplied custom script) handed to
// RAS_ParticleBuffer::SetCustomFragShader -- no file I/O, no hot-reload polling needed.

const char *lookSmokeSource = R"GLSL(
float hash21(vec2 p) {
	p = fract(p * vec2(123.34, 456.21));
	p += dot(p, p + 45.32);
	return fract(p.x * p.y);
}
float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	float a = hash21(i);
	float b = hash21(i + vec2(1.0, 0.0));
	float c = hash21(i + vec2(0.0, 1.0));
	float d = hash21(i + vec2(1.0, 1.0));
	return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}
float fbm(vec2 p) {
	return noise(p) * 0.5 + noise(p * 2.03 + 7.1) * 0.3 + noise(p * 4.1 + 3.3) * 0.2;
}
/* A billow: each sprite turned and shaped by its own seed, a round core with a lumpy edge that
 * frays as it ages, lit as a ball from above (lighter top, shaded bottom). */
void main() {
	float a = v_seed * 6.2831 + v_lifeFrac * 1.5 * (v_seed - 0.5);
	vec2 uv = mat2(cos(a), -sin(a), sin(a), cos(a)) * (v_uv * 2.0);
	float d = length(uv);
	float n = fbm(uv * 1.6 + vec2(v_seed * 37.0, v_seed * 11.0) + v_lifeFrac * 0.6);
	float shape = 1.0 - d + (n - 0.5) * (0.7 + 0.5 * v_lifeFrac);
	/* The noise can push the edge past the quad when old; fade to zero before the quad border
	 * so big, dense puffs (a burst) never show a straight cut. */
	float mask = smoothstep(0.0, 0.35, shape) * smoothstep(1.0, 0.72, d);
	vec2 sv = v_uv * 2.0;
	vec3 nrm = vec3(sv, sqrt(max(1.0 - dot(sv, sv), 0.0)));
	float lit = mix(0.55, 1.08, clamp(0.5 + 0.5 * dot(nrm, normalize(vec3(0.25, 0.8, 0.5))), 0.0, 1.0));
	lit *= mix(0.85, 1.0, n);
	vec3 rgb = mix(u_color.rgb, u_endColor.rgb, v_lifeFrac) * lit;
	/* Shows up right at the emitter (no gap above a chimney), fades over the last third. */
	float fade = clamp(v_lifeFrac / 0.02, 0.0, 1.0) * clamp((1.0 - v_lifeFrac) / 0.35, 0.0, 1.0);
	float alpha = mask * fade * u_color.a * mix(0.9, 0.35, v_lifeFrac);
	if (alpha <= 0.001) { discard; }
	fragColor = vec4(rgb, alpha);
}
)GLSL";

const char *lookFireSource = R"GLSL(
float hash21(vec2 p) {
	p = fract(p * vec2(123.34, 456.21));
	p += dot(p, p + 45.32);
	return fract(p.x * p.y);
}
float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	float a = hash21(i);
	float b = hash21(i + vec2(1.0, 0.0));
	float c = hash21(i + vec2(0.0, 1.0));
	float d = hash21(i + vec2(1.0, 1.0));
	return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}
float fbm(vec2 p) {
	return noise(p) * 0.55 + noise(p * 2.1 + 5.3) * 0.3 + noise(p * 4.3 + 1.7) * 0.15;
}
/* Black body ramp, non-linear: dark red edges, orange body, yellow then white core. */
vec3 fireRamp(float t) {
	t = clamp(t, 0.0, 1.0);
	vec3 c = mix(vec3(0.35, 0.02, 0.0), vec3(0.9, 0.18, 0.01), smoothstep(0.0, 0.35, t));
	c = mix(c, vec3(1.0, 0.55, 0.06), smoothstep(0.3, 0.6, t));
	c = mix(c, vec3(1.0, 0.88, 0.35), smoothstep(0.55, 0.82, t));
	return mix(c, vec3(1.0, 0.97, 0.88), smoothstep(0.8, 1.0, t));
}
/* PARTICLE_BLEND_PREMULT_ADDITIVE: RAS_ParticleBuffer draws this look additively (SRC_ALPHA, ONE,
 * i.e. ONE,ONE on rgb*alpha) whatever the emitter blend mode, so overlapping tongues add up to a
 * bright core instead of muddying each other. */
/* A flame tongue: round at the bottom, narrowing and torn upward by domain-warped noise rising
 * through it, hot (white-yellow) in its core while young, cooling to transparent dark red at the
 * edges and as it ages; flickers per sprite. */
void main() {
	vec2 uv = v_uv * 2.0;
	uv.x *= 1.0 + max(uv.y, 0.0) * 0.9;
	vec2 q = vec2(uv.x * 1.6 + v_seed * 31.0, uv.y * 1.2 - u_time * 2.2 - v_seed * 7.0);
	/* Domain warp: offset the lookup by another noise layer so the tongues curl. */
	vec2 w = vec2(fbm(q * 0.7 + vec2(1.7, 9.2) + u_time * 0.4),
	              fbm(q * 0.7 + vec2(8.3, 2.8) - u_time * 0.3));
	float n = fbm(q + (w - 0.5) * 1.4);
	float d = length(vec2(uv.x, uv.y * 0.8 + 0.15));
	float shape = 1.0 - d + (n - 0.5) * (0.8 + 0.6 * max(uv.y, 0.0));
	float mask = smoothstep(0.0, 0.45, shape);
	float heat = clamp((1.0 - v_lifeFrac * 1.25) * (0.3 + 0.9 * mask), 0.0, 1.0);
	heat = heat * heat * (3.0 - 2.0 * heat);
	heat = pow(heat, 1.3);
	float flicker = 0.85 + 0.15 * sin(u_time * 13.0 + v_seed * 40.0);
	vec3 ramp = fireRamp(heat);
	/* White Color keeps the natural black body ramp; a saturated Color recolors the flame
	 * (blue fire, electric plasma) while the hottest core stays white. */
	float lum = dot(ramp, vec3(0.3, 0.59, 0.11));
	vec3 hue = u_color.rgb / max(max(u_color.r, max(u_color.g, u_color.b)), 0.001);
	vec3 tinted = mix(hue * hue * lum * 1.2, vec3(lum), smoothstep(0.85, 1.0, heat) * 0.5);
	float chroma = clamp((max(u_color.r, max(u_color.g, u_color.b)) - min(u_color.r, min(u_color.g, u_color.b))) * 2.0, 0.0, 1.0);
	vec3 rgb = mix(ramp * u_color.rgb, tinted, chroma) * flicker * 0.6;
	float fade = clamp(v_lifeFrac / 0.04, 0.0, 1.0) * clamp((1.0 - v_lifeFrac) / 0.5, 0.0, 1.0);
	/* Edges (low heat) are dim red and nearly transparent; the core carries the light. */
	float alpha = mask * fade * u_color.a * mix(0.25, 1.0, smoothstep(0.0, 0.6, heat));
	if (alpha <= 0.001) { discard; }
	fragColor = vec4(rgb, alpha);
}
)GLSL";

const char *lookSparkleSource = R"GLSL(
float hash11(float p) {
	p = fract(p * 0.1031);
	p *= p + 33.33;
	p *= p + p;
	return fract(p);
}
void main() {
	float d = length(v_uv) * 2.0;
	float mask = smoothstep(1.0, 0.0, d);
	float seed = hash11(v_lifeFrac * 97.0 + u_time * 0.001);
	float blink = 0.5 + 0.5 * sin(u_time * (8.0 + seed * 12.0) + seed * 6.2831);
	blink = pow(max(blink, 0.0), 3.0);
	vec3 rgb = mix(u_color.rgb, u_endColor.rgb, v_lifeFrac) * (1.0 + blink * 2.0);
	float alpha = mask * v_alpha * (0.25 + blink * 0.75);
	if (alpha <= 0.001) { discard; }
	fragColor = vec4(rgb, alpha);
}
)GLSL";

const char *lookDissolveSource = R"GLSL(
float hash21(vec2 p) {
	p = fract(p * vec2(123.34, 456.21));
	p += dot(p, p + 45.32);
	return fract(p.x * p.y);
}
float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	float a = hash21(i);
	float b = hash21(i + vec2(1.0, 0.0));
	float c = hash21(i + vec2(0.0, 1.0));
	float d = hash21(i + vec2(1.0, 1.0));
	return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}
void main() {
	vec2 uv = v_uv + 0.5;
	vec4 baseColor = mix(u_color, u_endColor, v_lifeFrac);
	vec3 rgb;
	float baseMask;
	if (u_useTexture) {
		vec4 texColor = particle_texture(uv);
		rgb = baseColor.rgb * texColor.rgb;
		baseMask = texColor.a;
	} else {
		float d = length(v_uv) * 2.0;
		baseMask = smoothstep(1.0, 0.0, d);
		rgb = baseColor.rgb;
	}
	float grain = noise(uv * 18.0);
	float dissolveMask = step(v_lifeFrac, grain);
	float edge = smoothstep(0.0, 0.12, grain - v_lifeFrac);
	vec3 edgeGlow = mix(vec3(1.6, 0.9, 0.3), vec3(0.0), edge);
	float alpha = baseMask * dissolveMask * v_alpha * baseColor.a;
	if (alpha <= 0.001) { discard; }
	fragColor = vec4(rgb + edgeGlow * (1.0 - edge) * dissolveMask, alpha);
}
)GLSL";

const char *lookRainbowTrailSource = R"GLSL(
vec3 hsv2rgb(vec3 c) {
	vec4 k = vec4(1.0, 2.0 / 3.0, 1.0 / 3.0, 3.0);
	vec3 p = abs(fract(c.xxx + k.xyz) * 6.0 - k.www);
	return c.z * mix(k.xxx, clamp(p - k.xxx, 0.0, 1.0), c.y);
}
void main() {
	float d = length(v_uv) * 2.0;
	float mask = smoothstep(1.0, 0.0, d);
	float hue = fract(u_time * 0.25 + v_lifeFrac * 0.4);
	vec3 rgb = hsv2rgb(vec3(hue, 0.85, 1.0));
	float alpha = mask * v_alpha * (1.0 - v_lifeFrac);
	if (alpha <= 0.001) { discard; }
	fragColor = vec4(rgb, alpha);
}
)GLSL";

const char *lookTornadoSource = R"GLSL(
float hash21(vec2 p) {
	p = fract(p * vec2(123.34, 456.21));
	p += dot(p, p + 45.32);
	return fract(p.x * p.y);
}
float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	float a = hash21(i);
	float b = hash21(i + vec2(1.0, 0.0));
	float c = hash21(i + vec2(0.0, 1.0));
	float d = hash21(i + vec2(1.0, 1.0));
	return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}
float fbm(vec2 p) {
	float v = 0.0;
	float amp = 0.5;
	for (int i = 0; i < 4; i++) {
		v += amp * noise(p);
		p *= 2.02;
		amp *= 0.55;
	}
	return v;
}
void main() {
	vec2 uv = v_uv;
	float d = length(uv) * 2.0;
	// Suction/vortex twist -- faster near the core, like the original, but the density comes
	// from layered FBM now instead of a flat sine so the funnel reads as thick volumetric dust.
	float spin = 3.0 + 5.0 / max(d, 0.12);
	float ang = atan(uv.y, uv.x) + u_time * spin;
	vec2 bandCoord = vec2(ang * 1.6, d * 3.0 - u_time * 0.4);
	float density = fbm(bandCoord + fbm(bandCoord * 1.7) * 0.6);
	float bands = smoothstep(0.25, 0.85, density);
	float grain = hash21(vec2(v_lifeFrac * 53.0, floor(ang * 6.0)));
	float dust = mix(bands, grain, 0.3);
	float mask = smoothstep(1.0, 0.0, d) * (0.3 + 0.7 * dust);
	// Dark charcoal core with a warm amber rim on one side, like golden-hour sun breaking
	// through the storm and grazing the rotating vortex edge.
	vec3 darkCore = vec3(0.05, 0.05, 0.06);
	vec3 amberRim = vec3(1.0, 0.6, 0.25);
	float rim = smoothstep(0.35, 1.0, d) * clamp(dot(normalize(uv + vec2(1e-4)), vec2(0.75, 0.4)), 0.0, 1.0);
	vec3 stormColor = mix(u_color.rgb, u_endColor.rgb, v_lifeFrac);
	vec3 rgb = mix(mix(darkCore, stormColor, 0.6), amberRim, rim * 0.6);
	float alpha = mask * v_alpha * u_color.a;
	if (alpha <= 0.001) { discard; }
	fragColor = vec4(rgb, alpha);
}
)GLSL";

const char *lookWindSource = R"GLSL(
void main() {
	vec2 uv = v_uv;
	float wobble = sin(uv.x * 18.0 + u_time * 10.0) * 0.04;
	float lengthMask = smoothstep(0.5, 0.15, abs(uv.x));
	float thicknessMask = smoothstep(0.5, 0.0, abs(uv.y - wobble) * 6.0);
	float mask = lengthMask * thicknessMask;
	vec3 rgb = mix(u_color.rgb, u_endColor.rgb, v_lifeFrac);
	float alpha = mask * v_alpha * u_color.a * (1.0 - v_lifeFrac * v_lifeFrac) * 0.6;
	if (alpha <= 0.001) { discard; }
	fragColor = vec4(rgb, alpha);
}
)GLSL";

const char *lookAuroraSource = R"GLSL(
float hash21(vec2 p) {
	p = fract(p * vec2(123.34, 456.21));
	p += dot(p, p + 45.32);
	return fract(p.x * p.y);
}
float noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	float a = hash21(i);
	float b = hash21(i + vec2(1.0, 0.0));
	float c = hash21(i + vec2(0.0, 1.0));
	float d = hash21(i + vec2(1.0, 1.0));
	return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}
vec3 hsv2rgb(vec3 c) {
	vec4 k = vec4(1.0, 2.0 / 3.0, 1.0 / 3.0, 3.0);
	vec3 p = abs(fract(c.xxx + k.xyz) * 6.0 - k.www);
	return c.z * mix(k.xxx, clamp(p - k.xxx, 0.0, 1.0), c.y);
}
void main() {
	vec2 uv = v_uv + 0.5;
	float wave = sin(uv.y * 5.0 + u_time * 0.6) * 0.12 + sin(uv.y * 11.0 - u_time * 0.9) * 0.05;
	float distFromCenter = abs(uv.x - 0.5 - wave);
	float width = mix(0.06, 0.22, uv.y);
	float mask = smoothstep(width, 0.0, distFromCenter);
	mask *= smoothstep(0.0, 0.15, uv.y) * smoothstep(1.0, 0.75, uv.y);
	float shimmer = noise(vec2(uv.x * 30.0, uv.y * 4.0 - u_time * 0.5));
	mask *= 0.6 + 0.4 * shimmer;
	float hue = 0.33 + 0.25 * sin(u_time * 0.15 + uv.y * 1.5);
	vec3 auroraColor = hsv2rgb(vec3(hue, 0.75, 1.0));
	vec3 rgb = mix(auroraColor, mix(u_color.rgb, u_endColor.rgb, v_lifeFrac), 0.25);
	float alpha = mask * v_alpha * u_color.a;
	if (alpha <= 0.001) { discard; }
	fragColor = vec4(rgb, alpha);
}
)GLSL";

// Retroreflector (road cat's eye / reflective tape). No real light: the "headlight" is the camera
// itself (view -Z), which is physically close for a retroreflector since it bounces light back
// toward its source. Lit by a cone around the view direction and a distance falloff; Color is the
// lit glow (alpha = intensity), End Color the faint unlit dot (alpha = how visible).
const char *lookReflectorSource = R"GLSL(
void main() {
	float dist = length(v_viewPos);
	vec3 dir = v_viewPos / max(dist, 1e-4);
	float cone = smoothstep(cos(radians(40.0)), cos(radians(12.0)), -dir.z);
	float range = 1.0 - smoothstep(40.0, 120.0, dist);
	float lit = cone * range;
	float d = length(v_uv) * 2.0;
	float core = smoothstep(0.4, 0.0, d);
	float halo = pow(smoothstep(1.0, 0.0, d), 3.0);
	vec3 litRgb = u_color.rgb * u_color.a * (core * 4.0 + halo * 1.5);
	vec3 dimRgb = u_endColor.rgb * u_endColor.a * core;
	vec3 rgb = mix(dimRgb, litRgb, lit);
	if (max(rgb.r, max(rgb.g, rgb.b)) < 0.002) { discard; }
	fragColor = vec4(rgb, 1.0);
}
)GLSL";

} // namespace

const char *RAS_GetBuiltinParticleLookSource(int look)
{
	switch (look) {
		case GPU_PARTICLE_LOOK_REFLECTOR: return lookReflectorSource;
		case GPU_PARTICLE_LOOK_SMOKE: return lookSmokeSource;
		case GPU_PARTICLE_LOOK_SPARKLE: return lookSparkleSource;
		case GPU_PARTICLE_LOOK_DISSOLVE: return lookDissolveSource;
		case GPU_PARTICLE_LOOK_RAINBOW_TRAIL: return lookRainbowTrailSource;
		case GPU_PARTICLE_LOOK_TORNADO: return lookTornadoSource;
		case GPU_PARTICLE_LOOK_WIND: return lookWindSource;
		case GPU_PARTICLE_LOOK_AURORA: return lookAuroraSource;
		case GPU_PARTICLE_LOOK_FIRE: return lookFireSource;
		default: return "";
	}
}

namespace {

unsigned int CompileDrawProgram(const std::string &customFragShader)
{
	GLuint vert = glCreateShader(GL_VERTEX_SHADER);
	RAS_ShaderSource(vert, drawVertexSource);
	glCompileShader(vert);

	// A custom script supplies its own `void main()`; the preamble already declares every
	// varying/uniform it might use (see drawFragmentPreamble above).
	// The look's main() is renamed and wrapped so soft particles (fade where the sprite meets
	// the scene geometry) apply to every look, built-in or custom, without each one doing it.
	const std::string fragSourceStr = std::string(drawFragmentPreamble) +
		"#define main particle_look_main\n" +
		(customFragShader.empty() ? drawFragmentDefaultMain : customFragShader) +
		"\n#undef main\n" + drawFragmentSoftMain;
	const char *fragSource = fragSourceStr.c_str();

	GLuint frag = glCreateShader(GL_FRAGMENT_SHADER);
	RAS_ShaderSource(frag, fragSource);
	glCompileShader(frag);

	GLint status;
	GLchar log[2048];
	GLsizei length = 0;

	glGetShaderiv(vert, GL_COMPILE_STATUS, &status);
	if (!status) {
		glGetShaderInfoLog(vert, sizeof(log), &length, log);
#ifdef __EMSCRIPTEN__
		particle_shader_web_diagnostic("compile", "vertex", "particle-draw", log);
#endif
		CM_Error("particle draw vertex shader compile failed:\n" << log);
		glDeleteShader(vert);
		glDeleteShader(frag);
		return 0;
	}
	glGetShaderiv(frag, GL_COMPILE_STATUS, &status);
	if (!status) {
		glGetShaderInfoLog(frag, sizeof(log), &length, log);
#ifdef __EMSCRIPTEN__
		particle_shader_web_diagnostic("compile", "fragment", "particle-draw", log);
#endif
		CM_Error("particle draw fragment shader compile failed:\n" << log);
		glDeleteShader(vert);
		glDeleteShader(frag);
		return 0;
	}

	GLuint program = glCreateProgram();
	glAttachShader(program, vert);
	glAttachShader(program, frag);
	// Locations must match the draw VAOs built in RAS_ParticleBuffer::Create: 0 = per-vertex
	// quad corner (divisor 0), 1/2 = per-instance particle position/age (divisor 1).
	glBindAttribLocation(program, 0, "in_corner");
	glBindAttribLocation(program, 1, "in_particlePos");
	glBindAttribLocation(program, 2, "in_particleAge");
	glLinkProgram(program);

	glGetProgramiv(program, GL_LINK_STATUS, &status);
	glDeleteShader(vert);
	glDeleteShader(frag);
	if (!status) {
		glGetProgramInfoLog(program, sizeof(log), &length, log);
#ifdef __EMSCRIPTEN__
		particle_shader_web_diagnostic("link", "", "particle-draw", log);
#endif
		CM_Error("particle draw program link failed:\n" << log);
		glDeleteProgram(program);
		return 0;
	}

	return program;
}

std::weak_ptr<RAS_ParticleShaderCache> g_particleShaderCache;

// Fase P: one compiled cache per unique custom fragment script text, alongside the single
// default (empty-script) cache above. Keyed by the raw script text rather than a hash -- scripts
// are short, this map is only touched when an emitter's script changes (not per frame), and a
// weak_ptr entry left behind after its cache is destroyed is just an inert map slot, recompiled
// in place next time that exact text is used again.
std::map<std::string, std::weak_ptr<RAS_ParticleShaderCache>> g_customParticleShaderCaches;

} // namespace

RAS_ParticleShaderCache::RAS_ParticleShaderCache(const std::string &customFragShader)
	:m_drawProgram(0),
	m_drawViewLoc(-1),
	m_drawProjLoc(-1),
	m_drawLifetimeLoc(-1),
	m_drawSizeLoc(-1),
	m_drawColorLoc(-1),
	m_drawTextureLoc(-1),
	m_drawUseTextureLoc(-1),
	m_drawEndColorLoc(-1),
	m_drawEndSizeLoc(-1),
	m_drawTimeLoc(-1),
	m_drawUseSizeCurveLoc(-1),
	m_drawSizeCurveTexLoc(-1),
	m_drawUseColorCurveLoc(-1),
	m_drawColorCurveTexLoc(-1),
	m_deltaTimeLoc(-1),
	m_lifetimeLoc(-1),
	m_emitterRadiusLoc(-1),
	m_velocityRandomnessLoc(-1),
	m_timeLoc(-1),
	m_gravityLoc(-1),
	m_emitterPosLoc(-1),
	m_velocityBaseLoc(-1),
	m_emissionDirLoc(-1),
	m_emissionAngleLoc(-1),
	m_collisionModeLoc(-1),
	m_collisionHeightLoc(-1),
	m_collisionBounceLoc(-1),
	m_collisionFrictionLoc(-1),
	m_collisionViewProjLoc(-1),
	m_collisionDepthTexLoc(-1),
	m_collisionDepthTexValidLoc(-1),
	m_valid(false)
{
	m_updateShader.reset(new RAS_TransformFeedbackShader());
	const std::vector<std::pair<int, std::string>> attribLocations = {
		{0, "in_position"}, {1, "in_velocity"}, {2, "in_age"}
	};
	if (!m_updateShader->Create(updateVertexSource, {"out_position", "out_velocity", "out_age"}, attribLocations)) {
		return;
	}

	m_drawProgram = CompileDrawProgram(customFragShader);
	if (!m_drawProgram) {
		return;
	}

	m_drawViewLoc = glGetUniformLocation(m_drawProgram, "u_view");
	m_drawProjLoc = glGetUniformLocation(m_drawProgram, "u_projection");
	m_drawLifetimeLoc = glGetUniformLocation(m_drawProgram, "u_lifetime");
	m_drawSizeLoc = glGetUniformLocation(m_drawProgram, "u_size");
	m_drawColorLoc = glGetUniformLocation(m_drawProgram, "u_color");
	m_drawTextureLoc = glGetUniformLocation(m_drawProgram, "u_texture");
	m_drawUseTextureLoc = glGetUniformLocation(m_drawProgram, "u_useTexture");
	m_drawFlipbookLoc = glGetUniformLocation(m_drawProgram, "u_flipbook");
	m_drawBillboardModeLoc = glGetUniformLocation(m_drawProgram, "u_billboardMode");
	m_drawModelLoc = glGetUniformLocation(m_drawProgram, "u_model");
	m_drawStaticLoc = glGetUniformLocation(m_drawProgram, "u_static");
	m_drawEndColorLoc = glGetUniformLocation(m_drawProgram, "u_endColor");
	m_drawEndSizeLoc = glGetUniformLocation(m_drawProgram, "u_endSize");
	m_drawTimeLoc = glGetUniformLocation(m_drawProgram, "u_time");
	m_drawUseSizeCurveLoc = glGetUniformLocation(m_drawProgram, "u_useSizeCurve");
	m_drawSizeCurveTexLoc = glGetUniformLocation(m_drawProgram, "u_sizeCurveTex");
	m_drawUseColorCurveLoc = glGetUniformLocation(m_drawProgram, "u_useColorCurve");
	m_drawColorCurveTexLoc = glGetUniformLocation(m_drawProgram, "u_colorCurveTex");
	m_drawSoftDepthTexLoc = glGetUniformLocation(m_drawProgram, "u_softDepthTex");
	m_drawSoftValidLoc = glGetUniformLocation(m_drawProgram, "u_softValid");
	m_drawProjZLoc = glGetUniformLocation(m_drawProgram, "u_projZ");
	m_drawSoftDistanceLoc = glGetUniformLocation(m_drawProgram, "u_softDistance");
	m_drawSoftOriginLoc = glGetUniformLocation(m_drawProgram, "u_softOrigin");

	const GLuint updateProgram = m_updateShader->GetProgram();
	m_deltaTimeLoc = glGetUniformLocation(updateProgram, "u_deltaTime");
	m_lifetimeLoc = glGetUniformLocation(updateProgram, "u_lifetime");
	m_emitterRadiusLoc = glGetUniformLocation(updateProgram, "u_emitterRadius");
	m_velocityRandomnessLoc = glGetUniformLocation(updateProgram, "u_velocityRandomness");
	m_timeLoc = glGetUniformLocation(updateProgram, "u_time");
	m_gravityLoc = glGetUniformLocation(updateProgram, "u_gravity");
	m_emitterPosLoc = glGetUniformLocation(updateProgram, "u_emitterPos");
	m_velocityBaseLoc = glGetUniformLocation(updateProgram, "u_velocityBase");
	m_emissionDirLoc = glGetUniformLocation(updateProgram, "u_emissionDir");
	m_emissionAngleLoc = glGetUniformLocation(updateProgram, "u_emissionAngle");
	m_burstModeLoc = glGetUniformLocation(updateProgram, "u_burstMode");
	m_burstNowLoc = glGetUniformLocation(updateProgram, "u_burstNow");
	m_dragLoc = glGetUniformLocation(updateProgram, "u_drag");

	m_collisionModeLoc = glGetUniformLocation(updateProgram, "u_collisionMode");
	m_collisionHeightLoc = glGetUniformLocation(updateProgram, "u_collisionHeight");
	m_collisionBounceLoc = glGetUniformLocation(updateProgram, "u_collisionBounce");
	m_collisionFrictionLoc = glGetUniformLocation(updateProgram, "u_collisionFriction");
	m_collisionViewProjLoc = glGetUniformLocation(updateProgram, "u_collisionViewProj");
	m_collisionDepthTexLoc = glGetUniformLocation(updateProgram, "u_collisionDepthTex");
	m_collisionDepthTexValidLoc = glGetUniformLocation(updateProgram, "u_collisionDepthTexValid");

	m_useVortexLoc = glGetUniformLocation(updateProgram, "u_useVortex");
	m_vortexRotationSpeedLoc = glGetUniformLocation(updateProgram, "u_vortexRotationSpeed");
	m_vortexRadiusTopLoc = glGetUniformLocation(updateProgram, "u_vortexRadiusTop");
	m_vortexHeightLoc = glGetUniformLocation(updateProgram, "u_vortexHeight");
	m_vortexAxisLoc = glGetUniformLocation(updateProgram, "u_vortexAxis");

	m_valid = true;
}

RAS_ParticleShaderCache::~RAS_ParticleShaderCache()
{
	if (m_drawProgram) {
		glDeleteProgram(m_drawProgram);
	}
}

std::shared_ptr<RAS_ParticleShaderCache> RAS_ParticleShaderCache::Get(const std::string &customFragShader)
{
	if (customFragShader.empty()) {
		std::shared_ptr<RAS_ParticleShaderCache> existing = g_particleShaderCache.lock();
		if (existing) {
			return existing;
		}

		std::shared_ptr<RAS_ParticleShaderCache> created(new RAS_ParticleShaderCache(customFragShader));
		if (!created->Ok()) {
			return nullptr;
		}

		g_particleShaderCache = created;
		return created;
	}

	std::weak_ptr<RAS_ParticleShaderCache> &slot = g_customParticleShaderCaches[customFragShader];
	std::shared_ptr<RAS_ParticleShaderCache> existing = slot.lock();
	if (existing) {
		return existing;
	}

	std::shared_ptr<RAS_ParticleShaderCache> created(new RAS_ParticleShaderCache(customFragShader));
	if (!created->Ok()) {
		return nullptr;
	}

	slot = created;
	return created;
}
