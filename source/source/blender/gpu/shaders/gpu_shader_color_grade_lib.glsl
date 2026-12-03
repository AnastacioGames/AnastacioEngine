/* Color grading after the tonemap, shared by the game filter and the viewport.
 * [0] saturation, temperature, contrast, vibrance  [1] gain, gamma, tint intensity, enabled
 * [2] lift  [3] shadow tint  [4] midtone tint  [5] highlight tint (0.5 = neutral). */
uniform vec4 ge_ColorGrade[6];

vec3 colorGrade(vec3 c)
{
	if (ge_ColorGrade[1].w < 0.5) {
		return c;
	}
	vec4 a = ge_ColorGrade[0];
	vec4 b = ge_ColorGrade[1];
	c *= b.x;
	c += ge_ColorGrade[2].rgb * clamp(1.0 - c, 0.0, 1.0);
	c = pow(max(c, vec3(0.0)), vec3(1.0 / max(b.y, 0.01)));
	c *= vec3(1.0 + 0.2 * a.y, 1.0, 1.0 - 0.2 * a.y);
	c = (c - 0.5) * (1.0 + a.z) + 0.5;
	float luma = dot(c, vec3(0.2126, 0.7152, 0.0722));
	float chroma = clamp(max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b)), 0.0, 1.0);
	c = mix(vec3(luma), c, a.x * max(1.0 + a.w * (1.0 - chroma), 0.0));
	float shadows = 1.0 - smoothstep(0.0, 0.5, luma);
	float highlights = smoothstep(0.5, 1.0, luma);
	vec3 tint = ge_ColorGrade[3].rgb * shadows + ge_ColorGrade[4].rgb * (1.0 - shadows - highlights) +
	            ge_ColorGrade[5].rgb * highlights;
	c = mix(c, c * tint * 2.0, b.z);
	return clamp(c, 0.0, 1.0);
}
