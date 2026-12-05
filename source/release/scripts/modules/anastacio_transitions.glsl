// Scene transition effects, shared by the game (KX_SceneTransition.cpp) and the editor preview
// (anastacio_transition_preview.py). Each block starts at "//EFFECT NAME" and defines
// vec4 transition(vec2 uv), as in gl-transitions. A new effect also goes in the C++ and RNA lists.

//EFFECT FADE
vec4 transition(vec2 uv)
{
	vec4 color = vec4(transition_color, 1.0);
	if (progress < 0.5) {
		return mix(getFromColor(uv), color, progress * 2.0);
	}
	return mix(color, getToColor(uv), progress * 2.0 - 1.0);
}

//EFFECT CROSSFADE
vec4 transition(vec2 uv)
{
	return mix(getFromColor(uv), getToColor(uv), progress);
}

//EFFECT WIPE
vec4 transition(vec2 uv)
{
	float edge = progress * 1.04 - 0.02;
	return mix(getFromColor(uv), getToColor(uv), 1.0 - smoothstep(edge - 0.02, edge + 0.02, uv.x));
}

//EFFECT SLIDE
vec4 transition(vec2 uv)
{
	if (uv.x > 1.0 - progress) {
		return getToColor(uv - vec2(1.0 - progress, 0.0));
	}
	return getFromColor(uv + vec2(progress, 0.0));
}

//EFFECT CIRCLE
vec4 transition(vec2 uv)
{
	vec2 size = vec2(ratio, 1.0);
	float dist = length((uv - 0.5) * size);
	float radius = progress * (length(size) * 0.5 + 0.02) - 0.01;
	return mix(getFromColor(uv), getToColor(uv), 1.0 - smoothstep(radius - 0.01, radius + 0.01, dist));
}

//EFFECT BLINDS
vec4 transition(vec2 uv)
{
	return (fract(uv.y * 10.0) < progress) ? getToColor(uv) : getFromColor(uv);
}

//EFFECT PIXELIZE
vec4 transition(vec2 uv)
{
	float blocks = mix(400.0, 12.0, 1.0 - abs(progress * 2.0 - 1.0));
	vec2 grid = vec2(blocks, blocks / ratio);
	vec2 p = (floor(uv * grid) + 0.5) / grid;
	/* Sharp picture at both ends. */
	if (progress < 0.02 || progress > 0.98) {
		p = uv;
	}
	return mix(getFromColor(p), getToColor(p), smoothstep(0.35, 0.65, progress));
}

//EFFECT DISSOLVE
vec4 transition(vec2 uv)
{
	vec2 cell = floor(uv * vec2(ratio, 1.0) * 120.0);
	float noise = fract(sin(dot(cell, vec2(12.9898, 78.233))) * 43758.5453);
	return (noise < progress * 1.001) ? getToColor(uv) : getFromColor(uv);
}

//EFFECT SWIRL
vec4 transition(vec2 uv)
{
	vec2 size = vec2(ratio, 1.0);
	vec2 p = (uv - 0.5) * size;
	float amount = 1.0 - abs(progress * 2.0 - 1.0);
	float falloff = max(0.0, 1.0 - length(p) / (length(size) * 0.5));
	float angle = falloff * falloff * amount * 9.0;
	float s = sin(angle);
	float c = cos(angle);
	vec2 q = vec2(p.x * c - p.y * s, p.x * s + p.y * c) / size + 0.5;
	return mix(getFromColor(q), getToColor(q), smoothstep(0.3, 0.7, progress));
}

//EFFECT CLOCK
vec4 transition(vec2 uv)
{
	vec2 p = (uv - 0.5) * vec2(ratio, 1.0);
	/* 0 at twelve o'clock, growing clockwise. */
	float turn = fract(atan(p.x, p.y) / 6.28318530718);
	return (turn < progress) ? getToColor(uv) : getFromColor(uv);
}

//EFFECT ZOOM
vec4 transition(vec2 uv)
{
	vec2 from = (uv - 0.5) * (1.0 - progress * 0.6) + 0.5;
	vec2 to = (uv - 0.5) * (0.4 + progress * 0.6) + 0.5;
	return mix(getFromColor(from), getToColor(to), smoothstep(0.2, 0.8, progress));
}

//EFFECT GLITCH
vec4 transition(vec2 uv)
{
	float amount = 1.0 - abs(progress * 2.0 - 1.0);
	float line = floor(uv.y * 28.0);
	float noise = fract(sin(line * 91.7 + floor(progress * 18.0) * 47.3) * 43758.5453);
	vec2 shift = vec2((noise - 0.5) * 0.25 * amount, 0.0);
	vec2 split = vec2(0.02 * amount, 0.0);
	float t = step(noise, smoothstep(0.25, 0.75, progress));
	vec2 p = uv + shift;
	vec4 left = mix(getFromColor(p - split), getToColor(p - split), t);
	vec4 mid = mix(getFromColor(p), getToColor(p), t);
	vec4 right = mix(getFromColor(p + split), getToColor(p + split), t);
	return vec4(left.r, mid.g, right.b, 1.0);
}
