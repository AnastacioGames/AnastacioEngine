/*
 * ***** BEGIN GPL LICENSE BLOCK *****
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 * ***** END GPL LICENSE BLOCK *****
 */

/** \file KX_SceneTransition.cpp
 *  \ingroup ketsji
 */

#include "KX_SceneTransition.h"

#include "KX_KetsjiEngine.h"

#include "BL_Converter.h"
#include "RAS_ICanvas.h"
#include "RAS_Rasterizer.h"
#include "RAS_Shader.h"

#include "CM_Message.h"

#include "GPU_glew.h"

extern "C" {
#include "PIL_time.h"
extern char datatoc_RAS_VertexShader2DFilter_glsl[];
}

#include <algorithm>
#include <cmath>

/* A hitch while the new scene starts must not swallow the effect. */
static const float MAX_FRAME_TIME = 0.1f;

static const char *transitionHeader = R"(
#if __VERSION__ >= 130
in vec2 texCoordVarying;
layout(location = 0) out vec4 fragColor;
#  define TEXTURE texture
#  define TEXCOORD texCoordVarying
#  define FRAGCOLOR fragColor
#else
#  define TEXTURE texture2D
#  define TEXCOORD gl_TexCoord[0].st
#  define FRAGCOLOR gl_FragColor
#endif

uniform sampler2D from_texture;
uniform sampler2D to_texture;
uniform float progress;
uniform float ratio;
uniform vec3 transition_color;

vec4 getFromColor(vec2 uv)
{
	return TEXTURE(from_texture, uv);
}

vec4 getToColor(vec2 uv)
{
	return TEXTURE(to_texture, uv);
}
)";

static const char *transitionMain = R"(
void main(void)
{
	FRAGCOLOR = vec4(transition(TEXCOORD).rgb, 1.0);
}
)";

/* Old scene -> color -> new scene. */
static const char *fadeEffect = R"(
vec4 transition(vec2 uv)
{
	vec4 color = vec4(transition_color, 1.0);
	if (progress < 0.5) {
		return mix(getFromColor(uv), color, progress * 2.0);
	}
	return mix(color, getToColor(uv), progress * 2.0 - 1.0);
}
)";

static const char *crossfadeEffect = R"(
vec4 transition(vec2 uv)
{
	return mix(getFromColor(uv), getToColor(uv), progress);
}
)";

static const char *wipeEffect = R"(
vec4 transition(vec2 uv)
{
	float edge = progress * 1.04 - 0.02;
	return mix(getFromColor(uv), getToColor(uv), 1.0 - smoothstep(edge - 0.02, edge + 0.02, uv.x));
}
)";

static const char *slideEffect = R"(
vec4 transition(vec2 uv)
{
	if (uv.x > 1.0 - progress) {
		return getToColor(uv - vec2(1.0 - progress, 0.0));
	}
	return getFromColor(uv + vec2(progress, 0.0));
}
)";

static const char *circleEffect = R"(
vec4 transition(vec2 uv)
{
	vec2 size = vec2(ratio, 1.0);
	float dist = length((uv - 0.5) * size);
	float radius = progress * (length(size) * 0.5 + 0.02) - 0.01;
	return mix(getFromColor(uv), getToColor(uv), 1.0 - smoothstep(radius - 0.01, radius + 0.01, dist));
}
)";

static const char *blindsEffect = R"(
vec4 transition(vec2 uv)
{
	return (fract(uv.y * 10.0) < progress) ? getToColor(uv) : getFromColor(uv);
}
)";

static const char *pixelizeEffect = R"(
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
)";

static const char *dissolveEffect = R"(
vec4 transition(vec2 uv)
{
	vec2 cell = floor(uv * vec2(ratio, 1.0) * 120.0);
	float noise = fract(sin(dot(cell, vec2(12.9898, 78.233))) * 43758.5453);
	return (noise < progress * 1.001) ? getToColor(uv) : getFromColor(uv);
}
)";

static const char *swirlEffect = R"(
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
)";

static const char *clockEffect = R"(
vec4 transition(vec2 uv)
{
	vec2 p = (uv - 0.5) * vec2(ratio, 1.0);
	/* 0 at twelve o'clock, growing clockwise. */
	float turn = fract(atan(p.x, p.y) / 6.28318530718);
	return (turn < progress) ? getToColor(uv) : getFromColor(uv);
}
)";

static const char *zoomEffect = R"(
vec4 transition(vec2 uv)
{
	vec2 from = (uv - 0.5) * (1.0 - progress * 0.6) + 0.5;
	vec2 to = (uv - 0.5) * (0.4 + progress * 0.6) + 0.5;
	return mix(getFromColor(from), getToColor(to), smoothstep(0.2, 0.8, progress));
}
)";

static const char *glitchEffect = R"(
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
)";

/* Same order as the Transition list of the Scene actuator (rna_actuator.c). */
static const struct {
	const char *name;
	const char *source;
} effects[] = {
	{"FADE", fadeEffect},
	{"CROSSFADE", crossfadeEffect},
	{"WIPE", wipeEffect},
	{"SLIDE", slideEffect},
	{"CIRCLE", circleEffect},
	{"BLINDS", blindsEffect},
	{"PIXELIZE", pixelizeEffect},
	{"DISSOLVE", dissolveEffect},
	{"SWIRL", swirlEffect},
	{"CLOCK", clockEffect},
	{"ZOOM", zoomEffect},
	{"GLITCH", glitchEffect},
};

static const char *FindEffect(const std::string& name)
{
	for (const auto& effect : effects) {
		if (name == effect.name) {
			return effect.source;
		}
	}
	return nullptr;
}

const char *KX_SceneTransition::EffectName(int index)
{
	const int count = sizeof(effects) / sizeof(effects[0]);
	return (index >= 0 && index < count) ? effects[index].name : "";
}

class KX_SceneTransition::Shader : public RAS_Shader
{
public:
	explicit Shader(const char *effect)
	{
		SetDiagnosticName("scene-transition");
		m_progs[VERTEX_PROGRAM] = datatoc_RAS_VertexShader2DFilter_glsl;
		m_progs[FRAGMENT_PROGRAM] = std::string(transitionHeader) + effect + transitionMain;
		LinkProgram();
	}

	bool Valid() const
	{
		return m_shader != nullptr;
	}

	void Bind(float progress, float ratio, const float color[3])
	{
		BindProg();
		SetSampler(GetUniformLocation("from_texture", false), 0);
		SetSampler(GetUniformLocation("to_texture", false), 1);
		SetUniform(GetUniformLocation("progress", false), progress);
		SetUniform(GetUniformLocation("ratio", false), ratio);
		SetUniform(GetUniformLocation("transition_color", false), mt::vec3(color[0], color[1], color[2]));
		ApplyShader();
	}
};

KX_SceneTransition::KX_SceneTransition(KX_KetsjiEngine *engine)
	:m_engine(engine),
	m_state(IDLE),
	m_duration(0.0f),
	m_color{0.0f, 0.0f, 0.0f},
	m_time(0.0f),
	m_lastTime(-1.0),
	m_textures{0, 0},
	m_width(0),
	m_height(0)
{
}

KX_SceneTransition::~KX_SceneTransition()
{
	Reset();
}

void KX_SceneTransition::Reset()
{
	if (m_textures[0]) {
		glDeleteTextures(2, m_textures);
		m_textures[0] = m_textures[1] = 0;
	}
	m_shader.reset();
	m_width = m_height = 0;
	m_state = IDLE;
}

bool KX_SceneTransition::Start(const std::string& oldScene, const std::string& newScene, const std::string& effect,
                               float duration, const float color[3])
{
	const char *source = FindEffect(effect);
	if (!source) {
		CM_Warning("unknown scene transition \"" << effect << "\"");
		return false;
	}
	if (!m_engine->GetConverter()->GetBlenderSceneForName(newScene)) {
		return false;
	}
	/* A script calling this every frame must not restart the effect forever. */
	if (m_state != IDLE && newScene == m_newScene) {
		return true;
	}

	/* Nothing to show: plain replacement. */
	const bool stereo = m_engine->GetRasterizer()->GetStereoMode() != RAS_Rasterizer::RAS_STEREO_NOSTEREO;
	if (!std::isfinite(duration) || duration <= 0.0f || stereo || !m_engine->GetRender()) {
		Reset();
		return m_engine->ReplaceScene(oldScene, newScene);
	}

	std::unique_ptr<Shader> shader(new Shader(source));
	if (!shader->Valid()) {
		Reset();
		return m_engine->ReplaceScene(oldScene, newScene);
	}

	m_shader = std::move(shader);
	m_oldScene = oldScene;
	m_newScene = newScene;
	m_duration = duration;
	std::copy(color, color + 3, m_color);
	m_time = 0.0f;
	m_lastTime = -1.0;
	m_state = CAPTURE;
	return true;
}

void KX_SceneTransition::Update()
{
	if (m_state != CAPTURED) {
		return;
	}
	/* Another replacement or removal got there first: it wins, without effect. */
	if (m_engine->FindScene(m_oldScene) && m_engine->ReplaceScene(m_oldScene, m_newScene)) {
		m_state = PLAYING;
	}
	else {
		Reset();
	}
}

bool KX_SceneTransition::CopyScreen(unsigned short index, const int *viewport)
{
	const int width = viewport[2];
	const int height = viewport[3];
	if (width <= 0 || height <= 0) {
		return false;
	}

	if (!m_textures[0]) {
		glGenTextures(2, m_textures);
		m_width = m_height = 0;
	}

	glActiveTexture(GL_TEXTURE0);
	/* The window was resized: both copies get the new size, the old picture is stretched on draw. */
	if (index == 0 && (width != m_width || height != m_height)) {
		for (unsigned short i = 0; i < 2; ++i) {
			glBindTexture(GL_TEXTURE_2D, m_textures[i]);
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		}
		m_width = width;
		m_height = height;
	}

	glBindTexture(GL_TEXTURE_2D, m_textures[index]);
	if (index == 1) {
		/* The "to" copy always matches the current window. */
		glCopyTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, viewport[0], viewport[1], width, height, 0);
	}
	else {
		glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, viewport[0], viewport[1], width, height);
	}
	glBindTexture(GL_TEXTURE_2D, 0);
	return true;
}

void KX_SceneTransition::Draw(RAS_Rasterizer *rasterizer, RAS_ICanvas *canvas)
{
	if (m_state == IDLE) {
		return;
	}
	const int *viewport = canvas->GetViewPort();

	if (m_state == CAPTURE) {
		/* Interrupting a running effect shows the plain scene for this one frame, and that is the
		 * new "from". */
		if (CopyScreen(0, viewport)) {
			m_state = CAPTURED;
		}
		return;
	}
	if (m_state == CAPTURED || !CopyScreen(1, viewport)) {
		return;
	}

	const double now = PIL_check_seconds_timer();
	if (m_lastTime >= 0.0) {
		m_time += std::min((float)(now - m_lastTime), MAX_FRAME_TIME);
	}
	m_lastTime = now;

	const float progress = m_time / m_duration;
	if (progress >= 1.0f) {
		/* The back buffer already holds the new scene. */
		Reset();
		return;
	}

	rasterizer->SetViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
	rasterizer->SetScissor(viewport[0], viewport[1], viewport[2], viewport[3]);
	rasterizer->SetFrontFace(true);
	rasterizer->SetDepthFunc(RAS_Rasterizer::RAS_ALWAYS);
	rasterizer->Disable(RAS_Rasterizer::RAS_BLEND);

	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, m_textures[1]);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, m_textures[0]);

	m_shader->Bind(progress, (float)viewport[2] / (float)viewport[3], m_color);
	rasterizer->DrawOverlayPlane();
	m_shader->UnbindProg();

	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, 0);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, 0);

	rasterizer->SetDepthFunc(RAS_Rasterizer::RAS_LEQUAL);
}
