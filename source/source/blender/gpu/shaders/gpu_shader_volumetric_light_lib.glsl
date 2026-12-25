/* Volumetric Lighting (Render > Post Processing), the Range 1.8 "Fake Volumetric": an additive glow around
 * Point lamps (analytic, no raymarch), the cone of Spot lamps (raymarched, with their shadow map) and the
 * shafts of the Sun, composited over the image with a screen blend.
 * Shared by the game filter (RAS_VolumetricLighting2DFilter.glsl) and the 3D View pass
 * (gpu_shader_fx_volumetric_light_frag.glsl): both prepend this text and call volApply(). Lamp data is in view
 * space, filled by KX_FillVolumetricLighting (KX_RenderPipeline.cpp) and gpu_volumetric_fill (gpu_compositing.c). */

#define VOL_MAX_LIGHTS 24

/* x lamp count, y steps, z point intensity, w spot intensity */
uniform vec4 vol_params;
/* xyz view space position, w radius (Point glow) */
uniform vec4 vol_pos[VOL_MAX_LIGHTS];
/* xyz view space direction the Spot points to, w how far the cone reaches */
uniform vec4 vol_dir[VOL_MAX_LIGHTS];
/* rgb color, w energy */
uniform vec4 vol_col[VOL_MAX_LIGHTS];
/* x type (0 Point, 1 Spot), y strength, z shadow slot (-1 none), w shadow bias */
uniform vec4 vol_info[VOL_MAX_LIGHTS];
/* x cos of the cone edge, y blend of the edge */
uniform vec4 vol_cone[VOL_MAX_LIGHTS];
/* [0] xyz view space direction toward the Sun, w distance
 * [1] rgb color * intensity, w 1 when the Sun glows
 * [2] x 1 when it has a shadow map, y shadow bias */
uniform vec4 vol_sun[3];
/* view space -> shadow map: 0..7 Spot slots, 8 Sun */
uniform mat4 vol_mats[9];

uniform sampler2DShadow vol_shadow0;
uniform sampler2DShadow vol_shadow1;
uniform sampler2DShadow vol_shadow2;
uniform sampler2DShadow vol_shadow3;
uniform sampler2DShadow vol_shadow4;
uniform sampler2DShadow vol_shadow5;
uniform sampler2DShadow vol_shadow6;
uniform sampler2DShadow vol_shadow7;
uniform sampler2DShadow vol_sunshadow;

/* Where the view ray starts, in view space: 0 in perspective, on the near plane in orthographic. */
vec3 vol_origin = vec3(0.0);
/* Half the width of an orthographic view, 0 in perspective. */
float vol_halfwidth = 0.0;

float vol_random(vec2 p)
{
	return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453);
}

float vol_shadow_lookup(int slot, vec4 co)
{
	if (slot == 0) return textureProj(vol_shadow0, co);
	if (slot == 1) return textureProj(vol_shadow1, co);
	if (slot == 2) return textureProj(vol_shadow2, co);
	if (slot == 3) return textureProj(vol_shadow3, co);
	if (slot == 4) return textureProj(vol_shadow4, co);
	if (slot == 5) return textureProj(vol_shadow5, co);
	if (slot == 6) return textureProj(vol_shadow6, co);
	return textureProj(vol_shadow7, co);
}

/* 1 when the point is lit by the Spot with that shadow slot (outside the map = lit). */
float vol_spot_shadow(int i, vec3 p)
{
	int slot = int(vol_info[i].z + 0.5);
	if (vol_info[i].z < -0.5) {
		return 1.0;
	}
	vec4 co = vol_mats[slot] * vec4(p, 1.0);
	co.z -= vol_info[i].w * co.w;
	if (co.w <= 0.00001) {
		return 1.0;
	}
	vec3 q = co.xyz / co.w;
	if (q.x <= 0.0 || q.x >= 1.0 || q.y <= 0.0 || q.y >= 1.0 || q.z <= 0.0 || q.z >= 1.0) {
		return 1.0;
	}
	return vol_shadow_lookup(slot, co);
}

/* Range's smooth glow: 1 / (1 + 4 x^2) squared around the closest point of the camera ray. */
float vol_point(vec3 rayDir, vec3 lampPosition, float rayLength, float radius, bool hasSurface)
{
	float safeRadius = max(radius, 0.00001);
	float rawT = dot(lampPosition, rayDir);
	float t = hasSurface ? clamp(rawT, 0.0, rayLength) : max(rawT, 0.0);

	float lightDistSq = dot(lampPosition, lampPosition);
	/* From the vector, not from squared lengths: the 3D View in orthographic starts very far away. */
	vec3 toLamp = lampPosition - rayDir * t;
	float distSq = dot(toLamp, toLamp);

	float xSq = distSq / (safeRadius * safeRadius);
	float scattering = 1.0 / (1.0 + xSq * 4.0);
	scattering *= scattering;

	/* No flat cut when the lamp passes behind or very close to the camera. */
	float behindFade = smoothstep(-safeRadius, safeRadius, rawT);
	float nearFade = smoothstep(safeRadius * 0.6, safeRadius, sqrt(lightDistSq));
	return scattering * behindFade * nearFade;
}

float vol_spot(int i, vec3 rayDir, float rayLength, bool hasSurface)
{
	vec3 lampPosition = vol_pos[i].xyz - vol_origin;
	vec3 spotDir = normalize(vol_dir[i].xyz);

	float maxDistance = max(vol_dir[i].w, 0.0001);
	/* March only the part of the ray inside a sphere that holds the cone, so every step counts. */
	float reach = maxDistance / max(vol_cone[i].x, 0.1);
	float middle = dot(lampPosition, rayDir);
	vec3 toLamp = lampPosition - rayDir * middle;
	float halfChordSq = reach * reach - dot(toLamp, toLamp);
	if (halfChordSq <= 0.0) {
		return 0.0;
	}
	float halfChord = sqrt(halfChordSq);
	float marchStart = max(middle - halfChord, 0.0);
	float marchEnd = middle + halfChord;
	if (hasSurface) {
		marchEnd = min(marchEnd, rayLength);
	}
	if (marchEnd - marchStart <= 0.0001) {
		return 0.0;
	}

	int steps = max(int(vol_params.y), 1);
	float stepLength = (marchEnd - marchStart) / float(steps);
	float jitter = steps > 32 ? 0.5 : vol_random(gl_FragCoord.xy);
	float spotCos = vol_cone[i].x;
	float spotBlend = vol_cone[i].y;
	float scattering = 0.0;

	for (int s = 0; s < 256; s++) {
		if (s >= steps) {
			break;
		}
		float t = marchStart + (float(s) + jitter) * stepLength;
		vec3 samplePosition = rayDir * t;
		vec3 fromLight = samplePosition - lampPosition;

		float axial = dot(fromLight, spotDir);
		if (axial <= 0.0 || axial >= maxDistance) {
			continue;
		}
		float dist = length(fromLight);
		if (dist <= 0.0001) {
			continue;
		}
		float coneDot = dot(fromLight / dist, spotDir);
		if (coneDot <= spotCos) {
			continue;
		}

		float coneFade = spotBlend > 0.00001 ?
			smoothstep(spotCos, min(spotCos + spotBlend, 1.0), coneDot) : 1.0;
		float body = mix(0.55, 1.0, clamp((coneDot - spotCos) / max(1.0 - spotCos, 0.0001), 0.0, 1.0));
		float distanceFade = 1.0 - smoothstep(maxDistance * 0.75, maxDistance, axial);
		float startFade = smoothstep(0.0, maxDistance * 0.02, axial);
		float surfaceFade = hasSurface ? smoothstep(0.0, stepLength * 1.5, rayLength - t) : 1.0;

		scattering += coneFade * body * distanceFade * startFade * surfaceFade * vol_spot_shadow(i, vol_origin + samplePosition);
	}
	return scattering * stepLength / maxDistance;
}

/* The Sun has no position or cone: integrate how much of the camera ray is lit. */
vec3 vol_sun_glow(vec3 rayDir, float rayLength, bool hasSurface)
{
	float distance = max(vol_sun[0].w, 0.1);
	/* The 3D View in orthographic puts the near plane far behind its pivot (z = 0): start about where the eye
	 * is in perspective with the same framing. */
	float start = max(vol_origin.z - vol_halfwidth, 0.0);
	float end = hasSurface ? min(rayLength - start, distance) : distance;
	if (end <= 0.0) {
		return vec3(0.0);
	}
	int steps = max(int(vol_params.y), 1);
	float stepLength = end / float(steps);
	float visibility = 0.0;
	for (int s = 0; s < 256; s++) {
		if (s >= steps) {
			break;
		}
		float lit = 1.0;
		if (vol_sun[2].x > 0.5) {
			vec4 co = vol_mats[8] * vec4(vol_origin + rayDir * (start + (float(s) + 0.5) * stepLength), 1.0);
			co.z -= vol_sun[2].y * co.w;
			vec3 q = co.xyz / co.w;
			if (co.w > 0.0 && all(greaterThan(q, vec3(0.0))) && all(lessThan(q, vec3(1.0)))) {
				lit = textureProj(vol_sunshadow, co);
			}
		}
		visibility += lit;
	}
	/* Mild forward scattering, bounded so looking toward the Sun does not blow out. */
	float alignment = max(dot(rayDir, normalize(vol_sun[0].xyz)), 0.0);
	float phase = 0.25 + 0.75 * alignment * alignment;
	return vol_sun[1].rgb * phase * visibility * stepLength / distance;
}

/* The image with the glow over it. depth is the depth buffer value, invproj the inverse projection. */
vec4 volApply(vec4 baseColor, float depth, vec2 texcoord, mat4 invproj)
{
	bool hasSurface = depth < 0.999999;
	vec2 ndc = texcoord * 2.0 - 1.0;
	vec4 viewPoint = invproj * vec4(ndc, hasSurface ? depth * 2.0 - 1.0 : 0.0, 1.0);
	viewPoint.xyz /= viewPoint.w;

	/* In orthographic the inverse projection keeps w constant and the rays are parallel. */
	if (abs(invproj[2][3]) < 1e-9) {
		vec4 nearPoint = invproj * vec4(ndc, -1.0, 1.0);
		vol_origin = nearPoint.xyz / nearPoint.w;
		vol_halfwidth = max(invproj[0][0], invproj[1][1]);
	}

	vec3 ray = viewPoint.xyz - vol_origin;
	float rayLength = length(ray);
	if (rayLength <= 0.00001) {
		return baseColor;
	}
	vec3 rayDir = ray / rayLength;
	vec3 scattering = vec3(0.0);
	int count = int(vol_params.x + 0.5);

	for (int i = 0; i < VOL_MAX_LIGHTS; i++) {
		if (i >= count) {
			break;
		}
		float factor;
		float intensity;
		if (vol_info[i].x < 0.5) {
			factor = vol_point(rayDir, vol_pos[i].xyz - vol_origin, rayLength, vol_pos[i].w, hasSurface);
			intensity = vol_params.z;
		}
		else {
			factor = vol_spot(i, rayDir, rayLength, hasSurface);
			intensity = vol_params.w;
		}
		/* Soft clamp of the energy so a very strong lamp does not wash the screen out. */
		float energy = max(vol_col[i].w, 0.0);
		float compressedEnergy = energy / (1.0 + energy * 0.15);
		scattering += vol_col[i].rgb * compressedEnergy * vol_info[i].y * intensity * factor;
	}

	if (vol_sun[1].w > 0.5) {
		scattering += vol_sun_glow(rayDir, rayLength, hasSurface);
	}

	vec3 glow = clamp(scattering, 0.0, 1.0);
	return vec4(1.0 - (1.0 - baseColor.rgb) * (1.0 - glow), baseColor.a);
}
