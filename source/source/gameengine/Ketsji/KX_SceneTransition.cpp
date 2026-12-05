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
extern char datatoc_anastacio_transitions_glsl[];
}

#include <algorithm>
#include <cmath>
#include <iterator>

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

/* Same order as the Transition list of the Scene actuator (rna_actuator.c).
 * The sources are in release/scripts/modules/anastacio_transitions.glsl. */
static const char *effectNames[] = {
	"FADE", "CROSSFADE", "WIPE", "SLIDE", "CIRCLE", "BLINDS",
	"PIXELIZE", "DISSOLVE", "SWIRL", "CLOCK", "ZOOM", "GLITCH"
};

/* Text of one "//EFFECT NAME" block, empty if there is none. */
static std::string FindEffect(const std::string& name)
{
	if (std::find(std::begin(effectNames), std::end(effectNames), name) == std::end(effectNames)) {
		return "";
	}
	const std::string sources(datatoc_anastacio_transitions_glsl);
	const std::string marker = "//EFFECT " + name;
	size_t begin = sources.find(marker);
	/* The whole name: "FADE" must not take a "FADE_X" block. */
	while (begin != std::string::npos && sources[begin + marker.size()] != '\n' &&
	       sources[begin + marker.size()] != '\r') {
		begin = sources.find(marker, begin + 1);
	}
	if (begin == std::string::npos) {
		return "";
	}
	begin += marker.size();
	const size_t end = sources.find("//EFFECT ", begin);
	return sources.substr(begin, (end == std::string::npos) ? end : end - begin);
}

const char *KX_SceneTransition::EffectName(int index)
{
	const int count = sizeof(effectNames) / sizeof(effectNames[0]);
	return (index >= 0 && index < count) ? effectNames[index] : "";
}

class KX_SceneTransition::Shader : public RAS_Shader
{
public:
	explicit Shader(const std::string& effect)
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
                               float duration, const float color[3], const std::string& customSource)
{
	/* The built-in effects win over a text with the same name. */
	std::string source = customSource.empty() ? FindEffect(effect) : customSource;
	/* "CUSTOM" is the actuator without a usable text: no search by name. */
	if (source.empty() && effect != "CUSTOM") {
		source = m_engine->GetConverter()->GetTextSource(effect);
	}
	if (source.empty() && effect != "CUSTOM") {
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
	if (source.empty()) {
		CM_Warning("custom scene transition without a shader text");
	}
	if (source.empty() || !std::isfinite(duration) || duration <= 0.0f || stereo || !m_engine->GetRender()) {
		Reset();
		return m_engine->ReplaceScene(oldScene, newScene);
	}

	std::unique_ptr<Shader> shader(new Shader(source));
	if (!shader->Valid()) {
		CM_Warning("scene transition \"" << effect << "\" does not compile, replacing without effect");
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
	if (m_state != CAPTURE && m_state != CAPTURED) {
		return;
	}
	/* Rendering was turned off: no frame will be copied, only the replacement is left to do. */
	const bool render = m_engine->GetRender();
	if (m_state == CAPTURE && render) {
		return;
	}
	/* Another replacement or removal got there first: it wins, without effect. */
	if (m_engine->FindScene(m_oldScene) && !m_engine->IsReplaceScheduled(m_oldScene) &&
	    m_engine->ReplaceScene(m_oldScene, m_newScene) && render)
	{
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
