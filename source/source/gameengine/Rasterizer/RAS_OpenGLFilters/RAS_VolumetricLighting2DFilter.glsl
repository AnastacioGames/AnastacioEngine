/* Volumetric Lighting (Render > Post Processing). The glow itself is gpu_shader_volumetric_light_lib.glsl,
 * prepended to this text by KX_2DFilterManager::EnsureVolumetricFilters and shared with the 3D View pass. */

#ifdef USE_CORE_PROFILE
in vec2 texCoordVarying;

out vec4 fragColor;
  #define gl_FragColor fragColor
#endif

uniform sampler2D bgl_RenderedTexture;
uniform sampler2D bgl_DepthTexture;
uniform mat4 unfinvprojmat;

void main()
{
#ifdef USE_CORE_PROFILE
	vec2 texcoord = texCoordVarying;
#else
	vec2 texcoord = gl_TexCoord[0].st;
#endif
	gl_FragColor = volApply(texture(bgl_RenderedTexture, texcoord), texture(bgl_DepthTexture, texcoord).x,
	                        texcoord, unfinvprojmat);
}
