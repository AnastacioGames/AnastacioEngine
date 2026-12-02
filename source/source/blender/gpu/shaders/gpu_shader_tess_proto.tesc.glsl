/* Tessellation prototype (NO-GO for production): TCS with a uniform level.
 * No "#version" line: GPU_shader_create_tess adds 4.00. Patch positions come from the vertex stage's gl_Position. */
layout(vertices = 3) out;
uniform float level;
void main()
{
	gl_out[gl_InvocationID].gl_Position = gl_in[gl_InvocationID].gl_Position;
	if (gl_InvocationID == 0) {
		gl_TessLevelOuter[0] = level;
		gl_TessLevelOuter[1] = level;
		gl_TessLevelOuter[2] = level;
		gl_TessLevelInner[0] = level;
	}
}
