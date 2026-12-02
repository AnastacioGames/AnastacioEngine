/* Tessellation prototype (NO-GO for production): TES interpolates the patch and displaces Z with a sine of time.
 * Patch positions are local XY in -0.5..0.5; world = origin + p * size. */
layout(triangles, equal_spacing, ccw) in;
uniform mat4 mvp;
uniform vec3 origin;
uniform float size;
uniform float time;
out float fs_height;
void main()
{
	vec3 p = gl_TessCoord.x * gl_in[0].gl_Position.xyz +
	         gl_TessCoord.y * gl_in[1].gl_Position.xyz +
	         gl_TessCoord.z * gl_in[2].gl_Position.xyz;
	float h = sin(p.x * 12.566 + time) * sin(p.y * 12.566 + time) * 0.25;
	fs_height = h;
	vec3 w = origin + vec3(p.xy * size, h);
	gl_Position = mvp * vec4(w, 1.0);
}
