
#ifdef GL_ES
  precision highp sampler2DShadow;
#endif

#if __VERSION__ < 130
  #define texelFetch texelFetch2D
  #define textureLod texture2DLod
  #define textureSize textureSize2D
#endif

#ifdef USE_CORE_PROFILE
  /* Core profile has no texture2D/texture2DLod/texture2DProj/textureCubeLod --
   * alias the legacy names used throughout this file to their core equivalents. */
  #define texture2D texture
  #define texture3D texture
  #define texture2DLod textureLod
  #define texture2DProj textureProj
  #define textureCubeLod textureLod
  /* Legacy shadow2DProj(sampler2DShadow, vec4) returns a vec4 with the depth-compare
   * result broadcast to all 4 components; textureProj() on a sampler2DShadow already
   * does the compare and returns it as a single float -- re-broadcast to vec4 so
   * call sites using shadow2DProj(...).x keep working unchanged. */
  #define shadow2DProj(map, co) vec4(textureProj(map, co))

uniform mat4 unfviewmat;
uniform mat4 unfobmat;
uniform mat4 unfprojmat;
uniform mat3 unfnormalmat;

  /* Core profile has no gl_ModelViewMatrix/gl_ProjectionMatrix/gl_NormalMatrix --
   * alias them to the uniforms above (already forced on for every material under
   * WITH_GL_PROFILE_CORE, see gpu_material.c). */
  #define gl_ProjectionMatrix unfprojmat
  #define gl_ProjectionMatrixInverse inverse(unfprojmat)
  #define gl_ModelViewMatrix (unfviewmat * unfobmat)
  #define gl_ModelViewMatrixInverse inverse(unfviewmat * unfobmat)
  #define gl_NormalMatrix unfnormalmat
#endif


/* Converters */

float convert_rgba_to_float(vec4 color)
{
#ifdef USE_NEW_SHADING
	return color.r * 0.2126 + color.g * 0.7152 + color.b * 0.0722;
#else
	return (color.r + color.g + color.b) / 3.0;
#endif
}

float exp_blender(float f)
{
	return pow(2.71828182846, f);
}

float compatible_pow(float x, float y)
{
	if (y == 0.0) /* x^0 -> 1, including 0^0 */
		return 1.0;

	/* glsl pow doesn't accept negative x */
	if (x < 0.0) {
		if (mod(-y, 2.0) == 0.0)
			return pow(-x, y);
		else
			return -pow(-x, y);
	}
	else if (x == 0.0)
		return 0.0;

	return pow(x, y);
}

float unmix(float a, float b, float f)
{
	return clamp((f - a) / (b - a), 0.0, 1.0);
}

float pow5(float x)
{
	return (x * x) * (x * x) * x;
}

void rgb_to_hsv(vec4 rgb, out vec4 outcol)
{
	float cmax, cmin, h, s, v, cdelta;
	vec3 c;

	cmax = max(rgb[0], max(rgb[1], rgb[2]));
	cmin = min(rgb[0], min(rgb[1], rgb[2]));
	cdelta = cmax - cmin;

	v = cmax;
	if (cmax != 0.0)
		s = cdelta / cmax;
	else {
		s = 0.0;
		h = 0.0;
	}

	if (s == 0.0) {
		h = 0.0;
	}
	else {
		c = (vec3(cmax, cmax, cmax) - rgb.xyz) / cdelta;

		if (rgb.x == cmax) h = c[2] - c[1];
		else if (rgb.y == cmax) h = 2.0 + c[0] -  c[2];
		else h = 4.0 + c[1] - c[0];

		h /= 6.0;

		if (h < 0.0)
			h += 1.0;
	}

	outcol = vec4(h, s, v, rgb.w);
}

void hsv_to_rgb(vec4 hsv, out vec4 outcol)
{
	float i, f, p, q, t, h, s, v;
	vec3 rgb;

	h = hsv[0];
	s = hsv[1];
	v = hsv[2];

	if (s == 0.0) {
		rgb = vec3(v, v, v);
	}
	else {
		if (h == 1.0)
			h = 0.0;

		h *= 6.0;
		i = floor(h);
		f = h - i;
		rgb = vec3(f, f, f);
		p = v * (1.0 - s);
		q = v * (1.0 - (s * f));
		t = v * (1.0 - (s * (1.0 - f)));

		if (i == 0.0) rgb = vec3(v, t, p);
		else if (i == 1.0) rgb = vec3(q, v, p);
		else if (i == 2.0) rgb = vec3(p, v, t);
		else if (i == 3.0) rgb = vec3(p, q, v);
		else if (i == 4.0) rgb = vec3(t, p, v);
		else rgb = vec3(v, p, q);
	}

	outcol = vec4(rgb, hsv.w);
}

float srgb_to_linearrgb(float c)
{
	if (c < 0.04045)
		return (c < 0.0) ? 0.0 : c * (1.0 / 12.92);
	else
		return pow((c + 0.055) * (1.0 / 1.055), 2.4);
}

float linearrgb_to_srgb(float c)
{
	if (c < 0.0031308)
		return (c < 0.0) ? 0.0 : c * 12.92;
	else
		return 1.055 * pow(c, 1.0 / 2.4) - 0.055;
}

void srgb_to_linearrgb(vec4 col_from, out vec4 col_to)
{
	col_to.r = srgb_to_linearrgb(col_from.r);
	col_to.g = srgb_to_linearrgb(col_from.g);
	col_to.b = srgb_to_linearrgb(col_from.b);
	col_to.a = col_from.a;
}

void linearrgb_to_srgb(vec4 col_from, out vec4 col_to)
{
	col_to.r = linearrgb_to_srgb(col_from.r);
	col_to.g = linearrgb_to_srgb(col_from.g);
	col_to.b = linearrgb_to_srgb(col_from.b);
	col_to.a = col_from.a;
}

/* Game: Scene > Color Management aproximado (Fase 5). Recebe linear, devolve ja
 * codificado para o display (substitui linearrgb_to_srgb na saida). contrast 0 =
 * Standard; >0 = Filmic aproximado: log2 de -10 a +6.5 stops em torno de 0.18
 * (faixa do Filmic do Blender) com curva S que leva o cinza medio a ~0.5. */
float game_filmic_curve(float c, float contrast)
{
	const float s0 = 10.0 / 16.5;
	float s = clamp((log2(max(c, 1e-10) / 0.18) + 10.0) / 16.5, 0.0, 1.0);
	float b = contrast * (1.0 - s0) / s0;
	if (s < s0)
		return 0.5 * pow(s / s0, contrast);
	return 1.0 - 0.5 * pow((1.0 - s) / (1.0 - s0), b);
}

void game_view_transform(vec4 col_from, float exposure, float gamma, float contrast, out vec4 col_to)
{
	/* contrast < 0: Probe Volume GI capture, which keeps linear light. */
	if (contrast < 0.0) {
		col_to = col_from;
		return;
	}
	vec3 c = col_from.rgb * exp2(exposure);
	vec3 d;
	if (contrast > 0.0)
		d = vec3(game_filmic_curve(c.r, contrast), game_filmic_curve(c.g, contrast), game_filmic_curve(c.b, contrast));
	else
		d = vec3(linearrgb_to_srgb(c.r), linearrgb_to_srgb(c.g), linearrgb_to_srgb(c.b));
	if (gamma > 0.0 && gamma != 1.0)
		d = pow(max(d, vec3(0.0)), vec3(1.0 / gamma));
	col_to = vec4(d, col_from.a);
}

/* Inverse of game_filmic_curve (both branches are monotonic power curves). */
float game_filmic_curve_inverse(float d, float contrast)
{
	const float s0 = 10.0 / 16.5;
	float b = contrast * (1.0 - s0) / s0;
	float s;
	d = clamp(d, 0.0, 1.0);
	if (d < 0.5)
		s = s0 * pow(d / 0.5, 1.0 / contrast);
	else
		s = 1.0 - (1.0 - s0) * pow((1.0 - d) / 0.5, 1.0 / b);
	return 0.18 * exp2(s * 16.5 - 10.0);
}

/* Inverse of game_view_transform: display encoded color back to linear. contrast < 0 means the
 * color was never transformed (color management off) and is returned as is. */
vec3 game_view_untransform(vec3 d, float exposure, float gamma, float contrast)
{
	if (contrast < 0.0)
		return d;
	if (gamma > 0.0 && gamma != 1.0)
		d = pow(max(d, vec3(0.0)), vec3(gamma));
	vec3 c;
	if (contrast > 0.0)
		c = vec3(game_filmic_curve_inverse(d.r, contrast), game_filmic_curve_inverse(d.g, contrast), game_filmic_curve_inverse(d.b, contrast));
	else
		c = vec3(srgb_to_linearrgb(d.r), srgb_to_linearrgb(d.g), srgb_to_linearrgb(d.b));
	return c * exp2(-exposure);
}

/* BC5 (RGTC2) normal maps sample as (x, y, 0): blue exactly 0 never happens in a tangent-space
 * RGB map (that would be Z = -1), so rebuild the unit Z there. */
vec3 normal_map_color(vec3 color)
{
	if (color.b == 0.0) {
		vec2 xy = color.rg * 2.0 - 1.0;
		color.b = sqrt(max(0.0, 1.0 - dot(xy, xy))) * 0.5 + 0.5;
	}
	return color;
}

void color_to_normal(vec3 color, out vec3 normal)
{
	color = normal_map_color(color);
	normal.x =  2.0 * ((color.r) - 0.5);
	normal.y = -2.0 * ((color.g) - 0.5);
	normal.z =  2.0 * ((color.b) - 0.5);
}

void color_to_normal_new_shading(vec3 color, out vec3 normal)
{
	color = normal_map_color(color);
	normal.x =  2.0 * ((color.r) - 0.5);
	normal.y =  2.0 * ((color.g) - 0.5);
	normal.z =  2.0 * ((color.b) - 0.5);
}

void color_to_blender_normal_new_shading(vec3 color, out vec3 normal)
{
	normal.x =  2.0 * ((color.r) - 0.5);
	normal.y = -2.0 * ((color.g) - 0.5);
	normal.z = -2.0 * ((color.b) - 0.5);
}

#define M_PI 3.14159265358979323846
#define M_1_PI 0.31830988618379069

/* Piso minimo de roughness no specular: roughness 0 = espelho perfeito, cujo
 * highlight de uma luz pontual/sol colapsa num pico sub-pixel (um ponto branco).
 * Limitamos a nitidez a esse piso para o highlight ficar sempre visivel, como o
 * "mais brilhante" classico do BGE. So afeta o specular, nunca o difuso. */
#define RANGE_SPEC_MIN_ROUGHNESS 0.1
/* roughness ~0: no lamp highlight, instead of a lone white dot */
#define RANGE_SPEC_FADE_ROUGHNESS 0.05

/*********** SHADER NODES ***************/

void vcol_attribute(vec4 attvcol, out vec4 vcol)
{
	vcol = vec4(attvcol.x, attvcol.y, attvcol.z, 1.0);
}

void uv_attribute(vec2 attuv, out vec3 uv)
{
	uv = vec3(attuv * 2.0 - vec2(1.0, 1.0), 0.0);
}

void geom(
        vec3 co, vec3 nor, mat4 viewinvmat, vec3 attorco, vec2 attuv, vec4 attvcol,
        out vec3 global, out vec3 local, out vec3 view, out vec3 orco, out vec3 uv,
        out vec3 normal, out vec4 vcol, out float vcol_alpha, out float frontback)
{
	local = co;
	view = (gl_ProjectionMatrix[3][3] == 0.0) ? normalize(local) : vec3(0.0, 0.0, -1.0);
	global = (viewinvmat * vec4(local, 1.0)).xyz;
	orco = attorco;
	uv_attribute(attuv, uv);
	normal = -normalize(nor);   /* blender render normal is negated */
	vcol_attribute(attvcol, vcol);
	srgb_to_linearrgb(vcol, vcol);
	vcol_alpha = attvcol.a;
	frontback = (gl_FrontFacing) ? 1.0 : 0.0;
}

void particle_info(
        vec4 sprops, vec4 loc, vec3 vel, vec3 avel,
        out float index, out float random, out float age,
        out float life_time, out vec3 location,
        out float size, out vec3 velocity, out vec3 angular_velocity)
{
	index = sprops.x;
	random = loc.w;
	age = sprops.y;
	life_time = sprops.z;
	size = sprops.w;

	location = loc.xyz;
	velocity = vel;
	angular_velocity = avel;
}

void vect_normalize(vec3 vin, out vec3 vout)
{
	vout = normalize(vin);
}

void direction_transform_m4v3(vec3 vin, mat4 mat, out vec3 vout)
{
	vout = (mat * vec4(vin, 0.0)).xyz;
}

/* Normal from world to object space: transpose of the object matrix (the inverse is only right for
 * uniform scale). */
void normal_world_to_object_m4v3(vec3 vin, mat4 objmat, out vec3 vout)
{
	vout = normalize((vec4(vin, 0.0) * objmat).xyz);
}

void point_transform_m4v3(vec3 vin, mat4 mat, out vec3 vout)
{
	vout = (mat * vec4(vin, 1.0)).xyz;
}

/* Instancing: loc-to-view and its inverse from the view matrix and the instance matrix
 * (GPU_material_builtin); the per-object uniforms are never set for instanced draws. */
void mat4_mul_m4m4(mat4 a, mat4 b, out mat4 r)
{
	r = a * b;
}

void point_texco_remap_square(vec3 vin, out vec3 vout)
{
	vout = vec3(vin - vec3(0.5, 0.5, 0.5)) * 2.0;
}

vec2 uv_point_to_sphere(vec3 vin) {
	float len = length(vin);
	if (len > 0.0) {
		float u = 0.0;
		if (vin.x != 0.0 && vin.y != 0.0)
			 u = (1.0 - atan(vin.x, vin.y) / M_PI) / 2.0;
		return vec2(u, 1.0 - acos(vin.z / len) / M_PI);
	}
	return vec2(0.0);
}

void point_map_to_sphere(vec3 vin, out vec3 vout)
{
	vout = vec3(uv_point_to_sphere(vin), 0.0);
}

vec3 projection_to_plane(vec3 p, vec3 pc, vec3 pn)
{
	float dist = dot(pn, p - pc);
	return p - dist * pn;
}

void point_map_to_tube(vec3 vin, out vec3 vout)
{
	float u, v;
	v = (vin.z + 1.0) * 0.5;
	float len = sqrt(vin.x * vin.x + vin.y * vin[1]);
	if (len > 0.0)
		u = (1.0 - (atan(vin.x / len, vin.y / len) / M_PI)) * 0.5;
	else
		v = u = 0.0;

	vout = vec3(u, v, 0.0);
}

/* Float Math */
float safe_divide(float a, float b)
{
  return (b != 0.0) ? a / b : 0.0;
}

/* Vector Math */

vec2 safe_divide(vec2 a, vec2 b)
{
  return vec2(safe_divide(a.x, b.x), safe_divide(a.y, b.y));
}

vec3 safe_divide(vec3 a, vec3 b)
{
  return vec3(safe_divide(a.x, b.x), safe_divide(a.y, b.y), safe_divide(a.z, b.z));
}

vec4 safe_divide(vec4 a, vec4 b)
{
  return vec4(
      safe_divide(a.x, b.x), safe_divide(a.y, b.y), safe_divide(a.z, b.z), safe_divide(a.w, b.w));
}

vec2 safe_divide(vec2 a, float b)
{
  return (b != 0.0) ? a / b : vec2(0.0);
}

vec3 safe_divide(vec3 a, float b)
{
  return (b != 0.0) ? a / b : vec3(0.0);
}

vec4 safe_divide(vec4 a, float b)
{
  return (b != 0.0) ? a / b : vec4(0.0);
}

/* Matrix Math */

mat3 euler_to_mat3(vec3 euler)
{
  float cx = cos(euler.x);
  float cy = cos(euler.y);
  float cz = cos(euler.z);
  float sx = sin(euler.x);
  float sy = sin(euler.y);
  float sz = sin(euler.z);

  mat3 mat;
  mat[0][0] = cy * cz;
  mat[0][1] = cy * sz;
  mat[0][2] = -sy;

  mat[1][0] = sy * sx * cz - cx * sz;
  mat[1][1] = sy * sx * sz + cx * cz;
  mat[1][2] = cy * sx;

  mat[2][0] = sy * cx * cz + sx * sz;
  mat[2][1] = sy * cx * sz - sx * cz;
  mat[2][2] = cy * cx;
  return mat;
}

void mapping_mat4(vec3 vec, mat4 mat, vec3 minvec, vec3 maxvec, float domin, float domax, out vec3 outvec)
{
	outvec = (mat * vec4(vec, 1.0)).xyz;
	if (domin == 1.0)
		outvec = max(outvec, minvec);
	if (domax == 1.0)
		outvec = min(outvec, maxvec);
}

void mapping_point(vec3 vector, vec3 location, vec3 rotation, vec3 scale, out vec3 result)
{
  result = (euler_to_mat3(rotation) * (vector * scale)) + location;
}

void mapping_texture(vec3 vector, vec3 location, vec3 rotation, vec3 scale, out vec3 result) //
{
  result = safe_divide(transpose(euler_to_mat3(rotation)) * (vector - location), scale);
}

void mapping_vector(vec3 vector, vec3 location, vec3 rotation, vec3 scale, out vec3 result)
{
  result = euler_to_mat3(rotation) * (vector * scale);
}

void mapping_normal(vec3 vector, vec3 location, vec3 rotation, vec3 scale, out vec3 result) //
{
  result = normalize(euler_to_mat3(rotation) * safe_divide(vector, scale));
}

void camera(vec3 co, out vec3 outview, out float outdepth, out float outdist)
{
	outdepth = abs(co.z);
	outdist = length(co);
	outview = normalize(co);
}

void lamp(
        vec4 col, float energy, vec3 lv, float dist, vec3 shadow, float visifac,
        out vec4 outcol, out vec3 outlv, out float outdist, out vec4 outshadow, out float outvisifac)
{
	outcol = col * energy;
	outlv = lv;
	outdist = dist;
	outshadow = vec4(shadow, 1.0);
	outvisifac = visifac;
}

void math_add(float val1, float val2, out float outval)
{
	outval = val1 + val2;
}

void math_subtract(float val1, float val2, out float outval)
{
	outval = val1 - val2;
}

void math_multiply(float val1, float val2, out float outval)
{
	outval = val1 * val2;
}

void math_roughness_multiply_comp(float val1, float val2, out float outval)
{
	outval = 1.0 - (val1 * val2);
}

void math_divide(float val1, float val2, out float outval)
{
	if (val2 == 0.0)
		outval = 0.0;
	else
		outval = val1 / val2;
}

void math_sine(float val, out float outval)
{
	outval = sin(val);
}

void math_cosine(float val, out float outval)
{
	outval = cos(val);
}

void math_tangent(float val, out float outval)
{
	outval = tan(val);
}

void math_asin(float val, out float outval)
{
	if (val <= 1.0 && val >= -1.0)
		outval = asin(val);
	else
		outval = 0.0;
}

void math_acos(float val, out float outval)
{
	if (val <= 1.0 && val >= -1.0)
		outval = acos(val);
	else
		outval = 0.0;
}

void math_atan(float val, out float outval)
{
	outval = atan(val);
}

void math_pow(float val1, float val2, out float outval)
{
	if (val1 >= 0.0) {
		outval = compatible_pow(val1, val2);
	}
	else {
		float val2_mod_1 = mod(abs(val2), 1.0);

		if (val2_mod_1 > 0.999 || val2_mod_1 < 0.001)
			outval = compatible_pow(val1, floor(val2 + 0.5));
		else
			outval = 0.0;
	}
}

void math_log(float val1, float val2, out float outval)
{
	if (val1 > 0.0  && val2 > 0.0)
		outval = log2(val1) / log2(val2);
	else
		outval = 0.0;
}

void math_max(float val1, float val2, out float outval)
{
	outval = max(val1, val2);
}

void math_min(float val1, float val2, out float outval)
{
	outval = min(val1, val2);
}

void math_round(float val, out float outval)
{
	outval = floor(val + 0.5);
}

void math_less_than(float val1, float val2, out float outval)
{
	if (val1 < val2)
		outval = 1.0;
	else
		outval = 0.0;
}

void math_greater_than(float val1, float val2, out float outval)
{
	if (val1 > val2)
		outval = 1.0;
	else
		outval = 0.0;
}

void math_modulo(float val1, float val2, out float outval)
{
	if (val2 == 0.0)
		outval = 0.0;
	else
		outval = mod(val1, val2);

	/* change sign to match C convention, mod in GLSL will take absolute for negative numbers,
	 * see https://www.opengl.org/sdk/docs/man/html/mod.xhtml */
	outval = (val1 > 0.0) ? outval : outval - val2;
}

void math_abs(float val1, out float outval)
{
	outval = abs(val1);
}

void math_atan2(float val1, float val2, out float outval)
{
	outval = atan(val1, val2);
}

void math_floor(float val, out float outval)
{
	outval = floor(val);
}

void math_ceil(float val, out float outval)
{
	outval = ceil(val);
}

void math_fract(float val, out float outval)
{
	outval = val - floor(val);
}

void math_sqrt(float val, out float outval)
{
	if (val > 0.0)
		outval = sqrt(val);
	else
		outval = 0.0;
}

void squeeze(float val, float width, float center, out float outval)
{
	outval = 1.0 / (1.0 + pow(2.71828183, -((val - center) * width)));
}

void vec_math_add(vec3 v1, vec3 v2, out vec3 outvec, out float outval)
{
	outvec = v1 + v2;
	outval = (abs(outvec[0]) + abs(outvec[1]) + abs(outvec[2])) / 3.0;
}

void vec_math_mul(vec3 v1, vec3 v2, out vec3 outvec, out float outval)
{
	outvec = v1 * v2;
	outval = (abs(outvec[0]) + abs(outvec[1]) + abs(outvec[2])) / 3.0;
}

void vec_math_sub(vec3 v1, vec3 v2, out vec3 outvec, out float outval)
{
	outvec = v1 - v2;
	outval = (abs(outvec[0]) + abs(outvec[1]) + abs(outvec[2])) / 3.0;
}

void vec_math_average(vec3 v1, vec3 v2, out vec3 outvec, out float outval)
{
	outvec = v1 + v2;
	outval = length(outvec);
	outvec = normalize(outvec);
}
void vec_math_mix(float strength, vec3 v1, vec3 v2, out vec3 outvec)
{
	outvec = strength * v1 + (1.0 - strength) * v2;
}

void vec_math_dot(vec3 v1, vec3 v2, out vec3 outvec, out float outval)
{
	outvec = vec3(0, 0, 0);
	outval = dot(v1, v2);
}

void vec_math_cross(vec3 v1, vec3 v2, out vec3 outvec, out float outval)
{
	outvec = cross(v1, v2);
	outval = length(outvec);
	outvec /= outval;
}

void vec_math_reflect(vec3 v1, vec3 v2, out vec3 outvec, out float outval)
{
	outvec = reflect(v1, v2);
	outval = length(outvec);
	outvec /= outval;
}

void vec_math_normalize(vec3 v, out vec3 outvec, out float outval)
{
	outval = length(v);
	outvec = normalize(v);
}

void vec_math_negate(vec3 v, out vec3 outv)
{
	outv = -v;
}

void invert_z(vec3 v, out vec3 outv)
{
	v.z = -v.z;
	outv = v;
}

void normal(vec3 dir, vec3 nor, out vec3 outnor, out float outdot)
{
	outnor = nor;
	outdot = -dot(dir, nor);
}

void normal_new_shading(vec3 dir, vec3 nor, out vec3 outnor, out float outdot)
{
	outnor = normalize(nor);
	outdot = dot(normalize(dir), nor);
}

void curves_vec(float fac, vec3 vec, sampler2D curvemap, out vec3 outvec)
{
	outvec.x = texture2D(curvemap, vec2((vec.x + 1.0) * 0.5, 0.0)).x;
	outvec.y = texture2D(curvemap, vec2((vec.y + 1.0) * 0.5, 0.0)).y;
	outvec.z = texture2D(curvemap, vec2((vec.z + 1.0) * 0.5, 0.0)).z;

	if (fac != 1.0)
		outvec = (outvec * fac) + (vec * (1.0 - fac));

}

void curves_rgb(float fac, vec4 col, sampler2D curvemap, out vec4 outcol)
{
	outcol.r = texture2D(curvemap, vec2(texture2D(curvemap, vec2(col.r, 0.0)).a, 0.0)).r;
	outcol.g = texture2D(curvemap, vec2(texture2D(curvemap, vec2(col.g, 0.0)).a, 0.0)).g;
	outcol.b = texture2D(curvemap, vec2(texture2D(curvemap, vec2(col.b, 0.0)).a, 0.0)).b;

	if (fac != 1.0)
		outcol = (outcol * fac) + (col * (1.0 - fac));

	outcol.a = col.a;
}

void set_sss(float brightness, float visifac, vec3 lightcol, float scale, vec3 radius, float typi,
		vec3 col, float i, vec3 view, vec3 lv, vec3 normal, vec4 diff, out vec4 outcol) 
{
	/* Scale <= 0 would divide by zero in pow() below (NaN/black pixels). */
	scale = max(scale, 0.001);
	float ndl = dot(normal, lv);

	vec3 res = 0.2 * exp(-3.0 * abs(ndl) / (radius + 0.001));

	vec3 sss = scale * radius * col * mix(res, res + pow(visifac, 10.0 / scale), typi);
	sss *= lightcol * brightness * visifac;

	outcol = vec4(diff.rgb + sss, 1.0);
}

void set_value(float val, out float outval)
{
	outval = val;
}

void set_rgb(vec3 col, out vec3 outcol)
{
	outcol = col;
}

void set_rgba(vec4 col, out vec4 outcol)
{
	outcol = col;
}

void set_value_zero(out float outval)
{
	outval = 0.0;
}

void set_value_one(out float outval)
{
	outval = 1.0;
}

void set_rgb_zero(out vec3 outval)
{
	outval = vec3(0.0);
}

void set_rgb_one(out vec3 outval)
{
	outval = vec3(1.0);
}

void set_rgba_zero(out vec4 outval)
{
	outval = vec4(0.0);
}

void set_rgba_one(out vec4 outval)
{
	outval = vec4(1.0);
}

void brightness_contrast(vec4 col, float brightness, float contrast, out vec4 outcol)
{
	float a = 1.0 + contrast;
	float b = brightness - contrast * 0.5;

	outcol.r = max(a * col.r + b, 0.0);
	outcol.g = max(a * col.g + b, 0.0);
	outcol.b = max(a * col.b + b, 0.0);
	outcol.a = col.a;
}

void mix_blend(float fac, vec4 col1, vec4 col2, out vec4 outcol)
{
	fac = clamp(fac, 0.0, 1.0);
	outcol = mix(col1, col2, fac);
	outcol.a = col1.a;
}

/* Plain vec3 blend for legacy World horizon/zenith colors (gpu_material_old_world) -- those
 * links carry RGB only (set_rgb), never alpha, so blending them through a vec4-shader-typed
 * function like node_mix_shader/mix_blend reads uninitialized alpha and can corrupt the result. */
void mix_rgb3(float fac, vec3 col1, vec3 col2, out vec3 outcol)
{
	outcol = mix(col1, col2, clamp(fac, 0.0, 1.0));
}

void mix_add(float fac, vec4 col1, vec4 col2, out vec4 outcol)
{
	fac = clamp(fac, 0.0, 1.0);
	outcol = mix(col1, col1 + col2, fac);
	outcol.a = col1.a;
}

void mix_mult(float fac, vec4 col1, vec4 col2, out vec4 outcol)
{
	fac = clamp(fac, 0.0, 1.0);
	outcol = mix(col1, col1 * col2, fac);
	outcol.a = col1.a;
}

void mix_screen(float fac, vec4 col1, vec4 col2, out vec4 outcol)
{
	fac = clamp(fac, 0.0, 1.0);
	float facm = 1.0 - fac;

	outcol = vec4(1.0) - (vec4(facm) + fac * (vec4(1.0) - col2)) * (vec4(1.0) - col1);
	outcol.a = col1.a;
}

void mix_overlay(float fac, vec4 col1, vec4 col2, out vec4 outcol)
{
	fac = clamp(fac, 0.0, 1.0);
	float facm = 1.0 - fac;

	outcol = col1;

	if (outcol.r < 0.5)
		outcol.r *= facm + 2.0 * fac * col2.r;
	else
		outcol.r = 1.0 - (facm + 2.0 * fac * (1.0 - col2.r)) * (1.0 - outcol.r);

	if (outcol.g < 0.5)
		outcol.g *= facm + 2.0 * fac * col2.g;
	else
		outcol.g = 1.0 - (facm + 2.0 * fac * (1.0 - col2.g)) * (1.0 - outcol.g);

	if (outcol.b < 0.5)
		outcol.b *= facm + 2.0 * fac * col2.b;
	else
		outcol.b = 1.0 - (facm + 2.0 * fac * (1.0 - col2.b)) * (1.0 - outcol.b);
}

void mix_sub(float fac, vec4 col1, vec4 col2, out vec4 outcol)
{
	fac = clamp(fac, 0.0, 1.0);
	outcol = mix(col1, col1 - col2, fac);
	outcol.a = col1.a;
}

void mix_div(float fac, vec4 col1, vec4 col2, out vec4 outcol)
{
	fac = clamp(fac, 0.0, 1.0);
	float facm = 1.0 - fac;

	outcol = col1;

	if (col2.r != 0.0) outcol.r = facm * outcol.r + fac * outcol.r / col2.r;
	if (col2.g != 0.0) outcol.g = facm * outcol.g + fac * outcol.g / col2.g;
	if (col2.b != 0.0) outcol.b = facm * outcol.b + fac * outcol.b / col2.b;
}

void mix_diff(float fac, vec4 col1, vec4 col2, out vec4 outcol)
{
	fac = clamp(fac, 0.0, 1.0);
	outcol = mix(col1, abs(col1 - col2), fac);
	outcol.a = col1.a;
}

void mix_dark(float fac, vec4 col1, vec4 col2, out vec4 outcol)
{
	fac = clamp(fac, 0.0, 1.0);
	outcol.rgb = min(col1.rgb, col2.rgb * fac);
	outcol.a = col1.a;
}

void mix_light(float fac, vec4 col1, vec4 col2, out vec4 outcol)
{
	fac = clamp(fac, 0.0, 1.0);
	outcol.rgb = max(col1.rgb, col2.rgb * fac);
	outcol.a = col1.a;
}

void mix_dodge(float fac, vec4 col1, vec4 col2, out vec4 outcol)
{
	fac = clamp(fac, 0.0, 1.0);
	outcol = col1;

	if (outcol.r != 0.0) {
		float tmp = 1.0 - fac * col2.r;
		if (tmp <= 0.0)
			outcol.r = 1.0;
		else if ((tmp = outcol.r / tmp) > 1.0)
			outcol.r = 1.0;
		else
			outcol.r = tmp;
	}
	if (outcol.g != 0.0) {
		float tmp = 1.0 - fac * col2.g;
		if (tmp <= 0.0)
			outcol.g = 1.0;
		else if ((tmp = outcol.g / tmp) > 1.0)
			outcol.g = 1.0;
		else
			outcol.g = tmp;
	}
	if (outcol.b != 0.0) {
		float tmp = 1.0 - fac * col2.b;
		if (tmp <= 0.0)
			outcol.b = 1.0;
		else if ((tmp = outcol.b / tmp) > 1.0)
			outcol.b = 1.0;
		else
			outcol.b = tmp;
	}
}

void mix_burn(float fac, vec4 col1, vec4 col2, out vec4 outcol)
{
	fac = clamp(fac, 0.0, 1.0);
	float tmp, facm = 1.0 - fac;

	outcol = col1;

	tmp = facm + fac * col2.r;
	if (tmp <= 0.0)
		outcol.r = 0.0;
	else if ((tmp = (1.0 - (1.0 - outcol.r) / tmp)) < 0.0)
		outcol.r = 0.0;
	else if (tmp > 1.0)
		outcol.r = 1.0;
	else
		outcol.r = tmp;

	tmp = facm + fac * col2.g;
	if (tmp <= 0.0)
		outcol.g = 0.0;
	else if ((tmp = (1.0 - (1.0 - outcol.g) / tmp)) < 0.0)
		outcol.g = 0.0;
	else if (tmp > 1.0)
		outcol.g = 1.0;
	else
		outcol.g = tmp;

	tmp = facm + fac * col2.b;
	if (tmp <= 0.0)
		outcol.b = 0.0;
	else if ((tmp = (1.0 - (1.0 - outcol.b) / tmp)) < 0.0)
		outcol.b = 0.0;
	else if (tmp > 1.0)
		outcol.b = 1.0;
	else
		outcol.b = tmp;
}

void mix_hue(float fac, vec4 col1, vec4 col2, out vec4 outcol)
{
	fac = clamp(fac, 0.0, 1.0);
	float facm = 1.0 - fac;

	outcol = col1;

	vec4 hsv, hsv2, tmp;
	rgb_to_hsv(col2, hsv2);

	if (hsv2.y != 0.0) {
		rgb_to_hsv(outcol, hsv);
		hsv.x = hsv2.x;
		hsv_to_rgb(hsv, tmp);

		outcol = mix(outcol, tmp, fac);
		outcol.a = col1.a;
	}
}

void mix_sat(float fac, vec4 col1, vec4 col2, out vec4 outcol)
{
	fac = clamp(fac, 0.0, 1.0);
	float facm = 1.0 - fac;

	outcol = col1;

	vec4 hsv, hsv2;
	rgb_to_hsv(outcol, hsv);

	if (hsv.y != 0.0) {
		rgb_to_hsv(col2, hsv2);

		hsv.y = facm * hsv.y + fac * hsv2.y;
		hsv_to_rgb(hsv, outcol);
	}
}

void mix_val(float fac, vec4 col1, vec4 col2, out vec4 outcol)
{
	fac = clamp(fac, 0.0, 1.0);
	float facm = 1.0 - fac;

	vec4 hsv, hsv2;
	rgb_to_hsv(col1, hsv);
	rgb_to_hsv(col2, hsv2);

	hsv.z = facm * hsv.z + fac * hsv2.z;
	hsv_to_rgb(hsv, outcol);
}

void mix_color(float fac, vec4 col1, vec4 col2, out vec4 outcol)
{
	fac = clamp(fac, 0.0, 1.0);
	float facm = 1.0 - fac;

	outcol = col1;

	vec4 hsv, hsv2, tmp;
	rgb_to_hsv(col2, hsv2);

	if (hsv2.y != 0.0) {
		rgb_to_hsv(outcol, hsv);
		hsv.x = hsv2.x;
		hsv.y = hsv2.y;
		hsv_to_rgb(hsv, tmp);

		outcol = mix(outcol, tmp, fac);
		outcol.a = col1.a;
	}
}

void mix_soft(float fac, vec4 col1, vec4 col2, out vec4 outcol)
{
	fac = clamp(fac, 0.0, 1.0);
	float facm = 1.0 - fac;

	vec4 one = vec4(1.0);
	vec4 scr = one - (one - col2) * (one - col1);
	outcol = facm * col1 + fac * ((one - col1) * col2 * col1 + col1 * scr);
}

void mix_linear(float fac, vec4 col1, vec4 col2, out vec4 outcol)
{
	fac = clamp(fac, 0.0, 1.0);

	outcol = col1 + fac * (2.0 * (col2 - vec4(0.5)));
}

void valtorgb(float fac, sampler2D colormap, out vec4 outcol, out float outalpha)
{
	outcol = texture2D(colormap, vec2(fac, 0.0));
	outalpha = outcol.a;
}

void rgbtobw(vec4 color, out float outval)
{
#ifdef USE_NEW_SHADING
	outval = color.r * 0.2126 + color.g * 0.7152 + color.b * 0.0722;
#else
	outval = color.r * 0.35 + color.g * 0.45 + color.b * 0.2; /* keep these factors in sync with texture.h:RGBTOBW */
#endif
}

void invert(float fac, vec4 col, out vec4 outcol)
{
	outcol.xyz = mix(col.xyz, vec3(1.0, 1.0, 1.0) - col.xyz, fac);
	outcol.w = col.w;
}

void clamp_vec3(vec3 vec, vec3 min, vec3 max, out vec3 out_vec)
{
	out_vec = clamp(vec, min, max);
}

void clamp_val(float value, float min, float max, out float out_value)
{
	out_value = clamp(value, min, max);
}

void hue_sat(float hue, float sat, float value, float fac, vec4 col, out vec4 outcol)
{
	vec4 hsv;

	rgb_to_hsv(col, hsv);

	hsv[0] = fract(hsv[0] + hue + 0.5);
	hsv[1] = clamp(hsv[1] * sat, 0.0, 1.0);
	hsv[2] = hsv[2] * value;

	hsv_to_rgb(hsv, outcol);

	outcol = mix(col, outcol, fac);
}

void separate_rgb(vec4 col, out float r, out float g, out float b)
{
	r = col.r;
	g = col.g;
	b = col.b;
}

void combine_rgb(float r, float g, float b, out vec4 col)
{
	col = vec4(r, g, b, 1.0);
}

void separate_xyz(vec3 vec, out float x, out float y, out float z)
{
	x = vec.r;
	y = vec.g;
	z = vec.b;
}

void combine_xyz(float x, float y, float z, out vec3 vec)
{
	vec = vec3(x, y, z);
}

void separate_hsv(vec4 col, out float h, out float s, out float v)
{
	vec4 hsv;

	rgb_to_hsv(col, hsv);
	h = hsv[0];
	s = hsv[1];
	v = hsv[2];
}

void combine_hsv(float h, float s, float v, out vec4 col)
{
	hsv_to_rgb(vec4(h, s, v, 1.0), col);
}

void output_node(vec4 rgb, float alpha, out vec4 outrgb)
{
	outrgb = vec4(rgb.rgb, alpha);
}

/*********** RANGE SPRITE ANIMATION NODE ***************/

void remainder(float frame, float x, float y, out float remainder_temp, out float quotient_floored)
{
  float L = x * y;
  quotient_floored = floor(frame / L);
  remainder_temp = frame - (quotient_floored * L);
}

void node_sprites_animation(float frame, float columns, float rows, float columns_offset, float rows_offset, out vec3 outLocation, out vec3 outScale)
{
  float remainder_temp1, remainder_temp2, quotient_floored1, quotient_floored2;

  remainder(floor(frame), columns, rows, remainder_temp1, quotient_floored1);
  remainder((remainder_temp1 - 0.00001), floor(columns), 1.0, remainder_temp2, quotient_floored2);

  outLocation = vec3(((1.0 - remainder_temp2) - floor(columns_offset)), (quotient_floored2 + (floor(rows_offset) + 1.0)), 0.0);
  outScale = vec3(floor(columns), floor(rows), 1.0);
}

/*********** TEXTURES ***************/

void texture_flip_blend(vec3 vec, out vec3 outvec)
{
	outvec = vec.yxz;
}

void texture_blend_lin(vec3 vec, out float outval)
{
	outval = (1.0 + vec.x) / 2.0;
}

void texture_blend_quad(vec3 vec, out float outval)
{
	outval = max((1.0 + vec.x) / 2.0, 0.0);
	outval *= outval;
}

void texture_wood_sin(vec3 vec, out float value, out vec4 color, out vec3 normal)
{
	float a = sqrt(vec.x * vec.x + vec.y * vec.y + vec.z * vec.z) * 20.0;
	float wi = 0.5 + 0.5 * sin(a);

	value = wi;
	color = vec4(wi, wi, wi, 1.0);
	normal = vec3(0.0, 0.0, 0.0);
}

float rando(vec2 coord)
{
    float dt= dot(coord.xy, vec2(12.9898,78.233));
    float sn= mod(dt, M_PI);
    return fract(sin(sn) * 43758.5453);
}

void texture_noise(vec3 vec, out float value, out vec4 color, out vec3 normal)
{
	vec2 co = vec.xy;
	color = vec4(rando(co), rando(co*2.0), rando(co*3.0), 1.0);
	value = (color.x + color.y + color.z) * 0.333333;
	normal = vec3(color.x - 0.5, 0.5 - color.y, color.z - 0.5);
}

void texture_image(vec3 vec, float lodbias, sampler2D ima, out float value, out vec4 color, out vec3 normal)
{
	color = texture2D(ima, (vec.xy + vec2(1.0, 1.0)) * 0.5, lodbias);
	value = color.a;

	normal.x = 2.0 * (color.r - 0.5);
	normal.y = 2.0 * (0.5 - color.g);
	normal.z = 2.0 * (color.b - 0.5);
}

/************* MTEX *****************/

float hypot(float x, float y)
{
	return sqrt(x * x + y * y);
}

/* World Rotation and Strength of image environments */
void env_rotate(vec3 co, float angle, out vec3 result)
{
	float c = cos(angle), s = sin(angle);
	result = vec3(c * co.x - s * co.y, s * co.x + c * co.y, co.z);
}

void env_gain(vec4 col, float gain, out vec4 result)
{
	result = vec4(col.rgb * max(1.0 + gain, 0.0), col.a);
}

vec2 uv_equirectangular(vec3 co)
{
	vec3 nco = normalize(co);
	float u = -atan(nco.y, nco.x) / (2.0 * M_PI) + 0.5;
	float v = atan(nco.z, hypot(nco.x, nco.y)) / M_PI + 0.5;

	return vec2(u, v);
}

vec2 uv_angular(vec3 co)
{
	vec3 nco = normalize(co);

	nco.y -= 1.0;

	float div = 2.0 * sqrt(max(-0.5 * nco.y, 0.0));
	if (div > 0.0)
		nco /= div;

	float u = 0.5 * (nco.x + 1.0);
	float v = 0.5 * (nco.z + 1.0);

	return vec2(u, v);
}

void texco_orco(vec3 attorco, out vec3 orco)
{
	orco = attorco;
}

void texco_uv(vec2 attuv, out vec3 uv)
{
	/* disabled for now, works together with leaving out mtex_2d_mapping */
	// uv = vec3(attuv*2.0 - vec2(1.0, 1.0), 0.0); */
	uv = vec3(attuv, 0.0);
}

void texco_norm(vec3 normal, out vec3 outnormal)
{
	/* corresponds to shi->orn, which is negated so cancels
	   out blender normal negation */
	outnormal = normalize(normal);
}

void texco_tangent(vec4 tangent, out vec3 outtangent)
{
	outtangent = normalize(tangent.xyz);
}

void texco_global(mat4 viewinvmat, vec3 co, out vec3 global)
{
	global = (viewinvmat * vec4(co, 1.0)).xyz;
}

void texco_object(mat4 viewinvmat, mat4 obinvmat, vec3 co, out vec3 object)
{
	object = (obinvmat * (viewinvmat * vec4(co, 1.0))).xyz;
}

void texco_refl(vec3 vn, vec3 view, out vec3 ref)
{
	ref = view - 2.0 * dot(vn, view) * vn;
}

void texco_frag(out vec3 frag)
{
	frag = gl_FragCoord.xyz;
}

void texco_window(vec3 vn, vec3 view, float ior, out vec3 ref)
{
	ref = normalize(view + vn * (ior - 1.0));
}

void texco_clouds(vec3 texco, out vec3 outtexco)
{
    outtexco = vec3(texco.xy / texco.z, texco.z);
}

void texco_object_other(mat4 viewmat, mat4 obmodelmat, vec3 co, out float stencil, out vec3 obj)
{
    vec4 inv = inverse(viewmat * obmodelmat) * vec4(co, 1.0);

    obj = inv.xyz;
    stencil = float(obj.x >= -1.0 && obj.x <= 1.0 && obj.y >= -1.0 && obj.y <= 1.0 && obj.z >= -1.0 && obj.z <= 1.0);
}

void shade_norm(vec3 normal, out vec3 outnormal)
{
	/* blender render normal is negated */
	outnormal = -normalize(normal);
}

void mtex_mirror(vec3 tcol, vec4 refcol, float tin, float colmirfac, out vec4 outrefcol)
{
	outrefcol = mix(refcol, vec4(tcol, 1.0), tin * colmirfac);
}

void mtex_rgb_blend(vec3 outcol, vec3 texcol, float fact, float facg, out vec3 incol)
{
	float facm;

	fact *= facg;
	facm = 1.0 - fact;

	incol = fact * texcol + facm * outcol;
}

void mtex_rgb_mul(vec3 outcol, vec3 texcol, float fact, float facg, out vec3 incol)
{
	float facm;

	fact *= facg;
	facm = 1.0 - fact;

	incol = (facm + fact * texcol) * outcol;
}

void mtex_rgb_screen(vec3 outcol, vec3 texcol, float fact, float facg, out vec3 incol)
{
	float facm;

	fact *= facg;
	facm = 1.0 - fact;

	incol = vec3(1.0) - (vec3(facm) + fact * (vec3(1.0) - texcol)) * (vec3(1.0) - outcol);
}

void mtex_rgb_overlay(vec3 outcol, vec3 texcol, float fact, float facg, out vec3 incol)
{
	float facm;

	fact *= facg;
	facm = 1.0 - fact;

	if (outcol.r < 0.5)
		incol.r = outcol.r * (facm + 2.0 * fact * texcol.r);
	else
		incol.r = 1.0 - (facm + 2.0 * fact * (1.0 - texcol.r)) * (1.0 - outcol.r);

	if (outcol.g < 0.5)
		incol.g = outcol.g * (facm + 2.0 * fact * texcol.g);
	else
		incol.g = 1.0 - (facm + 2.0 * fact * (1.0 - texcol.g)) * (1.0 - outcol.g);

	if (outcol.b < 0.5)
		incol.b = outcol.b * (facm + 2.0 * fact * texcol.b);
	else
		incol.b = 1.0 - (facm + 2.0 * fact * (1.0 - texcol.b)) * (1.0 - outcol.b);
}

void mtex_rgb_sub(vec3 outcol, vec3 texcol, float fact, float facg, out vec3 incol)
{
	incol = -fact * facg * texcol + outcol;
}

void mtex_rgb_add(vec3 outcol, vec3 texcol, float fact, float facg, out vec3 incol)
{
	incol = fact * facg * texcol + outcol;
}

void mtex_rgb_div(vec3 outcol, vec3 texcol, float fact, float facg, out vec3 incol)
{
	float facm;

	fact *= facg;
	facm = 1.0 - fact;

	if (texcol.r != 0.0) incol.r = facm * outcol.r + fact * outcol.r / texcol.r;
	if (texcol.g != 0.0) incol.g = facm * outcol.g + fact * outcol.g / texcol.g;
	if (texcol.b != 0.0) incol.b = facm * outcol.b + fact * outcol.b / texcol.b;
}

void mtex_rgb_diff(vec3 outcol, vec3 texcol, float fact, float facg, out vec3 incol)
{
	float facm;

	fact *= facg;
	facm = 1.0 - fact;

	incol = facm * outcol + fact * abs(texcol - outcol);
}

void mtex_rgb_dark(vec3 outcol, vec3 texcol, float fact, float facg, out vec3 incol)
{
	float facm, col;

	fact *= facg;
	facm = 1.0 - fact;

	incol.r = min(outcol.r, texcol.r) * fact + outcol.r * facm;
	incol.g = min(outcol.g, texcol.g) * fact + outcol.g * facm;
	incol.b = min(outcol.b, texcol.b) * fact + outcol.b * facm;
}

void mtex_rgb_light(vec3 outcol, vec3 texcol, float fact, float facg, out vec3 incol)
{
	float facm, col;

	fact *= facg;

	col = fact * texcol.r;
	if (col > outcol.r) incol.r = col; else incol.r = outcol.r;
	col = fact * texcol.g;
	if (col > outcol.g) incol.g = col; else incol.g = outcol.g;
	col = fact * texcol.b;
	if (col > outcol.b) incol.b = col; else incol.b = outcol.b;
}

void mtex_rgb_hue(vec3 outcol, vec3 texcol, float fact, float facg, out vec3 incol)
{
	vec4 col;

	mix_hue(fact * facg, vec4(outcol, 1.0), vec4(texcol, 1.0), col);
	incol.rgb = col.rgb;
}

void mtex_rgb_sat(vec3 outcol, vec3 texcol, float fact, float facg, out vec3 incol)
{
	vec4 col;

	mix_sat(fact * facg, vec4(outcol, 1.0), vec4(texcol, 1.0), col);
	incol.rgb = col.rgb;
}

void mtex_rgb_val(vec3 outcol, vec3 texcol, float fact, float facg, out vec3 incol)
{
	vec4 col;

	mix_val(fact * facg, vec4(outcol, 1.0), vec4(texcol, 1.0), col);
	incol.rgb = col.rgb;
}

void mtex_rgb_color(vec3 outcol, vec3 texcol, float fact, float facg, out vec3 incol)
{
	vec4 col;

	mix_color(fact * facg, vec4(outcol, 1.0), vec4(texcol, 1.0), col);
	incol.rgb = col.rgb;
}

void mtex_rgb_soft(vec3 outcol, vec3 texcol, float fact, float facg, out vec3 incol)
{
	vec4 col;

	mix_soft(fact * facg, vec4(outcol, 1.0), vec4(texcol, 1.0), col);
	incol.rgb = col.rgb;
}

void mtex_rgb_linear(vec3 outcol, vec3 texcol, float fact, float facg, out vec3 incol)
{
	fact *= facg;

	if (texcol.r > 0.5)
		incol.r = outcol.r + fact * (2.0 * (texcol.r - 0.5));
	else
		incol.r = outcol.r + fact * (2.0 * (texcol.r) - 1.0);

	if (texcol.g > 0.5)
		incol.g = outcol.g + fact * (2.0 * (texcol.g - 0.5));
	else
		incol.g = outcol.g + fact * (2.0 * (texcol.g) - 1.0);

	if (texcol.b > 0.5)
		incol.b = outcol.b + fact * (2.0 * (texcol.b - 0.5));
	else
		incol.b = outcol.b + fact * (2.0 * (texcol.b) - 1.0);
}

void mtex_value_vars(inout float fact, float facg, out float facm)
{
	fact *= abs(facg);
	facm = 1.0 - fact;

	if (facg < 0.0) {
		float tmp = fact;
		fact = facm;
		facm = tmp;
	}
}

void mtex_value_blend(float outcol, float texcol, float fact, float facg, out float incol)
{
	float facm;
	mtex_value_vars(fact, facg, facm);

	incol = fact * texcol + facm * outcol;
}

void mtex_value_mul(float outcol, float texcol, float fact, float facg, out float incol)
{
	float facm;
	mtex_value_vars(fact, facg, facm);

	facm = 1.0 - facg;
	incol = (facm + fact * texcol) * outcol;
}

void mtex_value_screen(float outcol, float texcol, float fact, float facg, out float incol)
{
	float facm;
	mtex_value_vars(fact, facg, facm);

	facm = 1.0 - facg;
	incol = 1.0 - (facm + fact * (1.0 - texcol)) * (1.0 - outcol);
}

void mtex_value_sub(float outcol, float texcol, float fact, float facg, out float incol)
{
	float facm;
	mtex_value_vars(fact, facg, facm);

	fact = -fact;
	incol = fact * texcol + outcol;
}

void mtex_value_add(float outcol, float texcol, float fact, float facg, out float incol)
{
	float facm;
	mtex_value_vars(fact, facg, facm);

	fact = fact;
	incol = fact * texcol + outcol;
}

void mtex_value_div(float outcol, float texcol, float fact, float facg, out float incol)
{
	float facm;
	mtex_value_vars(fact, facg, facm);

	if (texcol != 0.0)
		incol = facm * outcol + fact * outcol / texcol;
	else
		incol = 0.0;
}

void mtex_value_diff(float outcol, float texcol, float fact, float facg, out float incol)
{
	float facm;
	mtex_value_vars(fact, facg, facm);

	incol = facm * outcol + fact * abs(texcol - outcol);
}

void mtex_value_dark(float outcol, float texcol, float fact, float facg, out float incol)
{
	float facm;
	mtex_value_vars(fact, facg, facm);

	incol = facm * outcol + fact * min(outcol, texcol);
}

void mtex_value_light(float outcol, float texcol, float fact, float facg, out float incol)
{
	float facm;
	mtex_value_vars(fact, facg, facm);

	float col = fact * texcol;
	if (col > outcol) incol = col; else incol = outcol;
}

void mtex_value_clamp_positive(float fac, out float outfac)
{
	outfac = max(fac, 0.0);
}

void mtex_value_clamp(float fac, out float outfac)
{
	outfac = clamp(fac, 0.0, 1.0);
}

void mtex_har_divide(float har, out float outhar)
{
	outhar = har / 128.0;
}

void mtex_har_multiply_clamp(float har, out float outhar)
{
	har *= 128.0;

	if (har < 1.0) outhar = 1.0;
	else if (har > 511.0) outhar = 511.0;
	else outhar = har;
}

void mtex_alpha_from_col(vec4 col, out float alpha)
{
	alpha = col.a;
}

void mtex_alpha_to_col(vec4 col, float alpha, out vec4 outcol)
{
	outcol = vec4(col.rgb, alpha);
}

void mtex_alpha_multiply_value(vec4 col, float value, out vec4 outcol)
{
	outcol = vec4(col.rgb, col.a * value);
}

void mtex_rgbtoint(vec4 rgb, out float intensity)
{
	intensity = dot(vec3(0.35, 0.45, 0.2), rgb.rgb);
}

void mtex_rgb_to_value(vec4 rgb, out float value)
{
	value = max(rgb.r, max(rgb.g, rgb.b));
}

void mtex_red_from_col(vec4 col, out float value)
{
	value = col.r;
}

void mtex_green_from_col(vec4 col, out float value)
{
	value = col.g;
}

void mtex_blue_from_col(vec4 col, out float value)
{
	value = col.b;
}

void mtex_float_from_col(vec4 col, out float value)
{
	value = (col.r + col.g + col.b) / 3.0;
}

void mtex_value_invert(float invalue, out float outvalue)
{
	outvalue = 1.0 - invalue;
}

void mtex_rgb_invert(vec4 inrgb, out vec4 outrgb)
{
	outrgb = vec4(vec3(1.0) - inrgb.rgb, inrgb.a);
}

void mtex_value_stencil(float stencil, float intensity, out float outstencil, out float outintensity)
{
	float fact = intensity;
	outintensity = intensity * stencil;
	outstencil = stencil * fact;
}

void mtex_rgb_stencil(float stencil, vec4 rgb, out float outstencil, out vec4 outrgb)
{
	float fact = rgb.a;
	outrgb = vec4(rgb.rgb, rgb.a * stencil);
	outstencil = stencil * fact;
}

void mtex_mapping_ofs(vec3 texco, vec3 ofs, out vec3 outtexco)
{
	outtexco = texco + ofs;
}

void mtex_tangent_rotate(vec4 tangent, vec3 n, float rot, out vec4 outtangent)
{
	float cosr = cos(rot);
	float sinr = sin(rot);
	outtangent.xyz = tangent.xyz * cosr + cross(tangent.xyz, n) * sinr - n * dot(tangent.xyz, n) * (1.0 - cosr);
	outtangent.w = tangent.w;
}

void mtex_mapping_size(vec3 texco, vec3 size, out vec3 outtexco)
{
	outtexco = size * texco;
}

void mtex_mapping_transform(vec3 texco, float rot, vec3 ofs, vec3 size, out vec3 outtexco)
{
	mat2 mat = mat2(cos(rot), -sin(rot),
					sin(rot), cos(rot));

	outtexco = vec3((texco.xy - vec2(0.5)) * mat, texco.z - 0.5) * size + vec3(0.5) + ofs;
}

void mtex_2d_mapping(vec3 vec, out vec3 outvec)
{
	outvec = vec3(vec.xy * 0.5 + vec2(0.5), vec.z);
}

vec3 mtex_2d_mapping(vec3 vec)
{
	return vec3(vec.xy * 0.5 + vec2(0.5), vec.z);
}

void mtex_cube_map(vec3 co, samplerCube ima, float lodbias, out float value, out vec4 color)
{
	color = textureCubeLod(ima, co, lodbias);
	value = 1.0;
}

void mtex_cube_map_refl_from_refldir(
        samplerCube ima, vec3 reflecteddirection, float lodbias, out float value, out vec4 color)
{
        color = textureCubeLod(ima, reflecteddirection, lodbias);
        value = color.a;
}

void mtex_cube_map_refl_from_refldir_cubelod(
        samplerCube ima, vec3 reflecteddirection, float lodbias, out float value, out vec4 color)
{
        color = textureCubeLod(ima, reflecteddirection, lodbias);
        value = color.a;
}

vec4 mtex_cube_map_refl_color(samplerCube ima, mat4 viewmatrixinverse, float lodbias, vec3 vn, vec3 viewdirection)
{
	vec3 normaldirection = normalize(viewmatrixinverse * vec4(vn, 0.0)).xyz;
	vec3 reflecteddirection = reflect(viewdirection, normaldirection);
	vec4 col = textureCubeLod(ima, reflecteddirection, lodbias);
	return col;
}

vec4 mtex_cube_map_refr_color(samplerCube ima, mat4 viewmatrixinverse, float ior, float lodbias, vec3 vn, vec3 viewdirection)
{
	vec3 normaldirection = normalize(viewmatrixinverse * vec4(-vec3(vn.x, vn.y, vn.z), 0.0)).xyz;
	ior = (ior<1.0)?(ior/1.0):(1.0/ior);
	vec3 refracteddirection = refract(viewdirection, normaldirection, ior);
	vec4 col = textureCubeLod(ima, refracteddirection, lodbias);
	return col;
}

void mtex_cube_map_refl(
        samplerCube ima, vec3 vp, vec3 vn, float lodbias, mat4 viewmatrixinverse,
        out float value, out vec4 color)
{
	vec3 viewdirection = vec3(viewmatrixinverse * vec4(vp, 0.0));
	color = mtex_cube_map_refl_color(ima, viewmatrixinverse, lodbias, vn, viewdirection);
	value = 1.0;
}

void mtex_cube_map_refr(
        samplerCube ima, vec3 vp, vec3 vn, float lodbias, mat4 viewmatrixinverse, float ior,
        out float value, out vec4 color)
{
	vec3 viewdirection = vec3(viewmatrixinverse * vec4(vp, 0.0));
	color = mtex_cube_map_refr_color(ima, viewmatrixinverse, ior, lodbias, vn, viewdirection);
	value = 1.0;
}

void mtex_image(vec3 texco, sampler2D ima, float lodbias, out float value, out vec4 color)
{
	color = texture2D(ima, texco.xy, lodbias);
	value = 1.0;
}

float mtex_interior_hash(vec2 cell, float salt)
{
	vec3 p = fract(vec3(cell.xyx) * 0.1031 + salt);
	p += dot(p, p.yzx + 33.33);
	return fract((p.x + p.y) * p.z);
}

/* Photo coordinate (0..1) seen through the point p (-1..1) of a room opening, looking along view.
 * du/dv/nor are the dual basis of the face, depth the room depth in view units. */
vec2 mtex_interior_project(vec2 p, vec3 view, vec3 du, vec3 dv, vec3 nor, float depth, float backwall)
{
	vec2 d = 2.0 * vec2(dot(view, du), dot(view, dv));
	d.x = (abs(d.x) < 1e-6) ? 1e-6 : d.x;
	d.y = (abs(d.y) < 1e-6) ? 1e-6 : d.y;
	float dz = max(abs(dot(view, nor)) / depth, 1e-6);

	vec2 tside = (sign(d) - p) / d;
	float t = min(min(tside.x, tside.y), 1.0 / dz);
	float z = clamp(dz * t, 0.0, 1.0);

	/* Exact perspective of a box whose back wall covers backwall of the photo. */
	float scale = 1.0 / (1.0 + z * (1.0 / backwall - 1.0));
	return (p + d * t) * scale * 0.5 + 0.5;
}

/* Point of the room section where the eye ray crosses the card at fraction layer of the depth.
 * The card is real geometry, so it needs no photo projection; outside -1..1 a wall is in front. */
vec2 mtex_interior_card(vec2 p, vec3 view, vec3 du, vec3 dv, vec3 nor, float depth, float layer)
{
	vec2 d = 2.0 * vec2(dot(view, du), dot(view, dv));
	float dz = max(abs(dot(view, nor)) / depth, 1e-6);
	return (p + d * (layer / dz)) * 0.5 + 0.5;
}

/* Interior mapping (idea by Joost van Dongen, 2008): each UV tile is the opening of a box room, the
 * eye ray finds the wall it hits and that point is projected back into a one point perspective photo.
 * The room axes come from screen derivatives of position and UV, so no mesh tangents are needed and
 * rotated, mirrored or stretched faces work. prm = depth, back wall size, dark rooms, random mirror. */
void mtex_interior(vec3 uv, float rot, vec3 ofs, vec3 size, vec3 vp, vec3 view, vec4 prm, vec2 atlas,
                   float layer, sampler2D ima, float lodbias, out float value, out vec4 color)
{
	mat2 rmat = mat2(cos(rot), -sin(rot), sin(rot), cos(rot));
	/* Rotation around the centre, but the grid starts at the corner: Scale N gives N whole rooms. */
	vec2 r = ((uv.xy - vec2(0.5)) * rmat + vec2(0.5)) * size.xy + ofs.xy;

	vec3 dp1 = dFdx(vp), dp2 = dFdy(vp);
	vec2 du1 = dFdx(r), du2 = dFdy(r);
	vec3 dv1 = dFdx(view), dv2 = dFdy(view);
	vec2 cell = floor(r);
	vec2 p = fract(r) * 2.0 - 1.0;

	/* Without UVs (or degenerate ones) the photo stays flat. */
	vec2 st = fract(r);
	vec2 gx = du1, gy = du2;
	/* A layer without a valid projection is not drawn. */
	float cover = (layer > 0.0) ? 0.0 : 1.0;

	float det = du1.x * du2.y - du2.x * du1.y;
	vec3 dpdu = dp1 * du2.y - dp2 * du1.y;
	vec3 dpdv = dp2 * du1.x - dp1 * du2.x;
	vec3 nor = cross(dpdu, dpdv);
	float nlen = length(nor);

	if (det != 0.0 && nlen > 0.0) {
		dpdu /= det;
		dpdv /= det;
		nor /= nlen;
		float denom = dot(dpdu, cross(dpdv, nor));
		vec3 du = cross(dpdv, nor) / denom;
		vec3 dv = cross(nor, dpdu) / denom;
		float depth = max(prm.x * length(dpdv), 1e-6);
		float backwall = clamp(prm.y, 0.05, 1.0);

		if (layer > 0.0) {
			st = mtex_interior_card(p, view, du, dv, nor, depth, layer);
			cover = all(lessThanEqual(abs(st - 0.5), vec2(0.5))) ? 1.0 : 0.0;
			gx = mtex_interior_card(p + 2.0 * du1, view + dv1, du, dv, nor, depth, layer) - st;
			gy = mtex_interior_card(p + 2.0 * du2, view + dv2, du, dv, nor, depth, layer) - st;
		}
		else {
			st = mtex_interior_project(p, view, du, dv, nor, depth, backwall);
			/* Gradients: project the neighbour pixels into the same room, so the mip follows the
			 * compression of each wall. At the border the neighbour on the other side is used: a point
			 * outside the room has no ray hit. */
			float sx = any(greaterThan(abs(p + 2.0 * du1), vec2(1.0))) ? -1.0 : 1.0;
			float sy = any(greaterThan(abs(p + 2.0 * du2), vec2(1.0))) ? -1.0 : 1.0;
			vec2 px = clamp(p + sx * 2.0 * du1, -1.0, 1.0);
			vec2 py = clamp(p + sy * 2.0 * du2, -1.0, 1.0);
			gx = (mtex_interior_project(px, view + sx * dv1, du, dv, nor, depth, backwall) - st) * sx;
			gy = (mtex_interior_project(py, view + sy * dv2, du, dv, nor, depth, backwall) - st) * sy;
		}
	}

	if (mtex_interior_hash(cell, 0.17) < 0.5 * prm.w) {
		st.x = 1.0 - st.x;
		gx.x = -gx.x;
		gy.x = -gy.x;
	}

	vec2 tiles = max(floor(atlas + 0.5), vec2(1.0));
	float index = floor(mtex_interior_hash(cell, 0.53) * tiles.x * tiles.y);
	vec2 tile = vec2(mod(index, tiles.x), floor(index / tiles.x));

	/* Keeps the base level filter inside its photo of the atlas (distant mips still blend). */
	vec2 margin = min(0.5 * max(abs(gx), abs(gy)), vec2(0.25));
	st = clamp(st, margin, vec2(1.0) - margin);

	float bias = exp2(lodbias);
	color = textureGrad(ima, (tile + st) / tiles, gx * bias / tiles, gy * bias / tiles);
	if (mtex_interior_hash(cell, 0.89) < prm.z) {
		color.rgb *= 0.12;
	}
	if (layer > 0.0) {
		color.a *= cover;
	}
	value = 1.0;
}

void mtex_image_refl(vec3 I, vec4 camerafac, sampler2D ima, float lodbias, mat4 objectmatrix, mat4 viewmatrix, vec3 vp, vec3 vn, out float value, out vec4 color)
{
	vec4 projvec = gl_ProjectionMatrix * vec4(I, 1.0);
	vec3 window = vec3(mtex_2d_mapping(projvec.xyz / projvec.w).xy * camerafac.xy + camerafac.zw, 0.0);

	vec3 Z  = normalize(vec3(viewmatrix * objectmatrix * vec4( 0.0, 0.0, 1.0, 0.0)));

	vec3 reflecteddirection = reflect(vp, vn) - reflect(vp, Z);

	// 0.25 is an artistic constant, normal map distortion needs to be scaled down to give proper results
	vec2 uv = window.xy + vec2(reflecteddirection.x, reflecteddirection.y) * 0.25;

	color = texture2D(ima, uv, lodbias);
	value = 1.0;
}

void mtex_normal(vec3 texco, sampler2D ima, float lodbias, out vec3 normal)
{
	// The invert of the red channel is to make
	// the normal map compliant with the outside world.
	// It needs to be done because in Blender
	// the normal used points inward.
	// Should this ever change this negate must be removed.
	vec4 color = texture2D(ima, texco.xy, lodbias);
	color.rgb = normal_map_color(color.rgb);
	normal = 2.0 * (vec3(-color.r, color.g, color.b) - vec3(-0.5, 0.5, 0.5));
}

/* IMAGE_ARRAY (Range Engine 1.8): the layers are blended as colors, then read as a normal map */
void mtex_normal_from_color(vec4 color, out vec3 normal)
{
	color.rgb = normal_map_color(color.rgb);
	normal = 2.0 * (vec3(-color.r, color.g, color.b) - vec3(-0.5, 0.5, 0.5));
}

/* IMAGE_ARRAY: a stencil blends the next image over the result so far (red channel = weight) */
void mtex_array_blend(vec4 first, vec4 second, vec3 stencilco, sampler2D mask, out vec4 color)
{
	float weight = clamp(texture2D(mask, clamp(stencilco.xy, 0.0, 1.0)).r, 0.0, 1.0);
	color = mix(first, second, weight);
}

void mtex_bump_normals_init(vec3 vN, out vec3 vNorg, out vec3 vNacc, out float fPrevMagnitude)
{
	vNorg = vN;
	vNacc = vN;
	fPrevMagnitude = 1.0;
}

/** helper method to extract the upper left 3x3 matrix from a 4x4 matrix */
mat3 to_mat3(mat4 m4)
{
	mat3 m3;
	m3[0] = m4[0].xyz;
	m3[1] = m4[1].xyz;
	m3[2] = m4[2].xyz;
	return m3;
}

void mtex_bump_init_objspace(
        vec3 surf_pos, vec3 surf_norm,
        mat4 mView, mat4 mViewInv, mat4 mObj, mat4 mObjInv,
        float fPrevMagnitude_in, vec3 vNacc_in,
        out float fPrevMagnitude_out, out vec3 vNacc_out,
        out vec3 vR1, out vec3 vR2, out float fDet)
{
	mat3 obj2view = to_mat3(gl_ModelViewMatrix);
	mat3 view2obj = to_mat3(gl_ModelViewMatrixInverse);

	vec3 vSigmaS = view2obj * dFdx(surf_pos);
	vec3 vSigmaT = view2obj * dFdy(surf_pos);
	vec3 vN = normalize(surf_norm * obj2view);

	vR1 = cross(vSigmaT, vN);
	vR2 = cross(vN, vSigmaS);
	fDet = dot(vSigmaS, vR1);

	/* pretransform vNacc (in mtex_bump_apply) using the inverse transposed */
	vR1 = vR1 * view2obj;
	vR2 = vR2 * view2obj;
	vN = vN * view2obj;

	float fMagnitude = abs(fDet) * length(vN);
	vNacc_out = vNacc_in * (fMagnitude / fPrevMagnitude_in);
	fPrevMagnitude_out = fMagnitude;
}

void mtex_bump_init_texturespace(
        vec3 surf_pos, vec3 surf_norm,
        float fPrevMagnitude_in, vec3 vNacc_in,
        out float fPrevMagnitude_out, out vec3 vNacc_out,
        out vec3 vR1, out vec3 vR2, out float fDet)
{
	vec3 vSigmaS = dFdx(surf_pos);
	vec3 vSigmaT = dFdy(surf_pos);
	vec3 vN = surf_norm; /* normalized interpolated vertex normal */

	vR1 = normalize(cross(vSigmaT, vN));
	vR2 = normalize(cross(vN, vSigmaS));
	fDet = sign(dot(vSigmaS, vR1));

	float fMagnitude = abs(fDet);
	vNacc_out = vNacc_in * (fMagnitude / fPrevMagnitude_in);
	fPrevMagnitude_out = fMagnitude;
}

void mtex_bump_init_viewspace(
        vec3 surf_pos, vec3 surf_norm,
        float fPrevMagnitude_in, vec3 vNacc_in,
        out float fPrevMagnitude_out, out vec3 vNacc_out,
        out vec3 vR1, out vec3 vR2, out float fDet)
{
	vec3 vSigmaS = dFdx(surf_pos);
	vec3 vSigmaT = dFdy(surf_pos);
	vec3 vN = surf_norm; /* normalized interpolated vertex normal */

	vR1 = cross(vSigmaT, vN);
	vR2 = cross(vN, vSigmaS);
	fDet = dot(vSigmaS, vR1);

	float fMagnitude = abs(fDet);
	vNacc_out = vNacc_in * (fMagnitude / fPrevMagnitude_in);
	fPrevMagnitude_out = fMagnitude;
}

void mtex_bump_tap3(
        vec3 texco, sampler2D ima, float hScale,
        float lodbias, out float dBs, out float dBt)
{
	vec2 STll = texco.xy;
	vec2 STlr = texco.xy + dFdx(texco.xy);
	vec2 STul = texco.xy + dFdy(texco.xy);

	float Hll, Hlr, Hul;
	rgbtobw(texture2D(ima, STll, lodbias), Hll);
	rgbtobw(texture2D(ima, STlr, lodbias), Hlr);
	rgbtobw(texture2D(ima, STul, lodbias), Hul);

	dBs = hScale * (Hlr - Hll);
	dBt = hScale * (Hul - Hll);
}

#ifdef BUMP_BICUBIC

void mtex_bump_bicubic(
        vec3 texco, sampler2D ima, float hScale,
        float lodbias, out float dBs, out float dBt )
{
	float Hl;
	float Hr;
	float Hd;
	float Hu;

	vec2 TexDx = dFdx(texco.xy);
	vec2 TexDy = dFdy(texco.xy);

	vec2 STl = texco.xy - 0.5 * TexDx;
	vec2 STr = texco.xy + 0.5 * TexDx;
	vec2 STd = texco.xy - 0.5 * TexDy;
	vec2 STu = texco.xy + 0.5 * TexDy;

	rgbtobw(texture2D(ima, STl, lodbias), Hl);
	rgbtobw(texture2D(ima, STr, lodbias), Hr);
	rgbtobw(texture2D(ima, STd, lodbias), Hd);
	rgbtobw(texture2D(ima, STu, lodbias), Hu);

	vec2 dHdxy = vec2(Hr - Hl, Hu - Hd);
	float fBlend = clamp(1.0 - textureQueryLOD(ima, texco.xy).x, 0.0, 1.0);
	if (fBlend != 0.0) {
		// the derivative of the bicubic sampling of level 0
		ivec2 vDim;
		vDim = textureSize(ima, 0);

		// taking the fract part of the texture coordinate is a hardcoded wrap mode.
		// this is acceptable as textures use wrap mode exclusively in 3D view elsewhere in blender.
		// this is done so that we can still get a valid texel with uvs outside the 0,1 range
		// by texelFetch below, as coordinates are clamped when using this function.
		vec2 fTexLoc = vDim * fract(texco.xy) - vec2(0.5, 0.5);
		ivec2 iTexLoc = ivec2(floor(fTexLoc));
		vec2 t = clamp(fTexLoc - iTexLoc, 0.0, 1.0);        // sat just to be pedantic

/*******************************************************************************************
 * This block will replace the one below when one channel textures are properly supported. *
 *******************************************************************************************
		vec4 vSamplesUL = textureGather(ima, (iTexLoc+ivec2(-1,-1) + vec2(0.5,0.5))/vDim);
		vec4 vSamplesUR = textureGather(ima, (iTexLoc+ivec2(1,-1) + vec2(0.5,0.5))/vDim);
		vec4 vSamplesLL = textureGather(ima, (iTexLoc+ivec2(-1,1) + vec2(0.5,0.5))/vDim);
		vec4 vSamplesLR = textureGather(ima, (iTexLoc+ivec2(1,1) + vec2(0.5,0.5))/vDim);

		mat4 H = mat4(vSamplesUL.w, vSamplesUL.x, vSamplesLL.w, vSamplesLL.x,
		            vSamplesUL.z, vSamplesUL.y, vSamplesLL.z, vSamplesLL.y,
		            vSamplesUR.w, vSamplesUR.x, vSamplesLR.w, vSamplesLR.x,
		            vSamplesUR.z, vSamplesUR.y, vSamplesLR.z, vSamplesLR.y);
 */
		ivec2 iTexLocMod = iTexLoc + ivec2(-1, -1);

		mat4 H;

		for (int i = 0; i < 4; i++) {
			for (int j = 0; j < 4; j++) {
				ivec2 iTexTmp = iTexLocMod + ivec2(i, j);

				// wrap texture coordinates manually for texelFetch to work on uvs oitside the 0,1 range.
				// this is guaranteed to work since we take the fractional part of the uv above.
				iTexTmp.x = (iTexTmp.x < 0) ? iTexTmp.x + vDim.x : ((iTexTmp.x >= vDim.x) ? iTexTmp.x - vDim.x : iTexTmp.x);
				iTexTmp.y = (iTexTmp.y < 0) ? iTexTmp.y + vDim.y : ((iTexTmp.y >= vDim.y) ? iTexTmp.y - vDim.y : iTexTmp.y);

				rgbtobw(texelFetch(ima, iTexTmp, 0), H[i][j]);
			}
		}

		float x = t.x, y = t.y;
		float x2 = x * x, x3 = x2 * x, y2 = y * y, y3 = y2 * y;

		vec4 X  = vec4(-0.5 * (x3 + x) + x2,    1.5 * x3 - 2.5 * x2 + 1.0, -1.5 * x3 + 2.0 * x2 + 0.5 * x, 0.5 * (x3 - x2));
		vec4 Y  = vec4(-0.5 * (y3 + y) + y2,    1.5 * y3 - 2.5 * y2 + 1.0, -1.5 * y3 + 2.0 * y2 + 0.5 * y, 0.5 * (y3 - y2));
		vec4 dX = vec4(-1.5 * x2 + 2.0 * x - 0.5, 4.5 * x2 - 5.0 * x,        -4.5 * x2 + 4.0 * x + 0.5,      1.5 * x2 - x);
		vec4 dY = vec4(-1.5 * y2 + 2.0 * y - 0.5, 4.5 * y2 - 5.0 * y,        -4.5 * y2 + 4.0 * y + 0.5,      1.5 * y2 - y);

		// complete derivative in normalized coordinates (mul by vDim)
		vec2 dHdST = vDim * vec2(dot(Y, H * dX), dot(dY, H * X));

		// transform derivative to screen-space
		vec2 dHdxy_bicubic = vec2(dHdST.x * TexDx.x + dHdST.y * TexDx.y,
		                          dHdST.x * TexDy.x + dHdST.y * TexDy.y);

		// blend between the two
		dHdxy = dHdxy * (1.0 - fBlend) + dHdxy_bicubic * fBlend;
	}

	dBs = hScale * dHdxy.x;
	dBt = hScale * dHdxy.y;
}

#endif

void mtex_bump_tap5(
        vec3 texco, sampler2D ima, float hScale,
        float lodbias, out float dBs, out float dBt)
{
	vec2 TexDx = dFdx(texco.xy);
	vec2 TexDy = dFdy(texco.xy);

	vec2 STc = texco.xy;
	vec2 STl = texco.xy - 0.5 * TexDx;
	vec2 STr = texco.xy + 0.5 * TexDx;
	vec2 STd = texco.xy - 0.5 * TexDy;
	vec2 STu = texco.xy + 0.5 * TexDy;

	float Hc, Hl, Hr, Hd, Hu;
	rgbtobw(texture2D(ima, STc, lodbias), Hc);
	rgbtobw(texture2D(ima, STl, lodbias), Hl);
	rgbtobw(texture2D(ima, STr, lodbias), Hr);
	rgbtobw(texture2D(ima, STd, lodbias), Hd);
	rgbtobw(texture2D(ima, STu, lodbias), Hu);

	dBs = hScale * (Hr - Hl);
	dBt = hScale * (Hu - Hd);
}

void mtex_bump_deriv(
        vec3 texco, sampler2D ima, float ima_x, float ima_y, float hScale,
        float lodbias, out float dBs, out float dBt)
{
	float s = 1.0;      // negate this if flipped texture coordinate
	vec2 TexDx = dFdx(texco.xy);
	vec2 TexDy = dFdy(texco.xy);

	// this variant using a derivative map is described here
	// http://mmikkelsen3d.blogspot.com/2011/07/derivative-maps.html
	vec2 dim = vec2(ima_x, ima_y);
	vec2 dBduv = hScale * dim * (2.0 * texture2D(ima, texco.xy, lodbias).xy - 1.0);

	dBs = dBduv.x * TexDx.x + s * dBduv.y * TexDx.y;
	dBt = dBduv.x * TexDy.x + s * dBduv.y * TexDy.y;
}

void mtex_bump_apply(
        float fDet, float dBs, float dBt, vec3 vR1, vec3 vR2, vec3 vNacc_in,
        out vec3 vNacc_out, out vec3 perturbed_norm)
{
	vec3 vSurfGrad = sign(fDet) * (dBs * vR1 + dBt * vR2);

	vNacc_out = vNacc_in - vSurfGrad;
	perturbed_norm = normalize(vNacc_out);
}

void mtex_bump_apply_texspace(
        float fDet, float dBs, float dBt, vec3 vR1, vec3 vR2,
        sampler2D ima, vec3 texco, float ima_x, float ima_y, vec3 vNacc_in,
        out vec3 vNacc_out, out vec3 perturbed_norm)
{
	vec2 TexDx = dFdx(texco.xy);
	vec2 TexDy = dFdy(texco.xy);

	vec3 vSurfGrad = sign(fDet) * (
	        dBs / length(vec2(ima_x * TexDx.x, ima_y * TexDx.y)) * vR1 +
	        dBt / length(vec2(ima_x * TexDy.x, ima_y * TexDy.y)) * vR2);

	vNacc_out = vNacc_in - vSurfGrad;
	perturbed_norm = normalize(vNacc_out);
}

void mtex_negate_texnormal(vec3 normal, out vec3 outnormal)
{
	outnormal = vec3(-normal.x, -normal.y, normal.z);
}

/* Gram-Schmidt: the interpolated tangent drifts off the interpolated normal across a triangle, which
 * skews the normal map (stretched bumps, lighting seams). Re-orthogonalize it against N; a degenerate
 * tangent (no UVs) leaves the normal untouched. */
vec3 tbn_perturb(vec4 tangent, vec3 normal, vec3 texnormal)
{
	vec3 N = normalize(normal);
	vec3 T = tangent.xyz - N * dot(N, tangent.xyz);
	float tl = dot(T, T);
	/* also false for NaN: a broken tangent falls back to the plain normal */
	if (!(tl >= 1e-12)) {
		return N;
	}
	T *= inversesqrt(tl);
	vec3 B = ((tangent.w < 0.0) ? -1.0 : 1.0) * cross(N, T);
	return normalize(texnormal.x * T + texnormal.y * B + texnormal.z * N);
}

void mtex_nspace_tangent(vec4 tangent, vec3 normal, vec3 texnormal, out vec3 outnormal)
{
	outnormal = tbn_perturb(tangent, normal, texnormal);
}

void mtex_nspace_world(mat4 viewmat, vec3 texnormal, out vec3 outnormal)
{
	outnormal = normalize((viewmat * vec4(texnormal, 0.0)).xyz);
}

void mtex_nspace_object(vec3 texnormal, out vec3 outnormal)
{
	outnormal = normalize(gl_NormalMatrix * texnormal);
}

void mtex_blend_normal(float norfac, vec3 normal, vec3 newnormal, out vec3 outnormal)
{
	outnormal = (1.0 - norfac) * normal + norfac * newnormal;
	outnormal = normalize(outnormal);
}

/******* MATERIAL *********/

void lamp_visibility_sun(vec3 lampvec, out vec3 lv, out float dist, out float visifac)
{
	lv = lampvec;
	dist = 1.0;
	visifac = 1.0;
}

void lamp_visibility_hemi(vec3 lampvec, float lampdist, float cutoff, float dist, out vec3 lv, out float outvisifac)
{
	lv = lampvec;
	outvisifac = smoothstep(0.0, cutoff, max(lampdist - dist, 0.0) / lampdist);
}

void lamp_visibility_other(vec3 co, vec3 lampco, out vec3 lv, out float dist, out float visifac)
{
	lv = co - lampco;
	dist = length(lv);
	lv = normalize(lv);
	visifac = 1.0;
}

void lamp_visibility_area(vec3 co, vec3 lampvec, out vec3 lv, out float dist, out float visifac)
{
	dist = 1.0; //distance(V, nearest);
	lv = lampvec;
	visifac = 1.0; //dot(lv, co);
}

void lamp_falloff_invlinear(float lampdist, float dist, out float visifac)
{
	visifac = lampdist / (lampdist + dist);
}

void lamp_falloff_invsquare(float lampdist, float dist, out float visifac)
{
	visifac = lampdist / (lampdist + dist * dist);
}

void lamp_falloff_sliders(float lampdist, float ld1, float ld2, float dist, out float visifac)
{
	float lampdistkw = lampdist * lampdist;

	visifac = lampdist / (lampdist + ld1 * dist);
	visifac *= lampdistkw / (lampdistkw + ld2 * dist * dist);
}

void lamp_falloff_invcoefficients(float coeff_const, float coeff_lin, float coeff_quad, float dist, out float visifac)
{
	vec3 coeff = vec3(coeff_const, coeff_lin, coeff_quad);
	vec3 d_coeff = vec3(1.0, dist, dist * dist);
	float visifac_r = dot(coeff, d_coeff);
	if (visifac_r > 0.0)
		visifac = 1.0 / visifac_r;
	else
		visifac = 0.0;
}

void lamp_falloff_curve(float lampdist, sampler2D curvemap, float dist, out float visifac)
{
	visifac = texture2D(curvemap, vec2(dist / lampdist, 0.0)).x;
}

void lamp_falloff_invsquarecutoff(float radius, float dist, float cutoff, out float visifac)
{
	float d = dist - radius;
	if (d <= 0.0) {
		visifac = 1.0;
	}
	else {
		float denom = d / radius + 1.0;  
		float att = 1.0 / (denom * denom);  
		att = (att - cutoff) / (1.0 - cutoff);  
		att = max(att, 0.0);  
		visifac = att;
	}
}

void lamp_sphere_select_dist(float use_sphere, float dist, out float outdist)
{
	outdist = (use_sphere > 0.5) ? dist : 1.0;
}

void lamp_visibility_sphere_live(float use_sphere, float lampdist, float dist, float visifac, out float outvisifac)
{
	outvisifac = (use_sphere > 0.5) ? visifac * max(lampdist - dist, 0.0) / lampdist : visifac;
}

void lamp_visibility_sphere(float lampdist, float dist, float visifac, out float outvisifac)
{
	float t = lampdist - dist;

	outvisifac = visifac * max(t, 0.0) / lampdist;
}

void lamp_visibility_spot_square(vec3 lampvec, mat4 lampimat, vec3 scale, vec3 lv, out float inpr)
{
	if (dot(lv, lampvec) > 0.0) {
		vec3 lvrot = (lampimat * vec4(lv, 0.0)).xyz;
		/* without clever non-uniform scale, we could do: */
		// float x = max(abs(lvrot.x / lvrot.z), abs(lvrot.y / lvrot.z));
		float x = max(abs((lvrot.x / scale.x) / lvrot.z), abs((lvrot.y / scale.y) / lvrot.z));

		inpr = 1.0 / sqrt(1.0 + x * x);
	}
	else
		inpr = 0.0;
}

void lamp_visibility_spot_circle(vec3 lampvec, mat4 lampimat, vec3 scale, vec3 lv, out float inpr)
{
	/* without clever non-uniform scale, we could do: */
	// inpr = dot(lv, lampvec);
	if (dot(lv, lampvec) > 0.0) {
		vec3 lvrot = (lampimat * vec4(lv, 0.0)).xyz;
		float x = abs(lvrot.x / lvrot.z);
		float y = abs(lvrot.y / lvrot.z);

		float ellipse = abs((x * x) / (scale.x * scale.x) + (y * y) / (scale.y * scale.y));

		inpr = 1.0 / sqrt(1.0 + ellipse);
	}
	else
		inpr = 0.0;
}

void lamp_visibility_spot(float spotsi, float spotbl, float inpr, float visifac, out float outvisifac)
{
	float t = spotsi;

	if (inpr <= t) {
		outvisifac = 0.0;
	}
	else {
		t = inpr - t;

		/* soft area */
		if (spotbl != 0.0)
			inpr *= smoothstep(0.0, 1.0, t / spotbl);

		outvisifac = visifac * inpr;
	}
}

void lamp_visibility_clamp(float visifac, out float outvisifac)
{
	outvisifac = (visifac < 0.001) ? 0.0 : visifac;
}

void shade_alpha_depth(vec3 vp, sampler2D ima, float alpha, float factor, out float outalpha)
{
	/* Clamp to the texture's actual size: outside the game engine's depth pre-pass
	 * (e.g. in the regular 3D View) "ima" is a 1x1 placeholder texture, and an
	 * out-of-range texelFetch is undefined and returns 0 on most drivers -- which
	 * reads as "nothing behind this fragment" and makes the object fully
	 * transparent. Clamping keeps the placeholder's real value (far depth), so the
	 * effect is a no-op outside actual gameplay instead of hiding the object. */
	vec2 texsize = vec2(textureSize(ima, 0));
	vec2 depthuv = clamp(gl_FragCoord.xy / texsize, vec2(0.5) / texsize, vec2(1.0) - vec2(0.5) / texsize);
	float depth = texture(ima, depthuv).x;

	vec4 depthvp = gl_ProjectionMatrix * vec4(vp.xy, vp.z - factor, 1.0);

	float startfade = gl_FragCoord.z;
	float endfade = (1.0 + depthvp.z / depthvp.w) * 0.5;

	/* smoothstep() is undefined when edge0 > edge1. On a steeply angled
	 * billboard near the camera, vp.z (and thus endfade) can vary enough
	 * across the face that startfade/endfade flip order per-fragment,
	 * which drivers resolve inconsistently and shows up as a checkerboard
	 * of fully-opaque/fully-transparent pixels. Normalize the edge order
	 * and flip the result back when it was reversed. */
	float lo = min(startfade, endfade);
	float hi = max(startfade, endfade);
	float fade = smoothstep(lo, hi, depth);
	if (endfade < startfade)
		fade = 1.0 - fade;

	outalpha = alpha * fade;
}

void world_paper_view(vec3 vec, out vec3 outvec)
{
	vec3 nvec = normalize(vec);
	outvec = (gl_ProjectionMatrix[3][3] == 0.0) ? vec3(nvec.x, 0.0, nvec.y) : vec3(0.0, 0.0, -1.0);
}

void world_zen_mapping(vec3 view, float zenup, float zendown, out float zenfac)
{
	if (view.z >= 0.0)
		zenfac = zenup;
	else
		zenfac = zendown;
}

float world_stars(vec3 view, vec3 sundir, float factor){
	if (view.z <= 0.0) return 0.0;
	/* One possible star per grid cell over the upper hemisphere, so every
	 * direction gets the same density (the old hash only hit coords where x and y
	 * shared a sign, leaving two quadrants of the sky black). */
	vec2 p = view.xy / (view.z + 1.0) * 300.0;
	vec2 cell = floor(p);
	float h = rando(cell);
	vec2 starPos = vec2(rando(cell + 17.31), rando(cell + 41.73)) * 0.6 + 0.2;
	float present = step(0.82, h);
	float twinkle = 0.6 + 0.4 * fract(h * 37.0);
	float stars = 1.8 * present * twinkle * smoothstep(0.22, 0.0, length(fract(p) - starPos)) *
	              smoothstep(0.0, 0.15, view.z);

	return stars * (max(0.0, dot(-sundir, vec3(0.0, 0.0, 1.0)) + 0.5) + factor);
}

/* ---- Realistic night sky (World > Night > Style) ---- */

float stars_hash3(vec3 p)
{
	return fract(sin(dot(p, vec3(127.1, 311.7, 74.7))) * 43758.5453);
}

float stars_noise3(vec3 p)
{
	vec3 i = floor(p);
	vec3 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(mix(stars_hash3(i), stars_hash3(i + vec3(1, 0, 0)), f.x),
	               mix(stars_hash3(i + vec3(0, 1, 0)), stars_hash3(i + vec3(1, 1, 0)), f.x), f.y),
	           mix(mix(stars_hash3(i + vec3(0, 0, 1)), stars_hash3(i + vec3(1, 0, 1)), f.x),
	               mix(stars_hash3(i + vec3(0, 1, 1)), stars_hash3(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}

float stars_fbm(vec3 p)
{
	return 0.5 * stars_noise3(p) + 0.25 * stars_noise3(p * 2.03) + 0.125 * stars_noise3(p * 4.01) +
	       0.0625 * stars_noise3(p * 8.07);
}

/* Right ascension (hours) and declination (degrees) to a celestial unit vector. */
vec3 stars_radec(float ra, float dec)
{
	float a = radians(ra * 15.0);
	float d = radians(dec);
	return vec3(cos(d) * cos(a), cos(d) * sin(a), sin(d));
}

vec3 stars_temperature(float t)
{
	return mix(vec3(0.62, 0.74, 1.0), vec3(1.0, 0.82, 0.6), t);
}

/* Procedural background stars: equal-area grid in (longitude, sin(latitude)) of the celestial sphere. */
vec3 stars_field(vec3 c, float cells, float chance, float bmin, float bmax, float seed)
{
	float lon = atan(c.y, c.x) / (2.0 * M_PI) + 0.5;
	float coslat = sqrt(max(1.0 - c.z * c.z, 1e-4));
	vec2 p = vec2(lon * cells, (c.z * 0.5 + 0.5) * cells / M_PI);
	vec2 cell = floor(p);
	cell.x = mod(cell.x, cells);
	float h = rando(cell + seed);
	if (h > chance) return vec3(0.0);
	vec2 pos = vec2(rando(cell + seed + 17.31), rando(cell + seed + 41.73)) * 0.7 + 0.15;
	/* cell size in radians: longitude shrinks with latitude, sin(latitude) stretches */
	float ang = 2.0 * M_PI / cells;
	vec2 d = (fract(p) - pos) * vec2(ang * coslat, ang / coslat);
	float b = mix(bmin, bmax, pow(rando(cell + seed + 7.7), 3.0));
	float core = smoothstep(0.0014, 0.0, length(d));
	return stars_temperature(rando(cell + seed + 3.1)) * b * core;
}

#define STARS_COUNT 58

vec3 world_stars_real(vec3 view, vec3 sundir, float factor, bool vivid)
{
	if (view.z <= 0.0) return vec3(0.0);
	/* Daytime: nothing to draw, skip all the work below (most frames of a day scene). */
	float night = max(0.0, dot(-sundir, vec3(0.0, 0.0, 1.0)) + 0.5) + factor;
	if (night <= 0.0) return vec3(0.0);
	vec3 v = normalize(view);

	/* Celestial sphere seen from latitude -23 (southern Brazil); it turns with the sun azimuth. */
	const float lat = radians(-23.0);
	vec3 zc = vec3(0.0, cos(lat), sin(lat));
	float spin = atan(sundir.y, sundir.x);
	vec3 xc = vec3(cos(spin), 0.0, sin(spin));
	xc = normalize(xc - zc * dot(xc, zc));
	vec3 yc = cross(zc, xc);
	vec3 c = vec3(dot(v, xc), dot(v, yc), dot(v, zc));

	/* Milky Way: the noise only matters near the band, so skip it far from it. */
	vec3 gnp = stars_radec(12.857, 27.13);
	vec3 gcen = stars_radec(17.761, -28.94);
	float g = dot(c, gnp);
	float band = exp(-g * g * 45.0);
	vec3 col = vec3(0.0);
	/* World Star Quality: Medium drops the dark dust lanes, Low keeps a smooth band without noise
	 * and only the brighter star layer. */
	if (band > 0.002) {
		float bulge = pow(max(dot(c, gcen), 0.0), 6.0);
#ifdef STARS_LOW
		float n = 0.5, dust = 0.0;
#elif defined(STARS_MEDIUM)
		float n = stars_fbm(c * 6.0), dust = 0.0;
#else
		float n = stars_fbm(c * 6.0);
		float dust = smoothstep(0.45, 0.7, stars_fbm(c * 11.0 + 3.0)) * exp(-g * g * 260.0);
#endif
		col = vec3(0.5, 0.55, 0.72) * (vivid ? 2.2 : 1.0) * band * (0.05 + 0.25 * bulge) * (0.4 + 1.2 * n) * (1.0 - 0.8 * dust);
	}

	/* background stars, denser along the galactic band */
#ifndef STARS_LOW
	col += stars_field(c, 1400.0, 0.20 + 0.35 * band, 0.08, 0.4, 0.0);
#endif
	col += stars_field(c, 600.0, 0.18, 0.25, 1.1, 91.0);

	/* Named stars: direction on the celestial sphere (xyz, from stars_radec of ra in hours and dec in
	 * degrees, precomputed so the per-pixel loop has no trig) and visual magnitude (w). */
	const vec4 cat[STARS_COUNT] = vec4[STARS_COUNT](
		/* Orion 0-6 */
		vec4(0.02103, 0.99143, 0.12897, 0.5), vec4(0.19513, 0.97035, -0.14263, 0.13), vec4(0.15085, 0.98235, 0.11060, 1.64),
		vec4(0.12195, 0.99252, -0.00524, 2.2), vec4(0.10372, 0.99439, -0.02094, 1.69), vec4(0.08389, 0.99590, -0.03385, 1.77),
		vec4(0.05262, 0.98439, -0.16797, 2.07),
		/* Crux 7-10, Centaurus pointers 11-12 */
		vec4(-0.44940, -0.05235, -0.89180, 0.77), vec4(-0.49379, -0.10428, -0.86331, 1.25), vec4(-0.53802, -0.07356, -0.83971, 1.6),
		vec4(-0.51764, -0.03420, -0.85491, 2.8), vec4(-0.37392, -0.31264, -0.87318, -0.27), vec4(-0.42396, -0.25434, -0.86924, 0.6),
		/* Scorpius 13-25 */
		vec4(-0.34485, -0.82641, -0.44510, 1), vec4(-0.46028, -0.80013, -0.38462, 2.3), vec4(-0.45087, -0.82575, -0.33890, 2.6),
		vec4(-0.45284, -0.77541, -0.44010, 2.9), vec4(-0.31620, -0.82245, -0.47286, 2.8), vec4(-0.24789, -0.78813, -0.56338, 2.3),
		vec4(-0.23076, -0.75290, -0.61635, 3), vec4(-0.20801, -0.70904, -0.67379, 3.6), vec4(-0.15090, -0.71269, -0.68506, 3.3),
		vec4(-0.07226, -0.72778, -0.68200, 1.86), vec4(-0.04141, -0.76346, -0.64452, 3), vec4(-0.05933, -0.77455, -0.62973, 2.4),
		vec4(-0.09167, -0.79230, -0.60321, 1.62),
		/* Big Dipper 26-32 */
		vec4(-0.45912, 0.11507, 0.88089, 1.8), vec4(-0.53596, 0.13896, 0.83273, 2.4), vec4(-0.59194, 0.01597, 0.80582, 2.4),
		vec4(-0.54297, -0.03659, 0.83896, 3.3), vec4(-0.54431, -0.13068, 0.82865, 1.8), vec4(-0.53647, -0.20577, 0.81845, 2.2),
		vec4(-0.58152, -0.29477, 0.75825, 1.9),
		/* Cassiopeia 33-37 */
		vec4(0.51238, 0.02053, 0.85851, 2.3), vec4(0.54277, 0.09693, 0.83427, 2.2), vec4(0.47419, 0.11977, 0.87224, 2.4),
		vec4(0.46199, 0.18152, 0.86811, 2.7), vec4(0.38940, 0.21235, 0.89625, 3.4),
		/* Canis Major 38-41: Sirius, Mirzam, Wezen, Adhara */
		vec4(-0.18733, 0.93922, -0.28769, -1.46), vec4(-0.09398, 0.94662, -0.30835, 1.98), vec4(-0.26340, 0.85619, -0.44448, 1.83),
		vec4(-0.22134, 0.84641, -0.48435, 1.5),
		/* Other bright stars 42-57: Canopus, Procyon, Aldebaran, Vega, Altair, Deneb, Arcturus, Spica,
		 * Achernar, Fomalhaut, Capella, Polaris, Pleiades, Pollux, Regulus, Avior */
		vec4(-0.06319, 0.60269, -0.79547, -0.74), vec4(-0.41811, 0.90383, 0.09098, 0.34), vec4(0.34383, 0.89500, 0.28418, 0.85),
		vec4(0.12517, -0.76944, 0.62633, 0.03), vec4(0.45913, -0.87489, 0.15419, 0.77), vec4(0.45558, -0.53625, 0.71055, 1.25),
		vec4(-0.78380, -0.52699, 0.32854, -0.05), vec4(-0.91407, -0.35638, -0.19355, 0.97), vec4(0.49265, 0.22384, -0.84094, 0.46),
		vec4(0.83736, -0.23356, -0.49425, 1.16), vec4(0.13052, 0.68229, 0.71934, 0.08), vec4(0.01018, 0.00794, 0.99992, 1.98),
		vec4(0.49897, 0.76439, 0.40833, 1.6), vec4(-0.39144, 0.79116, 0.46993, 1.14), vec4(-0.86455, 0.45776, 0.20740, 1.35),
		vec4(-0.36295, 0.57225, -0.73539, 1.8)
	);
	for (int i = 0; i < STARS_COUNT; i++) {
		vec3 dv = c - cat[i].xyz;
		if (dot(dv, dv) > 0.0009) continue; /* farther than 0.03 */
		float d = length(dv);
		float b = clamp(pow(2.512, 1.0 - cat[i].w), 0.15, 6.0);
		/* Constellations style: the named stars stand out a little more. */
		if (vivid) b = min(b * 1.6 + 0.4, 4.0);
		float r = 0.0011 + 0.0004 * sqrt(b);
		vec3 tint = stars_temperature(rando(vec2(float(i), 5.0)));
		col += tint * (smoothstep(r, 0.0, d) * min(b, 2.0) + 0.03 * b * exp(-d / (r * 1.2)));
	}

	return col * night * smoothstep(0.0, 0.12, v.z);
}

vec2 rsi(vec3 r0, vec3 rd, float sr) {
	// ray-sphere intersection that assumes the sphere is centered at the origin.
	// No intersection when result.x > result.y
    // Optimized rsi, Pre-calculate the values ​​that will be reused
    float b = dot(rd, r0);
    // d = b*b - (dot(r0, r0) - sr*sr), written with the closest point to the center:
    // at planet scale the plain form cancels in float precision and makes noise at the horizon
    float h = length(r0 - b * rd);
    float d = (sr - h) * (sr + h);

    if (d < 0.0) return vec2(1e5, -1e5); // No intersection

    float sqrtD = sqrt(d);
    return vec2(-b - sqrtD, -b + sqrtD);
}

/* Optical depth of an exponential atmosphere from relative height h (height / scale height)
 * toward a direction with zenith cosine cosZ, in scale heights; X = planet radius / scale height.
 * Chapman approximation (Schuler): exact straight up and at the horizon, the planet shadows below it. */
float chapman_depth(float X, float h, float cosZ)
{
	float c = sqrt(M_PI * 0.5 * (X + h));
	if (cosZ >= 0.0) return c / (c * cosZ + 1.0) * exp(-h);
	float x0 = sqrt(1.0 - cosZ * cosZ) * (X + h);
	/* The ray to the sun hits the planet: fully shadowed. Evaluating the formula there overflows
	 * float precision (exp(X - x0) is huge) and draws rings around the anti-sun point. */
	if (x0 < X) return 1e9;
	return 2.0 * sqrt(M_PI * 0.5 * x0) * exp(X - x0) - c / (1.0 - c * cosZ) * exp(-h);
}

#ifdef SKY_VERY_LOW
/* integral of an exponential density between two samples a, b over a unit length (logarithmic mean) */
float sky_logmean(float a, float b)
{
	a = max(a, 1e-30);
	b = max(b, 1e-30);
	float d = a - b;
	return (abs(d) < 1e-4 * max(a, b)) ? 0.5 * (a + b) : d / log(a / b);
}

vec3 sky_logmean3(vec3 a, vec3 b)
{
	return vec3(sky_logmean(a.x, b.x), sky_logmean(a.y, b.y), sky_logmean(a.z, b.z));
}

/* Very Low, one end of a segment: Rayleigh/Mie density at distance t along the ray, each already
 * multiplied by its transmittance. The sun path uses the analytic Chapman depth (as every level).
 * The ray's own extinction is what High's 16 equal steps apply per sample (density * L / 16),
 * not the much longer Very Low segment: charging the long segment reddened the sky near the
 * horizon into a thin orange band. */
void sky_vlow_point(vec3 r0, vec3 r, float t, vec3 pSun, float rPlanet, vec3 kRlh, float kMie,
                    float shRlh, float shMie, float stepHigh, out vec3 rlh, out vec3 mie)
{
	vec3 pos = r0 + r * t;
	float rad = length(pos);
	float h = rad - rPlanet;
	float dR = exp(-h / shRlh);
	float dM = exp(-h / shMie);
	float cosSun = dot(pos, pSun) / rad;
	float jR = shRlh * chapman_depth(rPlanet / shRlh, h / shRlh, cosSun);
	float jM = shMie * chapman_depth(rPlanet / shMie, h / shMie, cosSun);
	vec3 attn = exp(-(kMie * (dM * stepHigh + jM) + kRlh * (dR * stepHigh + jR)));
	rlh = dR * attn;
	mie = dM * attn;
}
#endif

uniform float unfenvcheap; /* 1 = cheap environment lighting (viewport navigation) */
uniform float unfskyenv; /* 1 = the world is drawing the cached sky light cube, see GPU_set_sky_env() */
/* 1 while env_sky_atmospheric samples the sky to light an object: its 3 or 4 raymarches per pixel were
 * most of the cost of leaves and other overdrawn surfaces, and the light from 6 steps is the same. */
float sky_env_samples = 0.0;

vec3 sky_atmosphere(vec3 r,       // normalized ray direction
					vec3 r0,       // ray origin
					vec3 pSun,     // position of the sun
					float sunSize, // sun size
					float iSun,    // sun energy
					float env_sky, // env_sky, if true don't render the sun, only atmosphere
					float rPlanet, // radius of the planet in meters
					float rAtmos,  // radius of the atmosphere in meters
					vec3 kRlh,     // Rayleigh scattering coefficient
					float kMie,    // Mie scattering coefficient
					float shRlh,   // Rayleigh scale height
					float shMie,   // Mie scale height
					float g        // Mie preferred scattering direction
					)
{
#if defined(SKY_VERY_LOW)
	const float iSteps = 3.0;
#elif defined(SKY_LOW)
	// Sky Quality Low (Auto na Web/Android): 16 passos por pixel (e 3 chamadas por pixel de objeto) derrubavam o celular
	// a ~24 FPS; 6 passos mantem o degrade do ceu.
	const float iSteps = 6.0;
#else
	/* High: 6 steps while the viewport is navigating (unfenvcheap), else 16 */
	float iSteps = (unfenvcheap > 0.5 || sky_env_samples > 0.5) ? 6.0 : 16.0; // Primary rays.
#endif
	
	// Normalize the sun and view directions.
	pSun = normalize(pSun);
	r = normalize(r);

	// Calculate the step size of the primary ray.
	vec2 p = rsi(r0, r, rAtmos);
	if (p.x > p.y) return vec3(0,0,0);
	p.x = max(p.x, 0.0); // the camera is inside the atmosphere: start at the camera, not behind it
	vec2 pg = rsi(r0, r, rPlanet);
	float nSteps = iSteps;
	if (pg.x <= pg.y && pg.x > 0.0) {
		p.y = min(p.y, pg.x); // stop at the ground only when the ray hits it
#ifdef SKY_LOW
		// abaixo do horizonte o trecho ate o chao e curto e quase uniforme: 2 passos bastam
		nSteps = min(iSteps, 2.0);
#endif
	}
	float iStepSize = (p.y - p.x) / nSteps;
	float iTime = p.x;

	// Initialize accumulators for Rayleigh and Mie scattering.
	vec3 totalRlh = vec3(0,0,0);
	vec3 totalMie = vec3(0,0,0);

	// Calculate the Rayleigh and Mie phases.
	float mu = (env_sky <= 1.0) ? dot(r, pSun) : 0.1;
	float mumu = mu * mu;
	float gg = g * g;

	float pRlh = 3.0 / (32.0 * M_PI) * (1.0 + mumu);
	float pMie = 3.0 / (16.0 * M_PI) * ((1.0 - gg) * (mumu + 1.0)) / (pow(1.0 + gg - 2.0 * mu * g, 1.5) * (2.0 + gg));

#ifdef SKY_VERY_LOW
	/* Very Low (Chapman analytic): density x transmittance is close to exponential between two
	 * points, so each segment integrates the log-mean of its ends instead of one midpoint sample.
	 * Segments grow quadratically (dense near the camera, where the Mie haze lives). */
	{
		float stepHigh = (p.y - p.x) / 16.0;
		vec3 aR, aM, bR, bM;
		sky_vlow_point(r0, r, p.x, pSun, rPlanet, kRlh, kMie, shRlh, shMie, stepHigh, aR, aM);
		float ta = p.x;
		for (int i = 1; i <= int(iSteps); i++) {
			float f = float(i) / iSteps;
			float tb = p.x + (p.y - p.x) * f * f;
			sky_vlow_point(r0, r, tb, pSun, rPlanet, kRlh, kMie, shRlh, shMie, stepHigh, bR, bM);
			totalRlh += (tb - ta) * sky_logmean3(aR, bR);
			totalMie += (tb - ta) * sky_logmean3(aM, bM);
			aR = bR; aM = bM; ta = tb;
		}
	}
#else
	// Sample the primary ray.
	for (int i = 0; i < int(iSteps); i++) {
		if (float(i) >= nSteps) break;
		// Calculate the primary ray sample position.
		vec3 iPos = r0 + r * (iTime + iStepSize * 0.5);

		// Calculate the height of the sample.
		float iHeight = length(iPos) - rPlanet;

		// Calculate the optical depth of the Rayleigh and Mie scattering for this step.
		float odStepRlh = exp(-iHeight / shRlh) * iStepSize;
		float odStepMie = exp(-iHeight / shMie) * iStepSize;

		// Optical depth toward the sun, analytic instead of a secondary ray march.
		float cosSun = dot(iPos, pSun) / (iHeight + rPlanet);
		float jOdRlh = shRlh * chapman_depth(rPlanet / shRlh, iHeight / shRlh, cosSun);
		float jOdMie = shMie * chapman_depth(rPlanet / shMie, iHeight / shMie, cosSun);

		// Calculate attenuation.
		vec3 attn = exp(-(kMie * (odStepMie + jOdMie) + kRlh * (odStepRlh + jOdRlh)));

		// Accumulate scattering.
		totalRlh += odStepRlh * attn;
		totalMie += odStepMie * attn;
		iTime += iStepSize;
	}
#endif

	// Calculate and return the final color.
	return iSun * (pRlh * kRlh * totalRlh + pMie * kMie * totalMie);
}

/* ---- Aurora (World > Night > Aurora) ---- */

vec3 aurora_palette(float mode, float layer, float shift)
{
	vec3 green = vec3(0.1, 1.0, 0.45);
	if (mode < 0.5)
		return mix(green, vec3(0.25, 0.95, 0.75), layer);
	if (mode < 1.5)
		return mix(mix(green, vec3(0.65, 0.25, 0.95), smoothstep(0.2, 0.6, layer)),
		           vec3(0.95, 0.2, 0.35), smoothstep(0.65, 1.0, layer));
	vec3 c = 0.5 + 0.5 * cos(6.2831 * (shift + vec3(0.0, 0.33, 0.67)));
	return mix(c, green, 0.25);
}

void sky_aurora(vec3 view, vec3 sundir, float time, float mode, vec4 col, out vec4 outcol)
{
	outcol = col;
	if (unfskyenv > 0.5) return; /* cached sky light: the per pixel light has no aurora */
	vec3 v = normalize(view);
	float night = smoothstep(0.1, -0.2, sundir.z);
	if (v.z < 0.01 || night <= 0.0) return;

	float t = time * 0.1;
	vec3 acc = vec3(0.0);
	/* march through stacked layers: the bottom edge is sharp and bright, the top fades out */
	for (int i = 0; i < 28; i++) {
		float fi = float(i) / 27.0;
		float h = 1.0 + fi * 0.9;
		vec2 q = v.xy / (v.z + 0.04) * h * 0.35;
		float warp = stars_noise3(vec3(q * 0.35, t * 0.3)) * 3.0 + 0.6 * sin(q.x * 0.7 + t);
		float d = sin(q.y * 0.9 + warp);
		float ribbon = exp(-d * d * 18.0);
		float rays = 0.35 + 0.65 * stars_noise3(vec3(q.x * 9.0 + warp * 2.0, t * 2.0, 3.0));
		float a = ribbon * rays * exp(-fi * 2.2) * (1.0 - fi);
		acc += aurora_palette(mode, fi, t * 0.5 + q.x * 0.05 + fi * 0.3) * a;
	}
	outcol.rgb += acc * 0.12 * night * smoothstep(0.01, 0.25, v.z);
}

void sky_moon(vec3 view, vec3 sundir, float enabled, float size, float brightness, out vec3 moon)
{
	/* Moon opposite the sun, drawn as a lit sphere with maria and craters. */
	moon = vec3(0.0);
	vec3 moonDir = normalize(-sundir);
	float aboveHorizon = smoothstep(-0.02, 0.02, moonDir.z);
	if (enabled * aboveHorizon <= 0.0) return;
	vec3 v = normalize(view);
	float ang = sqrt(2.0 * max(size * 0.05, 0.00005)); /* angular radius */
	float align = dot(v, moonDir);
	if (align < cos(ang * 6.0)) return;

	vec3 t = normalize(cross(moonDir, abs(moonDir.z) < 0.99 ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0)));
	vec3 bt = cross(t, moonDir);
	vec2 uv = vec2(dot(v, t), dot(v, bt)) / sin(ang);
	float r2 = dot(uv, uv);
	float edge = fwidth(length(uv)) + 0.002;
	float disk = smoothstep(1.0 + edge, 1.0 - edge, sqrt(r2));
	vec3 col = vec3(0.0);
	if (r2 < 1.1) {
		vec3 n = vec3(uv, sqrt(max(1.0 - r2, 0.0)));
		/* maria: big dark basins */
		float maria = smoothstep(0.48, 0.62, stars_fbm(n * 2.2 + vec3(4.1, 1.7, 0.3)));
		/* craters and highlands roughness */
		float fine = stars_fbm(n * 14.0 + 7.0);
		float crat = smoothstep(0.62, 0.75, stars_fbm(n * 26.0 + 2.0));
		float albedo = mix(0.95, 0.52, maria) * (0.82 + 0.3 * fine) + 0.15 * crat * (1.0 - maria);
		float limb = 0.55 + 0.45 * pow(n.z, 0.35);
		col = vec3(0.96, 0.94, 0.89) * albedo * limb * disk;
	}
	float d = acos(clamp(align, -1.0, 1.0)) / ang;
	float glow = exp(-max(d - 1.0, 0.0) * 2.5) * (1.0 - disk) * 0.06;
	moon = (col + vec3(0.6, 0.68, 0.85) * glow) * brightness * enabled * aboveHorizon;
}

/* Optional surface cache. Geometry, edge anti-aliasing, halo and World controls remain live. */
void sky_moon_precomputed(vec4 sky, vec3 view, vec3 sundir, float enabled, float size,
                          float brightness, float rough, float ground, sampler2D surface, out vec4 outcol)
{
	if (unfskyenv > 0.5) { outcol = sky; return; }
	outcol = sky;
	/* Match the view transform of the selected procedural sky.
	 * Negative ground marks the atmospheric path. */
	if (ground < 0.0) view.z /= pow(rough + 1.0, 3.0);
	else if (view.z < 0.0 && ground == 0.0) view.z *= -1.0;
	vec3 moonDir = normalize(-sundir);
	float aboveHorizon = smoothstep(-0.02, 0.02, moonDir.z);
	if (enabled * aboveHorizon <= 0.0) return;
	vec3 v = normalize(view);
	float ang = sqrt(2.0 * max(size * 0.05, 0.00005));
	float align = dot(v, moonDir);
	if (align < cos(ang * 6.0)) return;
	vec3 t = normalize(cross(moonDir, abs(moonDir.z) < 0.99 ? vec3(0, 0, 1) : vec3(1, 0, 0)));
	vec3 bt = cross(t, moonDir);
	vec2 uv = vec2(dot(v, t), dot(v, bt)) / sin(ang);
	float r2 = dot(uv, uv);
	float edge = fwidth(length(uv)) + 0.002;
	float disk = smoothstep(1.0 + edge, 1.0 - edge, sqrt(r2));
	vec3 col = vec3(0.0);
	if (r2 < 1.1) {
		float nz = sqrt(max(1.0 - r2, 0.0));
		float albedo = texture2D(surface, clamp(uv * 0.5 + 0.5, 0.0, 1.0)).r;
		float limb = 0.55 + 0.45 * pow(nz, 0.35);
		col = vec3(0.96, 0.94, 0.89) * albedo * limb * disk;
	}
	float d = acos(clamp(align, -1.0, 1.0)) / ang;
	float glow = exp(-max(d - 1.0, 0.0) * 2.5) * (1.0 - disk) * 0.06;
	outcol.rgb += (col + vec3(0.6, 0.68, 0.85) * glow) * brightness * enabled * aboveHorizon;
}

void do_sky_simple(vec3 view, vec3 sundir, vec3 suncol, float energy, float sunsize,
				  float turbid, float ground, float moonEnabled, float moonSize, float moonBrightness, float rough,
				  vec4 hor, vec4 zen, vec4 nad, float env_sky, out vec4 outcol)
{
	if (view.z < 0.0 && ground == 0.0) view.z *= -1.0; // mirrored
	view = view.xyz / (rough * 0.5 + 1.0);
	float tur = turbid + rough * 2.0;
	turbid = min(turbid + rough * 0.5, 1.0);

	float daynight = unmix(-0.05, 0.15, dot(vec3(0.0, 0.0, 1.0), sundir));
	float nadirfac = max(unmix(-0.5 * (1.0 - ground), 0.1 * turbid * ground, view.z), 1.0 - ground);
	float bright = max(suncol.r, max(suncol.g, suncol.b));
	
	float horfac = (1.0 - abs(sundir.z));
	float sunview = clamp(dot(view, sundir) * 0.5 + 0.5, 0.0, 1.0);
	vec3 horpoint = smoothstep(turbid + horfac, turbid - 1.0, view.z / turbid) *
		                       sunview * nadirfac * turbid * horfac * suncol;
	
	if (sunsize > 0.0) { // Sun point
		vec3 view2 = (view * (rough * 0.5 + 1.0));
		float radius = exp2(mix(20.0, 10.0, turbid));
		float vdoth = max(dot(view2, normalize(view2 - sundir)) - (sunsize * 0.2 - turbid * 0.1) + 0.04, 0.0);
		float ggx = 1.0 + (vdoth * (vdoth * (radius - 1.0)));
		radius = radius * (0.25 - (turbid) * 0.1) / (ggx * ggx + (sunsize * 0.2 - turbid * 0.1) + turbid * 1024.0);

		horpoint += min(radius, 1.0) * M_PI * suncol * nadirfac;
	}

	float grtur = mix(tur * (1.1 - ground), tur, smoothstep(-tur, tur, view.z));
	float blend = pow(abs(view.z), 0.1 + grtur * 2.0);
	ground = ground * smoothstep(tur + 0.001 - rough, ground - 1.0 - tur + rough, view.z);
	nad = mix(hor, nad, mix(1.0, blend, 1.0 - max(pow5(turbid-rough), rough)));
	hor = mix(mix(hor, zen, blend), nad, ground);

	mix_screen(1.0 - turbid, hor, horpoint.rgbr * (1.0 + bright), outcol);
	outcol.rgb *= min(energy * 0.1 * daynight, 1.0);
	vec3 moon;
	sky_moon(view, sundir, moonEnabled, moonSize, moonBrightness, moon);
	outcol.rgb += moon;

	/* Stars only when env_sky <= 0.001 (skipped, not just multiplied by 0). */
	if (env_sky > 0.001) return;
	if (env_sky < -0.5)
		outcol.rgb += world_stars_real(view, sundir, 0.0, env_sky < -1.5) * (1.0 - rough);
	else
		outcol += world_stars(view, sundir, 0.0) * (1.0 - rough);
}

/* World > Atmospheric values arrive as live uniforms (dragging them must not recompile every
 * material), packed here into the two vec4 that do_sky_atmospheric reads. */
void world_atmosphere_pack(vec3 rcol, float rdensity, float tonemap, float intensity, float mdensity,
                           float mie_g, float altitude, out vec4 rlh, out vec4 atmo)
{
	rlh = vec4(rcol * (rdensity * 22.4e-6), tonemap);
	atmo = vec4(intensity, mdensity * 21e-6, mie_g, altitude);
}

/* rlh: Rayleigh coefficients (rgb) and w = 1 for the sky's own tonemap (0 when Filmic follows);
 * atmo: intensity, Mie coefficient, Mie direction g, viewer altitude in meters. */
/* The material environment (env_sky 1 or 2, never stars) calls this one: with the value in a uniform the
 * compiler would keep the star catalog in every material (8.5 s instead of 1.5 s to compile on AMD). */
void sky_atmospheric_nostars(vec3 view, vec4 rlh, vec4 atmo, vec3 sundir, vec3 suncolor, float energy,
								float sunsize, float moonEnabled, float moonSize, float moonBrightness, float env_sky, float rough, out vec4 outcol)
{
	view.z /= pow(rough + 1.0, 3.0);

	float sun = (sunsize / 3000.0) / max(dot(sundir, -view) + 1.0, 1e-6);
	float Ssize = clamp((sunsize * 100.0), 0.0, 1.0); // same sunSize but the normal value is 0.01, not 1.0.

	outcol.rgb = sky_atmosphere(normalize(view.xzy), vec3(0.0, 6371e3 + atmo.w, 0.0), sundir.xzy, Ssize, atmo.x, env_sky,
					6371e3, 6471e3, rlh.rgb, atmo.y, 8e3, 1.2e3, atmo.z) * suncolor;

	outcol.rgb = mix(outcol.rgb, 1.0 - exp(-outcol.rgb), rlh.w);
	outcol.a = 1.0;
					
	// Sun, if (env_sky <= 1.0 && sunsize > 0.0)
	float sunFactor = step(1e-6, sunsize) * step(env_sky, 1.0);
	float sunEnergy = max(0.0, dot(sundir, vec3(0.0, 0.0, 1.0)));
	float sunVisibility = smoothstep(-0.02, 0.0, view.z);
//	outcol.rgb += sun * suncolor * energy * sunVisibility * sunFactor;

	outcol.rgb += clamp(sun, 0.0, 1.0) * suncolor * energy * sunVisibility * sunFactor * sunEnergy;
	vec3 moon;
	sky_moon(view, sundir, moonEnabled, moonSize, moonBrightness, moon);
	outcol.rgb += moon;
}

void do_sky_atmospheric(vec3 view, vec4 rlh, vec4 atmo, vec3 sundir, vec3 suncolor, float energy,
								float sunsize, float moonEnabled, float moonSize, float moonBrightness, float env_sky, float rough, out vec4 outcol)
{
	if (unfskyenv > 0.5) {
		/* light, not the visible sky: same as env_atmo_sample() (no sun disc or sun glow, no moon or stars) */
		env_sky = 2.0;
		moonEnabled = 0.0;
		sky_env_samples = 1.0; /* same ray march steps as the per pixel light */
	}
	sky_atmospheric_nostars(view, rlh, atmo, sundir, suncolor, energy, sunsize, moonEnabled, moonSize,
	                        moonBrightness, env_sky, rough, outcol);
	/* Stars only when env_sky <= 0.001 (skipped, not just multiplied by 0). */
	if (env_sky > 0.001) return;
	view.z /= pow(rough + 1.0, 3.0);
	float Ssize = clamp((sunsize * 100.0), 0.0, 1.0);
	if (env_sky < -0.5)
		outcol.rgb += world_stars_real(view, sundir, 1.0 - Ssize, env_sky < -1.5) * (1.0 - rough);
	else
		outcol.rgb += vec3(world_stars(view, sundir, 1.0 - Ssize) * (1.0 - rough));
}

void world_blend_paper_real(vec3 vec, out float blend)
{
	blend = abs(vec.y);
}

void world_blend_paper(vec3 vec, out float blend)
{
	blend = (vec.y + 1.0) * 0.5;
}

void world_blend_real(vec3 vec, float turbid, float ground, out float blend)
{
	float up = normalize(vec).z;
	blend = pow(abs(up), mix(1.0 - ground, 1.0, smoothstep(-turbid, turbid, up)));
}

void world_blend(vec3 vec, out float blend)
{
	blend = (normalize(vec).z + 1.0) * 0.5;
}

void shade_view(vec3 co, out vec3 view)
{
	/* handle perspective/orthographic */
	view = (gl_ProjectionMatrix[3][3] == 0.0) ? normalize(co) : vec3(0.0, 0.0, -1.0);
}

void shade_tangent_v(vec3 lv, vec4 tang, out vec3 vn)
{
	vec3 c = cross(lv, tang.xyz);
	vec3 vnor = cross(c, tang.xyz);

	vn = -normalize(vnor);
}

void shade_anisotropic(vec3 n, vec3 v, vec4 t, float theta, out vec3 outvec) {

	vec3 p = t.xyz;
	theta *= 1.25 * M_PI;

	outvec = (p * cos(theta) + cross(n, p) * sin(theta) + n * dot(p, n) * (1.0 - cos(theta)));

	vec3 c = cross(v, outvec);
	vec3 vnor = cross(c, outvec);

	outvec = -normalize(vnor);
}

void shade_inp(vec3 vn, vec3 lv, out float inp)
{
	inp = dot(vn, lv);
}

void shade_back_inp(vec3 vn, vec3 lv, float inp, float tra, out float outinp)
{
	outinp = max(inp, 0.0) + max(dot(-vn, lv), 0.0) * tra;
}

/* Specular anti-aliasing (Kaplanyan 2016 / Tokuyoshi, as in HDRP): widen the GGX lobe by the
 * screen-space variance of the normal so a dense normal map or a curved mirror-like surface does
 * not sparkle/shimmer when the highlight is smaller than a pixel. Takes and returns perceptual
 * roughness (alpha = r^2). Call it in uniform control flow (uses derivatives). */
float specular_aa_roughness(vec3 N, float rough)
{
	vec3 dndx = dFdx(N), dndy = dFdy(N);
	float variance = 0.25 * (dot(dndx, dndx) + dot(dndy, dndy));
	float kernel = min(2.0 * variance, 0.18);
	float a = rough * rough;
	return sqrt(sqrt(clamp(a * a + kernel, 0.0, 1.0)));
}

void shade_ggx_spec(float inp, vec3 n, vec3 l, vec3 v, float rough, float spec, out float is)
{
    float bsdf = max(dot(n, normalize(v + l)), 0.0);
    rough = max(rough * rough, 0.0001);
    bsdf = bsdf * bsdf * (rough-1.0) + 1.0;

    is = (rough / (bsdf * bsdf * M_PI)) * spec * inp;
}

void lamp_area(vec3 lampright, vec3 lampup, vec3 lampvec, vec3 lamppos, vec2 size, vec3 co,
	out vec2 diagonal, out vec3 nearest, out float dist)
{
	// Project position to area light plane.
	vec3 projection = projection_to_plane(co, lamppos, lampvec);
	// Get the direction to the center.
	vec3 dir = projection - lamppos;

	// Move in plane space.
	diagonal = vec2(dot(dir, lampright), dot(dir, lampup));
	// Clamp the direction to the area square.
	vec2 halfSize = size / 2.0;
	vec2 nearest2D = clamp(diagonal, -halfSize, halfSize);

	// Back in world space.
	nearest = lamppos + (lampright * nearest2D.x + lampup * nearest2D.y);
	dist = distance(co, nearest);
}

void shade_inp_area(vec3 co, vec3 vn, vec3 lampvec, vec3 nearest, float dist, float visifac, float d, float k, out float inp)
{
	inp = 0.0;
	float strength = d * d / 4.0;

	if (visifac > 0.0) {
		vec3 L = normalize(nearest - co);
		float nDotL = clamp(dot(-lampvec, L) * (dot(-vn, L) * 0.5 + 0.5), 0.0, 1.0);
		float attenuation = 1.0 / (1.0 + dist);
		float intens = nDotL * attenuation;

		inp = pow(intens * strength, k);
	}
}

void lamp_area_spec(vec3 lampright, vec3 lampup, vec3 lampvec, vec3 lamppos, vec3 co, vec3 vn,
	out vec2 specdir, out float angle, out float dist)
{
	vec3 R = reflect(-co, -vn);
	vec3 E = co + R * (dot(lampvec, lamppos - co) / dot(lampvec, R));

	angle = clamp(dot(R, lampvec), 0.0, 1.0);

	vec3 dirSpec = E - lamppos;
	specdir = vec2(dot(dirSpec, lampright),dot(dirSpec, lampup));
	vec3 specPlane = lamppos + (lampright * specdir.x + lampup * specdir.y);

	dist = distance(co, specPlane);
}

void shade_area_spec(vec2 dirspec, float anglespec, float distspec, vec2 size, float rough, out float specfac)
{
	rough = max(rough, RANGE_SPEC_MIN_ROUGHNESS);
	float hard = 1.0 / max(rough * rough, 0.001);
	hard = hard * hard * 0.25;

	vec2 halfSize = size / 2.0;

	vec2 nearestSpec2D = clamp(dirspec, -halfSize, halfSize);

	specfac = 0.0;
	if (anglespec > 0.0) {
		specfac = length(nearestSpec2D - dirspec) * (hard / (distspec / 4.0));
		specfac = (1.001-rough) * (1.0 - clamp(specfac, 0.0, 1.0));
	}
}

void area_diff_texture(sampler2D tex, float lodbias, vec2 diagonal, float dist, vec2 size, out vec4 result)
{
	vec2 co = diagonal / (dist + 1.0) / size + vec2(0.5);
	// Negate Y axis diagonal because the lamp direction is negative.
	co.y = 1.0 - co.y;

	float lod = (pow(dist, 0.1) * 8.0) + lodbias;

	result = texture2DLod(tex, co, lod);
}

void area_spec_texture(float energy, vec2 specdir, float specdist, sampler2D tex, float lodbias, vec2 size, float rough, out vec4 result)
{
	rough = max(rough, RANGE_SPEC_MIN_ROUGHNESS);
	float hard = 1.0 / max(rough * rough, 0.001);
	hard *= hard * 0.25;

	float d = ((1.0 / hard) / 2.0) * (specdist / 4.0);

	vec2 co = (-specdir / (d + 1.0)) / size + 0.5;
	co.x = 1.0 - co.x;

	float lod = (2.0 / hard * max(specdist, 0.0)) + lodbias;
	result = texture2DLod(tex, co, lod) * energy;
}

void shade_diffuse_oren_nayar(float nl, vec3 n, vec3 l, vec3 v, float rough, out float is)
{
	float nv = max(dot(n, v), 0.0);

	float a = acos(nv);
	float b = acos(nl);
	float t; if (b > a) { t = a; a = b; b = t; }

	rough *= rough * M_PI;
	float A = 1.0 - 0.5 * (rough / (rough + 0.33));
	float B = 0.45 * (rough / (rough + 0.09));

	t = max(dot(normalize(l - nl * n), normalize(v - nv * n)), 0.0);

	is = nl * (A + (B * t * sin(a) * tan(max(b * 0.95, 0.001)))) * M_1_PI;
}

void shade_translucent(float nl, vec3 n, vec3 l, vec3 v,
					float rough, float turbid, float tra, float opacity, float ior, out float is)
{
	float r = max(rough * turbid + turbid * M_1_PI, 0.0001);
	r *= r;
	float btdf = max(dot(v, refract(-l, -n, ior)), 0.0);
	float back = max(dot(-n, l), 0.001);
	btdf = btdf * btdf * (r-1.0) + 1.0;
	is = (r / (btdf * btdf * M_PI)) * (back * (1.0 - opacity)) + max(nl, 0.0) + back * tra;
}

void lamp_visible(int lay, int oblay, vec3 col, float energy, out vec3 outcol, out float outenergy)
{
	int mask = min((lay & oblay), 1);
	outcol = col * float(mask);
	outenergy = energy * float(mask);
}

void shade_diffuse_toon(vec3 n, vec3 l, vec3 v, float size, float tsmooth, out float is)
{
	float rslt = dot(n, l);
	float ang = acos(rslt);

	if (ang < size) is = 1.0;
	else if (ang > (size + tsmooth) || tsmooth == 0.0) is = 0.0;
	else is = 1.0 - ((ang - size) / tsmooth);
}

void shade_diffuse_minnaert(float nl, vec3 n, vec3 v, float dark, float rough, float size, float blend, out float is)
{
	blend = (5.0 - blend * 0.5) * 0.4; // remap to [2.0 - 1.0]
	size  = (5.0 - size) * 0.2;		   // remap to [1.0 - 0.0]

	float nv = abs(dot(n, v) * blend + (1.0 - blend));
	float sigma = (dark - 1.0) * 2.0 * rough;

	nl = nl * size + (1.0 - size);

	is = mix(
		nl * pow(max(nv * nl, 0.1), sigma) * (dark + 0.01),
		nl * pow(1.0001 - nv,       sigma),
		float(dark > 1.0)
	);

	is = clamp(is, 0.0, 1.0);
}

void shade_diffuse_BSDF_Custom_Lambert(float nl, float size, float smoo, out float is, out float inp)
{
	size *= 0.2; // remap to [0.0 - 1.0]

	is = max((nl + size) / (1.0 + size), 0.0);
	is *= mix(pow5(is), 1.0, smoo * 0.2) * M_1_PI;
	inp = is;
}

void shade_diffuse_BSDF_Burley(float inp, vec3 n, vec3 l, vec3 v, float rough, out float is)
{
	float nl = clamp(inp, 0.001, 1.0);
	float nv = clamp(abs(dot(n, v)), 0.001, 1.0);
	float lh = clamp(dot(l, normalize(l + v)), 0.0, 1.0);

	float fd90 = 0.5 + 2.0 * lh * lh * rough;
	float l_scatter = 1.0 + (fd90 - 1.0) * pow5(1.0 - nl);
	float v_scatter = 1.0 + (fd90 - 1.0) * pow5(1.0 - nv);

	is = l_scatter * v_scatter * M_1_PI * nl;
}

void shade_fresnel_fac(vec3 view, vec3 vn, float ratio, float tin, out float facing)
{
	ratio *= 2.0; // Double the ratio
	float fac = ratio < 1.0 ? ratio : 1.0 - ratio + 1.0; // Reflected ratio
	float absi = abs(dot(view, vn));
	float invdot = ratio <= 1.0 ? 1.0 - absi : absi;

	facing = pow(invdot * tin, mix(0.5 / (1.0 - fac), 2.0 * fac, step(fac, 0.5)));
}

void shade_diffuse_fresnel(vec3 vn, vec3 lv, float size, float smoo, out float is, out float inp)
{
	// old fresnel diffuse
	//is = clamp(smoo + (1.0 - smoo) * pow(1.0 + abs(dot(lv, vn)), size), 0.0, 1.0);

	smoo = clamp(1.0 - smoo * 0.2, 0.0, 1.0); // remap from [0.0 - 5.0] to [1.0 - 0.0]

	is = M_1_PI * pow(
		min(1.0 + size * 0.2 - abs(dot(lv, vn)), 1.0),
		mix(0.5 / (1.001 - smoo), 2.0 * smoo, float(smoo < 0.5))
	);

	inp = max(dot(vn, lv), is);
}

void shade_cubic(float is, out float outis)
{
	if (is > 0.0 && is < 1.0)
		outis = smoothstep(0.0, 1.0, is);
	else
		outis = is;
}

void shade_visifac(float i, float visifac, float refl, out float outi)
{
	/*if (i > 0.0)*/
	outi = max(i * visifac * refl, 0.0);
	/*else
	    outi = i;*/
}

void shade_tangent_v_spec(vec4 tang, out vec3 vn)
{
	vn = tang.xyz;
}

void shade_add_to_diffuse(float i, vec3 lampcol, vec3 col, out vec3 outcol)
{
	if (i > 0.0)
		outcol = i * lampcol * col;
	else
		outcol = vec3(0.0, 0.0, 0.0);
}

void shade_hemi_spec(vec3 upcol, vec3 downcol, vec3 vn, vec3 lv, vec3 vp,
					 float rough, float visifac, float energy, out vec4 outcol, out float t)
{
	rough = max(rough, RANGE_SPEC_MIN_ROUGHNESS);
	float hard = 1.0 / max(rough * rough, 0.001);
	hard *= hard;

	float up = dot(vp, reflect(-lv, vn));
	float ang = abs(up);

	t = visifac * min(pow(ang * 0.5 + 0.5, max(hard, 1.0)) * hard, M_PI * 2.0);

	up = (1.0 - pow(1.0 - ang, hard)) * sign(up); /* ang / up is 0/0 when up == 0 */
	outcol = vec4(energy * mix(downcol, upcol, up * 0.5 + 0.5), 1.0);
}

float InScatter(vec3 start, vec3 dir, vec3 lightPos, float d)
{
	// calculate quadratic coefficients a,b,c
	vec3 q = start - lightPos;
	float b = dot(dir, q);
	float c = dot(q, q);

	// evaluate integral
	float s = 1.0 / sqrt(c - b*b);

	float l = s * (atan( (d + b) * s) - atan( b*s ));

	return l;	
}
 
vec3 linePlaneIntersect(in vec3 lp, in vec3 lv, in vec3 pc, in vec3 pn)
{
   return lp + lv * (dot(pn, pc - lp) / dot(pn, lv));
}

void shade_phong_spec(float nl, vec3 n, vec3 l, vec3 v, float rough, out float specfac)
{
	float fade = smoothstep(0.0, RANGE_SPEC_FADE_ROUGHNESS, rough);
	rough = max(rough, RANGE_SPEC_MIN_ROUGHNESS);
	float hard = 1.0 / max(rough * rough, 0.001);
	hard *= hard;

	float i = max(dot(v, reflect(-l, n)), 0.0);

	specfac = pow(i, max(hard, 1.0)) * hard * nl * M_1_PI;
	specfac *= fade;
}

void shade_cooktorr_spec(vec3 n, vec3 l, vec3 v, float rough, out float specfac)
{
	float fade = smoothstep(0.0, RANGE_SPEC_FADE_ROUGHNESS, rough);
	/* rough == 0 (comum) dava 1/0 = inf e depois 0 * inf = NaN; o desktop absorve o NaN no max(),
	 * mas ANGLE/WebGL propaga e o pixel fica preto. Mesmo piso de shade_phong_spec. */
	rough = max(rough, RANGE_SPEC_MIN_ROUGHNESS);
	float hard = 1.0 / max(rough * rough, 0.001);
	hard = hard * hard;

	vec3 h = normalize(v + l);
	float nh = max(dot(n, h), 0.0);
	float nv = max(dot(n, v), 0.0);
	float nl = max(dot(n, l), 0.0);

	float i = pow(nh, max(hard, 1.0)) / (0.1 + nv);

	specfac = i * hard * nl * M_1_PI;
	specfac *= fade;
}

void shade_blinn_spec(vec3 n, vec3 l, vec3 v, float spec, float rough, out float specfac)
{
	float fade = smoothstep(0.0, RANGE_SPEC_FADE_ROUGHNESS, rough);
	rough = max(rough, RANGE_SPEC_MIN_ROUGHNESS);
	float hard = (1.008-rough) * 512.0;
	float refrac = mix(4.0, 10.0, spec);
	hard = (hard < 100.0)? sqrt(1.0 / hard): 10.0 / hard;
	
	vec3 h = normalize(v + l);
	float nh = max(dot(n, h), 0.0);
	float nv = max(dot(n, v), 0.01);
	float nl = max(dot(n, l), 0.01);
	float vh = max(dot(v, h), 0.01);

	float ang = acos(nh);
	float D = exp_blender((-(ang * ang) / (2.0 * hard * hard)));

	float p = sqrt(((refrac * refrac) + (vh * vh) - 1.0));
	float F = (((p * p - 2.0 * p * vh + vh * vh) / (p * p + 2.0 * p * vh + vh * vh)) * 2.0);

	float G = min(min(1.0, (2.0 * nh * nv) / vh), (2.0 * nh * nl) / vh) *
			  mix(M_PI * 12.25, 1.0, rough);

	specfac = max(F * G * D, 0.0) * nl;
	specfac *= fade;
}

void shade_wardiso_spec(vec3 n, vec3 l, vec3 v, float rough, float fiber, out float specfac)
{
	vec3 h = normalize(l + v);
	float nh = max(dot(n, h), 0.001);
	float nv = max(dot(n, v), 0.001);
	float nl = max(dot(n, l), 0.001);
	vec2 alpha = rough * vec2((1.0 - fiber), fiber);

	vec3 T = normalize(cross(n, normalize(-v)));
	vec3 B = normalize(cross(n, T));
	float xh = dot(T, h) / alpha.x;
	float yh = dot(B, h) / alpha.y;

	float coeff = sqrt(nl / nv) / (4.0 * M_PI * alpha.x * alpha.y); 
	float theta = (xh * xh + yh * yh) / (1.0 + nh);
	specfac = coeff * exp_blender(-2.0 * theta) * M_PI;
}

void shade_toon_spec(vec3 n, vec3 l, vec3 v, float size, float tsmooth, out float specfac)
{
	vec3 h = normalize(l + v);
	float rslt = dot(h, n);
	float ang = acos(rslt);

	if (ang < size) rslt = 1.0;
	else if (ang >= (size + tsmooth) || tsmooth == 0.0) rslt = 0.0;
	else rslt = 1.0 - ((ang - size) / tsmooth);

	specfac = rslt;
}

void shade_BSDF_ggx_spec(vec3 n, vec3 l, vec3 v, float rough, float metal, out float specfac)
{
	// LdotH Optimized GGX -- http://filmicworlds.com/blog/optimizing-ggx-shaders-with-dotlh/
	vec3 h = normalize(l + v);
	float nl = clamp(dot(n, l), 0.001, 1.0);
	float lh = clamp(dot(l, h), 0.0, 1.0);
	float nh = clamp(dot(n, h), 0.0, 1.0);

	rough = specular_aa_roughness(n, rough);
	float alpha = rough * rough;
	float alphaSqr = alpha * alpha;
	float denom = nh * nh * (alphaSqr - 1.0) + 1.0;
	float D = alphaSqr / (M_PI * denom * denom);

	float F0 = 0.16;
	float F = metal + (1.0 - metal) * (pow(1.0 - lh, 5.0) * (1.0 - F0) + F0);
	
	float k = 0.5 * alpha;
	float G1V = 1.0 / (lh * (1.0 - k) + k);

	specfac = nl * D * F * G1V * G1V;
}

void shade_spec_t(float shadfac, float visifac, float specfac, out float t)
{
	t = shadfac * visifac * specfac;
}

void shade_energy_conservation(float diff, float spec, out float diff_out)
{
	diff_out = diff * (1.0 - min(spec, 1.0));
}

void shade_energy_combine(vec4 diff, vec4 spec, out vec4 diff_out)
{
	diff_out = diff * max(1.0 - spec, 0.0);
}

void shade_add_spec(float t, vec3 lampcol, vec3 speccol, vec3 diffcol, float f0, float metal, out vec3 outcol)
{
	outcol = lampcol * (t * metal * diffcol + t * f0 * speccol);
}

/* Retroreflective lobe: Phong around the lamp-to-eye angle, 1 at the peak whatever the width, 0.5 at
 * "angle" degrees. */
float retro_lobe(vec3 l, vec3 v, float angle)
{
	float m = log(0.5) / log(cos(radians(clamp(angle, 1.0, 80.0))));
	return pow(max(dot(l, v), 0.0), m);
}

/* Classic lamps (every vector negated, the angles are the same). */
void shade_retro_lobe(vec3 n, vec3 l, vec3 v, float angle, out float specfac)
{
	specfac = retro_lobe(l, v, angle) * max(dot(n, l), 0.0);
}

/* The returned light takes the surface color, so a printed sign stays readable. Up to strength 1 it takes
 * the place of the normal specular gradually; above that only the returned light grows. */
void shade_retro_mix(vec3 spec, float t, vec3 lampcol, vec3 speccol, vec3 diffcol, float strength, out vec3 outcol)
{
	outcol = spec * (1.0 - clamp(strength, 0.0, 1.0)) + lampcol * speccol * diffcol * (t * max(strength, 0.0));
}

/* shade_energy_combine, fading out as the strength goes up to 1. */
void shade_retro_conserve(vec4 diff, vec4 spec, float strength, out vec4 diff_out)
{
	diff_out = diff * max(1.0 - spec * (1.0 - clamp(strength, 0.0, 1.0)), 0.0);
}

void shade_add_mirror(vec3 mir, vec4 refcol, vec3 skyref, out vec3 result)
{
	refcol.rgb = mix(refcol.rgb - vec3(0.5), refcol.rgb, refcol.a);
	result = mir * refcol.rgb + (vec3(1.0) - mir * refcol.aaa) * skyref;
}

void alpha_spec_correction(vec3 spec, float spectra, float alpha, out float outalpha)
{
	if (spectra > 0.0) {
		float t = clamp(max(max(spec.r, spec.g), spec.b) * spectra, 0.0, 1.0);
		outalpha = (1.0 - t) * alpha + t;
	}
	else {
		outalpha = alpha;
	}
}

void shade_add(vec4 col1, vec4 col2, out vec4 outcol)
{
	outcol = col1 + col2;
}

void shade_madd(vec4 col, vec4 col1, vec4 col2, out vec4 outcol)
{
	outcol = col + col1 * col2;
}

void shade_add_clamped(vec4 col1, vec4 col2, out vec4 outcol)
{
	outcol = col1 + max(col2, vec4(0.0, 0.0, 0.0, 0.0));
}

void shade_madd_clamped(vec4 col, vec4 col1, vec4 col2, out vec4 outcol)
{
	outcol = col + max(col1 * col2, vec4(0.0, 0.0, 0.0, 0.0));
}

float fresnel_dielectric(vec3 Incoming, vec3 Normal, float eta); /* foward declaration from new shader utilities */

void fresnel_refl(vec3 vp, vec3 vn, float spec, float ior, float roughness, out float outf0)
{
	float ks = (ior - 1.0) / (ior + 1.0);
	float eta = 1.0 - (spec * 0.14 + ((ks * ks) / 0.76));
	float f0 = fresnel_dielectric(vp, vn, 1.0 / max(eta, 0.00001));
	outf0 = mix(f0, 0.16 * spec, roughness) * spec;
}

void shade_world_vectors(vec3 vp, vec3 vn, mat4 ivm, float ior, out vec3 wv, out vec3 wn, out vec3 wr)
{
	vec3 wp = (ivm * vec4(vp, 0.0)).xyz;
	
	wn = normalize(ivm * vec4(vn, 0.0)).xyz;
	wr = reflect(wp, wn);
	wv = refract(wp, -wn, 1.0/ior).xyz;
}

/* Reflection probe cube and info (see env_probe_mirror below); declared here because the sky functions
 * skip their samples when a probe will replace them. */
uniform samplerCube unfprobecube;
uniform vec4 unfprobeinfo;

void env_sky(vec4 hor, vec4 zen, vec4 nad, float ground, float rough, float turbid,
					vec3 sundir, vec3 suncol, float energy, float size, 
					vec3 wv, vec3 wn, vec3 wr, float probe_ok, out vec4 mirror, out vec4 diffibl, out vec4 transmit)
{
	if (probe_ok > 0.5 && unfprobeinfo.x > 0.5) {
		/* env_probe_mirror replaces mirror and diffibl with the probe cube: only refraction still needs the sky */
		mirror = vec4(0.0);
		diffibl = vec4(0.0);
		do_sky_simple(wv, sundir, suncol, energy, size, turbid, ground, 0.0, 0.01, 0.25, rough, hor, zen, nad, 1.0, transmit);
		return;
	}
	wn *= -0.31831;
	if (unfenvcheap > 0.5) {
		do_sky_simple(wn, sundir, suncol, energy, size, turbid, ground, 0.0, 0.01, 0.25, 1.831, hor, zen, nad, 1.0, diffibl);
		mirror = diffibl;
		transmit = diffibl;
		return;
	}
	do_sky_simple(wr, sundir, suncol, energy, size, turbid, ground, 0.0, 0.01, 0.25, rough, hor, zen, nad, 1.0, mirror);
	do_sky_simple(wn, sundir, suncol, energy, size, turbid, ground, 0.0, 0.01, 0.25, 1.831, hor, zen, nad, 1.0, diffibl);
	do_sky_simple(wv, sundir, suncol, energy, size, turbid, ground, 0.0, 0.01, 0.25, rough, hor, zen, nad, 1.0, transmit);
}

/* Atmospheric sky as seen by objects. The visible sky stays as it is: below the horizon its ray stops
 * at the planet and returns almost no light, which drew a hard line and a dark underside on matte
 * surfaces. soft = 1 samples no lower than the horizon and fades by a ground bounce factor towards
 * the nadir; soft = 0 (mirror like reflections) keeps the sharp horizon. */
#define SKY_ENV_GROUND 0.45

void env_atmo_sample(vec3 dir, float rough, float soft, vec3 sundir, vec4 rlh, vec4 atmo, float energy,
                     float sunsize, vec3 suncol, float env_sky, out vec4 col)
{
	vec3 d = normalize(dir);
	vec4 sharp = vec4(0.0);
	vec4 filled = vec4(0.0);
	if (d.z >= 0.0) {
		soft = 0.0; /* above the horizon both samples are the same: one raymarch */
	}
	if (soft < 1.0) {
		sky_atmospheric_nostars(d, rlh, atmo, sundir, suncol, energy, sunsize, 0.0, 0.01, 0.25, env_sky, rough, sharp);
	}
	if (soft > 0.0) {
		/* fixed azimuth when looking straight down (a zero vector would give NaN); no sun disc,
		 * it would draw a bright band under the horizon at sunset */
		vec3 up = (length(d.xy) > 1e-4) ? vec3(d.xy, 0.0) : vec3(1.0, 0.0, 0.0);
		sky_atmospheric_nostars(up, rlh, atmo, sundir, suncol, energy, 0.0, 0.0, 0.01, 0.25, env_sky, rough, filled);
		filled.rgb *= mix(1.0, SKY_ENV_GROUND, smoothstep(0.0, 1.0, -d.z));
	}
	col = mix(sharp, filled, soft);
}

void env_sky_atmospheric(vec3 wv, vec3 wn, vec3 wr, vec3 sundir, float rough,
						vec4 rlh, vec4 atmo, float energy, float sunsize, vec3 suncol, float env_sky, float probe_ok,
						float need_transmit, out vec4 mirror, out vec4 diffibl, out vec4 transmit)
{
	/* Lighting samples, not the visible sky: fewer steps (sky_atmosphere), the light they give is smooth. */
	sky_env_samples = 1.0;
	if (probe_ok > 0.5 && unfprobeinfo.x > 0.5) {
		/* a probe cube replaces mirror and diffibl (env_probe_mirror): only refraction still needs the sky */
		mirror = vec4(0.0);
		diffibl = vec4(0.0);
		transmit = vec4(0.0);
		if (need_transmit > 0.5) {
			sky_atmospheric_nostars(wv, rlh, atmo, sundir, suncol, energy, sunsize, 0.0, 0.01, 0.25, env_sky, rough, transmit);
		}
		sky_env_samples = 0.0;
		return;
	}
	if (unfenvcheap > 0.5) {
		env_atmo_sample(-wn, 1.831, 1.0, sundir, rlh, atmo, energy, sunsize, suncol, env_sky, diffibl);
		mirror = diffibl;
		transmit = diffibl;
		sky_env_samples = 0.0;
		return;
	}
	float soft = smoothstep(0.05, 0.4, rough);
#ifdef SKY_VERY_LOW
	// Very Low: um raymarch por pixel de objeto. Antes o ambiente copiava o reflexo (direcao wr, sem o
	// achatamento do rough 1.831), entao a sombra pegava o chao/horizonte do reflexo e ficava esverdeada.
	// Agora a amostra unica e a do ambiente (igual aos outros niveis) e o reflexo reaproveita ela.
	env_atmo_sample(-wn, 1.831, 1.0, sundir, rlh, atmo, energy, sunsize, suncol, env_sky, diffibl);
	mirror = diffibl;
#else
	env_atmo_sample(wr, rough, soft, sundir, rlh, atmo, energy, sunsize, suncol, env_sky, mirror);
	env_atmo_sample(-wn, 1.831, 1.0, sundir, rlh, atmo, energy, sunsize, suncol, env_sky, diffibl);
#endif
#ifdef SKY_LOW
	transmit = mirror; // celular: um raymarch a menos por pixel (transmissao so vale em refracao)
#else
	/* refraction looks through the surface: only for materials that can be see-through (env_apply
	 * mixes it by the opacity, a constant 1 leaves it out) */
	if (need_transmit > 0.5) {
		sky_atmospheric_nostars(wv, rlh, atmo, sundir, suncol, energy, sunsize, 0.0, 0.01, 0.25, env_sky, rough, transmit);
	}
	else {
		transmit = mirror;
	}
#endif
	sky_env_samples = 0.0;
}

/* Diffuse irradiance taps around the outward normal n: n itself plus 4 directions tilted ~50 deg,
 * averaged from a coarse mip they approximate the cosine-convolved environment. */
vec3 env_irradiance_dir(vec3 n, int k)
{
	vec3 t = normalize(abs(n.z) < 0.9 ? cross(n, vec3(0.0, 0.0, 1.0)) : cross(n, vec3(1.0, 0.0, 0.0)));
	vec3 b = cross(n, t);
	if (k == 0) return n;
	if (k == 1) return normalize(n * 0.643 + t * 0.766);
	if (k == 2) return normalize(n * 0.643 - t * 0.766);
	if (k == 3) return normalize(n * 0.643 + b * 0.766);
	return normalize(n * 0.643 - b * 0.766);
}

/* World image diffuse light from its SH9 (see gpu_world_sh9()): c0..c8 already hold the cosine
 * convolution / pi, so this is the diffuse radiance for the outward normal -wn. */
vec3 sh9_eval(vec3 n, vec3 c0, vec3 c1, vec3 c2, vec3 c3, vec3 c4, vec3 c5, vec3 c6, vec3 c7, vec3 c8)
{
	vec3 r = c0 * 0.282095 +
	         (c1 * n.y + c2 * n.z + c3 * n.x) * 0.488603 +
	         (c4 * (n.x * n.y) + c5 * (n.y * n.z) + c7 * (n.x * n.z)) * 1.092548 +
	         c6 * (0.315392 * (3.0 * n.z * n.z - 1.0)) +
	         c8 * (0.546274 * (n.x * n.x - n.y * n.y));
	return max(r, vec3(0.0));
}

void env_sh9(vec3 wn, vec3 c0, vec3 c1, vec3 c2, vec3 c3, vec3 c4, vec3 c5, vec3 c6, vec3 c7, vec3 c8, out vec4 diffibl)
{
	diffibl = vec4(sh9_eval(-wn, c0, c1, c2, c3, c4, c5, c6, c7, c8), 1.0);
}

/* Split-sum environment BRDF (Karis, mobile fit): specular = F0 * x + y for the
 * roughness-prefiltered reflection. */
vec2 env_brdf_approx(float NdotV, float rough)
{
	const vec4 c0 = vec4(-1.0, -0.0275, -0.572, 0.022);
	const vec4 c1 = vec4(1.0, 0.0425, 1.04, -0.04);
	vec4 r = rough * c0 + c1;
	float a004 = min(r.x * r.x, exp2(-9.28 * NdotV)) * r.x + r.y;
	return vec2(-1.04, 1.04) * a004 + r.zw;
}

/* Tabulated environment BRDF (gpu_brdf_lut.h, GPU_texture_global_brdf_lut): row = roughness,
 * column = NdotV. .rg = split-sum (A, B) of the base lobe, .a = the lights' lobe energy. */
vec4 env_brdf_lut(sampler2D lut, float NdotV, float rough)
{
	return texture2D(lut, vec2(clamp(NdotV, 0.0, 1.0), clamp(rough, 0.0, 1.0)));
}

/* Clearcoat directional albedo (GTR1, Fresnel IOR 1.5), same table, .b channel. */
float env_cc_lut(sampler2D lut, float CNdotV, float cc_rough)
{
	return env_brdf_lut(lut, CNdotV, cc_rough).b;
}

void env_cube_tex(float rough, float turbid, samplerCube wtex, vec3 wv, vec3 wn, vec3 wr, out vec4 mirror, out vec4 diffibl, out vec4 transmit)
{
#if __VERSION__ >= 130
	float maxlod = log2(float(max(textureSize(wtex, 0).x, 1)));
#else
	float maxlod = 9.0;
#endif
	rough = sqrt(rough);
	mirror = textureCubeLod(wtex, wr, rough * maxlod);
	/* wn points into the surface here (reflect() does not care, the irradiance does) */
	float irrlod = max(maxlod - 3.0, 0.0);
	diffibl = vec4(0.0);
	for (int k = 0; k < 5; k++) {
		diffibl += textureCubeLod(wtex, env_irradiance_dir(-wn, k), irrlod) * 0.2;
	}
	rough = rough * turbid * M_1_PI + turbid * M_1_PI;
	transmit = textureCubeLod(wtex, wv, rough * maxlod);
}

/* Reflection probe (cube map captured in the game), bound per object by GPU_material_bind_probe():
 * x = 1 when a cube is bound (the local probe around the object, or else the World captured at game
 * start), y = highest mip level. The cube replaces the World reflection and diffuse light. */
/* xyz = probe center, w = probe radius (0 for the World capture: no parallax) */
uniform vec4 unfprobepos;
/* Second cube blended in near the edge of the first one (a neighbor probe or the World capture):
 * unfprobeinfo2.x = its weight (0 = not bound), y = its highest mip level. */
uniform samplerCube unfprobecube2;
uniform vec4 unfprobeinfo2;
uniform vec4 unfprobepos2;
/* xyz = half extents of the parallax box around the probe center (world axes), all 0 = sphere */
uniform vec4 unfprobebox;
uniform vec4 unfprobebox2;
/* SH9 of each cube's diffuse light (GPU_texture_cube_sh9), used when unfprobeinfo.z / unfprobeinfo2.z
 * is 1; otherwise a few taps on a low mip (realtime probes, WebGL). */
uniform vec3 unfprobesh[9];
uniform vec3 unfprobesh2[9];
/* Probe Volume GI: SH9 of the grid at this object (linear light) and x = its weight over the
 * diffuse above (0 = outside every volume). The reflection still comes from the cubes. */
uniform vec3 unfprobegridsh[9];
uniform vec4 unfprobegrid;
#ifdef PROBE_VOLUME_GRID
/* Per pixel grid: atlas of 9 slabs (one per SH9 coefficient) of dims.z along z, rgb premultiplied
 * by "probe read", slab 0 alpha = read. min.w = fade scale outside the box, max.w = on. */
uniform sampler3D unfprobegridtex;
uniform vec4 unfprobegridmin;
uniform vec4 unfprobegridmax;
uniform vec4 unfprobegriddims;
#endif

/* The cached sky cube (pos.w < 0) holds the visible sky, so read it the way env_atmo_sample() samples
 * the sky for objects: ray flattened by roughness, and a ground bounce under the horizon instead of the
 * dark planet. Mip 0: the per pixel sky does not blur either. */
vec3 env_sky_cube_flat(vec3 d, float rough)
{
	return vec3(d.xy, d.z / pow(rough + 1.0, 3.0));
}

vec4 env_sky_cube_sample(samplerCube cube, vec3 dir, float rough, float soft)
{
	vec3 d = normalize(dir);
	vec4 sharp = textureCubeLod(cube, env_sky_cube_flat(d, rough), 0.0);
	if (d.z >= 0.0 || soft <= 0.0) {
		return sharp;
	}
	vec3 up = (length(d.xy) > 1e-4) ? vec3(d.xy, 0.0) : vec3(1.0, 0.0, 0.0);
	vec4 filled = textureCubeLod(cube, up, 0.0);
	filled.rgb *= mix(1.0, SKY_ENV_GROUND, smoothstep(0.0, 1.0, -d.z));
	return mix(sharp, filled, soft);
}

void env_probe_sample(samplerCube cube, vec4 pos, vec4 box, float maxlod, float hassh, vec3 wpos, vec3 wn, vec3 wr, float rough, out vec4 spec, out vec4 diff)
{
	vec3 dir = wr;
	if (pos.w < 0.0) {
		spec = env_sky_cube_sample(cube, wr, rough, smoothstep(0.05, 0.4, rough));
		diff = env_sky_cube_sample(cube, -wn, 1.831, 1.0);
		return;
	}
	if (pos.w > 0.0) {
		/* parallax: hit the probe sphere from the shaded point and look up the direction from its center */
		vec3 p = wpos - pos.xyz;
		vec3 r = normalize(wr);
		float t;
		if (box.x > 0.0) {
			/* box: exit distance of the ray through the nearest face ahead */
			vec3 rs = vec3(abs(r.x) > 1e-5 ? r.x : 1e-5, abs(r.y) > 1e-5 ? r.y : 1e-5, abs(r.z) > 1e-5 ? r.z : 1e-5);
			vec3 tf = max((box.xyz - p) / rs, (-box.xyz - p) / rs);
			t = max(min(min(tf.x, tf.y), tf.z), 0.0);
		}
		else {
			float b = dot(p, r);
			float c = dot(p, p) - pos.w * pos.w;
			t = -b + sqrt(max(b * b - c, 0.0));
		}
		/* fade the correction toward rough lobes, where the blur hides it */
		dir = mix(p + r * t, r, clamp(rough * 2.0, 0.0, 1.0));
	}
	spec = textureCubeLod(cube, dir, sqrt(rough) * maxlod);
	if (hassh > 0.5) {
		diff = vec4(0.0);
		return;
	}
	/* diffuse: a few taps around the normal on a low mip (same as env_cube_tex) */
	float irrlod = max(maxlod - 3.0, 0.0);
	diff = vec4(0.0);
	for (int k = 0; k < 5; k++) {
		diff += textureCubeLod(cube, env_irradiance_dir(-wn, k), irrlod) * 0.2;
	}
}

#ifdef PROBE_VOLUME_GRID
/* Weight of the grid at wpos (0 = off, outside or not read yet) and its diffuse for normal wn. */
float probe_grid_sample(vec3 wpos, vec3 wn, out vec3 diff)
{
	diff = vec3(0.0);
	if (unfprobegridmax.w < 0.5) {
		return 0.0;
	}
	vec3 outside = max(unfprobegridmin.xyz - wpos, wpos - unfprobegridmax.xyz);
	float fade = clamp(1.0 - max(max(outside.x, outside.y), outside.z) * unfprobegridmin.w, 0.0, 1.0);
	if (fade <= 0.0) {
		return 0.0;
	}
	vec3 dims = unfprobegriddims.xyz;
	/* a quarter of the spacing out of the surface (-wn is the outward normal): the probes behind a
	 * wall or under the floor weigh less */
	wpos -= wn * (0.5 / max(unfprobegridmin.w, 1e-4));
	vec3 g = clamp((wpos - unfprobegridmin.xyz) / max(unfprobegridmax.xyz - unfprobegridmin.xyz, vec3(1e-4)), 0.0, 1.0) * (dims - 1.0);
	vec2 uv = (g.xy + 0.5) / dims.xy;
	/* z stays between the texel centers of one slab: the filter never mixes two coefficients */
	float slab = 1.0 / (9.0 * dims.z);
	vec4 c0 = texture3D(unfprobegridtex, vec3(uv, (g.z + 0.5) * slab));
	if (c0.a < 1e-3) {
		return 0.0;
	}
	vec3 c[9];
	c[0] = c0.rgb;
	for (int k = 1; k < 9; k++) {
		c[k] = texture3D(unfprobegridtex, vec3(uv, (float(k) * dims.z + g.z + 0.5) * slab)).rgb;
	}
	/* w = bounce gain while the grid captures itself, 1 otherwise */
	float inv = unfprobegriddims.w / c0.a;
	diff = sh9_eval(-wn, c[0] * inv, c[1] * inv, c[2] * inv, c[3] * inv, c[4] * inv, c[5] * inv, c[6] * inv,
	                c[7] * inv, c[8] * inv);
	return fade * min(c0.a, 1.0);
}
#endif

/* Range 1.8 probe bake (unfprobegridmax.w = 2 + sky occlusion), classic materials. As in the classic
 * shading, vn and wn point into the surface. */
void probe_range_sky(vec4 skylight, vec3 vn, vec3 viewpos, mat4 viewinv, out vec4 result)
{
	result = skylight;
#ifdef PROBE_VOLUME_GRID
	if (unfprobegridmax.w < 1.5) {
		return;
	}
	vec3 wn = normalize((viewinv * vec4(vn, 0.0)).xyz);
	vec3 wpos = (viewinv * vec4(viewpos, 1.0)).xyz - wn * (0.5 / max(unfprobegridmin.w, 1e-4));
	vec3 outside = max(unfprobegridmin.xyz - wpos, wpos - unfprobegridmax.xyz);
	float fade = clamp(1.0 - max(max(outside.x, outside.y), outside.z) * unfprobegridmin.w, 0.0, 1.0);
	vec3 dims = unfprobegriddims.xyz;
	vec3 g = clamp((wpos - unfprobegridmin.xyz) / max(unfprobegridmax.xyz - unfprobegridmin.xyz, vec3(1e-4)), 0.0, 1.0) * (dims - 1.0);
	vec2 uv = (g.xy + 0.5) / dims.xy;
	float slab = 1.0 / (9.0 * dims.z);
	float read = texture3D(unfprobegridtex, vec3(uv, (g.z + 0.5) * slab)).a;
	if (read < 1e-3) {
		return;
	}
	float sky = texture3D(unfprobegridtex, vec3(uv, (dims.z + g.z + 0.5) * slab)).a / read;
	float visible = clamp(1.0 - (1.0 - sky) * (unfprobegridmax.w - 2.0), 0.0, 1.0);
	result.rgb *= mix(1.0, visible, fade * min(read, 1.0));
#endif
}

void probe_range_light(vec4 col, vec4 albedo, float refl, float metal, float opacity, vec3 vn, vec3 viewpos, mat4 viewinv,
                       out vec4 result)
{
	result = col;
#ifdef PROBE_VOLUME_GRID
	if (unfprobegridmax.w < 1.5) {
		return;
	}
	vec3 diff;
	float weight = probe_grid_sample((viewinv * vec4(viewpos, 1.0)).xyz, normalize((viewinv * vec4(vn, 0.0)).xyz), diff);
	result.rgb += albedo.rgb * diff * (weight * refl * (1.0 - metal) * opacity);
#endif
}

void env_probe_mirror(vec4 mirror, vec4 diffibl, vec3 wn, vec3 wr, float rough, float linearize, vec3 viewpos, mat4 viewinv, out vec4 result, out vec4 result_diff)
{
	if (unfprobeinfo.x > 0.5) {
		vec3 wpos = (viewinv * vec4(viewpos, 1.0)).xyz;
		env_probe_sample(unfprobecube, unfprobepos, unfprobebox, unfprobeinfo.y, unfprobeinfo.z, wpos, wn, wr, rough, result, result_diff);
		if (unfprobeinfo.z > 0.5) {
			result_diff = vec4(sh9_eval(-wn, unfprobesh[0], unfprobesh[1], unfprobesh[2], unfprobesh[3], unfprobesh[4],
			                            unfprobesh[5], unfprobesh[6], unfprobesh[7], unfprobesh[8]), 1.0);
		}
		if (unfprobeinfo2.x > 0.0) {
			vec4 spec2, diff2;
			env_probe_sample(unfprobecube2, unfprobepos2, unfprobebox2, unfprobeinfo2.y, unfprobeinfo2.z, wpos, wn, wr, rough, spec2, diff2);
			if (unfprobeinfo2.z > 0.5) {
				diff2 = vec4(sh9_eval(-wn, unfprobesh2[0], unfprobesh2[1], unfprobesh2[2], unfprobesh2[3], unfprobesh2[4],
				                      unfprobesh2[5], unfprobesh2[6], unfprobesh2[7], unfprobesh2[8]), 1.0);
			}
			result = mix(result, spec2, unfprobeinfo2.x);
			result_diff = mix(result_diff, diff2, unfprobeinfo2.x);
		}
		/* the capture holds display colors; back to linear (approximate under Filmic) */
		if (linearize > 0.5 && unfprobeinfo.w < 0.5) {
			srgb_to_linearrgb(result, result);
			srgb_to_linearrgb(result_diff, result_diff);
		}
	}
	else {
		result = mirror;
		result_diff = diffibl;
	}
#ifdef PROBE_VOLUME_GRID
	vec3 griddiff;
	/* a Range bake is added by probe_range_light, not mixed over the sky */
	float gridw = (unfprobegridmax.w < 1.5) ? probe_grid_sample((viewinv * vec4(viewpos, 1.0)).xyz, wn, griddiff) : 0.0;
	if (gridw > 0.0) {
		result_diff = mix(result_diff, vec4(griddiff, 1.0), gridw);
	}
	else
#endif
	if (unfprobegrid.x > 0.0) {
		vec4 grid = vec4(sh9_eval(-wn, unfprobegridsh[0], unfprobegridsh[1], unfprobegridsh[2], unfprobegridsh[3],
		                          unfprobegridsh[4], unfprobegridsh[5], unfprobegridsh[6], unfprobegridsh[7],
		                          unfprobegridsh[8]), 1.0);
		result_diff = mix(result_diff, grid, unfprobegrid.x);
	}
}

void env_equirect_tex(float rough, float turbid, sampler2D wtex, vec3 wv, vec3 wn, vec3 wr, out vec4 mirror, out vec4 diffibl, out vec4 transmit)
{
	/* mip 0 is 2:1, so log2(width) - 1 is the 2x1 level; the last usable level for a mirror blur */
	float maxlod = log2(float(max(textureSize(wtex, 0).x, 2))) - 1.0;
	rough = sqrt(rough);
	mirror =   texture2DLod(wtex, uv_equirectangular(wr), rough * maxlod);
	float irrlod = max(maxlod - 3.0, 0.0);
	diffibl = vec4(0.0);
	for (int k = 0; k < 5; k++) {
		diffibl += texture2DLod(wtex, uv_equirectangular(env_irradiance_dir(-wn, k)), irrlod) * 0.2;
	}
	rough = rough * turbid * M_1_PI + turbid * M_1_PI;
	transmit = texture2DLod(wtex, uv_equirectangular(wv), rough * maxlod);
}

void env_angular_tex(float rough, float turbid, sampler2D wtex, vec3 wv, vec3 wn, vec3 wr, out vec4 mirror, out vec4 diffibl, out vec4 transmit)
{
	float maxlod = log2(float(max(textureSize(wtex, 0).x, 1)));
	rough = sqrt(rough);
	mirror = texture2DLod(wtex, uv_angular(wr), rough * maxlod);
	float irrlod = max(maxlod - 3.0, 0.0);
	diffibl = vec4(0.0);
	for (int k = 0; k < 5; k++) {
		diffibl += texture2DLod(wtex, uv_angular(env_irradiance_dir(-wn, k)), irrlod) * 0.2;
	}
	rough = rough * turbid * M_1_PI + turbid * M_1_PI;
	transmit = texture2DLod(wtex, uv_angular(wv), rough * maxlod);
}

void env_apply(float amb, float refl, float f0, float metal, float opacity, float energy, float conserv,
					  vec4 col, vec4 albedo, vec4 speccol, vec4 mirror, vec4 diffibl, vec4 transmit, out vec4 outcol)
{
	vec4 diel = mix(transmit * (1.0 - f0), diffibl * refl * amb, opacity);
	vec4 base = mix(diel, mirror, metal) * albedo;
	/* Metals already get the tinted mirror in base; drop the dielectric coat for them so the
	 * specular reflection is not counted twice. */
	vec4 coat = mirror * f0 * speccol * (1.0 - metal);
	vec4 surf = base * (1.0 - coat * conserv) + coat;
	outcol = col + surf * energy;
}

void shade_maddf(vec4 col, float f, vec4 col1, out vec4 outcol)
{
	outcol = col + f * col1;
}

void shade_mul(vec4 col1, vec4 col2, out vec4 outcol)
{
	outcol = col1 * col2;
}

void shade_mul_value(float fac, vec4 col, out vec4 outcol)
{
	outcol = col * fac;
}

void shade_add_value(float fac, vec4 col, out vec4 outcol)
{
	outcol = col + fac;
}

void shade_mul_value_v3(float fac, vec3 col, out vec3 outcol)
{
	outcol = col * fac;
}

void shade_obcolor(vec4 col, vec4 obcol, out vec4 outcol)
{
	outcol = vec4(col.rgb * obcol.rgb, col.a);
}

void ramp_rgbtobw(vec3 color, out float outval)
{
	outval = color.r * 0.3 + color.g * 0.58 + color.b * 0.12;
}

void shade_only_shadow(float i, float shadfac, float energy, vec3 shadcol, out vec3 outshadrgb)
{
	outshadrgb = i * energy * (1.0 - shadfac) * (vec3(1.0) - shadcol);
}

void shade_alpha_fresnel(vec3 view, vec3 vn, float alpha, float fac, float blend, out float outalpha)
{
	float t = blend + (1.0 - blend) * pow(1.0 + abs(dot(view, vn)), fac);
	outalpha = alpha * clamp(t, 0.0, 1.0);
}

/* Marker: the depth pre-pass returns after this call with the alpha (see gpu_codegen.c). */
void depth_prepass_cutout(float alpha, out float outalpha)
{
	outalpha = alpha;
}

void shadow_cast_alpha_discard(vec4 col, float shad_alpha, float pass, out vec4 outcol)
{
	if (pass > 0.5) {
		/* Interleaved gradient noise: an even pattern the PCF filter averages into a partial shadow. */
		float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
		if (n >= shad_alpha) {
			discard;
		}
	}
	outcol = col;
}

void shade_only_shadow_amount(float shadfac, float visifac, float energy, out float amount)
{
	amount = (1.0 - shadfac) * clamp(visifac, 0.0, 1.0) * step(1e-4, energy);
}

void shade_only_shadow_result(vec3 rgb, float alpha, float amount, out vec4 outcol, out float outalpha)
{
	outcol = vec4(rgb, 1.0);
	outalpha = alpha * clamp(amount, 0.0, 1.0);
}

void shade_only_shadow_diffuse(vec3 shadrgb, vec3 rgb, vec4 diff, out vec4 outdiff)
{
	outdiff = diff - vec4(rgb * shadrgb, 0.0);
}

void shade_only_shadow_specular(vec3 shadrgb, vec3 specrgb, vec4 spec, out vec4 outspec)
{
	outspec = spec - vec4(specrgb * shadrgb, 0.0);
}

void shade_clamp_positive(vec4 col, out vec4 outcol)
{
	outcol = max(col, vec4(0.0));
}

bool shadow_visibility(vec4 co)
{
	return (co.w > 0.0 && co.x > 0.0 && co.x / co.w < 1.0 && co.y > 0.0 && co.y / co.w < 1.0);
}

vec4 shadow_proj_coord(vec3 rco, mat4 shadowpersmat)
{
	vec4 lco = shadowpersmat * vec4(rco, 1.0);
	return lco;
}

/* Direction from the fragment toward the lamp, in view space, recovered from the shadow matrix
 * itself (no extra uniform/argument). Ortho (sun): the depth row is the light axis. Perspective
 * (spot): the lamp is the point where clip x, y and w are all zero -- intersection of 3 planes. */
vec3 shadow_light_dir(vec3 rco, mat4 m)
{
	vec4 r0 = vec4(m[0][0], m[1][0], m[2][0], m[3][0]);
	vec4 r1 = vec4(m[0][1], m[1][1], m[2][1], m[3][1]);
	vec4 r2 = vec4(m[0][2], m[1][2], m[2][2], m[3][2]);
	vec4 r3 = vec4(m[0][3], m[1][3], m[2][3], m[3][3]);
	if (dot(r3.xyz, r3.xyz) < 1e-12) {
		return -normalize(r2.xyz);
	}
	vec3 c01 = cross(r0.xyz, r1.xyz), c13 = cross(r1.xyz, r3.xyz), c30 = cross(r3.xyz, r0.xyz);
	float det = dot(r0.xyz, c13);
	vec3 lpos = -(r0.w * c13 + r1.w * c30 + r3.w * c01) / det;
	return normalize(lpos - rco);
}

vec4 shadow_proj_coord(vec3 rco, vec3 vn, mat4 shadowpersmat, float bias, float slopebias)
{
	/* Slope-scaled bias: at grazing light angles one shadow texel spans a long strip of the
	 * receiver, so a constant bias leaves acne in stripes. Normal offset grows with sin(angle),
	 * depth bias with tan(angle) (capped), so head-on lighting keeps the shadow attached. */
	float NL = abs(dot(vn, shadow_light_dir(rco, shadowpersmat)));
	float sinNL = sqrt(max(1.0 - NL * NL, 0.0));
	float tanNL = min(sinNL / max(NL, 1e-3), 4.0);
	vec4 lco = shadowpersmat * vec4(rco + vn * (slopebias * (0.5 + sinNL)), 1.0);
	lco.z -= bias * (1.0 + tanNL) * lco.w;
	return lco / lco.w;
}

float dither(float c) {
	/* Interleaved gradient noise (Jimenez 2014): uniform in [0,1), no per-call array. */
	float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
	return floor(c + n);
}

void shade_dither(float c, out float outc){
	outc = dither(c);
}

float test_shadow_simple(sampler2DShadow shadowmap, vec4 co, float type)
{
	     if (type == 1.0) return step(0.6, shadow2DProj(shadowmap, co).x);
	else if (type == 2.0) return dither(shadow2DProj(shadowmap, co).x);
				        return shadow2DProj(shadowmap, co).x;
}

/* PCF radius in texels instead of raw UV: calibrated so a 2048 map matches the old look
 * (offset * 0.1), and other map sizes/cascades keep the same softness in texels. */
float shadow_pcf_scale(sampler2DShadow shadowmap)
{
	return 0.1 * 2048.0 / float(max(textureSize(shadowmap, 0).x, 1));
}

float texture_shadow_offset(sampler2DShadow shadowmap, vec4 co, vec2 offset)
{
	return shadow2DProj(shadowmap, vec4(co.xy + offset, co.z, co.w)).x;
}

float test_shadow_pcf_early_bail(sampler2DShadow shadowmap, vec4 co, float samples, float samplesize)
{
	float pcfscale = shadow_pcf_scale(shadowmap);
	float step = samplesize / samples;
	float fullstep = samplesize - step * 0.98;
	float halfsample = samplesize * 0.5 - step * 0.49;

	float result = 0.0;
	for (float y = -halfsample; y <= halfsample; y += fullstep) {
		for (float x = -halfsample; x <= halfsample; x += fullstep) {
			result += texture_shadow_offset(shadowmap, co, vec2(x, y) * pcfscale);
		}
	}

	if (result > 0.0 && result < 4.0) {
		float sampleoffset = halfsample - step;
		for (float y = -sampleoffset; y <= sampleoffset; y += step) {
			for (float x = -halfsample; x <= halfsample; x += step) {
				result += texture_shadow_offset(shadowmap, co, vec2(x, y) * pcfscale);
			}
		}
		for (float y = -halfsample; y <= halfsample; y += fullstep) {
			for (float x = -sampleoffset; x <= sampleoffset; x += step) {
				result += texture_shadow_offset(shadowmap, co, vec2(x, y) * pcfscale);
			}
		}
		result /= (samples * samples);
	}
	else {
		result /= 4.0;
	}

	return result;
}

/* Per-pixel rotation for the PCF disk: interleaved gradient noise (same as dither()). */
float shadow_ign()
{
	return fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
}

/* Rotated Poisson-disk PCF: the old regular grid with the same number of taps showed
 * stair-stepped bands in the penumbra; a Poisson disk turned per pixel by IGN breaks them into
 * fine noise the hardware 2x2 compare filter (and TAA/FXAA) smooths. Same tap count as before
 * (samples^2, capped at 16), radius = half the Soft size like the old grid. */
float shadow_pcf_poisson(sampler2DShadow shadowmap, vec4 co, float samples, float samplesize)
{
	const vec2 poisson[16] = vec2[](
		vec2(-0.94201624, -0.39906216), vec2( 0.94558609, -0.76890725),
		vec2(-0.09418410, -0.92938870), vec2( 0.34495938,  0.29387760),
		vec2(-0.91588581,  0.45771432), vec2(-0.81544232, -0.87912464),
		vec2(-0.38277543,  0.27676845), vec2( 0.97484398,  0.75648379),
		vec2( 0.44323325, -0.97511554), vec2( 0.53742981, -0.47373420),
		vec2(-0.26496911, -0.41893023), vec2( 0.79197514,  0.19090188),
		vec2(-0.24188840,  0.99706507), vec2(-0.81409955,  0.91437590),
		vec2( 0.19984126,  0.78641367), vec2( 0.14383161, -0.14100790));
	int n = int(clamp(samples * samples, 1.0, 16.0));
	float a = shadow_ign() * 6.2831853;
	float ca = cos(a), sa = sin(a);
	float radius = samplesize * 0.5 * shadow_pcf_scale(shadowmap);
	mat2 rot = mat2(ca, sa, -sa, ca) * radius;

	float result = 0.0;
	for (int i = 0; i < 16; i++) {
		if (i >= n) break;
		result += texture_shadow_offset(shadowmap, co, rot * poisson[i]);
	}
	return result / float(n);
}

float test_shadow_pcf(sampler2DShadow shadowmap, vec4 co, float samples, float samplesize)
{
	return shadow_pcf_poisson(shadowmap, co, samples, samplesize);
}

/* The jitter texture rotation (sampled at co.xy * 43543, aliasing with the shadow map) is replaced
 * by the per-pixel IGN rotation of the Poisson disk; the sampler stays in the signature. */
float test_shadow_pcf_jitter(sampler2DShadow shadowmap, vec4 co, sampler2D jitter, float samples, float samplesize)
{
	return shadow_pcf_poisson(shadowmap, co, samples, samplesize);
}

/* Shadow map depth [0, 1] to the distance from the lamp and back. clip = (near, far, ortho). */
float shadow_linear_depth(float d, vec3 clip)
{
	return (clip.z > 0.5) ? mix(clip.x, clip.y, d) : clip.x * clip.y / (clip.y - d * (clip.y - clip.x));
}

float shadow_depth_from_linear(float z, vec3 clip)
{
	return (clip.z > 0.5) ? (z - clip.x) / (clip.y - clip.x) : (clip.y - clip.x * clip.y / z) / (clip.y - clip.x);
}

/* PCSS (Fernando 2005): sharp shadow at the contact, softer away from the caster. The blocker
 * search uses only depth compares (no raw depth texture, so no extra sampler unit): 16 taps over
 * the search disk, each compared at the receiver and at two depths closer to the lamp. The share
 * of taps still blocked at each depth gives the receiver-blocker gap, which sets the PCF disk.
 * Sun (parallel rays): gaps in world units, penumbra = gap * light angle. Spot: gap relative to
 * the blocker distance. Soft sets the light size; the disk stops at 3x the plain PCF radius, and its taps
 * compare a bit closer to the lamp as it widens (a wide disk on a sloped receiver self-shadows).
 * Both disks are turned per pixel by IGN like shadow_pcf_poisson(). */
/* Sun (ortho) scales of a shadow matrix: x = depth per world unit, y = map UV per world unit,
 * z = 1 (ortho flag). Taken from the matrix so CSM cascades, each with its own projection, give
 * the same penumbra in world units. */
vec3 shadow_ortho_scale(mat4 m)
{
	return vec3(length(vec3(m[0][2], m[1][2], m[2][2])), length(vec3(m[0][0], m[1][0], m[2][0])), 1.0);
}

/* clip: Spot = (near, far, 0); Sun = shadow_ortho_scale() of its matrix. */
float test_shadow_pcss(sampler2DShadow shadowmap, vec4 co, float samples, float soft, float samplesize, vec3 clip)
{
	const vec2 poisson[16] = vec2[](
		vec2(-0.94201624, -0.39906216), vec2( 0.94558609, -0.76890725),
		vec2(-0.09418410, -0.92938870), vec2( 0.34495938,  0.29387760),
		vec2(-0.91588581,  0.45771432), vec2(-0.81544232, -0.87912464),
		vec2(-0.38277543,  0.27676845), vec2( 0.97484398,  0.75648379),
		vec2( 0.44323325, -0.97511554), vec2( 0.53742981, -0.47373420),
		vec2(-0.26496911, -0.41893023), vec2( 0.79197514,  0.19090188),
		vec2(-0.24188840,  0.99706507), vec2(-0.81409955,  0.91437590),
		vec2( 0.19984126,  0.78641367), vec2( 0.14383161, -0.14100790));
	float a = shadow_ign() * 6.2831853;
	float ca = cos(a), sa = sin(a);
	mat2 rot = mat2(ca, sa, -sa, ca);
	bool ortho = clip.z > 0.5;
	if (ortho) {
		/* samplesize = soft / frustum, and the map is 2 * frustum wide. */
		samplesize = 2.0 * soft * clip.y;
	}
	float texel = 1.0 / float(max(textureSize(shadowmap, 0).x, 1));
	float pcfradius = samplesize * 0.5 * shadow_pcf_scale(shadowmap);
	float maxradius = max(pcfradius * 3.0, texel * 2.0);

	/* Gap thresholds: Sun 1 and 4 world units, Spot (zr - zb) / zb of 0.25 and 1. */
	float zr = ortho ? 0.0 : shadow_linear_depth(co.z, clip);
	float ref1 = ortho ? co.z - clip.x : shadow_depth_from_linear(zr / 1.25, clip);
	float ref2 = ortho ? co.z - 4.0 * clip.x : shadow_depth_from_linear(zr / 2.0, clip);

	vec3 blocked = vec3(0.0);
	for (int i = 0; i < 16; i++) {
		vec2 uv = co.xy + rot * poisson[i] * maxradius;
		blocked.x += 1.0 - texture(shadowmap, vec3(uv, co.z));
		blocked.y += 1.0 - texture(shadowmap, vec3(uv, ref1));
		blocked.z += 1.0 - texture(shadowmap, vec3(uv, ref2));
	}
	if (blocked.x < 0.02) {
		return 1.0;
	}

	/* Mean gap of the blocked taps, from the share in each band (band midpoints). */
	vec3 mids = ortho ? vec3(0.5, 2.5, 8.0) : vec3(0.12, 0.6, 2.0);
	float gap = (dot(vec2(blocked.x - blocked.y, blocked.y - blocked.z), mids.xy) + blocked.z * mids.z) / blocked.x;
	/* Light size from Soft: Sun angle tan = soft * 0.02 (Soft 3 is about 3.4 degrees), map width
	 * 2 * frustum; Spot of radius soft * 0.1, map width about 2 * distance (90 degree cone). */
	float penumbra = ortho ? gap * samplesize * 0.01 : gap * soft * 0.05 / max(zr, 1e-3);
	float radius = clamp(penumbra, texel, maxradius);

	int n = int(clamp(samples * samples, 4.0, 16.0));
	mat2 disk = rot * radius;
	vec4 cob = co;
	/* Disk radius in world units (Spot: map about 2 * distance wide, 90 degree cone); a quarter
	 * of it as depth covers gentle slopes without lifting the shadow off its caster. */
	if (ortho) {
		cob.z = max(co.z - 0.25 * radius / max(clip.y, 1e-6) * clip.x, 0.0);
	}
	else {
		cob.z = shadow_depth_from_linear(max(zr - 0.5 * radius * zr, clip.x), clip);
	}
	float result = 0.0;
	for (int i = 0; i < 16; i++) {
		if (i >= n) break;
		result += texture_shadow_offset(shadowmap, cob, disk * poisson[i]);
	}
	return result / float(n);
}

float test_shadow_vsm(sampler2D shadowmap, vec4 co, float bias, float bleedbias)
{
	vec2 moments = texture2DProj(shadowmap, co).rg;
	float dist = co.z / co.w;
	float p = 0.0;

	if (dist <= moments.x)
		p = 1.0;

	float variance = moments.y - (moments.x * moments.x);
	variance = max(variance, bias / 10.0);

	float d = moments.x - dist;
	float p_max = variance / (variance + d * d);

	// Now reduce light-bleeding by removing the [0, x] tail and linearly rescaling (x, 1]
	p_max = clamp((p_max - bleedbias) / (1.0 - bleedbias), 0.0, 1.0);

	return max(p, p_max);
}

void shadow_simple(
        vec3 rco, vec3 vn, sampler2DShadow shadowmap, mat4 shadowpersmat, float type, float bias, float slopebias, float twosided, float inp,
        out float result)
{
	if (inp <= 0.0) {
		result = 1.0 - twosided;
	}
	else {
		vec4 co = shadow_proj_coord(rco, vn, shadowpersmat, bias, slopebias);

		if (shadow_visibility(co)) {
			result = test_shadow_simple(shadowmap, co, type);
		}
		else {
			result = 1.0;
		}
	}
}

void shadow_pcf(
        vec3 rco, vec3 vn, sampler2DShadow shadowmap, mat4 shadowpersmat, float bias, float slopebias,
        float samples, float samplesize, float twosided, float inp,
        out float result)
{
	if (inp <= 0.0) {
		result = 1.0 - twosided;
	}
	else {
		vec4 co = shadow_proj_coord(rco, vn, shadowpersmat, bias, slopebias);

		if (shadow_visibility(co)) {
			result = test_shadow_pcf(shadowmap, co, samples, samplesize);
		}
		else {
			result = 1.0;
		}
	}
}

void shadow_pcf_jitter(
        vec3 rco, vec3 vn, sampler2DShadow shadowmap, mat4 shadowpersmat, float bias, float slopebias,
        sampler2D jitter, float samples, float samplesize, float twosided, float inp,
        out float result)
{
	if (inp <= 0.0) {
		result = 1.0 - twosided;
	}
	else {
		vec4 co = shadow_proj_coord(rco, vn, shadowpersmat, bias, slopebias);

		if (shadow_visibility(co)) {
			result = test_shadow_pcf_jitter(shadowmap, co, jitter, samples, samplesize);
		}
		else {
			result = 1.0;
		}
	}
}

void shadow_pcf_early_bail(
        vec3 rco, vec3 vn, sampler2DShadow shadowmap, mat4 shadowpersmat, float bias, float slopebias,
        float samples, float samplesize, float twosided, float inp,
        out float result)
{
	if (inp <= 0.0) {
		result = 1.0 - twosided;
	}
	else {
		vec4 co = shadow_proj_coord(rco, vn, shadowpersmat, bias, slopebias);

		if (shadow_visibility(co)) {
			result = test_shadow_pcf_early_bail(shadowmap, co, samples, samplesize);
		}
		else {
			result = 1.0;
		}
	}
}

void shadow_pcss(
        vec3 rco, vec3 vn, sampler2DShadow shadowmap, mat4 shadowpersmat, float bias, float slopebias,
        float samples, float soft, float samplesize, vec3 clip, float twosided, float inp,
        out float result)
{
	if (inp <= 0.0) {
		result = 1.0 - twosided;
	} else {
		vec4 co = shadow_proj_coord(rco, vn, shadowpersmat, bias, slopebias);

		if (shadow_visibility(co)) {
			result = test_shadow_pcss(shadowmap, co, samples, soft, samplesize,
			                          (clip.z > 0.5) ? shadow_ortho_scale(shadowpersmat) : clip);
		} else {
			result = 1.0;
		}
	}
}

void shadow_vsm(
        vec3 rco, sampler2D shadowmap, mat4 shadowpersmat, float bias, float bleedbias, float inp,
        out float result)
{
	if (inp <= 0.0) {
		result = 0.0;
	}
	else {
		vec4 co = shadow_proj_coord(rco, shadowpersmat);

		if (shadow_visibility(co)) {
			result = test_shadow_vsm(shadowmap, co, bias, bleedbias);
		}
		else {
			result = 1.0;
		}
	}
}

/* Cascaded Shadow Mapping (Sun lamps only): 3 fixed cascades (Near/Medium/Low), selected per-fragment
 * by camera-space depth or Sun-local square distance against 2 split boundaries. Uses the same
 * single-tap sampling as shadow_simple/shadow_vsm (not the PCF-jitter/early-bail variants).
 *
 * Cascade boundaries are cross-faded over a band (10% of the split distance) instead of a hard cut,
 * so the harder-filtered far cascade doesn't pop visibly against the softer near one. The extra
 * cascade sample only happens inside that band -- outside it, this costs the same single tap as before. */
float csm_reference_distance(vec3 rco, mat4 lightimat, float referenceLight)
{
	/* rco is in active-camera view space. dynimat maps it to the Sun local space. */
	float cameraDistance = -rco.z;
	vec2 lightPlane = abs((lightimat * vec4(rco, 1.0)).xy);
	/* Chebyshev distance gives square cascade boundaries aligned to the Sun local axes. */
	float lightDistance = max(lightPlane.x, lightPlane.y);
	return mix(cameraDistance, lightDistance, step(0.5, referenceLight));
}

/* Camera cascades keep their independent projection matrices. Light cascades are concentric,
 * share one view and the same Z clip range, and differ only by their square XY half-size. Build
 * their XY coordinates directly in Sun-local space so rendering and sampling use the exact same
 * square even when the two cascade sub-lamp matrix uniforms are stale in an existing material. */
vec4 csm_shadow_proj_coord(vec3 rco, vec3 vn, mat4 shadowpersmat, mat4 basepersmat,
                           mat4 lightimat, float referenceLight, float halfSize,
                           float bias, float slopebias)
{
	if (referenceLight < 0.5) {
		return shadow_proj_coord(rco, vn, shadowpersmat, bias, slopebias);
	}
	/* The cascade matrix is the authoritative world/view -> shadow-map transform.
	 * Light-reference cascades are concentric, but each map still owns its complete
	 * orthographic projection (including the matching XY scale and Z range). */
	return shadow_proj_coord(rco, vn, shadowpersmat, bias, slopebias);
}

vec4 csm_shadow_proj_coord(vec3 rco, mat4 shadowpersmat, mat4 basepersmat,
                           mat4 lightimat, float referenceLight, float halfSize)
{
	if (referenceLight < 0.5) {
		return shadow_proj_coord(rco, shadowpersmat);
	}
	return shadow_proj_coord(rco, shadowpersmat);
}

/* One cascade lookup: plain filter types, or PCSS (type 4, pcss = samples, soft) with the
 * cascade's own scale so the penumbra keeps its world size across cascades. */
float csm_shadow_test(sampler2DShadow shadowmap, vec4 co, mat4 persmat, float type, vec2 pcss)
{
	if (type > 3.5) {
		return test_shadow_pcss(shadowmap, co, pcss.x, pcss.y, 0.0, shadow_ortho_scale(persmat));
	}
	return test_shadow_simple(shadowmap, co, type);
}

void shadow_simple_csm(
        vec3 rco, vec3 vn,
        sampler2DShadow shadowmap0, mat4 shadowpersmat0, float bias0, float slopebias0,
        sampler2DShadow shadowmap1, mat4 shadowpersmat1, float bias1, float slopebias1,
        sampler2DShadow shadowmap2, mat4 shadowpersmat2, float bias2, float slopebias2,
        mat4 lightimat, float referenceLight, float split0, float split1, float outerSize,
        float type, vec2 pcss, float twosided, float inp,
        out float result)
{
	if (inp <= 0.0) {
		result = 1.0 - twosided;
		return;
	}

	float viewdist = csm_reference_distance(rco, lightimat, referenceLight);
	vec4 co;

	/* Camera mode keeps the legacy cross-fade. Light mode uses concentric square
	 * cascades; a hard boundary is intentional here so a failed outer-map sample
	 * cannot be hidden as a white blend with the inner cascade. */
	float blend0 = (referenceLight < 0.5) ? split0 * 0.1 : 0.0;
	float blend1 = (referenceLight < 0.5) ? split1 * 0.1 : 0.0;

	if (viewdist < split0 - blend0) {
		co = csm_shadow_proj_coord(rco, vn, shadowpersmat0, shadowpersmat0, lightimat, referenceLight, split0, bias0, slopebias0);
		result = shadow_visibility(co) ? csm_shadow_test(shadowmap0, co, shadowpersmat0, type, pcss) : 1.0;
	}
	else if (viewdist < split0 + blend0) {
		/* Dithered cascade transition: each pixel takes one cascade with the blend weight as
		 * probability (IGN), one tap instead of two and no doubled-up soft band. */
		if (smoothstep(split0 - blend0, split0 + blend0, viewdist) <= shadow_ign()) {
			co = csm_shadow_proj_coord(rco, vn, shadowpersmat0, shadowpersmat0, lightimat, referenceLight, split0, bias0, slopebias0);
			result = shadow_visibility(co) ? csm_shadow_test(shadowmap0, co, shadowpersmat0, type, pcss) : 1.0;
		}
		else {
			co = csm_shadow_proj_coord(rco, vn, shadowpersmat1, shadowpersmat0, lightimat, referenceLight, split1, bias1, slopebias1);
			result = shadow_visibility(co) ? csm_shadow_test(shadowmap1, co, shadowpersmat1, type, pcss) : 1.0;
		}
	}
	else if (viewdist < split1 - blend1) {
		co = csm_shadow_proj_coord(rco, vn, shadowpersmat1, shadowpersmat0, lightimat, referenceLight, split1, bias1, slopebias1);
		result = shadow_visibility(co) ? csm_shadow_test(shadowmap1, co, shadowpersmat1, type, pcss) : 1.0;
	}
	else if (viewdist < split1 + blend1) {
		if (smoothstep(split1 - blend1, split1 + blend1, viewdist) <= shadow_ign()) {
			co = csm_shadow_proj_coord(rco, vn, shadowpersmat1, shadowpersmat0, lightimat, referenceLight, split1, bias1, slopebias1);
			result = shadow_visibility(co) ? csm_shadow_test(shadowmap1, co, shadowpersmat1, type, pcss) : 1.0;
		}
		else {
			co = csm_shadow_proj_coord(rco, vn, shadowpersmat2, shadowpersmat0, lightimat, referenceLight, outerSize, bias2, slopebias2);
			result = shadow_visibility(co) ? csm_shadow_test(shadowmap2, co, shadowpersmat2, type, pcss) : 1.0;
		}
	}
	else {
		co = csm_shadow_proj_coord(rco, vn, shadowpersmat2, shadowpersmat0, lightimat, referenceLight, outerSize, bias2, slopebias2);
		result = shadow_visibility(co) ? csm_shadow_test(shadowmap2, co, shadowpersmat2, type, pcss) : 1.0;
	}
}

void shadow_vsm_csm(
        vec3 rco,
        sampler2D shadowmap0, mat4 shadowpersmat0, float bias0, float bleedbias0,
        sampler2D shadowmap1, mat4 shadowpersmat1, float bias1, float bleedbias1,
        sampler2D shadowmap2, mat4 shadowpersmat2, float bias2, float bleedbias2,
        mat4 lightimat, float referenceLight, float split0, float split1, float outerSize, float inp,
        out float result)
{
	if (inp <= 0.0) {
		result = 0.0;
		return;
	}

	float viewdist = csm_reference_distance(rco, lightimat, referenceLight);
	vec4 co;

	float blend0 = (referenceLight < 0.5) ? split0 * 0.1 : 0.0;
	float blend1 = (referenceLight < 0.5) ? split1 * 0.1 : 0.0;

	if (viewdist < split0 - blend0) {
		co = csm_shadow_proj_coord(rco, shadowpersmat0, shadowpersmat0, lightimat, referenceLight, split0);
		result = shadow_visibility(co) ? test_shadow_vsm(shadowmap0, co, bias0, bleedbias0) : 1.0;
	}
	else if (viewdist < split0 + blend0) {
		co = csm_shadow_proj_coord(rco, shadowpersmat0, shadowpersmat0, lightimat, referenceLight, split0);
		float shadow0 = shadow_visibility(co) ? test_shadow_vsm(shadowmap0, co, bias0, bleedbias0) : 1.0;
		co = csm_shadow_proj_coord(rco, shadowpersmat1, shadowpersmat0, lightimat, referenceLight, split1);
		float shadow1 = shadow_visibility(co) ? test_shadow_vsm(shadowmap1, co, bias1, bleedbias1) : 1.0;
		result = mix(shadow0, shadow1, smoothstep(split0 - blend0, split0 + blend0, viewdist));
	}
	else if (viewdist < split1 - blend1) {
		co = csm_shadow_proj_coord(rco, shadowpersmat1, shadowpersmat0, lightimat, referenceLight, split1);
		result = shadow_visibility(co) ? test_shadow_vsm(shadowmap1, co, bias1, bleedbias1) : 1.0;
	}
	else if (viewdist < split1 + blend1) {
		co = csm_shadow_proj_coord(rco, shadowpersmat1, shadowpersmat0, lightimat, referenceLight, split1);
		float shadow1 = shadow_visibility(co) ? test_shadow_vsm(shadowmap1, co, bias1, bleedbias1) : 1.0;
		co = csm_shadow_proj_coord(rco, shadowpersmat2, shadowpersmat0, lightimat, referenceLight, outerSize);
		float shadow2 = shadow_visibility(co) ? test_shadow_vsm(shadowmap2, co, bias2, bleedbias2) : 1.0;
		result = mix(shadow1, shadow2, smoothstep(split1 - blend1, split1 + blend1, viewdist));
	}
	else {
		co = csm_shadow_proj_coord(rco, shadowpersmat2, shadowpersmat0, lightimat, referenceLight, outerSize);
		result = shadow_visibility(co) ? test_shadow_vsm(shadowmap2, co, bias2, bleedbias2) : 1.0;
	}
}

/* CSM debug visualization: tints incol by which cascade covers this fragment
 * (Near=red, Medium=green, Low=blue), same idea as the reference Range Engine's CSM debug mode. */
void csm_debug_tint(vec3 rco, float split0, float split1, vec3 incol, out vec3 result)
{
	float viewdist = -rco.z;
	vec3 tint;
	if (viewdist < split0) {
		tint = vec3(1.0, 0.25, 0.25);
	}
	else if (viewdist < split1) {
		tint = vec3(0.25, 1.0, 0.25);
	}
	else {
		tint = vec3(0.25, 0.25, 1.0);
	}
	/* This is a diagnostic view, so keep the cascade color unambiguous instead
	 * of merely tinting the material/light contribution.  The latter can be
	 * washed out by a white material, ambient light, or color management and
	 * makes adjacent cascades look like the same grey shade. */
	result = tint;
}

void shadow_fade(vec3 rco, float fadefac, mat4 shadowpersmat, float shadfac, out float result)
{
	vec4 co = shadow_proj_coord(rco, shadowpersmat);
	vec3 uv = smoothstep(mix(0.5, 0.25, fadefac), 0.5, abs(vec3(0.5) - co.xyz));
	/* result = 1.0 - min(1.0 - shadfac, 1.0 - (uv.x + uv.y + uv.z)); */
	result = mix(shadfac, 1.0, length(uv));
}

/* Shadow Fade for a Sun with cascades. Light-reference cascades are concentric, so the coverage
 * edge is the outer (Low) map: fading against the Near map would whiten Medium/Low entirely.
 * Camera-reference cascades keep the legacy Near-map fade. */
void shadow_fade_csm(vec3 rco, float fadefac, mat4 nearpersmat, mat4 outerpersmat,
                     float referenceLight, float shadfac, out float result)
{
	shadow_fade(rco, fadefac, (referenceLight < 0.5) ? nearpersmat : outerpersmat, shadfac, result);
}

/* Colored shadows. In a lamp's shadow color pass (pass = 1) a Colored Shadows caster outputs the
 * light it lets through: its color blended toward white as it gets more transparent, nothing where
 * it is almost opaque (lead lines of a stained glass). Alpha carries the depth, kept at its nearest
 * by the pass blending (GPU_lamp_shadow_color_begin). alpha < 0: use the surface alpha. */
void shadow_color_output(vec4 surface, vec3 base, float alpha, float glow, float pass, out vec4 result)
{
	if (pass < 0.5) {
		result = surface;
		return;
	}
	float a = clamp((alpha < 0.0) ? surface.a : alpha, 0.0, 1.0);
	/* The tint follows the glass alpha (half transparent = half tinted) and the glass also dims the
	 * light a little: a pure color at full light looked painted on, not seen through glass. */
	vec3 trans = mix(vec3(1.0), clamp(base, 0.0, 1.0), a) * (1.0 - 0.35 * a) * (1.0 - smoothstep(0.9, 1.0, a));
	/* Glow: the target is half float, the light let through may exceed the unshadowed light. */
	result = vec4(trans * (1.0 + max(glow, 0.0)), gl_FragCoord.z);
}

/* Light reaching a receiver through the Colored Shadows casters: the transmittance stored in the
 * lamp's color target where the receiver lies behind the nearest one, white elsewhere. */
vec3 shadow_color_tint_coord(sampler2D colormap, vec4 co)
{
	if (co.x < 0.0 || co.x > 1.0 || co.y < 0.0 || co.y > 1.0 || co.z > 1.0) {
		return vec3(1.0);
	}
	vec4 c = texture2D(colormap, co.xy);
	/* Depth: the farthest caster among the 4 texels the filter blends, cleared texels (1.0) left
	 * out. Seen from the light a pane is a strip a few texels wide (most of all in a Sun cascade):
	 * the filtered alpha mixes its depth with the clear around it and puts the caster behind the
	 * floor it shades, and the nearest texel of a tilted pane would tint the pane itself. */
	vec2 size = vec2(textureSize(colormap, 0));
	ivec2 t = ivec2(floor(co.xy * size - 0.5));
	ivec2 lim = ivec2(size) - 1;
	vec4 d = vec4(texelFetch(colormap, clamp(t, ivec2(0), lim), 0).a,
	              texelFetch(colormap, clamp(t + ivec2(1, 0), ivec2(0), lim), 0).a,
	              texelFetch(colormap, clamp(t + ivec2(0, 1), ivec2(0), lim), 0).a,
	              texelFetch(colormap, clamp(t + ivec2(1, 1), ivec2(0), lim), 0).a);
	d = mix(d, vec4(-1.0), step(vec4(0.9999), d));
	float depth = max(max(d.x, d.y), max(d.z, d.w));
	if (depth < 0.0) {
		return vec3(1.0);
	}
	/* Margin: a glass pane must not catch its own tint (acne, very visible with Glow). Only the half
	 * float error of the stored depth (up to ~0.0005): a Sun cascade spans hundreds of meters, so a
	 * larger margin hides the tint from a floor right behind the glass. */
	return (co.z > depth + 0.0008) ? c.rgb : vec3(1.0);
}

vec3 shadow_color_tint(vec3 rco, vec3 vn, sampler2D colormap, mat4 shadowpersmat, float bias, float slopebias)
{
	return shadow_color_tint_coord(colormap, shadow_proj_coord(rco, vn, shadowpersmat, bias, slopebias));
}

vec3 csm_shadow_color_tint(vec3 rco, vec3 vn, sampler2D colormap,
                           mat4 shadowpersmat, mat4 basepersmat, mat4 lightimat,
                           float referenceLight, float halfSize, float bias, float slopebias)
{
	return shadow_color_tint_coord(
	        colormap,
	        csm_shadow_proj_coord(rco, vn, shadowpersmat, basepersmat,
	                              lightimat, referenceLight, halfSize, bias, slopebias));
}

void shade_shadow_tint(vec3 lcol, vec3 rco, vec3 vn, sampler2D colormap, mat4 shadowpersmat, float bias, float slopebias,
                       out vec3 outcol)
{
	outcol = lcol * shadow_color_tint(rco, vn, colormap, shadowpersmat, bias, slopebias);
}

/* Same for a Sun with cascades: the cascade picked as in shadow_simple_csm, cross-faded over the
 * same band. */
void shade_shadow_tint_csm(vec3 lcol, vec3 rco, vec3 vn,
                           sampler2D colormap0, mat4 shadowpersmat0, float bias0, float slopebias0,
                           sampler2D colormap1, mat4 shadowpersmat1, float bias1, float slopebias1,
                           sampler2D colormap2, mat4 shadowpersmat2, float bias2, float slopebias2,
                           mat4 lightimat, float referenceLight, float split0, float split1, float outerSize,
                           out vec3 outcol)
{
	float viewdist = csm_reference_distance(rco, lightimat, referenceLight);
	float blend0 = (referenceLight < 0.5) ? split0 * 0.1 : 0.0;
	float blend1 = (referenceLight < 0.5) ? split1 * 0.1 : 0.0;
	vec3 tint;
	if (viewdist < split0 - blend0) {
		tint = csm_shadow_color_tint(rco, vn, colormap0, shadowpersmat0, shadowpersmat0,
		                             lightimat, referenceLight, split0, bias0, slopebias0);
	}
	else if (viewdist < split0 + blend0) {
		tint = mix(csm_shadow_color_tint(rco, vn, colormap0, shadowpersmat0, shadowpersmat0,
		                                  lightimat, referenceLight, split0, bias0, slopebias0),
		           csm_shadow_color_tint(rco, vn, colormap1, shadowpersmat1, shadowpersmat0,
		                                  lightimat, referenceLight, split1, bias1, slopebias1),
		           smoothstep(split0 - blend0, split0 + blend0, viewdist));
	}
	else if (viewdist < split1 - blend1) {
		tint = csm_shadow_color_tint(rco, vn, colormap1, shadowpersmat1, shadowpersmat0,
		                             lightimat, referenceLight, split1, bias1, slopebias1);
	}
	else if (viewdist < split1 + blend1) {
		tint = mix(csm_shadow_color_tint(rco, vn, colormap1, shadowpersmat1, shadowpersmat0,
		                                  lightimat, referenceLight, split1, bias1, slopebias1),
		           csm_shadow_color_tint(rco, vn, colormap2, shadowpersmat2, shadowpersmat0,
		                                  lightimat, referenceLight, outerSize, bias2, slopebias2),
		           smoothstep(split1 - blend1, split1 + blend1, viewdist));
	}
	else {
		tint = csm_shadow_color_tint(rco, vn, colormap2, shadowpersmat2, shadowpersmat0,
		                             lightimat, referenceLight, outerSize, bias2, slopebias2);
	}
	outcol = lcol * tint;
}

void shadows_only(float inp, float shadfac, vec3 shadowcolor, out vec3 result)
{
	result = vec3(1.0);

	if (inp > 0.0) {
		result -= (1.0 - shadfac) * (vec3(1.0) - shadowcolor);
	}
}

void shade_sun_texture(vec3 rco, vec3 lampco, sampler2D cookie, vec3 scale, float lodbias, mat4 ilm, out vec4 result)
{
	vec4 co = vec4(((ilm * vec4(rco - lampco, 1.0)).xyz), 1.0);
	result = texture2DProj(cookie, co * vec4(scale, 1.0), lodbias);
}

void shade_light_texture(vec3 rco, sampler2D cookie, vec3 scale, float lodbias, mat4 shadowpersmat, out vec4 result)
{
	vec4 co = shadowpersmat * vec4(rco, 1.0);
	result = texture2DProj(cookie, co * vec4(scale, 1.0), lodbias);
}

void shade_local_texture(vec3 rco, vec3 lampco, sampler2D cookie, vec3 scale, float lodbias, mat4 ilm, out vec4 result)
{
	vec4 co = vec4(normalize((ilm * vec4(rco - lampco, 0.0)).xyz), 1.0);
	co.xy = uv_angular(co.xyz);
	result = texture2DProj(cookie, co * vec4(scale, 1.0), lodbias);
}

void shade_hemi_diffuse(vec3 upcol, vec3 downcol, vec3 lv, vec3 vn, out vec4 result)
{
    result = vec4(mix(downcol, upcol, dot(vn, lv) * 0.5 + 0.5), 1.0);
}

vec4 boxproj(in vec3 v, vec3 wp, vec3 si, vec3 p, float cutoff)
{
	v = normalize(v);
	vec3 emx = si + p;
	vec3 emn = p - si;
	vec3 mx = (emx - wp) / v;
	vec3 mn = (emn - wp) / v;
	
	vec3 mnmx = vec3( (v.x > 0.0) ? mx.x : mn.x, (v.y > 0.0) ? mx.y : mn.y, (v.z > 0.0) ? mx.z : mn.z);

	vec3 pbox = (wp + v * min(min(mnmx.x, mnmx.y), mnmx.z)) - p;

    float mask = float(all(lessThan(wp, emx))) * float(all(greaterThan(wp, emn)));
	return vec4(pbox, mask * smoothstep(cutoff, 1.0, (si * 0.8) / length(p - wp)));
}

void probe_equirect_tex(vec3 vp, vec3 vn, sampler2D tex, float rough,
						vec3 lampco, vec3 size, float cutoff, float lampdist, mat4 ilm, out vec4 result)
{
	vec3 wp = vec3(ilm * vec4(vp, 1.0));
	vec3 wn = normalize(ilm * vec4(vn, 0.0)).xyz;
	vec3 wr = reflect(normalize(wp - ilm[3].xyz), wn);

	vec4 br = boxproj(wr, wp, size * lampdist, vec3(ilm * vec4(lampco, 1.0)), cutoff);
	br.xy = uv_equirectangular(br.xyz);

	result.rgb = mix(vec3(0.5), texture2DLod(tex, br.xy, sqrt(rough) * 9.0).rgb, br.w);
	result.a = br.w;
}

void probe_cube_tex(vec3 vp, vec3 vn, samplerCube tex, float rough,
					vec3 lampco, vec3 size, float cutoff, float lampdist, mat4 ilm, out vec4 result)
{
	vec3 wp = vec3(ilm * vec4(vp, 1.0));
	vec3 wn = normalize(ilm * vec4(vn, 0.0)).xyz;
	vec3 wr = reflect(normalize(wp - ilm[3].xyz), wn);

	vec4 br = boxproj(wr, wp, size * lampdist, vec3(ilm * vec4(lampco, 1.0)), cutoff);

	result.rgb = mix(vec3(0.5), textureCubeLod(tex, br.xyz, sqrt(rough) * 9.0).rgb, br.w);

	result.a = br.w;
}

float interlay(float a, float b)
{
	return (a < 0.5 || b < 0.5) ? 2.0 * a * b : (1.0 - 2.0 * (1.0 - a) * (1.0 - b));
}

vec3 commutative_overlay(vec3 a, vec3 b)
{
	return vec3(interlay(a.r, b.r), interlay(a.g, b.g), interlay(a.b, b.b));
}

void probe_combine(vec4 probe1, vec4 probe2, out vec4 outmirror)
{
	outmirror.rgb = commutative_overlay(probe2.rgb, probe1.rgb);
	outmirror.a = min(probe1.a + probe2.a, 1.0);
}

void shade_init_mirror(out vec4 outval)
{
	outval = vec4(vec3(0.5), 0.0); // gray 50% for overlay blend
}

void shade_exposure_correct(vec3 col, float linfac, float logfac, out vec3 outcol)
{
	outcol = linfac * (1.0 - exp(col * logfac));
}

float get_height_mist(vec3 wpos, mat4 ivm, float mistdist, float miststa, float mistheight, float mistdensity) {

	//mistdensity = unmix(0.0, 1000.0, mistdensity);

	vec3 cpos = ivm[3].xyz - vec3(0.0, 0.0, mistheight);
	wpos.z = min(wpos.z, 1000.0) - mistheight;

	vec3 view = cpos - wpos;

	float fw = dot(vec3(0.0, 0.0, 1.0), wpos);
	float fc = dot(vec3(0.0, 0.0, 1.0), cpos);
	float fv = dot(vec3(0.0, 0.0, 1.0), view);

	float k = clamp(-sign(fc), 0.0, 1.0);

    float h = min((1.0 - 2.0 * k) * fw, 0.0);

	h = -length(view * mistdensity) * ((k * (fw + fc)) - h * h / abs(fv));

	// set start and end of fog
	float fog = clamp((h - miststa) / (mistdist), 0.0, 1.0);
	float res = clamp(1.0 - exp2(-fog * mistdensity), 0.0, 1.0);
	return smoothstep(0.0, 0.7, res);
}

void shade_mist_factor(vec3 coH, vec3 co, mat4 ivm, float enable,
		float miststa, float mistdist, float mistheight, float mistdensity, float misttype, float misi, out float outfac)
{
	if (enable == 1.0) {
		float fac, zcor;

		zcor = (gl_ProjectionMatrix[3][3] == 0.0) ? length(co) : -co[2];
		fac = clamp((zcor - miststa) / mistdist, 0.0, 1.0);

		if (misttype == 0.0) fac *= fac; // QUADRATIC
		else if (misttype == 1.0);
		else if (misttype == 2.0) fac = sqrt(fac);
		else fac = get_height_mist(coH, ivm, mistdist, miststa, mistheight, mistdensity);

		outfac = 1.0 - (1.0 - fac) * (1.0 - misi);
	}
	else {
		outfac = 0.0;
	}
}

void shade_mix_mist_atmospheric(float fac, float hi, vec4 col, vec4 hor, vec4 zen, vec4 nad, vec3 sunDir, float sunSize, out vec4 outcol)
{
    float sunHeight = clamp(dot(sunDir, vec3(0.0, 0.0, 1.0)) + 0.1, 0.0, 0.9);
    vec3 fog = (sunSize > 0.0) ? pow(mix(hor.zyx, hor.xyz, sunHeight), vec3(1.0 / 2.2)) : hor.xyz;

    float fd = -(fac * fac * 10.0);

	vec3 atm = fog * (1.0 - clamp(pow(vec3(2.71828), zen.rgb * fd), 0.0, 1.0));
	atm += clamp(pow(vec3(2.71828), nad.rgb * fd), 0.0, 1.0) * col.rgb;
	fog = mix(fog, atm, unmix(5.0, 100.0, hi));

	outcol = vec4(mix(col.rgb, fog * sunHeight, fac), col.a);
}

void shade_world_mix(vec3 hor, vec4 col, out vec4 outcol)
{
	float fac = clamp(col.a, 0.0, 1.0);
	outcol = vec4(mix(hor, col.rgb, fac), col.a);
}

void shade_alpha_opaque(vec4 col, out vec4 outcol)
{
	outcol = vec4(col.rgb, 1.0);
}

void shade_alpha_obcolor(vec4 col, vec4 obcol, out vec4 outcol)
{
	outcol = vec4(col.rgb, col.a * obcol.a);
}

/*********** ATTACHMENT EXTRAS ***************/

void shade_gbuffer0(vec3 vn, float metal, float rough, float spec, float blend, float alpha, out vec4 outcol)
{
	// avoid_objects_with_transparency
    if (alpha < 0.99) { return; }

    // encode_normals_octahedron
    outcol.xy = vn.xy * (1.0 / (abs(vn.x) + abs(vn.y) + abs(vn.z)));

    if (vn.z <= 0.0)
        outcol.xy = ((1.0 - abs(outcol.yx)) * vec2((vn.x >= 0.0) ? 1.0 : -1.0, (vn.y >= 0.0) ? 1.0 : -1.0));

    outcol.b = min(0.99, metal) + floor(255.0 * rough);
    outcol.a = min(0.99, spec) + floor(255.0 * blend);
}

/*********** NEW SHADER UTILITIES **************/

float fresnel_dielectric_0(float eta)
{
	/* compute fresnel reflactance at normal incidence => cosi = 1.0 */
	float A = (eta - 1.0) / (eta + 1.0);

	return A * A;
}

float fresnel_dielectric_cos(float cosi, float eta)
{
	/* compute fresnel reflectance without explicitly computing
	 * the refracted direction */
	float c = abs(cosi);
	float g = eta * eta - 1.0 + c * c;
	float result;

	if (g > 0.0) {
		g = sqrt(g);
		float A = (g - c) / (g + c);
		float B = (c * (g + c) - 1.0) / (c * (g - c) + 1.0);
		result = 0.5 * A * A * (1.0 + B * B);
	}
	else {
		result = 1.0;  /* TIR (no refracted component) */
	}

	return result;
}

float fresnel_dielectric(vec3 Incoming, vec3 Normal, float eta)
{
	/* compute fresnel reflectance without explicitly computing
	 * the refracted direction */
	return fresnel_dielectric_cos(dot(Incoming, Normal), eta);
}

void generated_from_orco(vec3 orco, out vec3 generated)
{
	generated = orco * 0.5 + vec3(0.5);
}

int floor_to_int(float x)
{
	return int(floor(x));
}

int quick_floor(float x)
{
	return int(x) - ((x < 0.0) ? 1 : 0);
}

#ifdef BIT_OPERATIONS
float integer_noise(int n)
{
	int nn;
	n = (n + 1013) & 0x7fffffff;
	n = (n >> 13) ^ n;
	nn = (n * (n * n * 60493 + 19990303) + 1376312589) & 0x7fffffff;
	return 0.5 * (float(nn) / 1073741824.0);
}

uint hash(uint kx, uint ky, uint kz)
{
#define rot(x, k) (((x) << (k)) | ((x) >> (32 - (k))))
#define final(a, b, c) \
{ \
	c ^= b; c -= rot(b, 14); \
	a ^= c; a -= rot(c, 11); \
	b ^= a; b -= rot(a, 25); \
	c ^= b; c -= rot(b, 16); \
	a ^= c; a -= rot(c, 4);  \
	b ^= a; b -= rot(a, 14); \
	c ^= b; c -= rot(b, 24); \
}
	// now hash the data!
	uint a, b, c, len = 3u;
	a = b = c = 0xdeadbeefu + (len << 2u) + 13u;

	c += kz;
	b += ky;
	a += kx;
	final (a, b, c);

	return c;
#undef rot
#undef final
}

uint hash(int kx, int ky, int kz)
{
	return hash(uint(kx), uint(ky), uint(kz));
}

float bits_to_01(uint bits)
{
	return (float(bits) / 4294967295.0);
}

float cellnoise(vec3 p)
{
	int ix = quick_floor(p.x);
	int iy = quick_floor(p.y);
	int iz = quick_floor(p.z);

	return bits_to_01(hash(uint(ix), uint(iy), uint(iz)));
}

vec3 cellnoise_color(vec3 p)
{
	float r = cellnoise(p);
	float g = cellnoise(vec3(p.y, p.x, p.z));
	float b = cellnoise(vec3(p.y, p.z, p.x));

	return vec3(r, g, b);
}
#endif  // BIT_OPERATIONS

float floorfrac(float x, out int i)
{
	i = floor_to_int(x);
	return x - float(i);
}


/* Principled BSDF operations */

float sqr(float a)
{
	return a*a;
}

float schlick_fresnel(float u)
{
	float m = clamp(1.0 - u, 0.0, 1.0);
	float m2 = m * m;
	return m2 * m2 * m; // pow(m,5)
}

float GTR1(float NdotH, float a)
{
	if (a >= 1.0) {
		return M_1_PI;
	}

	a = max(a, 0.001);
	float a2 = a*a;
	float t = 1.0 + (a2 - 1.0) * NdotH*NdotH;
	return (a2 - 1.0) / (M_PI * log(a2) * t);
}

float GTR2(float NdotH, float a)
{
	float a2 = a*a;
	float t = 1.0 + (a2 - 1.0) * NdotH*NdotH;
	return a2 / (M_PI * t*t);
}

float GTR2_aniso(float NdotH, float HdotX, float HdotY, float ax, float ay)
{
	return 1.0 / (M_PI * ax*ay * sqr(sqr(HdotX / ax) + sqr(HdotY / ay) + NdotH*NdotH));
}

float smithG_GGX(float NdotV, float alphaG)
{
	float a = alphaG*alphaG;
	float b = NdotV*NdotV;
	return 1.0 / (NdotV + sqrt(a + b - a * b));
}

vec3 rotate_vector(vec3 p, vec3 n, float theta) {
	return (
	           p * cos(theta) + cross(n, p) *
	           sin(theta) + n * dot(p, n) *
	           (1.0 - cos(theta))
	       );
}


/*********** NEW SHADER NODES ***************/

/* Loop over every fixed-function slot RAS_Rasterizer::ProcessLighting() can fill (GL's 8 lights;
 * disabled slots are zeroed in RAS_OpenGLRasterizer::DisableLight). Only the first
 * NUM_SHADOW_LIGHTS get a shadow map -- keep that in sync with GPU_MATERIAL_NUM_SHADOW_LAMPS
 * (GPU_material.h) and RAS_Rasterizer::GPU_SHADOW_LAMPS_COUNT. */
#define NUM_LIGHTS 8
#define NUM_SHADOW_LIGHTS 4

#ifdef USE_CORE_PROFILE
/* Core/GLES3 (Web) has no gl_LightSource: RAS_OpenGLLight computes the same per-slot values
 * (eye space) and GPU_material_bind_scene_lights() uploads them here, same field names. */
struct SceneLightSource {
	vec4 position;
	vec4 diffuse;
	vec4 specular;
	vec4 halfVector;
	vec3 spotDirection;
	float spotExponent;
	float spotCutoff;
	float spotCosCutoff;
	float constantAttenuation;
	float linearAttenuation;
	float quadraticAttenuation;
};
uniform SceneLightSource unflightsource[NUM_LIGHTS];
#define SCENE_LIGHT(i) unflightsource[i]
#else
#define SCENE_LIGHT(i) gl_LightSource[i]
#endif

/* Per-scene-light shadow data for the light loop in node_bsdf_principled() (SCENE_LIGHT(i)).
 * Indices line up with that same slot i -- bound manually by RAS_Rasterizer/BL_BlenderShader
 * (GPU_material_bind_shadow_lamps), not by the GPUNodeLink material graph like the legacy
 * (non-node) material path uses. unfshadowenabled defaults to 0 (no shadow) for any material
 * whose shader never gets these set, so this is safe even if a given draw call doesn't bind them. */
uniform sampler2DShadow unfshadowmap[NUM_SHADOW_LIGHTS];
uniform mat4 unfshadowpersmat[NUM_SHADOW_LIGHTS];
uniform vec2 unfshadowbias[NUM_SHADOW_LIGHTS]; /* x = bias, y = slopebias, per GPULamp */
uniform float unfshadowenabled[NUM_SHADOW_LIGHTS]; /* 0 off, 1 Sun/Spot, 2 Point */
uniform vec4 unfshadowpoint[NUM_SHADOW_LIGHTS]; /* x = clip start, y = clip end, z = Point: 1 / face size, Sun/Spot: 1 ortho */
/* Lamp shadow filter of slot i: x = 0-2 plain (none/clip/dither), 4 PCSS (3 PCF, unused); y = samples, z = soft, w = soft / frustum. */
uniform vec4 unfshadowfilter[NUM_SHADOW_LIGHTS];
/* Colored shadows of slot i (GPU_lamp_shadow_color_*), used when unfshadowcolored[i] > 0.5. */
#ifndef NO_SHADOW_COLOR
uniform sampler2D unfshadowcolor[NUM_SHADOW_LIGHTS];
uniform float unfshadowcolored[NUM_SHADOW_LIGHTS];
#endif

/* Web and Android (GLSL ES), without cascades or PCSS: the shadow coordinates are worked out once for slot i and only
 * the read picks the map. The desktop version below repeats the whole lookup for each slot, and a mobile GPU pays for
 * that code even with one lamp (Adreno 660: the water surface went from ~9 to ~24 FPS). */
#if defined(GL_ES) && !defined(SHADOW_CSM) && !defined(SHADOW_PCSS)
#  define SCENE_SHADOW_SHARED
/* One read of the shadow map of slot i. */
float scene_shadow_tap(int i, vec4 co)
{
	if (i == 0) {
		return shadow2DProj(unfshadowmap[0], co).x;
	}
	if (i == 1) {
		return shadow2DProj(unfshadowmap[1], co).x;
	}
	if (i == 2) {
		return shadow2DProj(unfshadowmap[2], co).x;
	}
	return shadow2DProj(unfshadowmap[3], co).x;
}
#endif

/* Point lamp shadow from a 3x2 atlas of cube faces (+X -X +Y; -Y +Z -Z), lightmat = view to light
 * space. Face axes match gpu_point_face_rot[] in gpu_material.c. False: nothing to read, lit. */
bool shadow_point_coord(vec3 rco, vec3 vn, mat4 lightmat, vec2 bias, vec4 point, float inp,
                        out vec2 base, out vec2 tile, out float depth)
{
	base = tile = vec2(0.0);
	depth = 0.0;
	if (inp <= 0.0) {
		return false;
	}
	vec3 p = (lightmat * vec4(rco, 1.0)).xyz;
	vec3 n = mat3(lightmat) * vn;
	vec3 a = abs(p);
	float dist = max(a.x, max(a.y, a.z));
	/* Normal offset of ~1.5 texels at this distance, plus the lamp's slope bias. */
	p += n * (dist * 3.0 * point.z + bias.y);

	vec3 c;
	float face;
	a = abs(p);
	if (a.x >= a.y && a.x >= a.z) {
		face = (p.x > 0.0) ? 0.0 : 1.0;
		c = (p.x > 0.0) ? vec3(-p.y, p.z, -p.x) : vec3(p.y, p.z, p.x);
	}
	else if (a.y >= a.z) {
		face = (p.y > 0.0) ? 2.0 : 3.0;
		c = (p.y > 0.0) ? vec3(p.x, p.z, -p.y) : vec3(-p.x, p.z, p.y);
	}
	else {
		face = (p.z > 0.0) ? 4.0 : 5.0;
		c = (p.z > 0.0) ? vec3(-p.x, p.y, -p.z) : vec3(p.x, p.y, p.z);
	}

	float d = -c.z;
	float n0 = point.x, f0 = point.y;
	if (d <= n0 || d >= f0) {
		return false;
	}
	base = c.xy / d * 0.5 + 0.5;
	tile = vec2(mod(face, 3.0), floor(face / 3.0));

	d -= bias.x;
	depth = 0.5 * ((f0 + n0) / (f0 - n0) - 2.0 * f0 * n0 / ((f0 - n0) * d)) + 0.5;
	return true;
}

/* Soft edge: 3x3 taps one texel apart, each a bilinear compare. Every tap stays inside the
 * tile so filtering never reads a neighbour face. */
vec2 shadow_point_uv(vec2 base, vec2 tile, int x, int y, vec4 point)
{
	vec2 uv = clamp(base + vec2(float(x), float(y)) * point.z, vec2(point.z), vec2(1.0 - point.z));
	return (uv + tile) / vec2(3.0, 2.0);
}

float shadow_point(vec3 rco, vec3 vn, sampler2DShadow shadowmap, mat4 lightmat, vec2 bias, vec4 point, float inp)
{
	vec2 base, tile;
	float depth, sum = 0.0;
	if (!shadow_point_coord(rco, vn, lightmat, bias, point, inp, base, tile, depth)) {
		return 1.0;
	}
	for (int x = -1; x <= 1; x++) {
		for (int y = -1; y <= 1; y++) {
			sum += shadow2DProj(shadowmap, vec4(shadow_point_uv(base, tile, x, y, point), depth, 1.0)).x;
		}
	}
	return sum / 9.0;
}

#ifdef SCENE_SHADOW_SHARED
/* shadow_point() of the lamp in slot i. */
float scene_shadow_point(vec3 rco, vec3 vn, int i, mat4 lightmat, vec2 bias, vec4 point, float inp)
{
	vec2 base, tile;
	float depth, sum = 0.0;
	if (!shadow_point_coord(rco, vn, lightmat, bias, point, inp, base, tile, depth)) {
		return 1.0;
	}
	for (int x = -1; x <= 1; x++) {
		for (int y = -1; y <= 1; y++) {
			sum += scene_shadow_tap(i, vec4(shadow_point_uv(base, tile, x, y, point), depth, 1.0));
		}
	}
	return sum / 9.0;
}
#endif

/* shadow_point() for the BI material path (shade_one_light). */
void shadow_point_bi(vec3 rco, vec3 vn, sampler2DShadow shadowmap, mat4 lightmat, float bias, float slopebias,
                     vec4 point, float inp, out float result)
{
	result = shadow_point(rco, vn, shadowmap, lightmat, vec2(bias, slopebias), point, inp);
}

/* Sun/Spot shadow of a scene-light slot with the lamp's own filter (shadow_simple/shadow_pcf/shadow_pcss). */
float scene_shadow_filtered(vec3 rco, vec3 vn, sampler2DShadow shadowmap, mat4 persmat, vec2 bias, vec4 filt, vec4 clip, float inp)
{
	if (inp <= 0.0) {
		return 1.0;
	}
	vec4 co = shadow_proj_coord(rco, vn, persmat, bias.x, bias.y);
	if (!shadow_visibility(co)) {
		return 1.0;
	}
#ifdef SHADOW_PCSS
	if (filt.x > 3.5) {
		return test_shadow_pcss(shadowmap, co, filt.y, filt.z, filt.w,
		                        (clip.z > 0.5) ? shadow_ortho_scale(persmat) : clip.xyz);
	}
#endif
	if (filt.x > 2.5) {
		return shadow_pcf_poisson(shadowmap, co, filt.y, filt.w);
	}
	return test_shadow_simple(shadowmap, co, filt.x);
}

#ifdef SHADOW_CSM
/* Cascaded sun of the light loop: only the first CSM sun among the slots (unfshadowenabled = 3).
 * Its inner map stays in unfshadowmap[i]; the two outer cascades come here (GPU_material_bind_shadow_lamps). */
uniform sampler2DShadow unfcsmmap0;
uniform sampler2DShadow unfcsmmap1;
uniform mat4 unfcsmpersmat[2];
uniform vec4 unfcsmbias;   /* cascade 0 bias, slope; cascade 1 bias, slope */
uniform mat4 unfcsmimat;   /* lamp dynimat */
uniform vec4 unfcsmsplit;  /* reference, split 0, split 1, outer size */
uniform vec4 unfcsmfilter; /* filter type as in shade_one_light (4 = PCSS), samples, soft */

float scene_shadow_csm(vec3 rco, vec3 vn, sampler2DShadow shadowmap, mat4 persmat, vec2 bias, float inp)
{
	float result;
	shadow_simple_csm(rco, vn, shadowmap, persmat, bias.x, bias.y,
	                  unfcsmmap0, unfcsmpersmat[0], unfcsmbias.x, unfcsmbias.y,
	                  unfcsmmap1, unfcsmpersmat[1], unfcsmbias.z, unfcsmbias.w,
	                  unfcsmimat, unfcsmsplit.x, unfcsmsplit.y, unfcsmsplit.z, unfcsmsplit.w,
	                  unfcsmfilter.x, unfcsmfilter.yz, 0.0, inp, result);
	return result;
}
#endif

/* Shadow factor of scene-light slot i. GLSL ES 3.00 only allows constant indices into sampler
 * arrays, so the loop index can't reach unfshadowmap[] directly. */
#ifdef SCENE_SHADOW_SHARED
float scene_light_shadow(int i, vec3 rco, vec3 vn, float inp)
{
	float enabled = unfshadowenabled[i];
	if (inp <= 0.0 || enabled < 0.5) {
		return 1.0;
	}
	if (enabled > 1.5) {
		return scene_shadow_point(rco, vn, i, unfshadowpersmat[i], unfshadowbias[i], unfshadowpoint[i], inp);
	}
	vec4 co = shadow_proj_coord(rco, vn, unfshadowpersmat[i], unfshadowbias[i].x, unfshadowbias[i].y);
	if (!shadow_visibility(co)) {
		return 1.0;
	}
	float s = scene_shadow_tap(i, co);
	float type = unfshadowfilter[i].x;
	return (type == 1.0) ? step(0.6, s) : (type == 2.0) ? dither(s) : s;
}
#else
float scene_light_shadow(int i, vec3 rco, vec3 vn, float inp)
{
	float shadowfac = 1.0;
#ifdef SHADOW_CSM
	if (i == 0 && unfshadowenabled[0] > 2.5) {
		shadowfac = scene_shadow_csm(rco, vn, unfshadowmap[0], unfshadowpersmat[0], unfshadowbias[0], inp);
	}
	else
#endif
	if (i == 0 && unfshadowenabled[0] > 1.5) {
		shadowfac = shadow_point(rco, vn, unfshadowmap[0], unfshadowpersmat[0], unfshadowbias[0],
		                         unfshadowpoint[0], inp);
	}
	else if (i == 0 && unfshadowenabled[0] > 0.5) {
		shadowfac = scene_shadow_filtered(rco, vn, unfshadowmap[0], unfshadowpersmat[0], unfshadowbias[0],
		                                  unfshadowfilter[0], unfshadowpoint[0], inp);
	}
#ifdef SHADOW_CSM
	else if (i == 1 && unfshadowenabled[1] > 2.5) {
		shadowfac = scene_shadow_csm(rco, vn, unfshadowmap[1], unfshadowpersmat[1], unfshadowbias[1], inp);
	}
#endif
	else if (i == 1 && unfshadowenabled[1] > 1.5) {
		shadowfac = shadow_point(rco, vn, unfshadowmap[1], unfshadowpersmat[1], unfshadowbias[1],
		                         unfshadowpoint[1], inp);
	}
	else if (i == 1 && unfshadowenabled[1] > 0.5) {
		shadowfac = scene_shadow_filtered(rco, vn, unfshadowmap[1], unfshadowpersmat[1], unfshadowbias[1],
		                                  unfshadowfilter[1], unfshadowpoint[1], inp);
	}
#ifdef SHADOW_CSM
	else if (i == 2 && unfshadowenabled[2] > 2.5) {
		shadowfac = scene_shadow_csm(rco, vn, unfshadowmap[2], unfshadowpersmat[2], unfshadowbias[2], inp);
	}
#endif
	else if (i == 2 && unfshadowenabled[2] > 1.5) {
		shadowfac = shadow_point(rco, vn, unfshadowmap[2], unfshadowpersmat[2], unfshadowbias[2],
		                         unfshadowpoint[2], inp);
	}
	else if (i == 2 && unfshadowenabled[2] > 0.5) {
		shadowfac = scene_shadow_filtered(rco, vn, unfshadowmap[2], unfshadowpersmat[2], unfshadowbias[2],
		                                  unfshadowfilter[2], unfshadowpoint[2], inp);
	}
#ifdef SHADOW_CSM
	else if (i == 3 && unfshadowenabled[3] > 2.5) {
		shadowfac = scene_shadow_csm(rco, vn, unfshadowmap[3], unfshadowpersmat[3], unfshadowbias[3], inp);
	}
#endif
	else if (i == 3 && unfshadowenabled[3] > 1.5) {
		shadowfac = shadow_point(rco, vn, unfshadowmap[3], unfshadowpersmat[3], unfshadowbias[3],
		                         unfshadowpoint[3], inp);
	}
	else if (i == 3 && unfshadowenabled[3] > 0.5) {
		shadowfac = scene_shadow_filtered(rco, vn, unfshadowmap[3], unfshadowpersmat[3], unfshadowbias[3],
		                                  unfshadowfilter[3], unfshadowpoint[3], inp);
	}
	return shadowfac;
}
#endif

/* Colored shadows tint of scene-light slot i (white without Colored Shadows casters). */
vec3 scene_light_shadow_tint(int i, vec3 rco, vec3 vn)
{
#ifndef NO_SHADOW_COLOR
	if (i == 0 && unfshadowcolored[0] > 0.5) {
		return shadow_color_tint(rco, vn, unfshadowcolor[0], unfshadowpersmat[0], unfshadowbias[0].x, unfshadowbias[0].y);
	}
	else if (i == 1 && unfshadowcolored[1] > 0.5) {
		return shadow_color_tint(rco, vn, unfshadowcolor[1], unfshadowpersmat[1], unfshadowbias[1].x, unfshadowbias[1].y);
	}
	else if (i == 2 && unfshadowcolored[2] > 0.5) {
		return shadow_color_tint(rco, vn, unfshadowcolor[2], unfshadowpersmat[2], unfshadowbias[2].x, unfshadowbias[2].y);
	}
	else if (i == 3 && unfshadowcolored[3] > 0.5) {
		return shadow_color_tint(rco, vn, unfshadowcolor[3], unfshadowpersmat[3], unfshadowbias[3].x, unfshadowbias[3].y);
	}
#endif
	return vec3(1.0);
}

/* IES Texture node of the lamp in slot i (GPU_material_bind_scene_lights, GPU_lamp_ies_slot):
 * x = atlas band + 1 (0 = none), y = Strength; the lamp's X, Y, Z axes in view space. One band per profile,
 * horizontal angle along s (wraps), vertical angle along t. */
#define IES_PROFILES 16.0
#define IES_BAND 32.0
#ifndef NO_LAMP_IES
uniform vec4 unfiesinfo[NUM_LIGHTS];
uniform vec3 unfiesaxes[NUM_LIGHTS * 3];
uniform sampler2D unfiesatlas;

/* d: emission direction (light to surface) in view space; angles as svm_node_ies in Cycles. */
float scene_light_ies(int i, vec3 d)
{
	vec3 v = normalize(vec3(dot(d, unfiesaxes[i * 3]), dot(d, unfiesaxes[i * 3 + 1]), dot(d, unfiesaxes[i * 3 + 2])));
	float v_angle = acos(clamp(-v.z, -1.0, 1.0));
	float h_angle = atan(v.x, v.y) + M_PI;
	float band = unfiesinfo[i].x - 1.0;
	float t = (band * IES_BAND + clamp(v_angle / M_PI * IES_BAND, 0.5, IES_BAND - 0.5)) / (IES_PROFILES * IES_BAND);
	return unfiesinfo[i].y * textureLod(unfiesatlas, vec2(h_angle / (2.0 * M_PI), t), 0.0).r;
}
#endif

/* Direction to scene-light slot i and its attenuation (distance + spot cone), shared by every BSDF
 * with a light loop. I is the fragment's view-space position. Returns false for a disabled slot. */
bool scene_light_dir(int i, vec3 I, out vec3 l, out float atten)
{
	l = vec3(0.0, 0.0, 1.0);
	atten = 1.0;
	if (SCENE_LIGHT(i).diffuse.rgb == vec3(0.0) && SCENE_LIGHT(i).specular.rgb == vec3(0.0)) {
		return false;
	}

	/* position.w == 0: directional (Sun), position.xyz is already the direction to the light.
	 * w == 1: Point/Spot, position.xyz is the light position in view space. */
	vec4 light_position_world = SCENE_LIGHT(i).position;
	if (light_position_world.w == 0.0) {
		l = normalize(light_position_world.xyz);
	}
	else {
		vec3 light_vec = light_position_world.xyz - I;
		float light_dist = length(light_vec);
		l = light_vec / max(light_dist, 0.0001);
		atten = 1.0 / (SCENE_LIGHT(i).constantAttenuation +
		               SCENE_LIGHT(i).linearAttenuation * light_dist +
		               SCENE_LIGHT(i).quadraticAttenuation * light_dist * light_dist);
		if (SCENE_LIGHT(i).spotCutoff < 179.0) {
			float spotcos = dot(-l, normalize(SCENE_LIGHT(i).spotDirection));
			/* Cycles' spot_attenuation, not GL's pow(cos, exponent) (which shrinks a wide cone to a narrow spot).
			 * The rasterizer sends spotExponent = 128 * Spot Blend. */
			float spotcut = SCENE_LIGHT(i).spotCosCutoff;
			float spotsmooth = (1.0 - spotcut) * SCENE_LIGHT(i).spotExponent / 128.0;
			atten *= (spotcos <= spotcut) ? 0.0 :
			         (spotsmooth > 0.0) ? smoothstep(0.0, 1.0, (spotcos - spotcut) / spotsmooth) : 1.0;
		}
#ifndef NO_LAMP_IES
		if (unfiesinfo[i].x > 0.0) {
			atten *= scene_light_ies(i, -l);
		}
#endif
	}
	return true;
}

/* Attenuation times shadow map of slot i (see scene_light_shadow). */
float scene_light_visibility(int i, vec3 I, vec3 N, float NdotL, float atten)
{
	if (i < NUM_SHADOW_LIGHTS) {
		atten *= scene_light_shadow(i, I, N, NdotL);
	}
	return atten;
}

vec3 scene_view_vector(vec3 I)
{
	return (gl_ProjectionMatrix[3][3] == 0.0) ? -normalize(I) : vec3(0.0, 0.0, 1.0);
}

/* bsdfs */

void node_bsdf_diffuse_ambient(vec4 color, float roughness, vec3 N, vec3 I, vec3 ambient, out vec4 result)
{
	/* ambient light from the World color */
	vec3 L = ambient;

	for (int i = 0; i < NUM_LIGHTS; i++) {
		vec3 l;
		float atten;
		if (!scene_light_dir(i, I, l, atten)) {
			continue;
		}
		float NdotL = max(dot(N, l), 0.0);
		L += SCENE_LIGHT(i).diffuse.rgb * NdotL * scene_light_visibility(i, I, N, NdotL, atten);
	}

	result = vec4(L * color.rgb, color.a);
}

/* Native SSGI companion. `direct` deliberately excludes the World ambient term: it is a source
 * for nearby screen-space bounces, while `result`/`linear` keep the material's normal lighting. */
void node_bsdf_diffuse_ambient_ssgi(vec4 color, float emit, float roughness, vec3 N, vec3 I, vec3 ambient,
                                    out vec4 result, out vec4 ssgi_normal, out vec4 ssgi_albedo,
                                    out vec4 ssgi_direct, out vec4 ssgi_linear)
{
	vec3 direct = vec3(0.0);
	for (int i = 0; i < NUM_LIGHTS; i++) {
		vec3 l;
		float atten;
		if (!scene_light_dir(i, I, l, atten)) {
			continue;
		}
		float NdotL = max(dot(N, l), 0.0);
		direct += SCENE_LIGHT(i).diffuse.rgb * NdotL * scene_light_visibility(i, I, N, NdotL, atten);
	}
	/* The legacy material Emit slider is radiance, not diffuse irradiance.  Keep it
	 * separate from color so the SSGI source is not tinted a second time by the
	 * receiver's albedo in the filter. */
	vec3 emission = max(color.rgb * emit, vec3(0.0));
	vec3 linear = (ambient + direct) * color.rgb + emission;
	result = vec4(linear, color.a);
	/* Packed [0, 1]: this attachment is RGBA8 to save SSGI framebuffer memory. */
	ssgi_normal = vec4(normalize(N) * 0.5 + 0.5, 1.0);
	ssgi_albedo = vec4(clamp(color.rgb, 0.0, 1.0), 1.0);
	ssgi_direct = vec4(max(direct * color.rgb, vec3(0.0)) + emission, 1.0);
	ssgi_linear = vec4(linear, color.a);
}

/* Diffuse BSDF node: same as above without Emit (the node has only Color, Roughness and Normal
 * sockets, and GPU_stack_link maps them in order onto the first parameters). */
void node_bsdf_diffuse_ambient_ssgi_node(vec4 color, float roughness, vec3 N, vec3 I, vec3 ambient,
                                         out vec4 result, out vec4 ssgi_normal, out vec4 ssgi_albedo,
                                         out vec4 ssgi_direct, out vec4 ssgi_linear)
{
	node_bsdf_diffuse_ambient_ssgi(color, 0.0, roughness, N, I, ambient, result, ssgi_normal, ssgi_albedo,
	                               ssgi_direct, ssgi_linear);
}

void node_bsdf_diffuse(vec4 color, float roughness, vec3 N, out vec4 result)
{
	/* used by BSDFs without their own GLSL approximation (no fragment position: lights as Sun) */
	vec3 L = vec3(0.2);
	for (int i = 0; i < NUM_LIGHTS; i++) {
		L += SCENE_LIGHT(i).diffuse.rgb * max(dot(N, SCENE_LIGHT(i).position.xyz), 0.0);
	}
	result = vec4(L * color.rgb, color.a);
}

void node_bsdf_glossy(vec4 color, float roughness, vec3 N, vec3 I, vec3 ambient,
                      vec4 env_mirror, vec4 env_diffuse, float env_on, out vec4 result)
{
	roughness = specular_aa_roughness(N, roughness);
	/* reflected World environment (roughness-blurred), or the World color as ambient without one */
	vec3 L = (env_on > 0.5) ? env_mirror.rgb : ambient;

	vec3 V = scene_view_vector(I);
	float NdotV = max(dot(N, V), 1e-4);
	float a = max(sqr(roughness), sqr(RANGE_SPEC_MIN_ROUGHNESS));
	float roughg = sqr(roughness * 0.5 + 0.5);

	for (int i = 0; i < NUM_LIGHTS; i++) {
		vec3 l;
		float atten;
		if (!scene_light_dir(i, I, l, atten)) {
			continue;
		}
		float NdotL = dot(N, l);
		if (NdotL <= 0.0) {
			continue;
		}
		/* GGX like the Principled specular, white fresnel (Cycles' Glossy has none) */
		vec3 H = normalize(l + V);
		float bsdf = GTR2(max(dot(N, H), 0.0), a) * smithG_GGX(NdotL, roughg) * smithG_GGX(NdotV, roughg);
		L += SCENE_LIGHT(i).specular.rgb * bsdf * NdotL * scene_light_visibility(i, I, N, NdotL, atten);
	}

	result = vec4(L * color.rgb, color.a);
}

void node_bsdf_anisotropic(
        vec4 color, float roughness, float anisotropy, float rotation, vec3 N, vec3 T,
        vec3 I, vec3 ambient, vec4 env_mirror, vec4 env_diffuse, float env_on,
        out vec4 result)
{
	/* World reflection like the Glossy (isotropic), plus anisotropic GGX highlights from the scene
	 * lights with Cycles' roughness split and tangent rotation. */
	vec3 L = (env_on > 0.5) ? env_mirror.rgb : ambient;

	vec3 X = T - N * dot(N, T);
	X = (dot(X, X) > 1e-8) ? normalize(X) : normalize(cross(N, abs(N.x) < 0.9 ? vec3(1.0, 0.0, 0.0) : vec3(0.0, 1.0, 0.0)));
	vec3 Y = cross(N, X);
	if (rotation != 0.0) {
		float ang = 2.0 * M_PI * rotation;
		vec3 Xr = X * cos(ang) + Y * sin(ang);
		Y = cross(N, Xr);
		X = Xr;
	}

	float a = max(sqr(roughness), sqr(RANGE_SPEC_MIN_ROUGHNESS));
	float an = clamp(anisotropy, -0.99, 0.99);
	float ax, ay;
	if (an < 0.0) {
		ax = a / (1.0 + an);
		ay = a * (1.0 + an);
	}
	else {
		ax = a * (1.0 - an);
		ay = a / (1.0 - an);
	}
	ax = max(ax, 0.001);
	ay = max(ay, 0.001);

	vec3 V = scene_view_vector(I);
	float NdotV = max(dot(N, V), 1e-4);
	float roughg = sqr(roughness * 0.5 + 0.5);

	for (int i = 0; i < NUM_LIGHTS; i++) {
		vec3 l;
		float atten;
		if (!scene_light_dir(i, I, l, atten)) {
			continue;
		}
		float NdotL = dot(N, l);
		if (NdotL <= 0.0) {
			continue;
		}
		vec3 H = normalize(l + V);
		float bsdf = GTR2_aniso(max(dot(N, H), 0.0), dot(H, X), dot(H, Y), ax, ay) *
		             smithG_GGX(NdotL, roughg) * smithG_GGX(NdotV, roughg);
		L += SCENE_LIGHT(i).specular.rgb * bsdf * NdotL * scene_light_visibility(i, I, N, NdotL, atten);
	}

	result = vec4(L * color.rgb, color.a);
}

/* Tangent node (world space), orthogonalized against the normal like Cycles. */
vec3 tangent_orthogonalize(vec3 N, vec3 t)
{
	vec3 c = cross(t, N);
	return (dot(c, c) > 1e-12) ? cross(N, normalize(c)) : vec3(0.0);
}

void node_tangent(vec3 N, vec3 orco, float axis, mat4 obmat, mat4 viewinvmat, out vec3 T)
{
	vec3 d = orco * 0.5; /* generated coordinates minus 0.5 */
	vec3 t;
	if (axis < 0.5) {
		t = vec3(0.0, -d.z, d.y);
	}
	else if (axis < 1.5) {
		t = vec3(-d.z, 0.0, d.x);
	}
	else {
		t = vec3(-d.y, d.x, 0.0);
	}
	t = (obmat * vec4(t, 0.0)).xyz;
	T = tangent_orthogonalize(normalize((viewinvmat * vec4(N, 0.0)).xyz), t);
}

void node_tangentmap(vec3 N, vec4 attr_tangent, mat4 viewinvmat, out vec3 T)
{
	vec3 nw = normalize((viewinvmat * vec4(N, 0.0)).xyz);
	T = tangent_orthogonalize(nw, (viewinvmat * vec4(attr_tangent.xyz, 0.0)).xyz);
}

/* Light transmitted through glass/refraction: World environment when there is one, else the
 * World color. Used when there is no screen copy (solid blend mode, viewport, probe capture). */
vec3 glass_transmitted(vec3 ambient, vec4 env_diffuse, float env_on)
{
	return (env_on > 0.5) ? env_diffuse.rgb : ambient;
}

/* Screen-space refraction: the copy of the scene made after the solid pass, read along the
 * refracted view ray bent through a fixed thickness and projected back to the screen. The copy
 * exists only for Alpha Blend materials in the game (drawn after the copy); elsewhere scol is the
 * 1x1 placeholder and this returns false. Roughness picks a blurrier mip. */
bool glass_screen_refraction(sampler2D scol, vec3 N, vec3 I, float eta, float roughness, out vec3 T)
{
	ivec2 size = textureSize(scol, 0);
	if (size.x <= 1) {
		T = vec3(0.0);
		return false;
	}
	vec3 V = scene_view_vector(I);
	vec3 Ns = (dot(N, V) < 0.0) ? -N : N;
	vec3 r = refract(-V, Ns, 1.0 / eta);
	if (dot(r, r) == 0.0) {
		r = reflect(-V, Ns); /* total internal reflection */
	}
	const float thickness = 1.0;
	vec4 p0 = gl_ProjectionMatrix * vec4(I, 1.0);
	vec4 p1 = gl_ProjectionMatrix * vec4(I + (r + V) * thickness, 1.0);
	vec2 uv = gl_FragCoord.xy / vec2(size) + (p1.xy / p1.w - p0.xy / p0.w) * 0.5;
	uv = clamp(uv, vec2(0.0), vec2(1.0));
	float maxlod = log2(float(max(size.x, size.y)));
	T = textureLod(scol, uv, sqrt(clamp(roughness, 0.0, 1.0)) * maxlod * 0.6).rgb;
	return true;
}

void node_bsdf_glass(vec4 color, float roughness, float ior, vec3 N, vec3 I, vec3 ambient,
                     vec4 env_mirror, vec4 env_diffuse, float env_on, sampler2D scol, out vec4 result)
{
	vec3 V = scene_view_vector(I);
	float NdotV = dot(N, V);
	/* back faces: from inside the glass the relative IOR flips */
	float eta = max((NdotV < 0.0) ? 1.0 / max(ior, 1e-4) : ior, 1e-4);
	float F = fresnel_dielectric_cos(abs(NdotV), eta);

	/* reflection: World environment (or color as a dim stand-in) plus GGX highlights of scene lights */
	vec3 R = (env_on > 0.5) ? env_mirror.rgb : ambient;
	float a = max(sqr(roughness), 0.001);
	float roughg = sqr(roughness * 0.5 + 0.5);
	float NdotVc = max(abs(NdotV), 1e-4);
	vec3 Ns = (NdotV < 0.0) ? -N : N;
	for (int i = 0; i < NUM_LIGHTS; i++) {
		vec3 l;
		float atten;
		if (!scene_light_dir(i, I, l, atten)) {
			continue;
		}
		float NdotL = dot(Ns, l);
		if (NdotL <= 0.0) {
			continue;
		}
		vec3 H = normalize(l + V);
		float bsdf = GTR2(max(dot(Ns, H), 0.0), a) * smithG_GGX(NdotL, roughg) * smithG_GGX(NdotVc, roughg);
		R += SCENE_LIGHT(i).specular.rgb * bsdf * NdotL * scene_light_visibility(i, I, Ns, NdotL, atten);
	}

	vec3 T;
	if (glass_screen_refraction(scol, N, I, eta, roughness, T)) {
		/* the scene behind is already in T: opaque output, Alpha Blend just replaces */
		result = vec4(F * R * color.rgb + (1.0 - F) * T * color.rgb, 1.0);
		return;
	}
	T = glass_transmitted(ambient, env_diffuse, env_on) * color.rgb;
	result = vec4(F * R * color.rgb + (1.0 - F) * T, F);
}

void node_bsdf_toon(vec4 color, float size, float tsmooth, vec3 N, vec3 I, vec3 ambient, float glossy, out vec4 result)
{
	/* ambient light from the World color (diffuse only: a glossy highlight has no ambient term) */
	vec3 L = (glossy > 0.5) ? vec3(0.0) : ambient;

	/* same banding as Cycles' diffuse toon: full light inside size, linear falloff over smooth */
	float max_angle = clamp(size, 0.0, 1.0) * M_PI * 0.5;
	float smooth_angle = clamp(tsmooth, 0.0, 1.0) * M_PI * 0.5;

	/* Glossy component: the band is measured around the mirrored view direction, as in Cycles */
	vec3 V = scene_view_vector(I);
	vec3 R = reflect(-V, N);

	for (int i = 0; i < NUM_LIGHTS; i++) {
		vec3 l;
		float atten;
		if (!scene_light_dir(i, I, l, atten)) {
			continue;
		}
		float NdotL = dot(N, l);
		float cosa = (glossy > 0.5) ? dot(R, l) : NdotL;
		float angle = acos(clamp(cosa, -1.0, 1.0));
		float band = (angle < max_angle) ? 1.0 :
		             (angle < max_angle + smooth_angle) ? 1.0 - (angle - max_angle) / smooth_angle : 0.0;
		if (glossy > 0.5) {
			if (NdotL <= 0.0) {
				continue;
			}
			L += SCENE_LIGHT(i).specular.rgb * band * scene_light_visibility(i, I, N, NdotL, atten);
		}
		else {
			L += SCENE_LIGHT(i).diffuse.rgb * band * scene_light_visibility(i, I, N, max(NdotL, 0.0), atten);
		}
	}

	result = vec4(L * color.rgb, color.a);
}

/* Baked lightmap atlas (RGBM, gamma 2, range 8, see anastacio_lightmap.py). Texels outside the charts
 * have alpha 0: a = 0 means "not baked here". */
void lightmap_sample(vec3 uv, sampler2D tex, out vec4 lm)
{
	vec4 c = texture2D(tex, uv.xy);
	vec3 g = c.rgb * c.a * 8.0;
	lm = vec4(g * g, (c.a > 0.004) ? 1.0 : 0.0);
}

/* Alpha is an internal tag after RGBM was decoded: 1 = indirect/light volume,
 * 2 = AO atlas and 3 = static-lighting atlas.  Keeping it in this one vec4 avoids
 * changing the legacy GPU_stack_link ABI of the Principled node. */
void lightmap_mark_ao(vec4 lm, out vec4 result)
{
	result = vec4(lm.rgb, lm.a * 2.0);
}

void lightmap_mark_static(vec4 lm, out vec4 result)
{
	result = vec4(lm.rgb, lm.a * 3.0);
}

/* One face of the baked light volume (ambient cube, RGBM like the lightmap) at grid position p (in cells,
 * probe i at i + 0.5). Layout: x = face * dim.x + i, y = k * dim.y + j; x/y interpolate in the hardware,
 * z between two slices here. */
vec3 lightvol_face(sampler2D tex, vec3 p, vec3 dim, float face)
{
	vec2 size = vec2(dim.x * 6.0, dim.y * dim.z);
	vec2 xy = clamp(p.xy, vec2(0.5), dim.xy - 0.5);
	float z = clamp(p.z, 0.5, dim.z - 0.5) - 0.5;
	float k0 = floor(z);
	float k1 = min(k0 + 1.0, dim.z - 1.0);
	vec4 a = texture2D(tex, (vec2(face * dim.x, k0 * dim.y) + xy) / size);
	vec4 b = texture2D(tex, (vec2(face * dim.x, k1 * dim.y) + xy) / size);
	vec3 ga = a.rgb * a.a * 8.0;
	vec3 gb = b.rgb * b.a * 8.0;
	return mix(ga * ga, gb * gb, z - k0);
}

/* Baked light volume for meshes outside the lightmap (moving objects): fills lm where lm.a = 0 with the
 * irradiance of the probe grid around the shaded point (faces +X -X +Y -Y +Z -Z). */
void lightvol_sample(vec4 lm, vec3 viewpos, mat4 viewinv, vec3 N, sampler2D tex, vec3 vmin, vec3 vinv, vec3 dim,
                     out vec4 result)
{
	result = lm;
	if (lm.a < 0.5) {
		vec3 wpos = (viewinv * vec4(viewpos, 1.0)).xyz;
		vec3 wn = normalize((viewinv * vec4(N, 0.0)).xyz);
		vec3 p = (wpos - vmin) * vinv;
		vec3 n2 = wn * wn;
		vec3 irr = n2.x * lightvol_face(tex, p, dim, (wn.x >= 0.0) ? 0.0 : 1.0) +
		           n2.y * lightvol_face(tex, p, dim, (wn.y >= 0.0) ? 2.0 : 3.0) +
		           n2.z * lightvol_face(tex, p, dim, (wn.z >= 0.0) ? 4.0 : 5.0);
		result = vec4(irr, 1.0);
	}
}

void node_bsdf_principled(vec4 base_color, float subsurface, vec3 subsurface_radius, vec4 subsurface_color, float metallic, float specular,
	float specular_tint, float roughness, float anisotropic, float anisotropic_rotation, float sheen, float sheen_tint, float clearcoat,
	float clearcoat_roughness, float ior, float transmission, float transmission_roughness, vec3 N, vec3 CN, vec3 T,
	float retro_mask, vec3 I,
	vec4 env_mirror, vec4 env_diffuse, float env_on, sampler2D scol, vec4 lightmap,
	sampler2D brdf_lut, float lut_on, float ms_on, vec4 env_cc_mirror, float retro, float retro_angle,
	out vec4 result,
    out vec4 ssgi_normal, out vec4 ssgi_albedo, out vec4 ssgi_direct, out vec4 ssgi_linear)
{
	/* The interpolated vertex normal is shorter than 1 inside a face: a sharp highlight (clearcoat,
	 * low roughness) would fade there and only show along vertices and edges. */
	N = normalize(N);
	CN = normalize(CN);
	roughness = specular_aa_roughness(N, roughness);
	clearcoat_roughness = specular_aa_roughness(CN, clearcoat_roughness);
    /* Packed [0, 1]: this attachment is RGBA8 to save SSGI framebuffer memory. */
    ssgi_normal = vec4(normalize(N) * 0.5 + 0.5, 1.0);
	float ao_mode = step(1.5, lightmap.a) * (1.0 - step(2.5, lightmap.a));
	float static_mode = step(2.5, lightmap.a);
	/* AO only modulates ambient at runtime, so it must remain eligible for dynamic SSGI. */
	float baked_gi = step(0.5, lightmap.a) * (1.0 - ao_mode);
	/* A Light Volume sample remains tagged 1, so it never suppresses live direct diffuse. */
	float baked_static_diffuse = static_mode;
    ssgi_albedo = vec4(clamp(mix(base_color.rgb, subsurface_color.rgb, subsurface) *
        (1.0 - metallic) * (1.0 - transmission), 0.0, 1.0), 1.0 - baked_gi);
    vec3 direct_diffuse = vec3(0.0);
	/* ambient light */
	vec3 diffuse_albedo = mix(base_color.rgb, subsurface_color.rgb, subsurface * (1.0 - metallic));
	vec3 L = mix(0.1, 0.03, metallic) * diffuse_albedo;
	if (env_on > 0.5) {
		/* world environment (sky/HDRI) as diffuse irradiance; specular is added after the lights */
		L = env_diffuse.rgb * diffuse_albedo * (1.0 - metallic);
	}
	if (lightmap.a > 0.5) {
		if (ao_mode > 0.5) {
			/* Baked AO affects ambient diffuse only; the direct-light loop below stays untouched. */
			L *= clamp(lightmap.rgb, vec3(0.0), vec3(1.0));
		}
		else {
			/* baked indirect light replaces the probe/World diffuse; direct light stays dynamic below */
			L = lightmap.rgb * diffuse_albedo * (1.0 - metallic);
		}
	}

	float eta = (2.0 / (1.0 - sqrt(0.08 * specular))) - 1.0;

	/* set the viewing vector */
	vec3 V = (gl_ProjectionMatrix[3][3] == 0.0) ? -normalize(I) : vec3(0.0, 0.0, 1.0);

	/* get the tangent */
	vec3 Tangent = T;
	if (T == vec3(0.0)) {
		// if no tangent is set, use a default tangent
		if(N.x != N.y || N.x != N.z) {
			Tangent = vec3(N.z-N.y, N.x-N.z, N.y-N.x);  // (1,1,1) x N
		}
		else {
			Tangent = vec3(N.z-N.y, N.x+N.z, -N.y-N.x);  // (-1,1,1) x N
		}
	}

	/* rotate tangent */
	if (anisotropic_rotation != 0.0) {
		Tangent = rotate_vector(Tangent, N, anisotropic_rotation * 2.0 * M_PI);
	}

	/* calculate the tangent and bitangent */
	vec3 Y = normalize(cross(N, Tangent));
	vec3 X = cross(Y, N);

	/* fresnel normalization parameters */
	float F0 = fresnel_dielectric_0(eta);
	float F0_norm = 1.0 / (1.0 - F0);

	float Cdlum = 0.3 * base_color.r + 0.6 * base_color.g + 0.1 * base_color.b; // luminance approx.
	vec3 Ctint = Cdlum > 0.0 ? base_color.rgb / Cdlum : vec3(1.0); // normalize lum. to isolate hue+sat
	vec3 Cspec0 = mix(specular * 0.08 * mix(vec3(1.0), Ctint, specular_tint), base_color.rgb, metallic);
	vec3 Csheen = mix(vec3(1.0), Ctint, sheen_tint);

	/* Multiscatter GGX: real-time energy compensation (Kulla-Conty / Filament form, not Cycles'
	 * random walk). The single-scatter energy Ess comes from the environment table (standard
	 * Smith G); the same factor scales the lights' specular and the environment specular. */
	vec4 brdf = vec4(0.0);
	vec3 ms = vec3(1.0);
	if (ms_on > 0.5) {
		brdf = env_brdf_lut(brdf_lut, dot(N, V), roughness);
		float Ess = brdf.r + brdf.g;
		ms = 1.0 + Cspec0 * (1.0 - Ess) / max(Ess, 1e-4);
	}

	/* directional lights */
	for (int i = 0; i < NUM_LIGHTS; i++) {
		vec3 light_position;
		float light_atten;
		if (!scene_light_dir(i, I, light_position, light_atten)) {
			continue; /* disabled slot */
		}

		vec3 H = normalize(light_position + V);

		vec3 light_diffuse = SCENE_LIGHT(i).diffuse.rgb;
		vec3 light_specular = SCENE_LIGHT(i).specular.rgb;

		float NdotL = dot(N, light_position);
		float NdotV = dot(N, V);
		float LdotH = dot(light_position, H);

		vec3 diffuse_and_specular_bsdf = vec3(0.0);
		vec3 ssgi_light = vec3(0.0);
		if (NdotL >= 0.0 && NdotV >= 0.0) {
			float NdotH = dot(N, H);

			// Diffuse fresnel - go from 1 at normal incidence to .5 at grazing
			// and mix in diffuse retro-reflection based on roughness

			float FL = schlick_fresnel(NdotL), FV = schlick_fresnel(NdotV);
			float Fd90 = 0.5 + 2.0 * LdotH*LdotH * roughness;
			float Fd = mix(1.0, Fd90, FL) * mix(1.0, Fd90, FV);

			// Based on Hanrahan-Krueger brdf approximation of isotropic bssrdf
			// 1.25 scale is used to (roughly) preserve albedo
			// Fss90 used to "flatten" retroreflection based on roughness
			float Fss90 = LdotH*LdotH * roughness;
			float Fss = mix(1.0, Fss90, FL) * mix(1.0, Fss90, FV);
			float ss = 1.25 * (Fss * (1.0 / (NdotL + NdotV) - 0.5) + 0.5);

			// specular
			float aspect = sqrt(1.0 - anisotropic * 0.9);
			float a = sqr(max(roughness, RANGE_SPEC_MIN_ROUGHNESS));
			float ax = max(0.001, a / aspect);
			float ay = max(0.001, a * aspect);
			float Ds = GTR2_aniso(NdotH, dot(H, X), dot(H, Y), ax, ay); //GTR2(NdotH, a);
			float FH = (fresnel_dielectric_cos(LdotH, eta) - F0) * F0_norm;
			vec3 Fs = mix(Cspec0, vec3(1.0), FH);
			float roughg = sqr(roughness * 0.5 + 0.5);
			float Gs = smithG_GGX(NdotL, roughg) * smithG_GGX(NdotV, roughg);

			// sheen
			vec3 Fsheen = schlick_fresnel(LdotH) * sheen * Csheen;

			vec3 diffuse_bsdf = (mix(Fd * base_color.rgb, ss * subsurface_color.rgb, subsurface) + Fsheen) * light_diffuse;
            ssgi_light = diffuse_bsdf * (1.0 - metallic) * (1.0 - transmission);
			vec3 specular_bsdf = Gs * Fs * Ds * light_specular * ms;
			if (retro > 0.0) {
				/* mixed over the normal specular; the mask limits where the surface returns light */
				float amount = retro * clamp(retro_mask, 0.0, 1.0);
				specular_bsdf = specular_bsdf * (1.0 - min(amount, 1.0)) +
				                retro_lobe(light_position, V, retro_angle) * amount * base_color.rgb * light_specular;
			}
			diffuse_and_specular_bsdf = diffuse_bsdf * (1.0 - metallic) *
			                            (1.0 - baked_static_diffuse) + specular_bsdf;
		}
		diffuse_and_specular_bsdf *= max(NdotL, 0.0);

		float CNdotL = dot(CN, light_position);
		float CNdotV = dot(CN, V);

		vec3 clearcoat_bsdf = vec3(0.0);
		if (CNdotL >= 0.0 && CNdotV >= 0.0 && clearcoat > 0.0) {
			float CNdotH = dot(CN, H);
			//float FH = schlick_fresnel(LdotH);

			// clearcoat (ior = 1.5 -> F0 = 0.04)
			float Dr = GTR1(CNdotH, sqr(clearcoat_roughness));
			float Fr = fresnel_dielectric_cos(LdotH, 1.5); //mix(0.04, 1.0, FH);
			float Gr = smithG_GGX(CNdotL, 0.25) * smithG_GGX(CNdotV, 0.25);

			clearcoat_bsdf = clearcoat * Gr * Fr * Dr * vec3(0.25) * light_specular;
		}
		clearcoat_bsdf *= max(CNdotL, 0.0);

		diffuse_and_specular_bsdf *= light_atten;
		ssgi_light *= max(NdotL, 0.0) * light_atten * (1.0 - baked_static_diffuse);
		clearcoat_bsdf *= light_atten;

		/* Shadow map for this light slot, bound by GPU_material_bind_shadow_lamps() (see
		 * unfshadowmap/unfshadowpersmat/unfshadowbias/unfshadowenabled above). Mirrors what the
		 * legacy (non-node) material path does per-lamp via shadow_simple(). */
		if (i < NUM_SHADOW_LIGHTS) {
			vec3 shadowfac = scene_light_shadow(i, I, N, NdotL) * scene_light_shadow_tint(i, I, N);
			diffuse_and_specular_bsdf *= shadowfac;
            ssgi_light *= shadowfac;
			clearcoat_bsdf *= shadowfac;
		}

		L += diffuse_and_specular_bsdf + clearcoat_bsdf;
        direct_diffuse += ssgi_light;
	}

	if (env_on > 0.5) {
		/* environment specular: reflected sky/HDRI times the split-sum environment BRDF
		 * (analytic fit for GGX, the table plus compensation for Multiscatter GGX) */
		float NdotV_e = clamp(dot(N, V), 0.0, 1.0);
		vec2 AB_e = (ms_on > 0.5) ? brdf.rg : env_brdf_approx(NdotV_e, roughness);
		L += env_mirror.rgb * (Cspec0 * AB_e.x + AB_e.y) * ms;

		/* clearcoat environment: added on top like the lights' coat lobe (weight 0.25, IOR 1.5),
		 * with its own albedo (GTR1) from the table; analytic F0 0.04 fit without the table */
		if (clearcoat > 0.0) {
			float CNdotV_e = clamp(dot(CN, V), 0.0, 1.0);
			float Ecc;
			if (lut_on > 0.5) {
				Ecc = env_cc_lut(brdf_lut, CNdotV_e, clearcoat_roughness);
			}
			else {
				vec2 ABc = env_brdf_approx(CNdotV_e, clearcoat_roughness);
				Ecc = 0.04 * ABc.x + ABc.y;
			}
			L += env_cc_mirror.rgb * Ecc * 0.25 * clearcoat;
		}
	}

	/* transmission: the scene behind through the screen copy (Alpha Blend only, see
	 * glass_screen_refraction); without the copy it stays ignored, as before */
	float trans = clamp(transmission, 0.0, 1.0) * (1.0 - metallic);
	if (trans > 0.0) {
		float t_rough = 1.0 - (1.0 - roughness) * (1.0 - transmission_roughness);
		vec3 Tr;
		if (glass_screen_refraction(scol, N, I, max(ior, 1e-4), t_rough, Tr)) {
			float Fv = fresnel_dielectric_cos(abs(dot(N, V)), max(ior, 1e-4));
			L = mix(L, Tr * base_color.rgb, trans * (1.0 - Fv));
		}
	}

	result = vec4(L, 1.0);
	ssgi_direct = vec4(max(direct_diffuse, vec3(0.0)), 1.0);
    ssgi_linear = result;
}

/* Light arriving from behind the surface (Lambert on -N), like Cycles' Translucent BSDF. */
void node_bsdf_translucent(vec4 color, vec3 N, vec3 I, vec3 ambient, out vec4 result)
{
	vec3 L = ambient;
	for (int i = 0; i < NUM_LIGHTS; i++) {
		vec3 l;
		float atten;
		if (!scene_light_dir(i, I, l, atten)) {
			continue;
		}
		/* no shadow map: the back-lit side is always in the object's own shadow */
		L += SCENE_LIGHT(i).diffuse.rgb * max(dot(-N, l), 0.0) * atten;
	}
	result = vec4(L * color.rgb, color.a);
}

/* Holdout: cuts the object out of the image (black, alpha 0), like Cycles with Transparent film. */
void node_holdout(out vec4 result)
{
	result = vec4(0.0);
}

/* bary comes from gl_VertexID % 3 (the game gives these triangles their own vertices). Like Cycles, an
 * edge is within Size / 2, in world units or pixels; about one pixel of smoothing against aliasing. */
void node_wireframe(float size, float use_pixel_size, vec3 bary, vec3 co, out float fac)
{
	vec3 dist_px = bary / max(fwidth(bary), vec3(1e-6));
	float edge_px = min(min(dist_px.x, dist_px.y), dist_px.z);
	float half_px = 0.5 * size;
	if (use_pixel_size < 0.5) {
		float pixel_world = max(length(fwidth(co)) * 0.7071, 1e-8);
		half_px = 0.5 * size / pixel_world;
	}
	fac = 1.0 - smoothstep(half_px - 0.5, half_px + 0.5, edge_px);
}

void node_bsdf_transparent(vec4 color, out vec4 result)
{
	/* Fully see-through: no light of its own (Add blend would add the color) and alpha 0. The tint
	 * of colored transparency is not representable with plain alpha blending. */
	result = vec4(0.0);
}

/* Game approximation of Velvet: sheen that grows toward grazing view angles (narrower for low Sigma). */
void node_bsdf_velvet(vec4 color, float sigma, vec3 N, vec3 I, vec3 ambient, out vec4 result)
{
	vec3 V = scene_view_vector(I);
	float rim = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), mix(6.0, 1.5, clamp(sigma, 0.0, 1.0)));
	vec3 L = ambient * (0.5 + rim);
	for (int i = 0; i < NUM_LIGHTS; i++) {
		vec3 l;
		float atten;
		if (!scene_light_dir(i, I, l, atten)) {
			continue;
		}
		float NdotL = max(dot(N, l), 0.0);
		float wrap = clamp(dot(N, l) * 0.5 + 0.5, 0.0, 1.0);
		L += SCENE_LIGHT(i).diffuse.rgb * (0.5 * NdotL + rim * wrap) *
		     scene_light_visibility(i, I, N, NdotL, atten);
	}
	result = vec4(L * color.rgb, color.a);
}

/* Game approximation of Subsurface Scattering: per-channel wrap lighting, wider where
 * Radius * Scale is larger, so light bleeds past the terminator (skin, wax, leaves). */
void node_subsurface_scattering(
        vec4 color, float scale, vec3 radius, float sharpen, float texture_blur, vec3 N,
        vec3 I, vec3 ambient, out vec4 result)
{
	vec3 w = clamp(radius * scale, 0.0, 1.0) * (1.0 - 0.5 * sharpen);
	vec3 L = ambient;
	for (int i = 0; i < NUM_LIGHTS; i++) {
		vec3 l;
		float atten;
		if (!scene_light_dir(i, I, l, atten)) {
			continue;
		}
		float NdotL = dot(N, l);
		vec3 wrapped = max((vec3(NdotL) + w) / (1.0 + w), 0.0);
		/* the shadow map fades out toward the terminator, where the bleed zone is self-shadowed */
		float shadow = scene_light_visibility(i, I, N, max(NdotL, 0.0), 1.0);
		shadow = mix(1.0, shadow, clamp(NdotL * 4.0, 0.0, 1.0));
		L += SCENE_LIGHT(i).diffuse.rgb * wrapped * shadow * atten;
	}
	result = vec4(L * color.rgb, color.a);
}

float hair_gaussian(float x, float w)
{
	return exp(-x * x / (2.0 * w * w)) / (2.5066283 * w);
}

/* Hair BSDF on a mesh, after Cycles (kernel/closure/bsdf_hair.h): the strand runs along the tangent.
 * Longitudinal lobe on sin(theta_i) + sin(theta_o) shifted by Offset, width RoughnessU; azimuthal lobe
 * wide (cos(phi/2)) for Reflection, around the back (phi = pi, width RoughnessV) for Transmission. */
void node_bsdf_hair(vec4 color, float offset, float roughnessu, float roughnessv, vec3 tangent, vec3 N,
                    vec3 I, float transmission, vec3 ambient, vec4 env_diffuse, float env_on, out vec4 result)
{
	vec3 T = tangent - N * dot(N, tangent);
	T = (dot(T, T) > 1e-8) ? normalize(T) : normalize(cross(N, abs(N.x) < 0.9 ? vec3(1.0, 0.0, 0.0) : vec3(0.0, 1.0, 0.0)));
	vec3 V = scene_view_vector(I);
	float wu = max(roughnessu, 0.02);
	float wv = max(roughnessv, 0.02);
	/* Cycles shifts the reflection lobe by 2 * offset and transmission by -offset / 2 */
	float shift = (transmission > 0.5) ? -0.5 * offset : 2.0 * offset;

	/* the World lights the strand softly, as an ambient term */
	vec3 L = ((env_on > 0.5) ? env_diffuse.rgb : ambient) * 0.5;

	float sinO = dot(T, V);
	vec3 Vp = V - T * sinO;
	for (int i = 0; i < NUM_LIGHTS; i++) {
		vec3 l;
		float atten;
		if (!scene_light_dir(i, I, l, atten)) {
			continue;
		}
		float sinI = dot(T, l);
		float cosI = sqrt(max(1.0 - sinI * sinI, 0.0));
		vec3 lp = l - T * sinI;
		float cosphi = (dot(lp, lp) > 1e-8 && dot(Vp, Vp) > 1e-8) ? dot(normalize(lp), normalize(Vp)) : 1.0;
		float phi = acos(clamp(cosphi, -1.0, 1.0));

		float M = hair_gaussian(sinI + sinO - sin(shift), wu);
		float Nphi = (transmission > 0.5) ? hair_gaussian(M_PI - phi, wv) : 0.5 * cos(0.5 * phi);
		float NdotL = dot(N, l);
		float vis;
		if (transmission > 0.5) {
			/* light through the strands from behind: on a closed mesh (as in Cycles, where the body
			 * occludes it) it only gets through near the silhouette, where it grazes the surface */
			vis = smoothstep(-0.6, 0.0, NdotL) * (1.0 - smoothstep(0.0, 0.5, NdotL)) * atten / max(cosI, 0.2);
		}
		else {
			/* a mesh is opaque, unlike a strand: fade the lobe out past the terminator */
			vis = smoothstep(0.0, 0.35, NdotL) * scene_light_visibility(i, I, N, max(NdotL, 0.0), atten);
		}
		L += SCENE_LIGHT(i).specular.rgb * M * Nphi * cosI * vis;
	}

	result = vec4(L * color.rgb, color.a);
}

/* Absorption from a reflectance color, as sigma_from_reflectance in Cycles (bsdf_principled_hair). */
float hair_reflectance_scale(float x)
{
	return 5.969 - 0.215 * x + 2.532 * x * x - 10.73 * pow(x, 3.0) + 5.574 * pow(x, 4.0) + 0.245 * pow(x, 5.0);
}

vec3 hair_sigma_from_reflectance(vec3 c, float azimuthal_roughness)
{
	vec3 l = log(max(c, vec3(1e-4))) / hair_reflectance_scale(azimuthal_roughness);
	return l * l;
}

/* Principled Hair BSDF on a mesh: absorption from the parametrization like Cycles, then three lobes with
 * dielectric fresnel, the strand along the tangent (radial around the object Z axis):
 * R (white highlight), TT (colored, light from behind near the silhouette), TRT (colored second highlight). */
void node_bsdf_hair_principled(
        vec4 color, float melanin, float melanin_redness, vec4 tint, vec3 absorption, float roughness,
        float radial_roughness, float coat, float ior, float offset, float random_color, float random_roughness,
        float random, vec3 tangent, vec3 N, vec3 I, float parametrization, vec3 ambient, vec4 env_diffuse,
        float env_on, out vec4 result)
{
	float rr = clamp(radial_roughness, 0.0, 1.0);
	vec3 sigma;
	if (parametrization < 0.5) {
		sigma = hair_sigma_from_reflectance(color.rgb, rr);
	}
	else if (parametrization < 1.5) {
		float qty = -log(max(1.0 - clamp(melanin, 0.0, 1.0), 1e-4));
		float red = clamp(melanin_redness, 0.0, 1.0);
		sigma = qty * (1.0 - red) * vec3(0.506, 0.841, 1.653) + qty * red * vec3(0.343, 0.733, 1.924) +
		        hair_sigma_from_reflectance(tint.rgb, rr);
	}
	else {
		sigma = max(absorption, vec3(0.0));
	}
	vec3 A1 = exp(-2.0 * sigma); /* one pass through the strand */
	/* overall reflectance, the inverse of sigma_from_reflectance: the Color itself in the Color mode */
	vec3 albedo = exp(-hair_reflectance_scale(rr) * sqrt(sigma));

	vec3 T = tangent - N * dot(N, tangent);
	T = (dot(T, T) > 1e-8) ? normalize(T) : normalize(cross(N, abs(N.x) < 0.9 ? vec3(1.0, 0.0, 0.0) : vec3(0.0, 1.0, 0.0)));
	vec3 V = scene_view_vector(I);

	/* Cycles' longitudinal roughness mapping; TT is half as wide, TRT twice */
	float r = clamp(roughness, 0.0, 1.0);
	float w = max(0.726 * r + 0.812 * r * r + 3.7 * pow(r, 20.0), 0.02);
	float s = max(0.626 * rr + 1.5 * rr * rr, 0.05);
	float f = fresnel_dielectric_cos(abs(dot(N, V)), max(ior, 1.0001));
	/* Coat (fur) dims the white R highlight */
	float wR = f * (1.0 - clamp(coat, 0.0, 1.0) * 0.8);
	vec3 wTT = (1.0 - f) * (1.0 - f) * A1;
	vec3 wTRT = (1.0 - f) * (1.0 - f) * f * A1 * A1 * 4.0;
	/* higher orders (TRRT+), approximated as a soft diffuse body with the hair reflectance */
	vec3 wMS = 0.8 * (1.0 - f) * albedo;

	/* the World lights the strand softly with the hair's own color */
	vec3 L = ((env_on > 0.5) ? env_diffuse.rgb : ambient) * (wTRT + wMS);

	float sinO = dot(T, V);
	vec3 Vp = V - T * sinO;
	for (int i = 0; i < NUM_LIGHTS; i++) {
		vec3 l;
		float atten;
		if (!scene_light_dir(i, I, l, atten)) {
			continue;
		}
		float sinI = dot(T, l);
		vec3 lp = l - T * sinI;
		float cosphi = (dot(lp, lp) > 1e-8 && dot(Vp, Vp) > 1e-8) ? dot(normalize(lp), normalize(Vp)) : 1.0;
		float phi = acos(clamp(cosphi, -1.0, 1.0));
		float h = sinI + sinO;
		float NdotL = dot(N, l);

		float front = smoothstep(0.0, 0.35, NdotL) * scene_light_visibility(i, I, N, max(NdotL, 0.0), atten);
		/* TT only for light really coming from behind the strand, as seen from the camera */
		float back = smoothstep(-0.6, 0.0, NdotL) * (1.0 - smoothstep(0.0, 0.5, NdotL)) *
		             smoothstep(0.0, 0.4, -dot(l, V)) * atten;

		float wide = 0.5 * cos(0.5 * phi);
		vec3 lobes = vec3(wR * hair_gaussian(h - sin(2.0 * offset), w) * wide) +
		             wTRT * hair_gaussian(h + sin(4.0 * offset), 2.0 * w) * wide +
		             wMS * max(NdotL, 0.0);
		L += SCENE_LIGHT(i).specular.rgb * (lobes * front +
		     wTT * hair_gaussian(h + sin(offset), 0.5 * w) * hair_gaussian(M_PI - phi, s) * back);
	}

	result = vec4(L, 1.0);
}

void node_bsdf_refraction(vec4 color, float roughness, float ior, vec3 N, vec3 I, vec3 ambient,
                          vec4 env_mirror, vec4 env_diffuse, float env_on, sampler2D scol, out vec4 result)
{
	/* only the transmitted part (no fresnel in Cycles' Refraction BSDF) */
	vec3 V = scene_view_vector(I);
	float eta = max((dot(N, V) < 0.0) ? 1.0 / max(ior, 1e-4) : ior, 1e-4);
	vec3 T;
	if (glass_screen_refraction(scol, N, I, eta, roughness, T)) {
		result = vec4(T * color.rgb, 1.0);
		return;
	}
	/* alpha 0 like Transparent: with Alpha Blend the scene shows through untinted */
	result = vec4(glass_transmitted(ambient, env_diffuse, env_on) * color.rgb, 0.0);
}

/* Game approximation: no ray tracing, only the local concavity of the surface.
 * The curvature comes from screen derivatives of the view normal and position;
 * creases darken within Distance, occlusion from other objects is not computed. */
void node_ambient_occlusion(vec4 color, float distance, vec3 normal, vec3 viewnormal, vec3 viewpos,
                            out vec4 result_color, out float result_ao)
{
	vec3 N = normalize(viewnormal);
	vec3 dpx = dFdx(viewpos), dpy = dFdy(viewpos);
	float curvature = dot(dFdx(N), dpx) / max(dot(dpx, dpx), 1e-8) +
	                  dot(dFdy(N), dpy) / max(dot(dpy, dpy), 1e-8);
	result_ao = 1.0 - clamp(-curvature * distance * 0.25, 0.0, 1.0);
	result_color = vec4(color.rgb * result_ao, color.a);
}

/* emission */

void node_emission(vec4 color, float strength, vec3 N, out vec4 result)
{
	result = color * strength;
}

/* An Emission closure has no diffuse lobe to receive SSGI, but its linear
 * radiance is a valid source for other visible surfaces. */
void node_emission_ssgi(vec4 color, float strength, vec3 N, out vec4 result,
                        out vec4 ssgi_normal, out vec4 ssgi_albedo,
                        out vec4 ssgi_direct, out vec4 ssgi_linear)
{
	vec4 emission = color * strength;
	result = emission;
	ssgi_normal = vec4(normalize(N) * 0.5 + 0.5, 1.0);
	/* alpha zero deliberately excludes the emitter from receiving its own bounce. */
	ssgi_albedo = vec4(0.0);
	ssgi_direct = vec4(max(emission.rgb, vec3(0.0)), 1.0);
	ssgi_linear = emission;
}

/* background */

void background_transform_to_world(vec3 viewvec, out vec3 worldvec)
{
	vec4 v = (gl_ProjectionMatrix[3][3] == 0.0) ? vec4(viewvec, 1.0) : vec4(0.0, 0.0, 1.0, 1.0);
	vec4 co_homogenous = (gl_ProjectionMatrixInverse * v);

	vec4 co = vec4(co_homogenous.xyz / co_homogenous.w, 0.0);
	worldvec = (gl_ModelViewMatrixInverse * co).xyz;
}

void node_background(vec4 color, float strength, vec3 N, out vec4 result)
{
	result = color * strength;
}

/* closures */

void node_mix_shader(float fac, vec4 shader1, vec4 shader2, out vec4 shader)
{
	/* Weight the colors by their alpha (premultiplied mix): mixing with a Transparent shader must
	 * only lower alpha, not blend its color in (it washed the surface toward white). */
	float a = mix(shader1.a, shader2.a, fac);
	vec3 rgb = shader1.rgb * shader1.a * (1.0 - fac) + shader2.rgb * shader2.a * fac;
	shader = vec4((a > 1e-6) ? rgb / a : mix(shader1.rgb, shader2.rgb, fac), a);
}

/* Native SSGI data of Mix/Add Shader: normals blend by weight (alpha marks a written normal),
 * albedo and direct radiance by the same weights as the closures themselves. */
void ssgi_blend_closures(float w1, float w2, vec4 n1, vec4 a1, vec4 d1, vec4 n2, vec4 a2, vec4 d2,
                         out vec4 n, out vec4 a, out vec4 d)
{
	vec3 v1 = (n1.xyz * 2.0 - 1.0) * n1.a;
	vec3 v2 = (n2.xyz * 2.0 - 1.0) * n2.a;
	vec3 v = v1 * w1 + v2 * w2;
	if (dot(v, v) < 1e-8) {
		v = (n1.a > n2.a) ? v1 : v2;
	}
	n = (max(n1.a, n2.a) > 0.5 && dot(v, v) > 1e-8) ? vec4(normalize(v) * 0.5 + 0.5, 1.0) : vec4(0.0);
	a = vec4(clamp(a1.rgb * w1 + a2.rgb * w2, 0.0, 1.0), max(a1.a, a2.a));
	d = vec4(max(d1.rgb * w1 + d2.rgb * w2, vec3(0.0)), max(d1.a, d2.a));
}

void ssgi_mix_closure(float fac, vec4 n1, vec4 a1, vec4 d1, vec4 n2, vec4 a2, vec4 d2,
                      out vec4 n, out vec4 a, out vec4 d)
{
	fac = clamp(fac, 0.0, 1.0);
	ssgi_blend_closures(1.0 - fac, fac, n1, a1, d1, n2, a2, d2, n, a, d);
}

void ssgi_add_closure(vec4 n1, vec4 a1, vec4 d1, vec4 n2, vec4 a2, vec4 d2,
                      out vec4 n, out vec4 a, out vec4 d)
{
	ssgi_blend_closures(1.0, 1.0, n1, a1, d1, n2, a2, d2, n, a, d);
}

/* Closures without SSGI outputs: geometric normal (so rays stop on them), optional approximate
 * albedo to receive bounce, never a bounce source since their direct light cannot be separated. */
void ssgi_approximate_closure(vec4 color, float receives, vec3 N, out vec4 n, out vec4 a, out vec4 d)
{
	n = vec4(normalize(N) * 0.5 + 0.5, 1.0);
	a = vec4(clamp(color.rgb, 0.0, 1.0) * receives, receives);
	d = vec4(0.0, 0.0, 0.0, 1.0);
}

void node_add_shader(vec4 shader1, vec4 shader2, out vec4 shader)
{
	shader = shader1 + shader2;
}

/* fresnel */

void node_fresnel(float ior, vec3 N, vec3 I, out float result)
{
	/* handle perspective/orthographic */
	vec3 I_view = (gl_ProjectionMatrix[3][3] == 0.0) ? normalize(I) : vec3(0.0, 0.0, -1.0);

	float eta = max(ior, 0.00001);
	result = fresnel_dielectric(I_view, N, (gl_FrontFacing) ? eta : 1.0 / eta);
}

/* layer_weight */

void node_layer_weight(float blend, vec3 N, vec3 I, out float fresnel, out float facing)
{
	/* fresnel */
	float eta = max(1.0 - blend, 0.00001);
	vec3 I_view = (gl_ProjectionMatrix[3][3] == 0.0) ? normalize(I) : vec3(0.0, 0.0, -1.0);

	fresnel = fresnel_dielectric(I_view, N, (gl_FrontFacing) ? 1.0 / eta : eta);

	/* facing */
	facing = abs(dot(I_view, N));
	if (blend != 0.5) {
		blend = clamp(blend, 0.0, 0.99999);
		blend = (blend < 0.5) ? 2.0 * blend : 0.5 / (1.0 - blend);
		facing = pow(facing, blend);
	}
	facing = 1.0 - facing;
}

/* gamma */

void node_gamma(vec4 col, float gamma, out vec4 outcol)
{
	outcol = col;

	if (col.r > 0.0)
		outcol.r = compatible_pow(col.r, gamma);
	if (col.g > 0.0)
		outcol.g = compatible_pow(col.g, gamma);
	if (col.b > 0.0)
		outcol.b = compatible_pow(col.b, gamma);
}

/* geometry */

void node_attribute(vec3 attr, out vec4 outcol, out vec3 outvec, out float outf)
{
	outcol = vec4(attr, 1.0);
	outvec = attr;
	outf = (attr.x + attr.y + attr.z) / 3.0;
}

void node_uvmap(vec3 attr_uv, out vec3 outvec)
{
	outvec = attr_uv;
}

void node_geometry(
        vec3 I, vec3 N, mat4 toworld,
        out vec3 position, out vec3 normal, out vec3 tangent,
        out vec3 true_normal, out vec3 incoming, out vec3 parametric,
        out float backfacing, out float pointiness)
{
	position = (toworld * vec4(I, 1.0)).xyz;
	normal = (toworld * vec4(N, 0.0)).xyz;
	tangent = vec3(0.0);
	true_normal = normal;

	/* handle perspective/orthographic */
	vec3 I_view = (gl_ProjectionMatrix[3][3] == 0.0) ? normalize(I) : vec3(0.0, 0.0, -1.0);
	incoming = -(toworld * vec4(I_view, 0.0)).xyz;

	parametric = vec3(0.0);
	backfacing = (gl_FrontFacing) ? 0.0 : 1.0;
	pointiness = 0.5;
}

void node_tex_coord(
        vec3 I, vec3 N, mat4 viewinvmat, mat4 obinvmat, mat4 obmat, vec4 camerafac,
        vec3 attr_orco, vec3 attr_uv,
        out vec3 generated, out vec3 normal, out vec3 uv, out vec3 object,
        out vec3 camera, out vec3 window, out vec3 reflection)
{
	generated = attr_orco * 0.5 + vec3(0.5);
	/* Object-space normal = transpose(object matrix) * world normal, as Cycles; the inverse matrix
	 * is only right for uniform scale. */
	normal = normalize((vec4((viewinvmat * vec4(N, 0.0)).xyz, 0.0) * obmat).xyz);
	uv = attr_uv;
	object = (obinvmat * (viewinvmat * vec4(I, 1.0))).xyz;
	camera = vec3(I.xy, -I.z);
	vec4 projvec = gl_ProjectionMatrix * vec4(I, 1.0);
	window = vec3(mtex_2d_mapping(projvec.xyz / projvec.w).xy * camerafac.xy + camerafac.zw, 0.0);

	vec3 shade_I;
	shade_view(I, shade_I);
	vec3 view_reflection = reflect(shade_I, normalize(N));
	reflection = (viewinvmat * vec4(view_reflection, 0.0)).xyz;
}

void node_tex_coord_background(
        vec3 I, vec3 N, mat4 viewinvmat, mat4 obinvmat, vec4 camerafac,
        vec3 attr_orco, vec3 attr_uv,
        out vec3 generated, out vec3 normal, out vec3 uv, out vec3 object,
        out vec3 camera, out vec3 window, out vec3 reflection)
{
	vec4 v = (gl_ProjectionMatrix[3][3] == 0.0) ? vec4(I, 1.0) : vec4(0.0, 0.0, 1.0, 1.0);
	vec4 co_homogenous = (gl_ProjectionMatrixInverse * v);

	vec4 co = vec4(co_homogenous.xyz / co_homogenous.w, 0.0);

	co = normalize(co);
	vec3 coords = (gl_ModelViewMatrixInverse * co).xyz;

	generated = coords;
	normal = -coords;
	uv = vec3(attr_uv.xy, 0.0);
	object = coords;

	camera = vec3(co.xy, -co.z);
	window = (gl_ProjectionMatrix[3][3] == 0.0) ?
	         vec3(mtex_2d_mapping(I).xy * camerafac.xy + camerafac.zw, 0.0) :
	         vec3(vec2(0.5) * camerafac.xy + camerafac.zw, 0.0);

	reflection = -coords;
}

/* textures */

float calc_gradient(vec3 p, int gradient_type)
{
	float x, y, z;
	x = p.x;
	y = p.y;
	z = p.z;
	if (gradient_type == 0) {  /* linear */
		return x;
	}
	else if (gradient_type == 1) {  /* quadratic */
		float r = max(x, 0.0);
		return r * r;
	}
	else if (gradient_type == 2) {  /* easing */
		float r = min(max(x, 0.0), 1.0);
		float t = r * r;
		return (3.0 * t - 2.0 * t * r);
	}
	else if (gradient_type == 3) {  /* diagonal */
		return (x + y) * 0.5;
	}
	else if (gradient_type == 4) {  /* radial */
		return atan(y, x) / (M_PI * 2.0) + 0.5;
	}
	else {
		/* Bias a little bit for the case where p is a unit length vector,
		 * to get exactly zero instead of a small random value depending
		 * on float precision. */
		float r = max(0.999999 - sqrt(x * x + y * y + z * z), 0.0);
		if (gradient_type == 5) {  /* quadratic sphere */
			return r * r;
		}
		else if (gradient_type == 6) {  /* sphere */
			return r;
		}
	}
	return 0.0;
}

void node_tex_gradient(vec3 co, float gradient_type, out vec4 color, out float fac)
{
	float f = calc_gradient(co, int(gradient_type));
	f = clamp(f, 0.0, 1.0);

	color = vec4(f, f, f, 1.0);
	fac = f;
}

void node_tex_checker(vec3 co, vec4 color1, vec4 color2, float scale, out vec4 color, out float fac)
{
	vec3 p = co * scale;

	/* Prevent precision issues on unit coordinates. */
	p.x = (p.x + 0.000001) * 0.999999;
	p.y = (p.y + 0.000001) * 0.999999;
	p.z = (p.z + 0.000001) * 0.999999;

	int xi = int(abs(floor(p.x)));
	int yi = int(abs(floor(p.y)));
	int zi = int(abs(floor(p.z)));

	bool check = (((xi & 1) == (yi & 1)) == bool(zi & 1));

	color = check ? color1 : color2;
	fac = check ? 1.0 : 0.0;
}

#ifdef BIT_OPERATIONS
vec2 calc_brick_texture(vec3 p, float mortar_size, float mortar_smooth, float bias,
                        float brick_width, float row_height,
                        float offset_amount, int offset_frequency,
                        float squash_amount, int squash_frequency)
{
	int bricknum, rownum;
	float offset = 0.0;
	float x, y;

	rownum = floor_to_int(p.y / row_height);

	if (offset_frequency != 0 && squash_frequency != 0) {
		brick_width *= (rownum % squash_frequency != 0) ? 1.0 : squash_amount; /* squash */
		offset = (rownum % offset_frequency != 0) ? 0.0 : (brick_width * offset_amount); /* offset */
	}

	bricknum = floor_to_int((p.x + offset) / brick_width);

	x = (p.x + offset) - brick_width * bricknum;
	y = p.y - row_height * rownum;

	float tint = clamp((integer_noise((rownum << 16) + (bricknum & 0xFFFF)) + bias), 0.0, 1.0);

	float min_dist = min(min(x, y), min(brick_width - x, row_height - y));
	if (min_dist >= mortar_size) {
		return vec2(tint, 0.0);
	}
	else if (mortar_smooth == 0.0) {
		return vec2(tint, 1.0);
	}
	else {
		min_dist = 1.0 - min_dist/mortar_size;
		return vec2(tint, smoothstep(0.0, mortar_smooth, min_dist));
	}
}
#endif

void node_tex_brick(vec3 co,
                    vec4 color1, vec4 color2,
                    vec4 mortar, float scale,
                    float mortar_size, float mortar_smooth, float bias,
                    float brick_width, float row_height,
                    float offset_amount, float offset_frequency,
                    float squash_amount, float squash_frequency,
                    out vec4 color, out float fac)
{
#ifdef BIT_OPERATIONS
	vec2 f2 = calc_brick_texture(co * scale,
	                             mortar_size, mortar_smooth, bias,
	                             brick_width, row_height,
	                             offset_amount, int(offset_frequency),
	                             squash_amount, int(squash_frequency));
	float tint = f2.x;
	float f = f2.y;
	if (f != 1.0) {
		float facm = 1.0 - tint;
		color1 = facm * color1 + tint * color2;
	}
	color = mix(color1, mortar, f);
	fac = f;
#else
	color = vec4(1.0);
	fac = 1.0;
#endif
}

void node_tex_clouds(vec3 co, float size, out vec4 color, out float fac)
{
	color = vec4(1.0);
	fac = 1.0;
}

void node_tex_environment_equirectangular(vec3 co, sampler2D ima, float lodbias, out vec4 color)
{
	color = texture2DLod(ima, uv_equirectangular(co), lodbias);
}

void node_tex_environment_mirror_ball(vec3 co, sampler2D ima, float lodbias, out vec4 color)
{
	color = texture2DLod(ima, uv_angular(co), lodbias);
}

void node_tex_environment_empty(vec3 co, out vec4 color)
{
	color = vec4(1.0, 0.0, 1.0, 1.0);
}

void node_tex_image(vec3 co, sampler2D ima, out vec4 color, out float alpha)
{
	color = texture2D(ima, co.xy);
	alpha = color.a;
}

void node_tex_image_box(vec3 texco,
                        vec3 N,
                        sampler2D ima,
                        float blend,
                        out vec4 color,
                        out float alpha)
{
	vec3 signed_N = N;

	/* project from direction vector to barycentric coordinates in triangles */
	N = vec3(abs(N.x), abs(N.y), abs(N.z));
	N /= max(N.x + N.y + N.z, 1e-6);

	/* basic idea is to think of this as a triangle, each corner representing
	 * one of the 3 faces of the cube. in the corners we have single textures,
	 * in between we blend between two textures, and in the middle we a blend
	 * between three textures.
	 *
	 * the Nxyz values are the barycentric coordinates in an equilateral
	 * triangle, which in case of blending, in the middle has a smaller
	 * equilateral triangle where 3 textures blend. this divides things into
	 * 7 zones, with an if () test for each zone */

	vec3 weight = vec3(0.0, 0.0, 0.0);
	float limit = 0.5 * (1.0 + blend);

	/* first test for corners with single texture */
	if (N.x > limit * (N.x + N.y) && N.x > limit * (N.x + N.z)) {
		weight.x = 1.0;
	}
	else if (N.y > limit * (N.x + N.y) && N.y > limit * (N.y + N.z)) {
		weight.y = 1.0;
	}
	else if (N.z > limit * (N.x + N.z) && N.z > limit * (N.y + N.z)) {
		weight.z = 1.0;
	}
	else if (blend > 0.0) {
		/* in case of blending, test for mixes between two textures */
		if (N.z < (1.0 - limit) * (N.y + N.x)) {
			weight.x = N.x / (N.x + N.y);
			weight.x = clamp((weight.x - 0.5 * (1.0 - blend)) / blend, 0.0, 1.0);
			weight.y = 1.0 - weight.x;
		}
		else if (N.x < (1.0 - limit) * (N.y + N.z)) {
			weight.y = N.y / (N.y + N.z);
			weight.y = clamp((weight.y - 0.5 * (1.0 - blend)) / blend, 0.0, 1.0);
			weight.z = 1.0 - weight.y;
		}
		else if (N.y < (1.0 - limit) * (N.x + N.z)) {
			weight.x = N.x / (N.x + N.z);
			weight.x = clamp((weight.x - 0.5 * (1.0 - blend)) / blend, 0.0, 1.0);
			weight.z = 1.0 - weight.x;
		}
		else {
			/* last case, we have a mix between three */
			weight.x = ((2.0 - limit) * N.x + (limit - 1.0)) / (2.0 * limit - 1.0);
			weight.y = ((2.0 - limit) * N.y + (limit - 1.0)) / (2.0 * limit - 1.0);
			weight.z = ((2.0 - limit) * N.z + (limit - 1.0)) / (2.0 * limit - 1.0);
		}
	}
	else {
		/* Desperate mode, no valid choice anyway, fallback to one side.*/
		weight.x = 1.0;
	}
	/* Sample all three projections unconditionally: texture2D inside a branch that changes per pixel
	 * gets undefined derivatives, so the mip level breaks along the blend borders (seam lines). */
	vec2 uvx = texco.yz;
	if (signed_N.x < 0.0) {
		uvx.x = 1.0 - uvx.x;
	}
	vec2 uvy = texco.xz;
	if (signed_N.y > 0.0) {
		uvy.x = 1.0 - uvy.x;
	}
	vec2 uvz = texco.yx;
	if (signed_N.z > 0.0) {
		uvz.x = 1.0 - uvz.x;
	}
	color = weight.x * texture2D(ima, uvx) + weight.y * texture2D(ima, uvy) + weight.z * texture2D(ima, uvz);

	alpha = color.a;
}

void node_tex_image_empty(vec3 co, out vec4 color, out float alpha)
{
	color = vec4(0.0);
	alpha = 0.0;
}

void node_tex_magic(vec3 co, float scale, float distortion, float depth, out vec4 color, out float fac)
{
	vec3 p = co * scale;
	float x = sin((p.x + p.y + p.z) * 5.0);
	float y = cos((-p.x + p.y - p.z) * 5.0);
	float z = -cos((-p.x - p.y + p.z) * 5.0);

	if (depth > 0.0) {
		x *= distortion;
		y *= distortion;
		z *= distortion;
		y = -cos(x - y + z);
		y *= distortion;
		if (depth > 1.0) {
			x = cos(x - y - z);
			x *= distortion;
			if (depth > 2.0) {
				z = sin(-x - y - z);
				z *= distortion;
				if (depth > 3.0) {
					x = -cos(-x + y - z);
					x *= distortion;
					if (depth > 4.0) {
						y = -sin(-x + y + z);
						y *= distortion;
						if (depth > 5.0) {
							y = -cos(-x + y + z);
							y *= distortion;
							if (depth > 6.0) {
								x = cos(x + y + z);
								x *= distortion;
								if (depth > 7.0) {
									z = sin(x + y - z);
									z *= distortion;
									if (depth > 8.0) {
										x = -cos(-x - y + z);
										x *= distortion;
										if (depth > 9.0) {
											y = -sin(x - y + z);
											y *= distortion;
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}
	if (distortion != 0.0) {
		distortion *= 2.0;
		x /= distortion;
		y /= distortion;
		z /= distortion;
	}

	color = vec4(0.5 - x, 0.5 - y, 0.5 - z, 1.0);
	fac = (color.x + color.y + color.z) / 3.0;
}

#ifdef BIT_OPERATIONS
float noise_fade(float t)
{
	return t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
}

float noise_scale3(float result)
{
	return 0.9820 * result;
}

float noise_nerp(float t, float a, float b)
{
	return (1.0 - t) * a + t * b;
}

float noise_grad(uint hash, float x, float y, float z)
{
	uint h = hash & 15u;
	float u = h < 8u ? x : y;
	float vt = ((h == 12u) || (h == 14u)) ? x : z;
	float v = h < 4u ? y : vt;
	return (((h & 1u) != 0u) ? -u : u) + (((h & 2u) != 0u) ? -v : v);
}

float noise_perlin(float x, float y, float z)
{
	int X; float fx = floorfrac(x, X);
	int Y; float fy = floorfrac(y, Y);
	int Z; float fz = floorfrac(z, Z);

	float u = noise_fade(fx);
	float v = noise_fade(fy);
	float w = noise_fade(fz);

	float noise_u[2], noise_v[2];

	noise_u[0] = noise_nerp(u,
	        noise_grad(hash(X, Y, Z), fx, fy, fz),
	        noise_grad(hash(X + 1, Y, Z), fx - 1.0, fy, fz));

	noise_u[1] = noise_nerp(u,
	        noise_grad(hash(X, Y + 1, Z), fx, fy - 1.0, fz),
	        noise_grad(hash(X + 1, Y + 1, Z), fx - 1.0, fy - 1.0, fz));

	noise_v[0] = noise_nerp(v, noise_u[0], noise_u[1]);

	noise_u[0] = noise_nerp(u,
	        noise_grad(hash(X, Y, Z + 1), fx, fy, fz - 1.0),
	        noise_grad(hash(X + 1, Y, Z + 1), fx - 1.0, fy, fz - 1.0));

	noise_u[1] = noise_nerp(u,
	        noise_grad(hash(X, Y + 1, Z + 1), fx, fy - 1.0, fz - 1.0),
	        noise_grad(hash(X + 1, Y + 1, Z + 1), fx - 1.0, fy - 1.0, fz - 1.0));

	noise_v[1] = noise_nerp(v, noise_u[0], noise_u[1]);

	return noise_scale3(noise_nerp(w, noise_v[0], noise_v[1]));
}

float noise(vec3 p)
{
	return 0.5 * noise_perlin(p.x, p.y, p.z) + 0.5;
}

float snoise(vec3 p)
{
	return noise_perlin(p.x, p.y, p.z);
}

float noise_turbulence(vec3 p, float octaves, int hard)
{
	float fscale = 1.0;
	float amp = 1.0;
	float sum = 0.0;
	int i, n;
	octaves = clamp(octaves, 0.0, 16.0);
	n = int(octaves);
	for (i = 0; i <= n; i++) {
		float t = noise(fscale * p);
		if (hard != 0) {
			t = abs(2.0 * t - 1.0);
		}
		sum += t * amp;
		amp *= 0.5;
		fscale *= 2.0;
	}
	float rmd = octaves - floor(octaves);
	if  (rmd != 0.0) {
		float t = noise(fscale * p);
		if (hard != 0) {
			t = abs(2.0 * t - 1.0);
		}
		float sum2 = sum + t * amp;
		sum *= (float(1 << n) / float((1 << (n + 1)) - 1));
		sum2 *= (float(1 << (n + 1)) / float((1 << (n + 2)) - 1));
		return (1.0 - rmd) * sum + rmd * sum2;
	}
	else {
		sum *= (float(1 << n) / float((1 << (n + 1)) - 1));
		return sum;
	}
}
#endif  // BIT_OPERATIONS

void node_tex_noise(vec3 co, float scale, float detail, float distortion, out vec4 color, out float fac)
{
#ifdef BIT_OPERATIONS
	vec3 p = co * scale;
	int hard = 0;
	if (distortion != 0.0) {
		vec3 r, offset = vec3(13.5, 13.5, 13.5);
		r.x = noise(p + offset) * distortion;
		r.y = noise(p) * distortion;
		r.z = noise(p - offset) * distortion;
		p += r;
	}

	fac = noise_turbulence(p, detail, hard);
	color = vec4(fac,
	             noise_turbulence(vec3(p.y, p.x, p.z), detail, hard),
	             noise_turbulence(vec3(p.y, p.z, p.x), detail, hard),
	             1);
#else  // BIT_OPERATIONS
	color = vec4(1.0);
	fac = 1.0;
#endif  // BIT_OPERATIONS
}


#ifdef BIT_OPERATIONS

/* Musgrave fBm
 *
 * H: fractal increment parameter
 * lacunarity: gap between successive frequencies
 * octaves: number of frequencies in the fBm
 *
 * from "Texturing and Modelling: A procedural approach"
 */

float noise_musgrave_fBm(vec3 p, float H, float lacunarity, float octaves)
{
	float rmd;
	float value = 0.0;
	float pwr = 1.0;
	float pwHL = pow(lacunarity, -H);
	int i;

	for (i = 0; i < int(octaves); i++) {
		value += snoise(p) * pwr;
		pwr *= pwHL;
		p *= lacunarity;
	}

	rmd = octaves - floor(octaves);
	if (rmd != 0.0)
		value += rmd * snoise(p) * pwr;

	return value;
}

/* Musgrave Multifractal
 *
 * H: highest fractal dimension
 * lacunarity: gap between successive frequencies
 * octaves: number of frequencies in the fBm
 */

float noise_musgrave_multi_fractal(vec3 p, float H, float lacunarity, float octaves)
{
	float rmd;
	float value = 1.0;
	float pwr = 1.0;
	float pwHL = pow(lacunarity, -H);
	int i;

	for (i = 0; i < int(octaves); i++) {
		value *= (pwr * snoise(p) + 1.0);
		pwr *= pwHL;
		p *= lacunarity;
	}

	rmd = octaves - floor(octaves);
	if (rmd != 0.0)
		value *= (rmd * pwr * snoise(p) + 1.0); /* correct? */

	return value;
}

/* Musgrave Heterogeneous Terrain
 *
 * H: fractal dimension of the roughest area
 * lacunarity: gap between successive frequencies
 * octaves: number of frequencies in the fBm
 * offset: raises the terrain from `sea level'
 */

float noise_musgrave_hetero_terrain(vec3 p, float H, float lacunarity, float octaves, float offset)
{
	float value, increment, rmd;
	float pwHL = pow(lacunarity, -H);
	float pwr = pwHL;
	int i;

	/* first unscaled octave of function; later octaves are scaled */
	value = offset + snoise(p);
	p *= lacunarity;

	for (i = 1; i < int(octaves); i++) {
		increment = (snoise(p) + offset) * pwr * value;
		value += increment;
		pwr *= pwHL;
		p *= lacunarity;
	}

	rmd = octaves - floor(octaves);
	if (rmd != 0.0) {
		increment = (snoise(p) + offset) * pwr * value;
		value += rmd * increment;
	}

	return value;
}

/* Hybrid Additive/Multiplicative Multifractal Terrain
 *
 * H: fractal dimension of the roughest area
 * lacunarity: gap between successive frequencies
 * octaves: number of frequencies in the fBm
 * offset: raises the terrain from `sea level'
 */

float noise_musgrave_hybrid_multi_fractal(vec3 p, float H, float lacunarity, float octaves, float offset, float gain)
{
	float result, signal, weight, rmd;
	float pwHL = pow(lacunarity, -H);
	float pwr = pwHL;
	int i;

	result = snoise(p) + offset;
	weight = gain * result;
	p *= lacunarity;

	for (i = 1; (weight > 0.001f) && (i < int(octaves)); i++) {
		if (weight > 1.0)
			weight = 1.0;

		signal = (snoise(p) + offset) * pwr;
		pwr *= pwHL;
		result += weight * signal;
		weight *= gain * signal;
		p *= lacunarity;
	}

	rmd = octaves - floor(octaves);
	if (rmd != 0.0)
		result += rmd * ((snoise(p) + offset) * pwr);

	return result;
}

/* Ridged Multifractal Terrain
 *
 * H: fractal dimension of the roughest area
 * lacunarity: gap between successive frequencies
 * octaves: number of frequencies in the fBm
 * offset: raises the terrain from `sea level'
 */

float noise_musgrave_ridged_multi_fractal(vec3 p, float H, float lacunarity, float octaves, float offset, float gain)
{
	float result, signal, weight;
	float pwHL = pow(lacunarity, -H);
	float pwr = pwHL;
	int i;

	signal = offset - abs(snoise(p));
	signal *= signal;
	result = signal;
	weight = 1.0;

	for (i = 1; i < int(octaves); i++) {
		p *= lacunarity;
		weight = clamp(signal * gain, 0.0, 1.0);
		signal = offset - abs(snoise(p));
		signal *= signal;
		signal *= weight;
		result += signal * pwr;
		pwr *= pwHL;
	}

	return result;
}

float svm_musgrave(int type,
                   float dimension,
                   float lacunarity,
                   float octaves,
                   float offset,
                   float intensity,
                   float gain,
                   vec3 p)
{
	if (type == 0 /*NODE_MUSGRAVE_MULTIFRACTAL*/)
		return intensity * noise_musgrave_multi_fractal(p, dimension, lacunarity, octaves);
	else if (type == 1 /*NODE_MUSGRAVE_FBM*/)
		return intensity * noise_musgrave_fBm(p, dimension, lacunarity, octaves);
	else if (type == 2 /*NODE_MUSGRAVE_HYBRID_MULTIFRACTAL*/)
		return intensity * noise_musgrave_hybrid_multi_fractal(p, dimension, lacunarity, octaves, offset, gain);
	else if (type == 3 /*NODE_MUSGRAVE_RIDGED_MULTIFRACTAL*/)
		return intensity * noise_musgrave_ridged_multi_fractal(p, dimension, lacunarity, octaves, offset, gain);
	else if (type == 4 /*NODE_MUSGRAVE_HETERO_TERRAIN*/)
		return intensity * noise_musgrave_hetero_terrain(p, dimension, lacunarity, octaves, offset);
	return 0.0;
}
#endif  // #ifdef BIT_OPERATIONS

void node_tex_musgrave(vec3 co,
                       float scale,
                       float detail,
                       float dimension,
                       float lacunarity,
                       float offset,
                       float gain,
                       float type,
                       out vec4 color,
                       out float fac)
{
#ifdef BIT_OPERATIONS
	fac = svm_musgrave(int(type),
	                   dimension,
	                   lacunarity,
	                   detail,
	                   offset,
	                   1.0,
	                   gain,
	                   co * scale);
#else
	fac = 1.0;
#endif

	color = vec4(fac, fac, fac, 1.0);
}

/* Blackbody and Wavelength: ports of svm_math_blackbody_color and svm_node_wavelength from Cycles. */

void node_blackbody(float temperature, out vec4 color)
{
	float t = temperature;
	if (t >= 12000.0) {
		color = vec4(0.826270103, 0.994478524, 1.56626022, 1.0);
		return;
	}
	if (t < 965.0) {
		color = vec4(4.70366907, 0.0, 0.0, 1.0);
		return;
	}

	vec3 r, g;
	vec4 b;
	if (t >= 6365.0) {
		r = vec3(3.78765709e+03, 9.36026367e-06, 3.98995841e-01);
		g = vec3(-5.00279505e+02, -4.59745390e-06, 1.09090465e+00);
		b = vec4(6.72595954e-13, -2.73059993e-08, 4.24068546e-04, -7.52204323e-01);
	}
	else if (t >= 3315.0) {
		r = vec3(4.60124770e+03, 2.89727618e-05, 1.48001316e-01);
		g = vec3(-1.18134453e+03, -2.18913373e-05, 1.30656109e+00);
		b = vec4(-2.22463426e-13, -1.55078698e-08, 3.81675160e-04, -7.30646033e-01);
	}
	else if (t >= 1902.0) {
		r = vec3(4.66849800e+03, 2.85655028e-05, 1.29075375e-01);
		g = vec3(-1.42546105e+03, -4.01730887e-05, 1.44002695e+00);
		b = vec4(-2.02524603e-11, 1.79435860e-07, -2.60561875e-04, -1.41761141e-02);
	}
	else if (t >= 1449.0) {
		r = vec3(4.10671449e+03, -8.61949938e-05, 6.41423749e-01);
		g = vec3(-1.22075471e+03, 2.56245413e-05, 1.20753416e+00);
		b = vec4(0.0);
	}
	else if (t >= 1167.0) {
		r = vec3(3.37763626e+03, -4.34581697e-04, 1.64843306e+00);
		g = vec3(-1.00402363e+03, 1.29189794e-04, 9.08181524e-01);
		b = vec4(0.0);
	}
	else {
		r = vec3(2.52432244e+03, -1.06185848e-03, 3.11067539e+00);
		g = vec3(-7.50343014e+02, 3.15679613e-04, 4.73464526e-01);
		b = vec4(0.0);
	}

	float t_inv = 1.0 / t;
	color = vec4(r.x * t_inv + r.y * t + r.z,
	             g.x * t_inv + g.y * t + g.z,
	             ((b.x * t + b.y) * t + b.z) * t + b.w,
	             1.0);
}

/* Linear Rec.709 primaries, the Cycles default for xyz_to_rgb. */
vec3 node_xyz_to_rgb(vec3 xyz)
{
	return vec3(dot(vec3(3.240479, -1.537150, -0.498535), xyz),
	            dot(vec3(-0.969256, 1.875991, 0.041556), xyz),
	            dot(vec3(0.055648, -0.204043, 1.057311), xyz));
}

void node_wavelength(float wavelength, out vec4 color)
{
	const vec3 cie_colour_match[81] = vec3[81](
	vec3(0.0014,0.0000,0.0065), vec3(0.0022,0.0001,0.0105), vec3(0.0042,0.0001,0.0201),
	vec3(0.0076,0.0002,0.0362), vec3(0.0143,0.0004,0.0679), vec3(0.0232,0.0006,0.1102),
	vec3(0.0435,0.0012,0.2074), vec3(0.0776,0.0022,0.3713), vec3(0.1344,0.0040,0.6456),
	vec3(0.2148,0.0073,1.0391), vec3(0.2839,0.0116,1.3856), vec3(0.3285,0.0168,1.6230),
	vec3(0.3483,0.0230,1.7471), vec3(0.3481,0.0298,1.7826), vec3(0.3362,0.0380,1.7721),
	vec3(0.3187,0.0480,1.7441), vec3(0.2908,0.0600,1.6692), vec3(0.2511,0.0739,1.5281),
	vec3(0.1954,0.0910,1.2876), vec3(0.1421,0.1126,1.0419), vec3(0.0956,0.1390,0.8130),
	vec3(0.0580,0.1693,0.6162), vec3(0.0320,0.2080,0.4652), vec3(0.0147,0.2586,0.3533),
	vec3(0.0049,0.3230,0.2720), vec3(0.0024,0.4073,0.2123), vec3(0.0093,0.5030,0.1582),
	vec3(0.0291,0.6082,0.1117), vec3(0.0633,0.7100,0.0782), vec3(0.1096,0.7932,0.0573),
	vec3(0.1655,0.8620,0.0422), vec3(0.2257,0.9149,0.0298), vec3(0.2904,0.9540,0.0203),
	vec3(0.3597,0.9803,0.0134), vec3(0.4334,0.9950,0.0087), vec3(0.5121,1.0000,0.0057),
	vec3(0.5945,0.9950,0.0039), vec3(0.6784,0.9786,0.0027), vec3(0.7621,0.9520,0.0021),
	vec3(0.8425,0.9154,0.0018), vec3(0.9163,0.8700,0.0017), vec3(0.9786,0.8163,0.0014),
	vec3(1.0263,0.7570,0.0011), vec3(1.0567,0.6949,0.0010), vec3(1.0622,0.6310,0.0008),
	vec3(1.0456,0.5668,0.0006), vec3(1.0026,0.5030,0.0003), vec3(0.9384,0.4412,0.0002),
	vec3(0.8544,0.3810,0.0002), vec3(0.7514,0.3210,0.0001), vec3(0.6424,0.2650,0.0000),
	vec3(0.5419,0.2170,0.0000), vec3(0.4479,0.1750,0.0000), vec3(0.3608,0.1382,0.0000),
	vec3(0.2835,0.1070,0.0000), vec3(0.2187,0.0816,0.0000), vec3(0.1649,0.0610,0.0000),
	vec3(0.1212,0.0446,0.0000), vec3(0.0874,0.0320,0.0000), vec3(0.0636,0.0232,0.0000),
	vec3(0.0468,0.0170,0.0000), vec3(0.0329,0.0119,0.0000), vec3(0.0227,0.0082,0.0000),
	vec3(0.0158,0.0057,0.0000), vec3(0.0114,0.0041,0.0000), vec3(0.0081,0.0029,0.0000),
	vec3(0.0058,0.0021,0.0000), vec3(0.0041,0.0015,0.0000), vec3(0.0029,0.0010,0.0000),
	vec3(0.0020,0.0007,0.0000), vec3(0.0014,0.0005,0.0000), vec3(0.0010,0.0004,0.0000),
	vec3(0.0007,0.0002,0.0000), vec3(0.0005,0.0002,0.0000), vec3(0.0003,0.0001,0.0000),
	vec3(0.0002,0.0001,0.0000), vec3(0.0002,0.0001,0.0000), vec3(0.0001,0.0000,0.0000),
	vec3(0.0001,0.0000,0.0000), vec3(0.0001,0.0000,0.0000), vec3(0.0000,0.0000,0.0000)
	);

	float ii = (wavelength - 380.0) * (1.0 / 5.0);
	int i = int(ii);
	vec3 xyz;

	if (ii < 0.0 || i >= 80) {
		xyz = vec3(0.0);
	}
	else {
		xyz = mix(cie_colour_match[i], cie_colour_match[i + 1], ii - float(i));
	}

	vec3 rgb = node_xyz_to_rgb(xyz) * (1.0 / 2.52);
	color = vec4(max(rgb, vec3(0.0)), 1.0);
}

/* Preetham sky, port of sky_radiance_old from Cycles (kernel/svm/svm_sky.h).
 * The coefficients are computed on the CPU in node_shader_tex_sky.c. */
float sky_perez_function(vec4 lam, float lam4, float theta, float gamma)
{
	float cgamma = cos(gamma);
	return (1.0 + lam.x * exp(lam.y / cos(theta))) * (1.0 + lam.z * exp(lam.w * gamma) + lam4 * cgamma * cgamma);
}

void node_tex_sky(vec3 co, vec2 sun, vec3 radiance, vec4 config_x, vec4 config_y, vec4 config_z, vec3 config_last,
                  out vec4 color)
{
	float len = length(co);
	vec3 dir = (len > 0.0) ? co / len : vec3(0.0, 0.0, 1.0);

	float theta = acos(clamp(dir.z, -1.0, 1.0));
	float phi = atan(dir.x, dir.y);
	float sunphi = sun.x;
	float suntheta = sun.y;

	float cospsi = sin(theta) * sin(suntheta) * cos(sunphi - phi) + cos(theta) * cos(suntheta);
	float gamma = acos(clamp(cospsi, -1.0, 1.0));

	theta = min(theta, M_PI * 0.5 - 0.001);

	float x = radiance.y * sky_perez_function(config_y, config_last.y, theta, gamma);
	float y = radiance.z * sky_perez_function(config_z, config_last.z, theta, gamma);
	float Y = radiance.x * sky_perez_function(config_x, config_last.x, theta, gamma);

	float X = (y != 0.0) ? (x / y) * Y : 0.0;
	float Z = (y != 0.0 && Y != 0.0) ? (1.0 - x - y) / y * Y : 0.0;

	color = vec4(node_xyz_to_rgb(vec3(X, Y, Z)), 1.0);
}

/* Hosek / Wilkie, same as sky_radiance_new in Cycles (kernel/svm/svm_sky.h). The 9 coefficients of each
 * channel come in a mat3: c[0].xyz = 0..2, c[1].xyz = 3..5, c[2].xyz = 6..8. */
float sky_hosek_internal(mat3 c, float theta, float gamma)
{
	float ctheta = cos(theta);
	float cgamma = cos(gamma);
	float expM = exp(c[1].y * gamma);
	float rayM = cgamma * cgamma;
	float mieM = (1.0 + rayM) / pow(1.0 + c[2].z * c[2].z - 2.0 * c[2].z * cgamma, 1.5);
	float zenith = sqrt(ctheta);

	return (1.0 + c[0].x * exp(c[0].y / (ctheta + 0.01))) *
	       (c[0].z + c[1].x * expM + c[1].z * rayM + c[2].x * mieM + c[2].y * zenith);
}

void node_tex_sky_hosek(vec3 co, vec2 sun, vec3 radiance, mat3 config_x, mat3 config_y, mat3 config_z,
                        out vec4 color)
{
	float len = length(co);
	vec3 dir = (len > 0.0) ? co / len : vec3(0.0, 0.0, 1.0);

	float theta = acos(clamp(dir.z, -1.0, 1.0));
	float phi = atan(dir.x, dir.y);
	float cospsi = sin(theta) * sin(sun.y) * cos(sun.x - phi) + cos(theta) * cos(sun.y);
	float gamma = acos(clamp(cospsi, -1.0, 1.0));

	theta = min(theta, M_PI * 0.5 - 0.001);

	vec3 xyz = vec3(sky_hosek_internal(config_x, theta, gamma) * radiance.x,
	                sky_hosek_internal(config_y, theta, gamma) * radiance.y,
	                sky_hosek_internal(config_z, theta, gamma) * radiance.z);

	color = vec4(node_xyz_to_rgb(xyz) * (2.0 * M_PI / 683.0), 1.0);
}

void node_tex_voronoi(vec3 co, float scale, float exponent, float coloring, out vec4 color, out float fac)
{
#ifdef BIT_OPERATIONS
	vec3 p = co * scale;
	int xx, yy, zz, xi, yi, zi;
	float da[4];
	vec3 pa[4];

	xi = floor_to_int(p[0]);
	yi = floor_to_int(p[1]);
	zi = floor_to_int(p[2]);

	da[0] = 1e+10;
	da[1] = 1e+10;
	da[2] = 1e+10;
	da[3] = 1e+10;

	for (xx = xi - 1; xx <= xi + 1; xx++) {
		for (yy = yi - 1; yy <= yi + 1; yy++) {
			for (zz = zi - 1; zz <= zi + 1; zz++) {
				vec3 ip = vec3(xx, yy, zz);
				vec3 vp = cellnoise_color(ip);
				vec3 pd = p - (vp + ip);
				float d = dot(pd, pd);
				vp += vec3(xx, yy, zz);
				if (d < da[0]) {
					da[3] = da[2];
					da[2] = da[1];
					da[1] = da[0];
					da[0] = d;
					pa[3] = pa[2];
					pa[2] = pa[1];
					pa[1] = pa[0];
					pa[0] = vp;
				}
				else if (d < da[1]) {
					da[3] = da[2];
					da[2] = da[1];
					da[1] = d;

					pa[3] = pa[2];
					pa[2] = pa[1];
					pa[1] = vp;
				}
				else if (d < da[2]) {
					da[3] = da[2];
					da[2] = d;

					pa[3] = pa[2];
					pa[2] = vp;
				}
				else if (d < da[3]) {
					da[3] = d;
					pa[3] = vp;
				}
			}
		}
	}

	if (coloring == 0.0) {
		fac = abs(da[0]);
		color = vec4(fac, fac, fac, 1);
	}
	else {
		color = vec4(cellnoise_color(pa[0]), 1);
		fac = (color.x + color.y + color.z) * (1.0 / 3.0);
	}
#else  // BIT_OPERATIONS
	color = vec4(1.0);
	fac = 1.0;
#endif  // BIT_OPERATIONS
}

#ifdef BIT_OPERATIONS
float calc_wave(vec3 p, float distortion, float detail, float detail_scale, int wave_type, int wave_profile)
{
	float n;

	if (wave_type == 0) /* type bands */
		n = (p.x + p.y + p.z) * 10.0;
	else /* type rings */
		n = length(p) * 20.0;

	if (distortion != 0.0)
		n += distortion * noise_turbulence(p * detail_scale, detail, 0);

	if (wave_profile == 0) { /* profile sin */
		return 0.5 + 0.5 * sin(n);
	}
	else { /* profile saw */
		n /= 2.0 * M_PI;
		n -= int(n);
		return (n < 0.0) ? n + 1.0 : n;
	}
}
#endif  // BIT_OPERATIONS

void node_tex_wave(
        vec3 co, float scale, float distortion, float detail, float detail_scale, float wave_type, float wave_profile,
        out vec4 color, out float fac)
{
#ifdef BIT_OPERATIONS
	float f;
	f = calc_wave(co * scale, distortion, detail, detail_scale, int(wave_type), int(wave_profile));

	color = vec4(f, f, f, 1.0);
	fac = f;
#else  // BIT_OPERATIONS
	color = vec4(1.0);
	fac = 1.0;
#endif  // BIT_OPERATIONS
}

/* light path */

/* Hair Info on a mesh: no strands, so all outputs are zero, as Cycles returns for non-curve geometry. */
void node_hair_info(out float is_strand, out float intercept, out float thickness, out vec3 tangent_normal,
                    out float random)
{
	is_strand = 0.0;
	intercept = 0.0;
	thickness = 0.0;
	tangent_normal = vec3(0.0);
	random = 0.0;
}

void node_light_path(
	vec3 viewpos,
	out float is_camera_ray,
	out float is_shadow_ray,
	out float is_diffuse_ray,
	out float is_glossy_ray,
	out float is_singular_ray,
	out float is_reflection_ray,
	out float is_transmission_ray,
	out float ray_length,
	out float ray_depth,
	out float diffuse_depth,
	out float glossy_depth,
	out float transparent_depth,
	out float transmission_depth)
{
	is_camera_ray = 1.0;
	is_shadow_ray = 0.0;
	is_diffuse_ray = 0.0;
	is_glossy_ray = 0.0;
	is_singular_ray = 0.0;
	is_reflection_ray = 0.0;
	is_transmission_ray = 0.0;
	ray_length = length(viewpos);
	ray_depth = 1.0;
	diffuse_depth = 1.0;
	glossy_depth = 1.0;
	transparent_depth = 1.0;
	transmission_depth = 1.0;
}

void node_light_falloff(float strength, float tsmooth, vec3 viewpos, out float quadratic, out float linear, out float constant)
{
	/* Same as Cycles for a camera ray: ray length is the distance from the camera. */
	float ray_length = length(viewpos);
	float squared = ray_length * ray_length;
	if (tsmooth > 0.0) {
		strength *= squared / (tsmooth + squared);
	}
	quadratic = strength;
	linear = strength * ray_length;
	constant = strength * squared;
}

void node_object_info(mat4 obmat, vec3 info, out vec3 location, out float object_index, out float material_index, out float random)
{
	location = obmat[3].xyz;
	object_index = info.x;
	material_index = info.y;
	random = info.z;
}

void node_normal_map(vec4 tangent, vec3 normal, vec3 texnormal, out vec3 outnormal)
{
	outnormal = tbn_perturb(tangent, normal, texnormal);
}

void node_bump(float strength, float dist, float height, vec3 N, vec3 surf_pos, float invert, out vec3 result)
{
	if (invert != 0.0) {
		dist *= -1.0;
	}
	vec3 dPdx = dFdx(surf_pos);
	vec3 dPdy = dFdy(surf_pos);

	/* Get surface tangents from normal. */
	vec3 Rx = cross(dPdy, N);
	vec3 Ry = cross(N, dPdx);

	/* Compute surface gradient and determinant. */
	float det = dot(dPdx, Rx);
	float absdet = abs(det);

	float dHdx = dFdx(height);
	float dHdy = dFdy(height);
	vec3 surfgrad = dHdx * Rx + dHdy * Ry;

	strength = max(strength, 0.0);

	result = normalize(absdet * N - dist * sign(det) * surfgrad);
	result = normalize(strength * result + (1.0 - strength) * N);
}

void node_bevel(float radius, vec3 N, out vec3 result)
{
	result = N;
}

void node_displacement_object(float height, float midlevel, float scale, vec3 N, mat4 obmat, out vec3 result)
{
	N = (vec4(N, 0.0) * obmat).xyz;
	result = (height - midlevel) * scale * normalize(N);
	result = (obmat * vec4(result, 0.0)).xyz;
}

void node_displacement_world(float height, float midlevel, float scale, vec3 N, out vec3 result)
{
	result = (height - midlevel) * scale * normalize(N);
}

void node_vector_displacement_tangent(vec4 vector, float midlevel, float scale, vec4 tangent, vec3 normal, mat4 obmat, mat4 viewmat, out vec3 result)
{
	vec3 N_object = normalize(((vec4(normal, 0.0) * viewmat) * obmat).xyz);
	vec3 T_object = normalize(((vec4(tangent.xyz, 0.0) * viewmat) * obmat).xyz);
	vec3 B_object = tangent.w * normalize(cross(N_object, T_object));

	vec3 offset = (vector.xyz - vec3(midlevel)) * scale;
	result = offset.x * T_object + offset.y * N_object + offset.z * B_object;
	result = (obmat * vec4(result, 0.0)).xyz;
}

void node_vector_displacement_object(vec4 vector, float midlevel, float scale, mat4 obmat, out vec3 result)
{
	result = (vector.xyz - vec3(midlevel)) * scale;
	result = (obmat * vec4(result, 0.0)).xyz;
}

void node_vector_displacement_world(vec4 vector, float midlevel, float scale, out vec3 result)
{
	result = (vector.xyz - vec3(midlevel)) * scale;
}

/* Volume nodes (Game PBR): homogeneous medium inside the object's local box [-1, 1]^3 (the default
 * cube; object scale and rotation apply), along the view ray up to the opaque scene behind (depth copy
 * of the solid pass). Both faces may be drawn: the segment is counted once, on front faces from
 * outside and on back faces with the camera inside the box. Returns the length, mid = its middle. */
float volume_segment(vec3 I, mat4 viewinv, mat4 obinv, sampler2D depthtex, out vec3 mid)
{
	vec3 dir = -scene_view_vector(I);
	vec3 ro = (gl_ProjectionMatrix[3][3] == 0.0) ? vec3(0.0) : vec3(I.xy, 0.0);
	mat4 m = obinv * viewinv;
	vec3 ro_o = (m * vec4(ro, 1.0)).xyz;
	vec3 d_o = (m * vec4(dir, 0.0)).xyz;
	d_o = mix(d_o, vec3(1e-8), lessThan(abs(d_o), vec3(1e-8)));
	vec3 ta = (vec3(-1.0) - ro_o) / d_o;
	vec3 tb = (vec3(1.0) - ro_o) / d_o;
	vec3 tmin = min(ta, tb);
	vec3 tmax = max(ta, tb);
	float t0 = max(max(tmin.x, tmin.y), tmin.z);
	float t1 = min(min(tmax.x, tmax.y), tmax.z);
	mid = I;
	if ((t0 > 0.0) != gl_FrontFacing) {
		return 0.0;
	}
	t0 = max(t0, 0.0);
	vec2 size = vec2(textureSize(depthtex, 0));
	if (size.x > 1.0) {
		vec2 uv = gl_FragCoord.xy / size;
		vec4 sp = gl_ProjectionMatrixInverse * vec4(uv * 2.0 - 1.0, texture(depthtex, uv).x * 2.0 - 1.0, 1.0);
		t1 = min(t1, dot(sp.xyz / sp.w - ro, dir));
	}
	mid = ro + dir * (0.5 * (t0 + t1));
	return max(t1 - t0, 0.0);
}

/* Beer-Lambert through the segment, with single scattering of the scene lights at its middle
 * (Henyey-Greenstein phase, shadow at that point) plus the World color, and emission. With the
 * scene color copy (Alpha Blend) the scene behind is tinted per channel; without it the
 * transmittance is averaged into alpha. */
void volume_shade(vec3 sigma_a, vec3 sigma_s, vec3 emission, float g, vec3 I, mat4 viewinv, mat4 obinv,
                  vec3 ambient, sampler2D depthtex, sampler2D scol, out vec4 result)
{
	vec3 P;
	float t = volume_segment(I, viewinv, obinv, depthtex, P);
	vec3 sigma_t = max(sigma_a, vec3(0.0)) + max(sigma_s, vec3(0.0));
	vec3 Tr = exp(-sigma_t * t);

	vec3 Ls = ambient;
	if (t > 0.0 && dot(sigma_s, sigma_s) > 0.0) {
		vec3 V = scene_view_vector(P);
		g = clamp(g, -0.99, 0.99);
		float g2 = g * g;
		for (int i = 0; i < NUM_LIGHTS; i++) {
			vec3 l;
			float atten;
			if (!scene_light_dir(i, P, l, atten)) {
				continue;
			}
			/* phase times 4 pi: isotropic = 1, as the diffuse BSDF's light */
			float phase = (1.0 - g2) / pow(max(1.0 + g2 - 2.0 * g * dot(-l, V), 1e-4), 1.5);
			Ls += SCENE_LIGHT(i).diffuse.rgb * phase * scene_light_visibility(i, P, l, 1.0, atten);
		}
	}
	vec3 src = max(sigma_s, vec3(0.0)) * Ls + emission;
	bvec3 thin = lessThan(sigma_t, vec3(1e-5));
	vec3 L = src * mix((vec3(1.0) - Tr) / max(sigma_t, vec3(1e-5)), vec3(t), thin);

	ivec2 size = textureSize(scol, 0);
	if (size.x > 1) {
		vec3 bg = texture(scol, gl_FragCoord.xy / vec2(size)).rgb;
		result = vec4(bg * Tr + L, 1.0);
		return;
	}
	float a = clamp(1.0 - dot(Tr, vec3(1.0 / 3.0)), 0.0, 1.0);
	result = vec4(L / max(a, 1e-3), a);
}

void node_volume_absorption(vec4 color, float density, vec3 I, mat4 viewinv, mat4 obinv, vec3 ambient,
                            sampler2D depthtex, sampler2D scol, out vec4 result)
{
	/* as Cycles: absorption (1 - color) * density, no scattering */
	vec3 sigma_a = max(vec3(1.0) - color.rgb, vec3(0.0)) * max(density, 0.0);
	volume_shade(sigma_a, vec3(0.0), vec3(0.0), 0.0, I, viewinv, obinv, ambient, depthtex, scol, result);
}

void node_volume_scatter(vec4 color, float density, float anisotropy, vec3 I, mat4 viewinv, mat4 obinv,
                         vec3 ambient, sampler2D depthtex, sampler2D scol, out vec4 result)
{
	/* as Cycles: scattering color * density, no absorption */
	vec3 sigma_s = max(color.rgb, vec3(0.0)) * max(density, 0.0);
	volume_shade(vec3(0.0), sigma_s, vec3(0.0), anisotropy, I, viewinv, obinv, ambient, depthtex, scol, result);
}

void node_volume_principled(vec4 color, float density, float anisotropy, vec4 absorption_color,
                            float emission_strength, vec4 emission_color, float blackbody_intensity,
                            vec4 blackbody_tint, float temperature, vec3 I, mat4 viewinv, mat4 obinv,
                            vec3 ambient, sampler2D depthtex, sampler2D scol, out vec4 result)
{
	/* svm_node_principled_volume of Cycles without the attributes (no smoke data in a mesh) */
	density = max(density, 0.0);
	vec3 sigma_s = max(color.rgb, vec3(0.0)) * density;
	vec3 sigma_a = max(vec3(1.0) - color.rgb, vec3(0.0)) * max(vec3(1.0) - absorption_color.rgb, vec3(0.0)) * density;
	vec3 emission = emission_color.rgb * max(emission_strength, 0.0);
	if (blackbody_intensity > 0.0 && temperature > 1.0) {
		vec4 bb;
		node_blackbody(temperature, bb);
		float lum = dot(bb.rgb, vec3(0.2126, 0.7152, 0.0722));
		if (lum > 0.0) {
			/* Stefan-Boltzmann, scaled as Cycles: T^4 * 5.670373e-8 * 1e-6 / pi */
			float T2 = temperature * temperature;
			emission += bb.rgb / lum * blackbody_tint.rgb * blackbody_intensity * T2 * T2 * (5.670373e-14 / M_PI);
		}
	}
	volume_shade(sigma_a, sigma_s, emission, anisotropy, I, viewinv, obinv, ambient, depthtex, scol, result);
}

/* output */

void node_output_material(vec4 surface, vec4 volume, vec3 displacement, out vec4 result)
{
	result = surface;
}

void node_output_world(vec4 surface, vec4 volume, out vec4 result)
{
	result = surface;
}

void mtex_parallax(vec3 texco, vec3 vp, vec4 tangent, vec3 vn, sampler2D ima, float numsteps,
				  float bumpscale, vec3 scale, float discarduv, float comp, out vec3 ptexcoord)
{
	// Compute binormal/bitangent from tangent and normal.
	vec3 binormal = cross(-vn, tangent.xyz) * tangent.w;
	// Transform the fragment position in texture space.
	vec3 vvec = vec3(dot(tangent.xyz, vp), dot(binormal, vp), dot(-vn, vp));
	vec3 vv = normalize(vvec);

	// The component to extract the height information from
	int ci = int(comp);

	// The uv shift per depth step. Clamp the view slope so grazing angles do not smear the map
	// across the whole surface (1/vv.z grows without bound near the horizon).
	float vz = (vv.z < 0.0) ? min(vv.z, -0.15) : max(vv.z, 0.15);
	vec2 delta = (vec3(-vv.x, gl_FrontFacing ? vv.y : -vv.y, 0.0) * bumpscale / vz).xy;
	// More steps at grazing angles, where each step covers a longer stretch of the map.
	numsteps = clamp(numsteps * mix(2.0, 1.0, abs(vz)), 1.0, 256.0);

	// Mip level from the unshifted uv: the shifted one jumps between steps and would pick level 0
	// (aliasing/shimmer at distance); the shift is small so the footprint is the same.
	vec2 duvdx = dFdx(texco.xy);
	vec2 duvdy = dFdy(texco.xy);

	float height = 0.0;

	// The depth to start from, top to bottom.
	float depth = 1.0;
	float depthstep = 1.0 / numsteps;

	/* Uv is computed with the current depth value using the formula:
	 * uv = original_uv * delta_uv * (1.0 - depth)
	 */

	// Linear sample from top.
	for (int i = 0; float(i) < numsteps; ++i) {
		height = textureGrad(ima, texco.xy - delta * (1.0 - depth), duvdx, duvdy)[ci];
		// Stop if the texture height is greater than current depth.
		if (height > depth) {
			break;
		}

		depth -= depthstep;
	}

	/* Binary refinement between the last step above the surface and the first one below it.
	 * A linear interpolation fails on hard edges (block sides) and leaves stair-step streaks. */
	float above = min(depth + depthstep, 1.0);
	float below = depth;
	for (int i = 0; i < 6; ++i) {
		float mid = 0.5 * (above + below);
		if (textureGrad(ima, texco.xy - delta * (1.0 - mid), duvdx, duvdy)[ci] > mid) {
			below = mid;
		}
		else {
			above = mid;
		}
	}
	// Take the point already inside the surface so hard edges (block sides) read a stable texel.
	vec2 finaltexuv = texco.xy - delta * (1.0 - below);

	// Discard if uv is out of the range 0 to 1.
	vec2 clampmin = vec2(-0.5) * scale.xy;
	vec2 clampmax = vec2(0.5) * scale.xy;

	if ((discarduv == 1.0) &&
		(finaltexuv.x - 0.5 < clampmin.x || finaltexuv.x - 0.5 > clampmax.x ||
		finaltexuv.y - 0.5 < clampmin.y || finaltexuv.y - 0.5 > clampmax.y))
	{
		discard;
	}

	ptexcoord = vec3(finaltexuv, texco.z);
}

void parallax_uv_in(vec3 uv, out vec3 outuv)
{
	outuv = uv;
}

void parallax_uv_attribute(vec3 uv, out vec3 outuv)
{
	outuv = vec3(uv.xy * 2.0 - vec2(1.0), uv.z);
}

/* ********************** matcap style render ******************** */

void material_preview_matcap(vec4 color, sampler2D ima, vec4 N, vec4 mask, out vec4 result)
{
	vec3 normal;
	vec2 tex;

#ifndef USE_OPENSUBDIV
	/* remap to 0.0 - 1.0 range. This is done because OpenGL 2.0 clamps colors
	 * between shader stages and we want the full range of the normal */
	normal = vec3(2.0, 2.0, 2.0) * vec3(N.x, N.y, N.z) - vec3(1.0, 1.0, 1.0);
	if (normal.z < 0.0) {
		normal.z = 0.0;
	}
	normal = normalize(normal);
#else
	normal = inpt.v.normal;
	mask = vec4(1.0, 1.0, 1.0, 1.0);
#endif

	tex.x = 0.5 + 0.49 * normal.x;
	tex.y = 0.5 + 0.49 * normal.y;
	result = texture2D(ima, tex) * mask;
}

float VERTEX_ID, OBJECT_INDEX, MATERIAL_INDEX, RANDOM_INDEX;
float      TIME,      IOR, FRESNEL,     EMIT,   ALPHA;
float WORLD_ENERGY, MIST_START, MIST_END, MIST_MIN, MIST_TYPE;
vec2 UV, RESOLUTION;
vec3 ALBEDO, SPECULAR_RGB, EMIT_RGB,   ORCO, NORMAL, VIEW, OBJECT_POS, CAMERA_POS;
vec3 MIST_COLOR, HORIZON_COLOR, ZENITH_COLOR, GROUND_COLOR;
vec4 TANGENT, VERTEX_COLOR, OBJECT_COLOR;
float ROUGHNESS, METALLIC, DIFFUSE, SPECULAR, AMBIENT;
mat4 MODEL_MATRIX, VIEW_MATRIX, INV_VIEW_MATRIX;

void user_get_A(vec3 obinfo, vec3 vp, vec3 norm,
				vec4 objcol, vec4 vcol, vec4 tangent,
				vec2 attuv, float vertid, vec3 attorco, vec2 res,
				out vec3 outview)
{
	outview = vp;

	UV = attuv;
	RESOLUTION = res;
	OBJECT_COLOR = objcol;
	OBJECT_INDEX = obinfo.x;
	MATERIAL_INDEX = obinfo.y;
	RANDOM_INDEX = obinfo.z;

	VIEW = vp;
	NORMAL = norm;

	VERTEX_COLOR = vcol;
	TANGENT = tangent;

	ORCO = attorco;

	VERTEX_ID = vertid;
}

void user_get(mat4 viewmat, mat4 invviewmat, mat4 obmat,
			  vec3 diffrgb, vec3 specrgb, vec3 emitrgb,
			  float rough, float metal, float diff, float spec, float amb,
			  float time, float ior, float emit, float alpha,
			  float miststa, float mistdist, float mistype, float misi,
			  float woenergy, vec4 mistcol, vec3 hor, vec3 zen, vec4 nad,
			  out vec3 outcol)
{
	outcol = diffrgb;
	
	ALBEDO = diffrgb;
	SPECULAR_RGB = specrgb;
	EMIT_RGB = emitrgb;

	TIME = time;

	ROUGHNESS = rough;
	METALLIC = metal;
	SPECULAR = spec;

	DIFFUSE = diff;
	AMBIENT = amb;
	EMIT = emit;
	ALPHA = alpha;
	IOR = ior;
	//FRESNEL = fresnel;

	WORLD_ENERGY = 1.0;
	MIST_START = miststa;
	MIST_END = mistdist;
	MIST_MIN = misi;
	MIST_TYPE = mistype;

	MIST_COLOR = mistcol.rgb;
	HORIZON_COLOR = hor;
	ZENITH_COLOR = zen;
	GROUND_COLOR = nad.rgb;
	
	MODEL_MATRIX = obmat;
	VIEW_MATRIX = viewmat;
	INV_VIEW_MATRIX = invviewmat;

	OBJECT_POS = obmat[3].xyz;
	CAMERA_POS = invviewmat[3].xyz;
}

void user_set_material(vec3 col,
			  out float rough, out float metal, out float spec,
			  out vec3 diffrgb, out vec3 specrgb, out vec3 outnorm)
{
	outnorm = NORMAL;

	diffrgb = ALBEDO;
	specrgb = SPECULAR_RGB;

	rough = ROUGHNESS;
	metal = METALLIC;
	spec = SPECULAR;
}

void user_set_material_B(vec3 old_view, out vec3 view, out float diff,
						 out float amb, out float emit, out float alpha)
{
	view = VIEW;

	diff = DIFFUSE;
	amb = AMBIENT;
	emit = EMIT;
	alpha = ALPHA;
	//fresnel = FRESNEL;
}

void user_set_mist(out float miststa, out float mistdist, out float mistype, out float misi, out vec3 mistcol)
{
	miststa = MIST_START;
	mistdist = MIST_END;
	misi = MIST_MIN;
	mistype = MIST_TYPE;
	mistcol = MIST_COLOR;
}

void user_set_world(out vec3 hor, out vec3 zen, out vec3 nad){
	hor = HORIZON_COLOR;
	zen = ZENITH_COLOR;
	nad = GROUND_COLOR;
}

/* Damage node: impact hits of the object (game deformation), bound per object by
 * GPU_material_bind_damage(). xyz = local hit point, w = local radius; strength 0..1. */
uniform vec4 unfdamagehits[16];
uniform float unfdamagestrength[16];
uniform int unfdamagecount;

void node_damage(float softness, vec3 I, mat4 viewinvmat, mat4 obinvmat, out float mask, out float strength)
{
	vec3 p = (obinvmat * (viewinvmat * vec4(I, 1.0))).xyz;
	float edge = max(softness, 0.001);
	mask = 0.0;
	strength = 0.0;
	for (int i = 0; i < 16; i++) {
		if (i >= unfdamagecount) {
			break;
		}
		vec4 hit = unfdamagehits[i];
		float t = clamp(1.0 - distance(p, hit.xyz) / max(hit.w, 0.0001), 0.0, 1.0);
		float w = smoothstep(0.0, edge, t);
		mask = max(mask, w);
		strength = max(strength, w * unfdamagestrength[i]);
	}
}

/* ********************** Vertex and geometry stage nodes ******************** */

/* gpu_shader_vertex.glsl defines these for the vertex stage (USE_VERTEX_NODES), where the nodes
 * linked to the Material Output "Vertex Offset" run. In the fragment stage there is no vertex to
 * move: the vertex nodes give a zero offset. */
vec3 vertex_position()
{
	return vec3(0.0);
}

vec3 vertex_normal()
{
	return vec3(0.0);
}

vec3 vertex_instance_position()
{
	return vec3(0.0);
}

void node_vertex_offset(float height, float scale, vec3 direction, out vec3 offset)
{
	offset = direction * (height * scale);
}

void node_vertex_offset_normal(float height, float scale, vec3 direction, out vec3 offset)
{
	offset = vertex_normal() * (height * scale);
}

float node_wind_hash(vec2 p)
{
	p = mod(p, 256.0);
	return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453123);
}

float node_wind_noise(vec2 p)
{
	vec2 i = floor(p);
	vec2 f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	float a = node_wind_hash(i);
	float b = node_wind_hash(i + vec2(1.0, 0.0));
	float c = node_wind_hash(i + vec2(0.0, 1.0));
	float d = node_wind_hash(i + vec2(1.0, 1.0));
	return mix(a, b, u.x) + (c - a) * u.y * (1.0 - u.x) + (d - b) * u.x * u.y;
}

/* Same idea as the material Foliage wind: value noise over the mesh position plus the instance
 * position (instanced copies sway out of phase), vertices below the anchor height stay still. */
void node_vertex_wind(float strength, float speed, float scale, float anchor, vec3 direction, float time, out vec3 offset)
{
	vec3 co = vertex_position();
	vec2 p = (co.xy + vertex_instance_position().xy) * scale;
	float t = time * speed;
	float wind = node_wind_noise(p + vec2(t, t * 0.7)) * 2.0 - 1.0;
	float gust = node_wind_noise(p * 0.25 + vec2(t * 0.3)) * 0.5 + 0.5;
	float h = max(co.z - anchor, 0.0);
	vec3 dir = (dot(direction, direction) > 0.0) ? normalize(direction) : vec3(1.0, 0.0, 0.0);
	offset = (dir * gust + vec3(-dir.y, dir.x, 0.0) * wind * 0.5) * (strength * h);
}

void node_vertex_wave(float amplitude, float wavelength, float speed, vec3 direction, float time, out vec3 offset)
{
	vec3 co = vertex_position();
	vec3 dir = (dot(direction, direction) > 0.0) ? normalize(direction) : vec3(1.0, 0.0, 0.0);
	float phase = dot(co, dir) * (2.0 * M_PI / max(wavelength, 0.0001)) - time * speed;
	offset = vertex_normal() * (amplitude * sin(phase));
}

void node_camera_distance(vec3 viewpos, out float dist)
{
	dist = length(viewpos);
}

/* Fur Shells / Outline layer: replaced by the code generator with the value of the geometry stage
 * (0 on the base surface, 1 on the outer shell, -1 on the outline hull, 0 without geometry stage). */
/* Only evaluated by the tessellation stage (gpu_codegen.c reads its inputs). */
void node_tess_height(vec2 uv, sampler2D ima, out float height)
{
	height = texture2D(ima, uv).r;
}

void node_shell_layer(out float layer)
{
	layer = 0.0;
}

void node_shell_layer_info(float layer, out float fac, out float outline)
{
	fac = max(layer, 0.0);
	outline = (layer < -0.5) ? 1.0 : 0.0;
}

/* Strand mask for the shells: one strand per cell of the UV grid, thinner towards the tip.
 * direction/direction_strength only steer the geometry stage's offset (SHELL_DIR / SHELL_DIR_STRENGTH,
 * set from the same node inputs in GPU_material_shells); they are unused here, kept so the socket
 * order lines up with node_shader_gpu_fur_shells's GPU_stack_link call. */
void node_fur_shells(float length, float layers, float density, vec3 uv, vec3 direction, float direction_strength,
                      float layer, vec3 orco, out float fac, out float alpha)
{
	fac = max(layer, 0.0);
	vec2 coord = uv.xy;
	if (fwidth(coord.x) + fwidth(coord.y) == 0.0) {
		/* No UV map (the attribute is constant): project the generated coordinates along the
		 * main axis of the face. Every shell has the same coordinates, so the strands line up. */
		vec3 n = abs(cross(dFdx(orco), dFdy(orco)));
		coord = (n.z >= n.x && n.z >= n.y) ? orco.xy : ((n.x >= n.y) ? orco.yz : orco.xz);
		coord *= 0.5;
	}
	vec2 grid = coord * max(density, 1.0);
	vec2 cell = floor(grid);
	float h = fract(sin(dot(cell, vec2(12.9898, 78.233))) * 43758.5453);
	vec2 local = fract(grid) - 0.5;
	float radius = 0.5 * (1.0 - fac * h);
	alpha = (fac <= 0.0) ? 1.0 : ((h > fac && dot(local, local) < radius * radius) ? 1.0 : 0.0);
}

void node_outline(float width, float layer, out float fac)
{
	fac = (layer < -0.5) ? 1.0 : 0.0;
}

/* Billboard: rotates the mesh around its local origin so it keeps facing the camera. Assumes the
 * mesh was authored flat on the local XZ plane (X = width, Z = height), the usual convention for
 * a sprite/grass quad -- the offset moves X/Z into the camera's right/up directions (in object
 * space) and removes the original X/Z so the result replaces them rather than adding on top.
 * Lock Axis keeps the up vector on local +Z (cylindrical billboard, e.g. grass/trees); otherwise
 * the billboard is spherical (always fully faces the camera, e.g. particles/UI markers). */
void node_billboard(float lock_axis, float scale, mat4 invviewmat, mat4 invobmat, mat4 obmat,
                    float instanced, out vec3 offset)
{
	vec3 cam_right = invviewmat[0].xyz;
	vec3 cam_up = (lock_axis > 0.5) ? vec3(0.0, 0.0, 1.0) : invviewmat[1].xyz;
	vec3 cam_fwd = invviewmat[2].xyz;

	vec3 right_obj = normalize((invobmat * vec4(cam_right, 0.0)).xyz);
	vec3 up_obj;
	if (lock_axis > 0.5) {
		/* Cylindrical: keep the local +Z axis fixed, only swing around it to face the camera. */
		up_obj = vec3(0.0, 0.0, 1.0);
		vec3 fwd_obj = normalize((invobmat * vec4(cam_fwd, 0.0)).xyz);
		right_obj = normalize(cross(up_obj, fwd_obj));
	}
	else {
		up_obj = normalize((invobmat * vec4(cam_up, 0.0)).xyz);
	}

	/* Instancing: the vertex arrives already moved by the instance matrix (gpu_shader_vertex.glsl);
	 * work in the instance's object space and turn the offset back to world space. */
	vec3 co = vertex_position();
	if (instanced > 0.5) {
		co = (invobmat * vec4(co, 1.0)).xyz;
	}
	vec3 billboarded = (right_obj * co.x + up_obj * co.z) * max(scale, 0.0001);
	offset = billboarded - co;
	if (instanced > 0.5) {
		offset = mat3(obmat) * offset;
	}
}

/* Strands: the geometry stage emits Density thin triangles per input triangle, growing along the
 * normal; "layer" is 0.0 on the two base vertices and 1.0 on the tip vertex (see
 * code_generate_geometry_stage's STRAND branch), reused from the Fur Shells/Outline shell_layer
 * channel so Strands needs no extra varying. */
void node_strands_info(float density, float length, float curvature, float layer, out float tip)
{
	tip = clamp(layer, 0.0, 1.0);
}

/* Explode: the geometry stage offsets whole triangles along their normal (plus a per-triangle
 * random direction) by Factor; this node has no geometry of its own to compute, "amount" just
 * passes Factor through so it can be reused (e.g. to fade color/alpha with the same value). */
void node_explode(float factor, out float amount)
{
	amount = factor;
}

/* Planar Reflection: samples the 2D render target of this object's KX_PlanarReflector (a real
 * mirrored-camera capture, not the automatic cubemap probes Glossy already gets -- see
 * BL_BlenderShader::Update()/GPU_material_bind_planar()). unfplanarenabled is 0 whenever no
 * KX_PlanarReflector exists for this object yet (Enable off at scene conversion, or this material
 * is reused by an object with no mirror set up): the node then returns transparent black instead
 * of sampling an arbitrary/unbound texture unit. Resolution and Clip End are read directly off
 * the node's sockets when the scene converts (not here): they stay unused parameters below so the
 * function signature matches GPU_stack_link's "in" socket count one for one.
 * The capture is drawn with the reflected objects' own materials, so it is already display encoded
 * (game_view_transform); unfplanarview = (exposure, gamma, contrast) undoes that so Color is linear
 * like any other node output and the material using it is encoded only once. Feed Color to an
 * Emission shader for a pure mirror: through a BSDF Base Color the reflection is lit again by the
 * scene lights and darkens with them. */
uniform sampler2D unfplanartex;
uniform mat4 unfplanarviewproj;
uniform float unfplanarenabled;
uniform vec3 unfplanarview;

void node_planar_reflection(float enable, float resolution, float clipend, mat4 invviewmat, vec3 viewposition, out vec4 outcol)
{
	if (enable < 0.5 || unfplanarenabled < 0.5) {
		outcol = vec4(0.0);
		return;
	}

	vec4 worldpos = invviewmat * vec4(viewposition, 1.0);
	vec4 clip = unfplanarviewproj * worldpos;
	if (clip.w <= 0.0) {
		outcol = vec4(0.0);
		return;
	}

	vec2 uv = (clip.xy / clip.w) * 0.5 + 0.5;
	outcol = vec4(game_view_untransform(texture(unfplanartex, uv).rgb, unfplanarview.x, unfplanarview.y, unfplanarview.z), 1.0);
}

/* ---- Water surface (GEMAT_WATER) ----
 * WATER_SIMPLE (Material "Quality" Simple, or Auto on a phone): the lighter surface. It drops the foam ring around
 * objects and the detailed foam patterns, takes one step to find the rest point, one color lookup for the refraction,
 * two highlight lobes and, in GLSL ES, one read of each shadow map. The code is left out, not skipped: a mobile GPU pays for code
 * that never runs. */

/* Same four waves as water_offset() in gpu_shader_vertex.glsl, at the undisplaced point p:
 * xy = slope, z = height in -1..1, w = how much the crest is squeezed; drift = horizontal offset. */
vec4 water_wave(vec2 p, vec4 waves, vec2 dir, float time, out vec2 drift)
{
#ifdef WATER_SIMPLE
	/* cos and sin of the angles below: a mobile compiler works them out for every pixel. */
	const vec4 acos4 = vec4(1.0, 0.8253356, 0.6216100, -0.1288445);
	const vec4 asin4 = vec4(0.0, 0.5646425, -0.7833269, 0.9916648);
#else
	const vec4 angle = vec4(0.0, 0.6, -0.9, 1.7);
#endif
	const vec4 kmul = vec4(1.0, 1.7, 2.9, 4.3);
	const vec4 amul = vec4(0.5, 0.27, 0.15, 0.08);
	vec2 base = dot(dir, dir) > 1e-6 ? normalize(dir) : vec2(1.0, 0.0);
	float chop = clamp(waves.w, 0.0, 1.0) * min(waves.z * 20.0, 1.0);
	vec4 r = vec4(0.0);
	drift = vec2(0.0);
	for (int i = 0; i < 4; i++) {
#ifdef WATER_SIMPLE
		float c = acos4[i], s = asin4[i];
#else
		float c = cos(angle[i]), s = sin(angle[i]);
#endif
		vec2 d = vec2(c * base.x - s * base.y, s * base.x + c * base.y);
		float k = 0.7854 * waves.y * kmul[i];
		float ph = k * dot(d, p) - sqrt(9.8 * k) * waves.x * time;
		r.xy += d * k * waves.z * amul[i] * cos(ph);
		r.z += amul[i] * sin(ph);
		r.w += chop * 0.25 * sin(ph);
		drift += d * (chop * 0.25 / k) * cos(ph);
	}
	return r;
}

/* The point of the flat surface that the waves moved to xy. */
vec2 water_rest_point(vec2 xy, vec4 waves, vec2 dir, float time)
{
	vec2 p = xy, drift;
#ifdef WATER_SIMPLE
	const int steps = 1;
#else
	const int steps = 3;
#endif
	for (int i = 0; i < steps; i++) {
		water_wave(p, waves, dir, time, drift);
		p = xy - drift;
	}
	return p;
}

float water_hash(vec2 p)
{
	vec3 q = fract(vec3(p.xyx) * 0.1031);
	q += dot(q, q.yzx + 33.33);
	return fract((q.x + q.y) * q.z);
}

float water_noise(vec2 p)
{
	vec2 i = floor(p), f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(water_hash(i), water_hash(i + vec2(1.0, 0.0)), f.x),
	           mix(water_hash(i + vec2(0.0, 1.0)), water_hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

/* water_noise() in x and its slope in yz, from one lookup of the four corners. */
vec3 water_noise_grad(vec2 p)
{
	vec2 i = floor(p), f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f), du = 6.0 * f * (1.0 - f);
	float a = water_hash(i), b = water_hash(i + vec2(1.0, 0.0));
	float c = water_hash(i + vec2(0.0, 1.0)), d = water_hash(i + vec2(1.0, 1.0));
	return vec3(mix(mix(a, b, u.x), mix(c, d, u.x), u.y),
	            du * vec2(mix(b - a, d - c, u.y), mix(c - a, d - b, u.x)));
}

/* wave_height: the wave at this pixel, normalized to -1..1, for the crest foam. */
void water_normal(vec3 I, mat4 viewinv, vec4 waves, vec2 dir, float scale, float strength, float time, sampler2D nmap,
                  float nmap_on, out vec3 N, out float wave_height)
{
	vec3 P = (viewinv * vec4(I, 1.0)).xyz;
	vec2 drift;
	vec4 wave = water_wave(water_rest_point(P.xy, waves, dir, time), waves, dir, time, drift);
	vec2 slope = wave.xy / max(1.0 - wave.w, 0.25);
	/* Five scrolling ripple layers (the fine ones break the highlight into sparkles), each faded out before it gets
	 * smaller than a pixel. */
	float footprint = max(length(fwidth(P.xy)), 1e-5);
	float freq = 1.6 / max(scale, 0.01);
	float amp = 0.09 * strength;
	vec2 wind = (dot(dir, dir) > 1e-6 ? normalize(dir) : vec2(1.0, 0.0)) * waves.x * time;
	for (int i = 0; i < 5; i++) {
		float fade = clamp(1.5 - footprint * freq * 3.0, 0.0, 1.0);
		/* The next layers are finer still: far pixels skip them all. */
		if (fade <= 0.0) {
			break;
		}
		vec2 q = mat2(0.8, 0.6, -0.6, 0.8) * P.xy * freq + wind * (0.9 + 0.35 * float(i)) + float(i) * 17.3;
		vec2 g = water_noise_grad(q).yz;
		slope += (g * mat2(0.8, 0.6, -0.6, 0.8)) * amp * fade;
		freq *= 2.3;
		amp *= 0.75;
	}
	/* Normal map of the material's first texture slot: two copies drifting against each other. */
	if (nmap_on > 0.0) {
		vec2 uv = P.xy / (max(scale, 0.01) * 2.0);
		vec3 t1 = textureLod(nmap, uv + wind * 0.05, 0.0).xyz * 2.0 - 1.0;
		vec3 t2 = textureLod(nmap, uv * 1.7 - wind * 0.04 + 0.37, 0.0).xyz * 2.0 - 1.0;
		slope -= (t1.xy / max(t1.z, 0.25) + t2.xy / max(t2.z, 0.25)) * 0.5 * strength * 0.35;
	}
	vec3 nw = normalize(vec3(-slope, 1.0));
	N = normalize(nw * mat3(viewinv));
	wave_height = wave.z;
}

/* Light focused by the ripples: thin bright lines where two drifting noises meet. Same pattern as
 * RAS_Underwater2DFilter.glsl. */
float water_caustics(vec2 p, float time)
{
	float a = water_noise(p * 1.6 + vec2(time * 0.35, time * 0.21));
	float b = water_noise(p * 1.6 - vec2(time * 0.27, time * 0.31) + 17.3);
	return pow(1.0 - abs(a - b), 16.0);
}

/* The caustics of the material's second texture slot when it has an image, else the procedural ones. */
float water_caustics_any(vec2 p, float time, sampler2D ctex, float ctex_on)
{
	if (ctex_on > 0.0) {
		float a = textureLod(ctex, p * 0.25 + vec2(time * 0.02, time * 0.013), 1.0).r;
		float b = textureLod(ctex, p * 0.2 - vec2(time * 0.017, time * 0.022) + 0.5, 1.0).r;
		return min(a, b) * 1.8;
	}
	return water_caustics(p, time);
}

/* View space Z of a depth buffer value. */
float water_view_z(float depth)
{
	float ndc = depth * 2.0 - 1.0;
	if (gl_ProjectionMatrix[3][3] == 0.0) {
		return -gl_ProjectionMatrix[3][2] / (ndc + gl_ProjectionMatrix[2][2]);
	}
	return (ndc - gl_ProjectionMatrix[3][2]) / gl_ProjectionMatrix[2][2];
}

/* World position of the solid scene behind this fragment at view depth viewz: along the same view
 * ray, so no viewport size is needed (split screen and letterbox included). */
vec3 water_scene_pos(vec3 I, float viewz, mat4 viewinv)
{
	vec3 p = (gl_ProjectionMatrix[3][3] == 0.0) ? I * (viewz / min(I.z, -1e-4)) : vec3(I.xy, viewz);
	return (viewinv * vec4(p, 1.0)).xyz;
}

#ifdef WATER_SIMPLE
/* scene_light_visibility() with one read of the shadow map, also for a Point lamp (nine reads there). */
float water_light_visibility(int i, vec3 I, vec3 N, float nl, float atten)
{
#  ifdef SCENE_SHADOW_SHARED
	if (i >= NUM_SHADOW_LIGHTS || nl <= 0.0 || unfshadowenabled[i] < 0.5) {
		return atten;
	}
	vec4 co;
	float type = 0.0;
	if (unfshadowenabled[i] > 1.5) {
		vec2 base, tile;
		float depth;
		if (!shadow_point_coord(I, N, unfshadowpersmat[i], unfshadowbias[i], unfshadowpoint[i], nl, base, tile, depth)) {
			return atten;
		}
		co = vec4(shadow_point_uv(base, tile, 0, 0, unfshadowpoint[i]), depth, 1.0);
	}
	else {
		co = shadow_proj_coord(I, N, unfshadowpersmat[i], unfshadowbias[i].x, unfshadowbias[i].y);
		if (!shadow_visibility(co)) {
			return atten;
		}
		type = unfshadowfilter[i].x;
	}
	float s = scene_shadow_tap(i, co);
	return atten * ((type == 1.0) ? step(0.6, s) : (type == 2.0) ? dither(s) : s);
#  else
	return scene_light_visibility(i, I, N, nl, atten);
#  endif
}
#else
/* Cells of small bubbles: distance to the nearest feature point, one per cell. */
float water_bubbles(vec2 p)
{
	vec2 i = floor(p), f = fract(p);
	float d = 1.0;
	for (int y = -1; y <= 1; y++) {
		for (int x = -1; x <= 1; x++) {
			vec2 g = vec2(float(x), float(y));
			vec2 o = vec2(water_hash(i + g), water_hash(i + g + 19.7));
			d = min(d, length(g + o - f));
		}
	}
	return d;
}
#endif

/* Foam density 0..1. edge / crest: where the foam may be (0..1). quality: 0 Low (two noise lookups),
 * 1 Medium (warped three octave noise), 2 High (adds bubbles and a ragged shore line). Octaves finer than
 * a pixel fade out (fw) so far foam does not shimmer. */
float water_foam_density(vec2 P, float scale, float time, float edge, float crest, float quality)
{
	vec2 q = P * 3.0 * scale;
#ifndef WATER_SIMPLE
	if (quality < 0.5)
#endif
	{
		float n = water_noise(q + time * 0.35) * 0.6 + water_noise(q * 2.7 - time * 0.55) * 0.4;
		float foam = smoothstep(0.75 - 0.6 * edge, 0.95 - 0.5 * edge, n + 0.35 * edge) * edge;
		return max(foam, smoothstep(0.45, 0.8, n) * crest);
	}
#ifndef WATER_SIMPLE
	float fw = length(fwidth(q));
	/* The pattern is bent by a slow noise: no straight grid lines in the foam. */
	q += (vec2(water_noise(q * 0.45 + time * 0.12), water_noise(q * 0.45 + 7.3 - time * 0.1)) - 0.5) * 1.3;
	const mat2 turn = mat2(0.8, -0.6, 0.6, 0.8);
	vec2 q2 = turn * q * 2.03, q3 = turn * q2 * 2.01;
	float n = 0.5 * water_noise(q + time * 0.3);
	n += 0.3 * mix(0.5, water_noise(q2 - time * 0.45), 1.0 - smoothstep(0.25, 0.6, 2.03 * fw));
	n += 0.2 * mix(0.5, water_noise(q3 + time * 0.6), 1.0 - smoothstep(0.25, 0.6, 4.08 * fw));
	float foam = smoothstep(0.62 - 0.45 * edge, 0.88 - 0.4 * edge, n + 0.3 * edge) * edge;
	/* Crests: a thin broken line along the top, plus small patches just below it (not big clouds). */
	float lace = smoothstep(0.25, 0.55, n) * smoothstep(0.65, 1.0, crest);
	foam = max(foam, max(smoothstep(0.66 - 0.12 * crest, 0.9 - 0.08 * crest, n + 0.12 * crest) * crest, lace));
	if (quality > 1.5) {
		/* Bubbles on the fringe of the foam, and thin holes in its body. */
		float bubble = (1.0 - smoothstep(0.16, 0.34, water_bubbles(q * 2.4 + time * 0.2))) *
		               (1.0 - smoothstep(0.25, 0.6, 2.4 * fw));
		float fringe = max(edge, crest) * smoothstep(0.3, 0.55, n);
		foam = clamp(foam * (0.78 + 0.22 * smoothstep(0.35, 0.7, n * 1.4)) + 0.45 * bubble * fringe, 0.0, 1.0);
	}
	return foam;
#endif
}

void water_surface(vec3 I, vec3 N, float wave_height, mat4 viewinv, vec3 shallow, vec3 deep, float depth_height, float rough,
                   float chroma, vec4 waves, vec2 dir, float foam_amount, float foam_scale, vec3 foam_types,
                   float time, vec4 env_mirror, float env_on, vec3 horizon, sampler2D scol, sampler2D sdepth,
                   float exposure, float gamma, float contrast, vec2 caustics, sampler2D ctex, float ctex_on,
                   out vec4 result)
{
	vec3 P = (viewinv * vec4(I, 1.0)).xyz;
	vec3 V = scene_view_vector(I);
	if (dot(N, V) < 0.0) {
		N = -N;
	}
	float NdotV = max(dot(N, V), 0.0);
	float fresnel = 0.02 + 0.98 * pow(1.0 - NdotV, 5.0);

	/* Seen from below: what is above shows through the Snell window, total reflection outside it. */
	/* The side of the drawn face, not the height: near the surface a wave crest rises above the camera
	 * and is still seen from above. */
	vec3 face = cross(dFdx(P), dFdy(P));
	face *= sign(face.z);
	if (dot(face, viewinv[3].xyz - P) < 0.0 && gl_ProjectionMatrix[3][3] == 0.0) {
		vec3 inner = deep * mix(vec3(1.0), shallow, 0.5);
		vec3 through = inner;
		float cost2 = 1.0 - 1.33 * 1.33 * (1.0 - NdotV * NdotV);
		if (cost2 > 0.0) {
			vec3 above = horizon;
			vec3 up_view = normalize(vec3(0.0, 0.0, 1.0) * mat3(viewinv));
			vec2 flat_up_xy = up_view.xy;
			ivec2 bsize = textureSize(sdepth, 0);
			if (bsize.x > 1 && textureSize(scol, 0).x > 1) {
				vec2 buv = gl_FragCoord.xy / vec2(bsize);
				vec2 ruv = clamp(buv + (N.xy + flat_up_xy) * 0.08, vec2(0.001), vec2(0.999));
				if (textureLod(sdepth, ruv, 0.0).x < 1.0) {
					above = game_view_untransform(textureLod(scol, ruv, 0.0).rgb, exposure, gamma, contrast);
				}
			}
			/* Ripples lens the light: without this a plain sky reads as a flat color. */
			above *= clamp(1.0 + 2.0 * dot(N.xy + flat_up_xy, vec2(0.6, 0.8)), 0.65, 1.35);
			float reflected = 0.02 + 0.98 * pow(1.0 - sqrt(cost2), 5.0);
			through = mix(above, inner, reflected);
		}
		result = vec4(through, 1.0);
		return;
	}

	/* Body of the water: the scene behind it, tinted by the water column. */
	vec3 body = deep * mix(vec3(1.0), shallow, 0.5);
	float column = 1e5;
	float contact = 0.0;
	ivec2 size = textureSize(sdepth, 0);
	if (size.x > 1 && textureSize(scol, 0).x > 1) {
		vec2 uv = gl_FragCoord.xy / vec2(size);
		float depth = textureLod(sdepth, uv, 0.0).x;
		if (depth < 1.0) {
			column = max(P.z - water_scene_pos(I, water_view_z(depth), viewinv).z, 0.0);
		}
#ifndef WATER_SIMPLE
		/* Contact foam: objects that pierce the surface (pillars, rocks) get a ring of foam around them.
		 * Eight depth taps on a world radius find the nearest part of the scene at or above the water level. */
		if (foam_amount > 0.0 && foam_types.x > 0.0 && foam_types.z > 0.5) {
			const float ring = 0.45;
			float dist = (gl_ProjectionMatrix[3][3] == 0.0) ? max(-I.z, 0.1) : 1.0;
			float px = clamp(ring * gl_ProjectionMatrix[1][1] / dist * 0.5 * float(size.y), 1.0, 96.0);
			for (int k = 0; k < 8; k++) {
				float a = 0.7853982 * float(k);
				vec2 tuv = uv + vec2(cos(a), sin(a)) * px / vec2(size);
				if (tuv.x < 0.0 || tuv.y < 0.0 || tuv.x > 1.0 || tuv.y > 1.0) {
					continue;
				}
				float td = textureLod(sdepth, tuv, 0.0).x;
				if (td >= 1.0) {
					continue;
				}
				float tz = water_view_z(td);
				vec2 tn = tuv * 2.0 - 1.0;
				vec3 tv = (gl_ProjectionMatrix[3][3] == 0.0)
				              ? vec3((tn.x + gl_ProjectionMatrix[2][0]) * -tz / gl_ProjectionMatrix[0][0],
				                     (tn.y + gl_ProjectionMatrix[2][1]) * -tz / gl_ProjectionMatrix[1][1], tz)
				              : vec3((tn.x - gl_ProjectionMatrix[3][0]) / gl_ProjectionMatrix[0][0],
				                     (tn.y - gl_ProjectionMatrix[3][1]) / gl_ProjectionMatrix[1][1], tz);
				vec3 tp = (viewinv * vec4(tv, 1.0)).xyz;
				if (tp.z > P.z - 0.03) {
					contact = max(contact, 1.0 - clamp(length(tp.xy - P.xy) / ring, 0.0, 1.0));
				}
			}
		}
#endif
		/* Bend the lookup by the ripples, less in shallow water; never pick something in front. */
		vec3 flat_up = vec3(0.0, 0.0, 1.0) * mat3(viewinv);
		vec2 bend = (N.xy - normalize(flat_up).xy * sign(dot(flat_up, V))) * 0.06 * clamp(column, 0.0, 1.0);
		vec2 ruv = clamp(uv + bend, vec2(0.001), vec2(0.999));
		float rdepth = textureLod(sdepth, ruv, 0.0).x;
		if (water_view_z(rdepth) > I.z) {
			ruv = uv;
			rdepth = depth;
		}
#ifdef WATER_SIMPLE
		vec3 behind = textureLod(scol, ruv, 0.0).rgb;
#else
		vec2 split = (length(bend) > 1e-5 ? normalize(bend) : vec2(1.0, 0.0)) * chroma * clamp(column, 0.0, 1.0) / vec2(size);
		vec3 behind = vec3(textureLod(scol, ruv + split, 0.0).r, textureLod(scol, ruv, 0.0).g,
		                   textureLod(scol, ruv - split, 0.0).b);
#endif
		behind = game_view_untransform(behind, exposure, gamma, contrast);
		float rcolumn = 1e5;
		if (rdepth < 1.0) {
			vec3 bottom = water_scene_pos(I, water_view_z(rdepth), viewinv);
			rcolumn = max(P.z - bottom.z, 0.0);
			if (caustics.x > 0.0) {
				behind *= 1.0 + 1.4 * caustics.x * water_caustics_any(bottom.xy * caustics.y, time, ctex, ctex_on) *
				                smoothstep(0.0, 0.3, rcolumn) * exp(-0.3 * rcolumn);
			}
		}
		float t = smoothstep(0.0, 1.0, clamp(rcolumn / max(depth_height, 0.01), 0.0, 1.0));
		body = mix(behind * mix(vec3(1.0), shallow, clamp(t * 2.0 + 0.3, 0.0, 1.0)), deep, t);
		/* Deep water absorbs more light: darker toward the bottom of the column. */
		body *= 1.0 - 0.3 * t;
	}

	vec3 sky = (env_on > 0.5) ? env_mirror.rgb : horizon;
	if (unfplanarenabled > 0.5) {
		/* Mirrored camera capture, shifted by how much the ripples tilt the flat surface. */
		vec4 clip = unfplanarviewproj * vec4(P, 1.0);
		if (clip.w > 0.0) {
			vec3 up = normalize(vec3(0.0, 0.0, 1.0) * mat3(viewinv));
			vec2 ruv = clamp(clip.xy / clip.w * 0.5 + 0.5 + (N.xy - up.xy * sign(dot(up, V))) * 0.08,
			                 vec2(0.001), vec2(0.999));
			sky = game_view_untransform(textureLod(unfplanartex, ruv, 0.0).rgb, exposure, gamma, contrast);
		}
	}
	/* One loop, with a single shadow lookup per light, for the shade on the body, the glints and the light on the
	 * foam: the Direct3D compiler behind WebGL inlines the lookup at each use, and three loops took over 40 s. */
	float lit_w = 0.0, lit_v = 0.0;
	vec3 glints = vec3(0.0), lit = vec3(0.0);
	float power = 180.0 / max(rough * rough, 0.0025);
	for (int i = 0; i < NUM_LIGHTS; i++) {
		vec3 l;
		float atten;
		if (!scene_light_dir(i, I, l, atten)) {
			continue;
		}
		float nl = max(dot(N, l), 0.0);
		/* Main lobe, a wide soft glow that draws the sun trail, and a narrow lobe that sparkles on the fine ripples. */
		float NdotH = max(dot(N, normalize(l + V)), 0.0);
#ifdef WATER_SIMPLE
		/* The main lobe and the sun trail, from one logarithm. */
		float logh = log2(max(NdotH, 1e-4)) * power;
		float lobe = exp2(logh) * min((power + 8.0) / 200.0, 4.0) + 0.12 * exp2(logh * 0.06);
#else
		float lobe = pow(NdotH, power) * min((power + 8.0) / 200.0, 4.0);
		lobe += 0.12 * pow(NdotH, power * 0.06);
		lobe += 0.6 * pow(NdotH, power * 6.0) * min((power * 6.0 + 8.0) / 200.0, 4.0);
#endif
		vec3 glint = SCENE_LIGHT(i).specular.rgb * lobe;
		if (max(glint.r, max(glint.g, glint.b)) <= 0.002) {
			glint = vec3(0.0);
			if (nl <= 0.0) {
				continue;
			}
		}
#ifdef WATER_SIMPLE
		float visibility = water_light_visibility(i, I, N, nl, atten);
#else
		float visibility = scene_light_visibility(i, I, N, nl, atten);
#endif
		vec3 dc = SCENE_LIGHT(i).diffuse.rgb;
		if (nl > 0.0) {
			float w = dc.r + dc.g + dc.b;
			lit_w += w;
			lit_v += w * visibility;
		}
		lit += dc * nl * visibility;
		glints += glint * visibility;
	}
	if (lit_w > 0.0) {
		body *= mix(0.6, 1.0, lit_v / lit_w);
	}
	vec3 color = mix(body, sky, fresnel) + glints;

	/* Foam. */
	float foam = 0.0;
	if (foam_amount > 0.0) {
		/* High quality: the shore line is ragged instead of following the depth buffer exactly. */
		float shore = column;
#ifndef WATER_SIMPLE
		if (foam_types.z > 1.5 && foam_types.x > 0.0 && column < 0.5) {
			shore += (water_noise(P.xy * 2.0 * foam_scale + time * 0.2) - 0.5) * 0.14;
		}
#endif
		float edge = foam_types.x * max(1.0 - smoothstep(0.0, 0.3, shore), smoothstep(0.0, 0.6, contact));
		/* The wave is the sum of four sines (-1..1): its tops rarely pass 0.7, so the foam starts early on them. */
		float crest = foam_types.y * smoothstep(0.42, 0.8, wave_height) * min(waves.z * 8.0, 1.0);
		/* Both are zero on most pixels, and the foam with them: no noise there. */
		if (edge > 0.0 || crest > 0.0) {
			foam = water_foam_density(P.xy, foam_scale, time, edge, crest, foam_types.z) *
			       clamp(foam_amount * 2.0, 0.0, 1.0);
		}
	}
	if (foam > 0.0) {
		vec3 foam_light = horizon * 0.5 + lit;
		/* White foam: the light only tints it a little, so a low sun or a blue sky does not turn it lavender. */
		foam_light = mix(foam_light, vec3(dot(foam_light, vec3(0.3333))), 0.65) + 0.4;
		color = mix(color, min(foam_light, vec3(1.0)) * 0.96, foam);
	}

	result = vec4(color, 1.0);
}
