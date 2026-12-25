/* Volumetric Lighting in the 3D View, mirrors RAS_VolumetricLighting2DFilter.glsl: the glow itself is
 * gpu_shader_volumetric_light_lib.glsl, passed as this shader's library code. */

in vec4 uvcoord; // coordinates [0.0, 1.0]

uniform sampler2D colorbuffer; // color buffer
uniform sampler2D depthbuffer; // depth buffer
uniform mat4 vol_invproj;

void main()
{
	gl_FragColor = volApply(texture(colorbuffer, uvcoord.xy), texture(depthbuffer, uvcoord.xy).x, uvcoord.xy, vol_invproj);
}
