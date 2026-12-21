#ifdef USE_OPENSUBDIV
in vec3 normal;
in vec4 position;

out block {
	VertexData v;
} outpt;
#endif

#if __VERSION__ < 130
  #define in attribute
  #define flat
  #define out varying
#endif

#ifdef USE_INSTANCING
in mat3 ininstmatrix;
in vec3 ininstposition;
in vec4 ininstcolor;
in int ininstlayer;
in vec3 ininstinfo;

out vec4 varinstcolor;
out mat4 varinstmat;
out mat4 varinstinvmat;
flat out int varinstlayer;
out vec3 varinstinfo;

#endif

#ifdef USE_SKINNING
in vec4 boneIndices;
in vec4 boneWeights;
uniform mat4 boneMatrices[MAX_BONES];
#endif

uniform mat4 unfviewmat;
uniform mat4 unfobmat;

#ifdef USE_VELOCITY
/* TAA motion (docs/plano-taa.md, etapa 2): object matrix of the last rendered frame. */
uniform mat4 unfprevobmat;
out vec3 varmotion;
#ifdef USE_SKINNING
/* Bone palette of the last rendered frame. */
uniform mat4 prevBoneMatrices[MAX_BONES];
#endif
#endif

#ifdef USE_CORE_PROFILE
uniform mat4 unfprojmat;
uniform mat3 unfnormalmat;

layout(location = 0) in vec3 att_Position;
layout(location = 1) in vec3 att_Normal;

/* gpu_codegen.c appends a tangent-attribute transform after this file's main() body
 * that still references gl_NormalMatrix literally (codegen_print_uniforms_functions'
 * C string, not GLSL text this file controls) -- alias it here rather than touching
 * the generator. */
#define gl_NormalMatrix unfnormalmat
#endif

uniform float unftime;

out vec3 varposition;
out vec3 varnormal;
#ifdef USE_TESSELLATION
/* Smooth normal of the mesh vertex: copies of a vertex (hard edges, UV seams) move together. */
in vec3 atttessdir;
uniform mat4 unftessviewinv;
uniform vec3 unftesscam;
out vec3 vartessdir;
out float vartessdist;
#endif
out float varvertexid;
out vec3 varbarycentric;
/* Viewport only (unfbaryattrib = 1): triangle corner per loop from the mesh drawing, see attbary in
 * cdDM_drawMappedFacesGLSL. The Game leaves it 0 and uses gl_VertexID % 3. */
in vec3 attbary;
uniform float unfbaryattrib;

#if __VERSION__ < 130
  #undef in
  #undef flat
  #undef out
#endif

#ifdef CLIP_WORKAROUND
varying float gl_ClipDistance[6];
#endif

#ifdef USE_FOLIAGE
uniform vec3 unfoliageparams; // strength, wrapped time * turbulence, is_grass
#ifdef USE_INSTANCING
uniform vec4 unfoliagecamera; // world reference position, wind distance (<= 0: no limit)
#endif

/* The noise lattice repeats with this period, so the CPU can wrap the time by the same
 * amount without a visible jump and the hash never sees large, imprecise inputs.
 * Keep in sync with FOLIAGE_TIME_PERIOD in gpu_material.c. */
#define FOLIAGE_PERIOD 256.0

float foliage_random(in vec2 st) {
    st = mod(st, FOLIAGE_PERIOD);
    return fract(sin(dot(st.xy, vec2(12.9898,78.233))) * 43758.5453123);
}

float foliage_noise(in vec2 st) {
    vec2 i = floor(st);
    vec2 f = fract(st);

    float a = foliage_random(i);
    float b = foliage_random(i + vec2(1.0, 0.0));
    float c = foliage_random(i + vec2(0.0, 1.0));
    float d = foliage_random(i + vec2(1.0, 1.0));

    vec2 u = f * f * (3.0 - 2.0 * f);

    return mix(a, b, u.x) + (c - a) * u.y * (1.0 - u.x) + (d - b) * u.x * u.y;
}

void foliage_wind(in vec4 position, in vec2 phase, in float time, in float strength, in float grass, out vec4 transpos)
{
	transpos = position;

	/* A zero strength is sent for foliage objects outside their material's
	 * optimization radius. Return before evaluating the procedural noise. */
	if (strength == 0.0)
		return;

	/* Float compare: GLSL ES has no implicit int to float conversion. */
	if (grass > 0.5 && transpos.z < 0.1)
		return;

	float wind = foliage_noise(transpos.xy + phase + time);
	transpos.xy += vec2(wind * strength, -wind * strength);
}
#endif

/* Color, keep in sync with: gpu_shader_vertex_world.glsl */

float srgb_to_linearrgb(float c)
{
	if (c < 0.04045)
		return (c < 0.0) ? 0.0 : c * (1.0 / 12.92);
	else
		return pow((c + 0.055) * (1.0 / 1.055), 2.4);
}

void srgb_to_linearrgb(vec3 col_from, out vec3 col_to)
{
	col_to.r = srgb_to_linearrgb(col_from.r);
	col_to.g = srgb_to_linearrgb(col_from.g);
	col_to.b = srgb_to_linearrgb(col_from.b);
}

void srgb_to_linearrgb(vec4 col_from, out vec4 col_to)
{
	col_to.r = srgb_to_linearrgb(col_from.r);
	col_to.g = srgb_to_linearrgb(col_from.g);
	col_to.b = srgb_to_linearrgb(col_from.b);
	col_to.a = col_from.a;
}

bool is_srgb(int info)
{
#ifdef USE_NEW_SHADING
	return (info == 1)? true: false;
#else
	return false;
#endif
}

void set_var_from_attr(float attr, int info, out float var)
{
	var = attr;
}

/* LOD impostor atlas cell (3D View preview; applied to UV layers by gpu_codegen.c): xy offset, zw scale,
 * zw = 0 when off. */
uniform vec4 unfimpostorcell;

void set_var_from_attr(vec2 attr, int info, out vec2 var)
{
	var = attr;
}

void set_var_from_attr(vec3 attr, int info, out vec3 var)
{
	if (is_srgb(info)) {
		srgb_to_linearrgb(attr, var);
	}
	else {
		var = attr;
	}
}

void set_var_from_attr(vec4 attr, int info, out vec4 var)
{
	if (is_srgb(info)) {
		srgb_to_linearrgb(attr, var);
	}
	else {
		var = attr;
	}
}

/* end color code */

/* inputs for user code */
/* Core profile GLSL only allows constant expressions in global initializers, so these
 * are assigned at runtime at the top of main() instead of at declaration. */
vec3 VERTEX;
vec3 NORMAL;
float TIME;

void vertex(); /* declare here but user provides definition. */

#ifdef USE_VERTEX_NODES
/* Generated from the nodes linked to the Material Output "Vertex Offset" (gpu_codegen.c). */
void vertex_nodes(vec3 co, vec3 nor, out vec3 offset);

/* Read by the vertex nodes (the material library has zero versions for the fragment stage). */
vec3 vertex_position()
{
	return VERTEX;
}

vec3 vertex_normal()
{
	return NORMAL;
}

vec3 vertex_instance_position()
{
#ifdef USE_INSTANCING
	return ininstposition;
#else
	return vec3(0.0);
#endif
}
#endif

#ifdef USE_WATER
uniform vec4 unfwaterwaves; /* speed, width, height, steepness */
uniform vec2 unfwaterdir;

/* Four Gerstner waves in world XY. Keep in sync with water_wave() in gpu_shader_material.glsl. */
vec3 water_offset(vec2 p, float time)
{
	const vec4 angle = vec4(0.0, 0.6, -0.9, 1.7);
	const vec4 kmul = vec4(1.0, 1.7, 2.9, 4.3);
	const vec4 amul = vec4(0.5, 0.27, 0.15, 0.08);
	vec2 base = dot(unfwaterdir, unfwaterdir) > 1e-6 ? normalize(unfwaterdir) : vec2(1.0, 0.0);
	float chop = clamp(unfwaterwaves.w, 0.0, 1.0) * min(unfwaterwaves.z * 20.0, 1.0);
	vec3 offset = vec3(0.0);
	for (int i = 0; i < 4; i++) {
		float c = cos(angle[i]), s = sin(angle[i]);
		vec2 d = vec2(c * base.x - s * base.y, s * base.x + c * base.y);
		float k = 0.7854 * unfwaterwaves.y * kmul[i];
		float ph = k * dot(d, p) - sqrt(9.8 * k) * unfwaterwaves.x * time;
		offset.xy += d * (chop * 0.25 / k) * cos(ph);
		offset.z += unfwaterwaves.z * amul[i] * sin(ph);
	}
	return offset;
}
#endif

void main()
{
#ifdef USE_CORE_PROFILE
	VERTEX = att_Position;
	NORMAL = att_Normal;
#else
	VERTEX = gl_Vertex.xyz;
	NORMAL = gl_Normal;
#endif
	TIME = unftime;

#ifndef USE_OPENSUBDIV
#ifdef USE_CORE_PROFILE
	vec4 position = vec4(att_Position, 1.0);
	vec3 normal = att_Normal;
#else
	vec4 position = gl_Vertex;
	vec3 normal = gl_Normal;
#endif
#endif

#ifdef USE_FOLIAGE
	/* Wind runs in mesh space, before instancing and skinning, so the grass anchor (z < 0.1)
	 * and the displacement axes belong to the mesh itself. */
	{
		float foliage_strength = unfoliageparams[0];
		vec2 foliage_phase = vec2(0.0);
#ifdef USE_INSTANCING
		/* All instances share one draw call: give each its own noise phase and apply the
		 * wind distance per instance (the CPU can only test the whole batch). */
		foliage_phase = ininstposition.xy;
		if (unfoliagecamera.w > 0.0) {
			vec3 foliage_delta = ininstposition - unfoliagecamera.xyz;
			if (dot(foliage_delta, foliage_delta) > unfoliagecamera.w * unfoliagecamera.w)
				foliage_strength = 0.0;
		}
#endif
		foliage_wind(position, foliage_phase, unfoliageparams[1], foliage_strength, unfoliageparams[2], position);
	}
#endif

#ifdef USE_WATER
	{
		vec4 water_world = unfobmat * position;
		water_world.xyz += water_offset(water_world.xy, unftime);
		position = inverse(unfobmat) * water_world;
	}
#endif

#ifdef USE_INSTANCING
	mat4 instmat = mat4(vec4(ininstmatrix[0], ininstposition.x),
						vec4(ininstmatrix[1], ininstposition.y),
						vec4(ininstmatrix[2], ininstposition.z),
						vec4(0.0, 0.0, 0.0, 1.0));

	varinstmat = transpose(instmat);
	/* Affine inverse by hand (rows of the 3x3 inverse = cross products / det): exact on every
	 * driver, unlike the old GPU_ATI path that used the matrix itself as its inverse and broke
	 * every node reading the inverse object matrix (Billboard, GLSL Script @surface). */
	{
		vec3 ia = varinstmat[0].xyz, ib = varinstmat[1].xyz, ic = varinstmat[2].xyz;
		vec3 r0 = cross(ib, ic), r1 = cross(ic, ia), r2 = cross(ia, ib);
		float idet = dot(ia, r0);
		mat3 inv3 = transpose(mat3(r0, r1, r2)) / (abs(idet) > 1e-20 ? idet : (idet < 0.0 ? -1e-20 : 1e-20));
		varinstinvmat = mat4(vec4(inv3[0], 0.0), vec4(inv3[1], 0.0), vec4(inv3[2], 0.0),
		                     vec4(-(inv3 * varinstmat[3].xyz), 1.0));
	}
	varinstcolor = ininstcolor;
	varinstlayer = ininstlayer;
	varinstinfo = ininstinfo;

	position *= instmat;
	normal *= ininstmatrix;
#endif

#ifdef USE_SKINNING
	mat4 skinMat = boneWeights.x * boneMatrices[int(boneIndices.x)]
	             + boneWeights.y * boneMatrices[int(boneIndices.y)]
	             + boneWeights.z * boneMatrices[int(boneIndices.z)]
	             + boneWeights.w * boneMatrices[int(boneIndices.w)];

#ifdef USE_VELOCITY
	mat4 prevSkinMat = boneWeights.x * prevBoneMatrices[int(boneIndices.x)]
	                 + boneWeights.y * prevBoneMatrices[int(boneIndices.y)]
	                 + boneWeights.z * prevBoneMatrices[int(boneIndices.z)]
	                 + boneWeights.w * prevBoneMatrices[int(boneIndices.w)];
	/* Pose change of this vertex since the last frame, in mesh space. */
	vec3 skinmotion = (prevSkinMat * position).xyz - (skinMat * position).xyz;
#endif

	position = skinMat * position;
	normal = mat3(skinMat) * normal;
#endif

	VERTEX = position.xyz;
	NORMAL = normal; /* after instancing/skinning, like VERTEX */
	varvertexid = float(gl_VertexID);
	int corner = gl_VertexID % 3;
	varbarycentric = vec3(corner == 0 ? 1.0 : 0.0, corner == 1 ? 1.0 : 0.0, corner == 2 ? 1.0 : 0.0);
	if (unfbaryattrib > 0.5) {
		/* No attribute array bound (edit mode, subsurf): no edges rather than a wrong pattern. */
		varbarycentric = (attbary == vec3(0.0)) ? vec3(1.0) : attbary;
	}

#ifdef USE_USER_CODE
	/* for user code */
	vertex();
	normal = NORMAL; /* user code may bend the normal too */
#endif

#ifdef USE_VERTEX_NODES
	{
		vec3 vertex_offset;
		vertex_nodes(VERTEX, normal, vertex_offset);
		VERTEX += vertex_offset;
	}
#endif

#ifdef USE_VELOCITY
	/* Object motion plus the GPU skinning pose change; instancing and vertex offsets use this
	 * frame's shape in both terms. */
	vec3 prevvertex = VERTEX;
#ifdef USE_SKINNING
	prevvertex += skinmotion;
#endif
	varmotion = (unfprevobmat * vec4(prevvertex, 1.0)).xyz - (unfobmat * vec4(VERTEX, 1.0)).xyz;
#endif

#ifdef USE_CORE_PROFILE
	mat4 modelviewmat = unfviewmat * unfobmat;
	vec4 co = modelviewmat * vec4(VERTEX, position.w);

	varposition = co.xyz;
	varnormal = normalize(unfnormalmat * normal);

	gl_Position = unfprojmat * co;

	/* Core profile has no gl_ClipPlane/gl_ClipVertex. Mirror/planar-reflection clipping
	 * (KX_PlanarMap) is a documented no-op under CORE for now -- see
	 * RAS_OpenGLRasterizer::EnableClipPlane -- porting to gl_ClipDistance[] is out of
	 * scope until that feature is revisited. */
#else
	vec4 co = gl_ModelViewMatrix * vec4(VERTEX, position.w);

	varposition = co.xyz;
	varnormal = normalize(gl_NormalMatrix * normal);


	gl_Position = gl_ProjectionMatrix * co;

#ifdef USE_TESSELLATION
	{
		vec3 tessdir = atttessdir;
		/* Meshes without the attribute read zero and fall back to the shading normal. Tested
		 * before the instance matrix, whose scale changes the length. */
		bool hastessdir = dot(tessdir, tessdir) > 0.25;
		/* The length of vartessdir carries 1 / object scale to the evaluation stage, so the height is
		 * in object units: start from a unit vector in mesh space. */
#ifdef USE_CORE_PROFILE
		tessdir = normalize(hastessdir ? tessdir : att_Normal);
#else
		tessdir = normalize(hastessdir ? tessdir : gl_Normal);
#endif
#ifdef USE_INSTANCING
		/* Inverse transpose of the instance matrix, like gl_NormalMatrix does for non uniform scale. */
		tessdir = inverse(ininstmatrix) * tessdir;
#endif
#ifdef USE_SKINNING
		/* Bones turn the direction but do not change the height (as with CPU skinning). */
		tessdir = normalize(mat3(skinMat) * tessdir) * length(tessdir);
#endif
		tessdir = gl_NormalMatrix * tessdir;
		vartessdir = hastessdir ? tessdir : varnormal * length(tessdir);
		vartessdist = length((unftessviewinv * vec4(co.xyz, 1.0)).xyz - unftesscam);
	}
#endif

#ifdef CLIP_WORKAROUND
	int i;
	for (i = 0; i < 6; i++)
		gl_ClipDistance[i] = dot(co, gl_ClipPlane[i]);
#elif !defined(GPU_ATI)
	// Setting gl_ClipVertex is necessary to get glClipPlane working on NVIDIA
	// graphic cards, while on ATI it can cause a software fallback.
	gl_ClipVertex = co;
#endif
#endif

#ifdef USE_OPENSUBDIV
	outpt.v.position = co;
	outpt.v.normal = varnormal;
#endif
