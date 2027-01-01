/* Camera inside a water volume (KX_UpdateWaterVolume): distance fog toward the water color and a
 * small wobble. The water line is decided per pixel, on the near plane, against the wave surface
 * under the camera. */

#ifdef USE_CORE_PROFILE
in vec2 texCoordVarying;

out vec4 fragColor;
  #define gl_FragColor fragColor
  #define texcoord texCoordVarying
#else
  #define texcoord gl_TexCoord[0].st
  #define texture texture2D
#endif

uniform sampler2D bgl_RenderedTexture;
uniform sampler2D bgl_DepthTexture;
uniform mat4 unfinvprojmat;

/* [0..3] view -> world
 * [4] xy surface slope under the camera, z surface height there, w highest crest
 * [5] rgb fog color, w visibility distance
 * [6] x distortion, y time, zw camera position
 * [7] x caustics strength, y caustics scale, z dust, w lens state: elapsed centiseconds * 128 + strength hundredths, 0 = none */
uniform vec4 water_data[8];

float hash(vec3 p)
{
	p = fract(p * 0.3183099 + vec3(0.11, 0.27, 0.43));
	p *= 17.0;
	return fract(p.x * p.y * p.z * (p.x + p.y + p.z));
}

/* Same hash and noise as water_noise() in gpu_shader_material.glsl: the pattern must not change when
 * the camera crosses the surface. */
float hash2(vec2 p)
{
	vec3 q = fract(vec3(p.xyx) * 0.1031);
	q += dot(q, q.yzx + 33.33);
	return fract((q.x + q.y) * q.z);
}

float noise(vec2 p)
{
	vec2 i = floor(p), f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash2(i), hash2(i + vec2(1.0, 0.0)), f.x),
	           mix(hash2(i + vec2(0.0, 1.0)), hash2(i + vec2(1.0, 1.0)), f.x), f.y);
}

/* Same pattern as water_caustics() in gpu_shader_material.glsl. */
float caustics(vec2 p, float time)
{
	float a = noise(p * 1.6 + vec2(time * 0.35, time * 0.21));
	float b = noise(p * 1.6 - vec2(time * 0.27, time * 0.31) + 17.3);
	return pow(1.0 - abs(a - b), 16.0);
}

/* Specks fixed in the world and slowly drifting, on four shells around the camera. */
float dust(vec3 front, vec3 dir, float dist, float time)
{
	float sum = 0.0;
	for (int i = 0; i < 4; i++) {
		float d = 0.5 + 0.8 * float(i);
		if (d > dist) {
			break;
		}
		vec3 p = (front + dir * d) * 9.0 + vec3(0.3, 0.2, -0.12) * time;
		vec3 cell = floor(p);
		if (hash(cell) > 0.93) {
			vec3 center = 0.3 + 0.4 * vec3(hash(cell + 1.7), hash(cell + 5.3), hash(cell + 9.1));
			sum += (1.0 - smoothstep(0.05, 0.22, length(fract(p) - center))) * (1.0 - 0.2 * float(i));
		}
	}
	return sum;
}

/* Drops running down the lens: how far to bend the screen lookup, and their rim light in z. */
vec3 lens_drops(vec2 uv, float aspect, float time, float amount)
{
	vec3 sum = vec3(0.0);
	for (int layer = 0; layer < 2; layer++) {
		float cells = 7.0 + 6.0 * float(layer);
		vec2 p = vec2(uv.x * aspect, uv.y) * cells;
		float column = floor(p.x);
		p.y += time * (0.15 + 0.5 * hash2(vec2(column, float(layer))));
		vec2 cell = floor(p);
		float pick = hash2(cell + 17.0 * float(layer));
		if (pick > 0.22 * amount) {
			continue;
		}
		vec2 center = 0.3 + 0.4 * vec2(hash2(cell + 3.1), hash2(cell + 7.7));
		float radius = (0.10 + 0.12 * hash2(cell + 11.3)) * sqrt(amount);
		vec2 d = (fract(p) - center) / radius;
		d.y *= 0.8;
		float r = length(d);
		if (r < 1.0) {
			sum.xy -= d * radius / cells * 1.4 * vec2(1.0 / aspect, 1.0);
			sum.z += smoothstep(0.6, 1.0, r) * (1.0 - smoothstep(0.85, 1.0, r)) * max(d.y, 0.0);
		}
	}
	return sum;
}

/* Water left on the lens after coming out, ported from Martins Upitis' distort.glsl (water 0.99): a film
 * drawn by tall noise streaks that drains away, then a few big drops that dry slowly. Both bend the picture
 * with the per pixel slope of the noise, like a wet lens, and split the colors a little. */
uniform float bgl_RenderedTextureWidth;
uniform float bgl_RenderedTextureHeight;

vec3 grad3(vec3 c)
{
	vec3 h = fract(sin(vec3(dot(c, vec3(127.1, 311.7, 74.7)), dot(c, vec3(269.5, 183.3, 246.1)),
	                        dot(c, vec3(113.5, 271.9, 124.6)))) * 43758.5453);
	return normalize(h * 2.0 - 1.0 + 1e-4);
}

/* 3D gradient noise, about -1..1. */
float pnoise3(vec3 p)
{
	vec3 i = floor(p), f = fract(p);
	vec3 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
	float n[8];
	for (int k = 0; k < 8; k++) {
		vec3 o = vec3(float(k & 1), float((k >> 1) & 1), float((k >> 2) & 1));
		n[k] = dot(grad3(i + o), f - o);
	}
	return 3.4 * mix(mix(mix(n[0], n[1], u.x), mix(n[2], n[3], u.x), u.y),
	                 mix(mix(n[4], n[5], u.x), mix(n[6], n[7], u.x), u.y), u.z);
}

/* elapsed: seconds since the camera came out. strength: the material's Lens Drops (0..1). */
vec3 lens_water(vec2 uv, float elapsed, float strength, float timer, float randomtime, vec3 round_drop)
{
	uv += round_drop.xy;
	float w = bgl_RenderedTextureWidth, h = bgl_RenderedTextureHeight;
	vec2 fadeedge = clamp(uv * 12.0, 0.0, 1.0) - clamp(1.0 - (1.0 - uv) * 12.0, 0.0, 1.0);
	float edge = 1.0 - pow(1.0 - fadeedge.x * fadeedge.y, 2.0);
	float weak = 1.0 - clamp(strength, 0.0, 1.0);

	float film_fast = elapsed * 0.5 + weak * 0.45;
	float drying = elapsed * 0.004 + weak * 0.06;
	float noiz = 0.0, drop = 0.0;
	if (film_fast < 1.2) {
		noiz += pnoise3(vec3(uv * vec2(w / 90.0, h / 200.0) + vec2(0.0, timer * 0.6), 1.0 + timer * 0.2)) * 0.25;
		noiz += pnoise3(vec3(uv * vec2(w / 1200.0, h / 1800.0) + vec2(0.0, timer * 0.5), 3.0 + timer * 0.3)) * 0.75;
	}
	drop += pnoise3(vec3(uv * vec2(w / 40.0, h / 60.0), randomtime / 8.0 + timer * 0.02)) * 0.2;
	drop += pnoise3(vec3(uv * vec2(w / 80.0, h / 200.0), randomtime * 2.1 + timer * 0.03)) * 0.25;

	float drops = smoothstep(film_fast, 0.5 + film_fast, noiz * 0.5 + 0.5);
	float droplet = smoothstep(0.75 + drying, 1.0 + drying, drop * 0.5 + 0.5);
	droplet = pow(clamp(droplet + drops, 0.0, 1.0), 0.1) * 3.0;
	float dropletmask = smoothstep(0.77 + drying, 0.79 + drying, drop * 0.5 + 0.5);
	float mask = smoothstep(0.02 + film_fast, 0.03 + film_fast, noiz * 0.5 + 0.5);

	/* The bend is how fast the field changes from one pixel to the next. */
	vec2 bend = vec2(dFdx(uv.x + droplet), dFdy(uv.y + droplet)) * edge;
	float wet = clamp(dropletmask + mask, 0.0, 1.0);
	float fadein = clamp(elapsed * 10.0, 0.0, 1.0);
	vec3 color = texture(bgl_RenderedTexture, clamp(uv, vec2(0.001), vec2(0.999))).rgb;
	vec3 seen;
	seen.r = texture(bgl_RenderedTexture, clamp(uv - bend * 1.1, vec2(0.001), vec2(0.999))).r;
	seen.g = texture(bgl_RenderedTexture, clamp(uv - bend * 1.2, vec2(0.001), vec2(0.999))).g;
	seen.b = texture(bgl_RenderedTexture, clamp(uv - bend * 1.3, vec2(0.001), vec2(0.999))).b;
	return mix(color, seen, wet * fadein) + 0.35 * round_drop.z;
}

vec3 world_position(vec2 uv, float depth, mat4 viewinv)
{
	vec4 v = unfinvprojmat * vec4(vec3(uv, depth) * 2.0 - 1.0, 1.0);
	return (viewinv * vec4(v.xyz / v.w, 1.0)).xyz;
}

void main()
{
	vec2 uv = texcoord;
	mat4 viewinv = mat4(water_data[0], water_data[1], water_data[2], water_data[3]);
	vec3 front = world_position(uv, 0.0, viewinv);
	float surface = water_data[4].z + dot(water_data[4].xy, front.xy - water_data[6].zw);
	if (front.z > surface) {
		/* [7].w packs the lens state: whole centiseconds since coming out * 128 + the strength in hundredths. */
		float packedDroplets = water_data[7].w;
		if (packedDroplets > 0.0) {
			float strength = mod(packedDroplets, 128.0) / 100.0;
			float elapsed = floor(packedDroplets / 128.0) / 100.0;
			float start = water_data[6].y - elapsed;
			/* Round drops running down on top of the film, drying out over the first 8 seconds. */
			float aspect = abs(dFdy(uv.y) / max(abs(dFdx(uv.x)), 1e-6));
			vec3 round_drop = lens_drops(uv, aspect, water_data[6].y, strength * clamp(1.0 - elapsed / 8.0, 0.0, 1.0));
			vec3 lens = lens_water(uv, elapsed, strength, water_data[6].y, fract(start * 0.173) * 10.0, round_drop);
			/* Eyes adapting to the light: coming out of the dim water the picture starts overexposed and washed
			 * toward white, then settles in a couple of seconds. */
			float glare = exp(-elapsed * 1.2);
			lens = mix(lens, vec3(dot(lens, vec3(0.3333))), 0.35 * glare) * (1.0 + 0.7 * glare);
			gl_FragColor = vec4(lens, 1.0);
			return;
		}
		gl_FragColor = texture(bgl_RenderedTexture, uv);
		return;
	}

	float t = water_data[6].y;
	vec2 wobble = vec2(sin(uv.y * 31.0 + t * 1.9), cos(uv.x * 27.0 + t * 1.6)) * water_data[6].x * 0.012;
	vec2 duv = clamp(uv + wobble, vec2(0.001), vec2(0.999));
	vec4 color = texture(bgl_RenderedTexture, duv);

	vec3 ray = world_position(duv, texture(bgl_DepthTexture, duv).x, viewinv) - front;
	float dist = length(ray);

	if (water_data[7].x > 0.0) {
		vec3 bottom = front + ray;
		float column = water_data[4].z - bottom.z;
		color.rgb *= 1.0 + 1.4 * water_data[7].x * caustics(bottom.xy * water_data[7].y, t) *
		             smoothstep(0.05, 0.35, column) * exp(-0.3 * max(column, 0.0));
	}
	/* Looking up, the water ends at the surface (it writes no depth). Only for rays steep enough to
	 * leave the water: grazing ones reflect back, also where the near plane cuts the surface away. */
	float above = max(water_data[4].w - front.z, 0.0);
	if (ray.z > above) {
		dist *= mix(1.0, above / ray.z, smoothstep(0.55, 0.75, ray.z / dist));
	}

	vec3 water = water_data[5].rgb;
	float fog = 1.0 - exp(-3.0 * dist / water_data[5].w);
	vec3 absorb = mix(vec3(1.0), clamp(water / max(max(water.r, max(water.g, water.b)), 0.001), 0.0, 1.0), 0.45);
	vec3 result = mix(color.rgb * absorb, water, fog);
	if (water_data[7].z > 0.0) {
		result += (water + 0.15) * water_data[7].z * dust(front, ray / max(length(ray), 1e-5), dist, t);
	}
	gl_FragColor = vec4(result, color.a);
}
