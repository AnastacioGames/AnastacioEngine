
#ifdef USE_CORE_PROFILE
in vec2 texCoordVarying;

out vec4 fragColor;
  #define gl_FragColor fragColor
#endif

uniform sampler2D bgl_RenderedTexture;
uniform sampler2D bgl_DepthTexture;
uniform float bgl_RenderedTextureWidth;
uniform float bgl_RenderedTextureHeight;

uniform vec4 ge_LensFlareParams; // scale, intensity, time, quality (0 High, 1 Medium, 2 Low)
uniform vec2 ge_LensFlareSunPos; // sun position in screen space, [0,1]

vec2 texcoord;

float lensNoise(float n)
{
	return fract(sin(n));
}

float lensNoise(vec2 co)
{
	return fract(sin(dot(co.xy, vec2(12.9898, 78.233))) * 43758.5453);
}

/* quality: 0 High, 1 Medium (no small ghosts), 2 Low (glow and the big ghosts only, no noise). */
vec3 lensflare(vec2 uv, vec2 pos, float sunscale, float timer, float quality)
{
	vec2 main = uv - pos;
	vec2 uvd = uv * length(uv);

	if (quality > 1.5) {
		float g0 = 1.8 / (length(main) / sunscale + 1.0);
		vec2 d2 = uvd + 0.8 * pos, d22 = uvd + 0.85 * pos, d23 = uvd + 0.9 * pos;
		vec3 ghost = vec3(0.25 / (1.0 + 32.0 * dot(d2, d2)), 0.23 / (1.0 + 32.0 * dot(d22, d22)),
		                  0.21 / (1.0 + 32.0 * dot(d23, d23)));
		return ghost + vec3(g0);
	}

	float ang = atan(main.y, main.x);
	float dist = length(main);
	dist = pow(dist, 0.1);
	float n = lensNoise(vec2((ang - timer / 9.0) * 16.0, dist * 32.0));

	float f0 = 1.0 / (length(uv - pos) / sunscale + 1.0);
	f0 = f0 + f0 * (sin((ang + timer / 18.0 + lensNoise(abs(ang) + n / 2.0) * 2.0) * 12.0) * 0.1 + dist * 0.1 + 0.8);

	float f2 = max(1.0 / (1.0 + 32.0 * pow(length(uvd + 0.8 * pos), 2.0)), 0.0) * 0.25;
	float f22 = max(1.0 / (1.0 + 32.0 * pow(length(uvd + 0.85 * pos), 2.0)), 0.0) * 0.23;
	float f23 = max(1.0 / (1.0 + 32.0 * pow(length(uvd + 0.9 * pos), 2.0)), 0.0) * 0.21;

	vec2 uvx = mix(uv, uvd, -0.5);

	float f4 = max(0.01 - pow(length(uvx + 0.4 * pos), 2.4), 0.0) * 6.0;
	float f42 = max(0.01 - pow(length(uvx + 0.45 * pos), 2.4), 0.0) * 5.0;
	float f43 = max(0.01 - pow(length(uvx + 0.5 * pos), 2.4), 0.0) * 3.0;

	vec3 c = vec3(f0);
	c.r += f2 + f4;
	c.g += f22 + f42;
	c.b += f23 + f43;
	if (quality > 0.5) {
		return c;
	}

	uvx = mix(uv, uvd, -0.4);

	float f5 = max(0.01 - pow(length(uvx + 0.2 * pos), 5.5), 0.0) * 2.0;
	float f52 = max(0.01 - pow(length(uvx + 0.4 * pos), 5.5), 0.0) * 2.0;
	float f53 = max(0.01 - pow(length(uvx + 0.6 * pos), 5.5), 0.0) * 2.0;

	uvx = mix(uv, uvd, -0.5);

	float f6 = max(0.01 - pow(length(uvx - 0.3 * pos), 1.6), 0.0) * 6.0;
	float f62 = max(0.01 - pow(length(uvx - 0.325 * pos), 1.6), 0.0) * 3.0;
	float f63 = max(0.01 - pow(length(uvx - 0.35 * pos), 1.6), 0.0) * 5.0;

	c.r += f5 + f6;
	c.g += f52 + f62;
	c.b += f53 + f63;

	return c;
}

/* Only the very bright pixels (the sun, its glints on water, lamps) feed the streaks. */
vec3 flare_bright(vec2 uv)
{
	vec3 c = texture(bgl_RenderedTexture, clamp(uv, 0.0, 1.0)).rgb;
	float l = dot(c, vec3(0.333));
	return c * smoothstep(0.8, 1.05, l);
}

/* Anamorphic streak: the bright pixels smeared sideways, bluish like a cinema lens. */
vec3 flare_streak(vec2 uv)
{
	float step_px = max(bgl_RenderedTextureHeight / 720.0, 0.5) / bgl_RenderedTextureWidth;
	vec3 sum = vec3(0.0);
	for (int i = 1; i <= 8; i++) {
		float o = float(i);
		float w = exp(-0.3 * o);
		float d = o * o * 1.3 * step_px;
		sum += (flare_bright(uv + vec2(d, 0.0)) + flare_bright(uv - vec2(d, 0.0))) * w;
	}
	return sum * vec3(0.5, 0.72, 1.0) * 0.22;
}

/* Rays toward the sun: each pixel gathers the bright pixels on the line to the sun. */
vec3 flare_rays(vec2 uv, vec2 sun_uv)
{
	vec2 dir = (sun_uv - uv) * 0.45 / 10.0;
	vec3 sum = vec3(0.0);
	float w = 1.0;
	vec2 p = uv;
	for (int i = 0; i < 10; i++) {
		p += dir;
		sum += flare_bright(p) * w;
		w *= 0.86;
	}
	return sum * vec3(1.0, 0.92, 0.75) * 0.09;
}

void main()
{
#ifdef USE_CORE_PROFILE
	texcoord = texCoordVarying;
#else
	texcoord = gl_TexCoord[0].st;
#endif

	vec4 renderedTex = texture(bgl_RenderedTexture, texcoord);

	float sunScale = ge_LensFlareParams.x * 0.02;
	float intensity = ge_LensFlareParams.y;
	float timer = ge_LensFlareParams.z;

	/* Cheap sun occlusion: depth-compare at the sun's own screen position instead
	 * of a CPU rayCast. bgl_DepthTexture reads 1.0 on background/sky (same convention
	 * as the light scattering filter), so anything nearer than that hides the sun. */
	float sunDepth = texture(bgl_DepthTexture, clamp(ge_LensFlareSunPos, 0.0, 1.0)).x;
	float visibility = smoothstep(0.995, 1.0, sunDepth);

	if (ge_LensFlareSunPos.x < 0.0 || ge_LensFlareSunPos.x > 1.0 ||
	    ge_LensFlareSunPos.y < 0.0 || ge_LensFlareSunPos.y > 1.0) {
		visibility = 0.0;
	}

	/* Streaks of the bright glints on the water and the lamps: Low quality skips them. */
	if (ge_LensFlareParams.w < 1.5) {
		renderedTex.rgb += flare_streak(texcoord) * intensity;
	}

	/* Sun hidden or off screen: every pixel takes this branch together, so the
	 * flare math below (pow/noise per pixel) costs nothing on weak GPUs. */
	if (visibility <= 0.0) {
		gl_FragColor = renderedTex;
		return;
	}
	if (ge_LensFlareParams.w < 1.5) {
		renderedTex.rgb += flare_rays(texcoord, ge_LensFlareSunPos) * intensity * visibility;
	}

	float xconv = bgl_RenderedTextureWidth / bgl_RenderedTextureHeight;
	vec2 sunPos = vec2((ge_LensFlareSunPos.x - 0.5) * xconv, ge_LensFlareSunPos.y - 0.5);
	vec2 uv = vec2((texcoord.x - 0.5) * xconv, texcoord.y - 0.5);

	vec3 lens = lensflare(uv, sunPos, sunScale, timer, ge_LensFlareParams.w);
	renderedTex.rgb += lens * intensity * visibility;

	gl_FragColor = renderedTex;
}
