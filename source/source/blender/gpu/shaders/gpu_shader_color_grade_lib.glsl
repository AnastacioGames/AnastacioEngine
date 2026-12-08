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

/* Files from Range Engine 1.8 (ge_ColorGrade[2].w = 1). The formulas were fitted to photos of a
 * gray and color chart rendered by Range, so the same values give the same picture: the curves work on
 * the linear color times 2^exposure, and the color grading runs after them in this order. */
vec3 rangeLinear(vec3 c)
{
	c = max(c, vec3(0.0));
	return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}

/* White balance matrix, measured at -1, -0.5, 0, 0.28, 0.5 and 1. Rows are r, g, b. */
vec3 rangeTemperature(vec3 c, float t)
{
	vec3 r0 = vec3(1.0, 0.0, 0.0), g0 = vec3(0.0, 1.0, 0.0), b0 = vec3(0.0, 0.0, 1.0);
	vec3 r1, g1, b1;
	float f;
	t = clamp(t, -1.0, 1.0);
	if (t < -0.5) {
		r0 = vec3(0.9203, -0.1086, -0.0242); g0 = vec3(0.0056, 1.0135, -0.0084); b0 = vec3(0.0115, 0.0411, 1.4525);
		r1 = vec3(0.9462, -0.0735, -0.0156); g1 = vec3(0.0035, 1.0121, -0.0069); b1 = vec3(0.0076, 0.0254, 1.2797);
		f = (t + 1.0) / 0.5;
	}
	else if (t < 0.0) {
		r1 = r0; g1 = g0; b1 = b0;
		r0 = vec3(0.9462, -0.0735, -0.0156); g0 = vec3(0.0035, 1.0121, -0.0069); b0 = vec3(0.0076, 0.0254, 1.2797);
		f = (t + 0.5) / 0.5;
	}
	else if (t < 0.28) {
		r1 = vec3(1.042, 0.0645, 0.0102); g1 = vec3(-0.003, 0.9831, 0.0037); b1 = vec3(-0.0038, -0.016, 0.82);
		f = t / 0.28;
	}
	else if (t < 0.5) {
		r0 = vec3(1.042, 0.0645, 0.0102); g0 = vec3(-0.003, 0.9831, 0.0037); b0 = vec3(-0.0038, -0.016, 0.82);
		r1 = vec3(1.0929, 0.1453, 0.0194); g1 = vec3(-0.0067, 0.9605, 0.0058); b1 = vec3(-0.0084, -0.0314, 0.6595);
		f = (t - 0.28) / 0.22;
	}
	else {
		r0 = vec3(1.0929, 0.1453, 0.0194); g0 = vec3(-0.0067, 0.9605, 0.0058); b0 = vec3(-0.0084, -0.0314, 0.6595);
		r1 = vec3(1.3675, 0.6481, 0.059); g1 = vec3(-0.0314, 0.7848, 0.0099); b1 = vec3(-0.0219, -0.0631, 0.2334);
		f = (t - 0.5) / 0.5;
	}
	return vec3(dot(c, mix(r0, r1, f)), dot(c, mix(g0, g1, f)), dot(c, mix(b0, b1, f)));
}

vec3 rangeRational(vec3 u, float a, float b, float c, float d, float e)
{
	return (a * u * u + b * u + vec3(c)) / (d * u * u + e * u + vec3(1.0));
}

/* params: tonemap type (as in the AGE enum), exposure, gamma. */
vec3 rangeColorGrade(vec3 color, vec3 params)
{
	vec4 a = ge_ColorGrade[0];
	vec4 b = ge_ColorGrade[1];
	vec3 c = max(rangeTemperature(rangeLinear(color) * pow(2.0, params.y), a.y), vec3(0.0));

	if (params.x == 0.0) {
		c = rangeRational(c, 1.96794, -0.108012, -0.0046615, 1.737226, 6.397004);
	}
	else if (params.x == 1.0) {
		vec3 v = mat3(0.59719, 0.07600, 0.02840, 0.35458, 0.90834, 0.13383, 0.04823, 0.01566, 0.83777) * c;
		c = mat3(1.60475, -0.10208, -0.00327, -0.53108, 1.10813, -0.07276, -0.07367, -0.00605, 1.07602) *
		    ((v * (v + 0.0245786) - 0.000090537) / (v * (0.983729 * v + 0.4329510) + 0.238081));
	}
	else if (params.x == 2.0) {
		c = rangeRational(c, 16.33328, 7.748152, 0.05, 16.09429, 13.57660);
	}
	else if (params.x == 3.0) {
		vec3 h = max(c - 0.004, vec3(0.0));
		c = (h * (6.2 * h + 0.5)) / (h * (6.2 * h + 1.7) + 0.06);
	}
	c = pow(clamp(c, 0.0, 1.0), vec3(1.0 / max(params.z, 0.01)));

	c = clamp((c - 0.5) * (1.0 + a.z) + 0.5, 0.0, 1.0);
	c = clamp(c + ge_ColorGrade[2].rgb, 0.0, 1.0);
	c = pow(c, vec3(1.0 / max(b.y, 0.01)));
	c = clamp(c * b.x, 0.0, 1.0);

	vec3 weights = vec3(0.2126, 0.7152, 0.0722);
	float luma = dot(c, weights);
	float chroma = max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b));
	c = clamp(mix(vec3(luma), c, 1.0 + a.w * (1.0 - 0.75 * chroma)), 0.0, 1.0);
	c = clamp(mix(vec3(dot(c, weights)), c, a.x), 0.0, 1.0);

	luma = dot(c, weights);
	float shadows = 1.0 - smoothstep(-0.014, 0.38, luma);
	float midtones = smoothstep(-0.083, 0.585, luma) * (1.0 - smoothstep(0.492, 0.876, luma));
	float highlights = smoothstep(0.598, 0.9, luma);
	vec3 zones = vec3(0.5) + (ge_ColorGrade[3].rgb - 0.5) * shadows + (ge_ColorGrade[4].rgb - 0.5) * midtones +
	             (ge_ColorGrade[5].rgb - 0.5) * highlights;
	return clamp(mix(c, zones, b.z), 0.0, 1.0);
}
