#ifdef USE_CORE_PROFILE
in vec2 texCoordVarying;

out vec4 fragColor;
  #define gl_FragColor fragColor
#endif

// Camera FX, pass A: bokeh depth of field around the camera focus (KX_Camera::UpdateGameFX).
uniform sampler2D bgl_RenderedTexture;
uniform sampler2D bgl_DepthTexture;
uniform float bgl_RenderedTextureWidth;
uniform float bgl_RenderedTextureHeight;

// [0] focus distance, focus range, near, far
// [1] max blur (px), rings, cat eye strength (0 = off), perspective
// [2] speed blur, focus x, focus y, protect
// [3] turn x, turn y, directional blur on, unused
// [4] chromatic, vignette, vignette radius, fisheye
// [5] blades, unused, unused, half resolution buffer bound (dof_half)
uniform vec4 ge_CameraFX[11]; // same size as the upload in RAS_2DFilter.cpp

/* Desktop: the bokeh gather runs at half resolution (this text with DOF_HALF_RES, own off screen,
 * rgb blurred, a = blur radius in pixels) and this full resolution pass only blends it over the
 * sharp image by the circle of confusion of each pixel. */
uniform sampler2D dof_half;
/* Reduction (DOF_REDUCE, half resolution, runs before the gather): rgb = 2x2 average of the color,
 * a = circle of confusion (0..1). The gather reads only this texture, one fetch per sample. */
uniform sampler2D dof_reduce;
#ifdef DOF_PREVIEW_FRAME
/* 3D View preview: the camera frame inside the region (x, y, w, h in uv) for the cat eye center. */
uniform vec4 dof_frame;
#endif

float linearDepth(vec2 uv)
{
	float d = texture(bgl_DepthTexture, uv).r;
	float n = ge_CameraFX[0].z;
	float f = ge_CameraFX[0].w;
	if (ge_CameraFX[1].w > 0.5) {
		return n * f / (f - d * (f - n));
	}
	return n + d * (f - n);
}

// 0 = sharp, 1 = full blur.
float circleOfConfusion(float z)
{
	float focus = ge_CameraFX[0].x;
	float halfRange = ge_CameraFX[0].y * 0.5;
	float away = max(abs(z - focus) - halfRange, 0.0);
	// Grows with the distance relative to the focus, like a real lens.
	return clamp(away / max(focus * 0.5, 0.5), 0.0, 1.0);
}

// Radius scale of a polygonal aperture at angle a (circle when blades < 3).
float bladeShape(float a)
{
	float blades = ge_CameraFX[5].x;
	if (blades < 3.0) {
		return 1.0;
	}
	float seg = 6.2831853 / blades;
	float x = mod(a, seg) - seg * 0.5;
	return cos(seg * 0.5) / cos(x);
}

void main()
{
#ifdef USE_CORE_PROFILE
	vec2 uv = texCoordVarying;
#else
	vec2 uv = gl_TexCoord[0].st;
#endif
	vec2 texel = vec2(1.0 / bgl_RenderedTextureWidth, 1.0 / bgl_RenderedTextureHeight);
#ifdef DOF_REDUCE
	/* A half resolution pixel center lies on the corner of 4 full resolution texels: one bilinear
	 * fetch averages them. The CoC is the average of the 4 depths' CoC. */
	vec2 h = texel * 0.5;
	float cocSum = circleOfConfusion(linearDepth(uv + vec2(-h.x, -h.y))) +
	               circleOfConfusion(linearDepth(uv + vec2(h.x, -h.y))) +
	               circleOfConfusion(linearDepth(uv + vec2(-h.x, h.y))) +
	               circleOfConfusion(linearDepth(uv + vec2(h.x, h.y)));
	gl_FragColor = vec4(texture(bgl_RenderedTexture, uv).rgb, cocSum * 0.25);
	return;
#else
#ifdef DOF_HALF_RES
	vec4 center = texture(dof_reduce, uv);
	float coc = center.a;
#else
	vec4 center = texture(bgl_RenderedTexture, uv);
	float coc = circleOfConfusion(linearDepth(uv));
#endif
	float maxRadius = ge_CameraFX[1].x;
	float radius = coc * maxRadius;
#ifndef DOF_HALF_RES
	if (radius < 0.5) {
		gl_FragColor = center;
		return;
	}
	if (ge_CameraFX[5].w > 0.5) {
		/* Composite: fade from the sharp pixel to the half resolution bokeh over the first pixels
		 * of blur, so the focus plane stays full resolution. */
		vec3 blurred = texture(dof_half, uv).rgb;
		gl_FragColor = vec4(mix(center.rgb, blurred, smoothstep(0.5, 2.0, radius)), center.a);
		return;
	}
#else
	if (radius < 0.5) {
		gl_FragColor = vec4(center.rgb, radius);
		return;
	}
#endif

	float aspect = bgl_RenderedTextureWidth / bgl_RenderedTextureHeight;
	// Cat eye: the aperture is clipped by a disc pushed toward the frame center.
#ifdef DOF_PREVIEW_FRAME
	aspect *= dof_frame.z / dof_frame.w;
	vec2 fromCenter = ((uv - dof_frame.xy) / dof_frame.zw - 0.5) * vec2(aspect, 1.0);
#else
	vec2 fromCenter = (uv - 0.5) * vec2(aspect, 1.0);
#endif
	float catEye = ge_CameraFX[1].z;

	int rings = int(ge_CameraFX[1].y);
	vec3 sum = center.rgb;
	float weight = 1.0;

	for (int ring = 1; ring <= 5; ++ring) {
		if (ring > rings) {
			break;
		}
		float ringFrac = float(ring) / float(rings);
		int count = ring * 6;
		for (int i = 0; i < 30; ++i) {
			if (i >= count) {
				break;
			}
			float a = 6.2831853 * (float(i) + 0.5 * float(ring)) / float(count);
			vec2 dir = vec2(cos(a), sin(a)) * ringFrac * bladeShape(a);
			if (catEye > 0.0 && length(dir + fromCenter * catEye * 2.0) > 1.0) {
				continue;
			}
			vec2 suv = uv + dir * radius * texel;
#ifdef DOF_HALF_RES
			vec4 s = texture(dof_reduce, suv);
			vec3 c = s.rgb;
			float scoc = s.a * maxRadius;
#else
			vec3 c = texture(bgl_RenderedTexture, suv).rgb;
			float scoc = circleOfConfusion(linearDepth(suv)) * maxRadius;
#endif
			// A sample only spreads over this pixel if its own blur reaches it,
			// so sharp foreground edges do not bleed into the background.
			float w = clamp(scoc - ringFrac * radius + 1.0, 0.0, 1.0);
			// Bright samples weigh more: bokeh highlights.
			w *= 1.0 + dot(c, vec3(0.3, 0.59, 0.11)) * 2.0;
			sum += c * w;
			weight += w;
		}
	}

#ifdef DOF_HALF_RES
	gl_FragColor = vec4(sum / weight, radius);
#else
	gl_FragColor = vec4(sum / weight, center.a);
#endif
#endif // DOF_REDUCE
}
