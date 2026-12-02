/** \file gameengine/Rasterizer/RAS_DrawDebugger.cpp
 *  \ingroup bgerast
 */

#include "RAS_DrawDebugger.h"

#include "GPU_glew.h"

namespace RAS_DrawDebugger {

namespace {

/* Frames in flight: timestamps are read when the GPU is done, never stalling. */
const int FRAMES = 4;

struct Frame {
	std::vector<Event> events;
	std::vector<unsigned int> queries;  // two per event: start, end
	bool pending = false;
};

struct State {
	bool enabled = false;
	bool mainPass = false;
	bool capturing = false;
	int limit = -1;
	int current = 0;
	int drawIndex = 0;  // counts even when the frame is not recorded: the limit still holds
	std::string view;
	NameResolver resolver = nullptr;
	Frame frames[FRAMES];
	std::vector<Event> results;
};

State g_state;

bool TimersSupported()
{
#ifdef __EMSCRIPTEN__
	return false;
#else
	return GLEW_ARB_timer_query;
#endif
}

/* Publishes the frame if its timestamps are ready. */
void Collect(Frame& frame)
{
#ifndef __EMSCRIPTEN__
	if (TimersSupported()) {
		for (size_t i = frame.events.size(); i-- > 0; ) {
			if (frame.events[i].skipped) {
				continue;
			}
			GLint ready = 0;
			glGetQueryObjectiv(frame.queries[i * 2 + 1], GL_QUERY_RESULT_AVAILABLE, &ready);
			if (!ready) {
				return;
			}
			break;
		}
		for (size_t i = 0; i < frame.events.size(); ++i) {
			if (!frame.events[i].skipped) {
				GLuint64 start = 0, end = 0;
				glGetQueryObjectui64v(frame.queries[i * 2], GL_QUERY_RESULT, &start);
				glGetQueryObjectui64v(frame.queries[i * 2 + 1], GL_QUERY_RESULT, &end);
				frame.events[i].ms = (double)(end - start) * 1e-6;
			}
		}
	}
#endif
	g_state.results.swap(frame.events);
	frame.events.clear();
	frame.pending = false;
}

void Stamp(Frame& frame, size_t slot)
{
#ifndef __EMSCRIPTEN__
	if (!TimersSupported()) {
		return;
	}
	while (frame.queries.size() <= slot) {
		GLuint query = 0;
		glGenQueries(1, &query);
		frame.queries.push_back(query);
	}
	glQueryCounter(frame.queries[slot], GL_TIMESTAMP);
#endif
}

}  // namespace

void SetNameResolver(NameResolver resolver)
{
	g_state.resolver = resolver;
}

void SetEnabled(bool enabled)
{
	if (enabled != g_state.enabled) {
		Reset();
		g_state.enabled = enabled;
	}
}

bool IsEnabled()
{
	return g_state.enabled;
}

void SetLimit(int limit)
{
	g_state.limit = limit;
}

int GetLimit()
{
	return g_state.limit;
}

void Reset()
{
	g_state.enabled = false;
	g_state.capturing = false;
	g_state.limit = -1;
	g_state.results.clear();
	for (Frame& frame : g_state.frames) {
		frame.events.clear();
		frame.pending = false;
		/* Freed so the next game (maybe a new GL context) never reuses stale ids. */
		if (!frame.queries.empty()) {
			glDeleteQueries((GLsizei)frame.queries.size(), frame.queries.data());
			frame.queries.clear();
		}
	}
}

void BeginFrame()
{
	if (!g_state.enabled) {
		return;
	}
	g_state.drawIndex = 0;
	if (g_state.capturing) {
		g_state.frames[g_state.current].pending = true;
	}
	/* Oldest first, so the newest ready frame wins. */
	for (int i = 1; i <= FRAMES; ++i) {
		Frame& frame = g_state.frames[(g_state.current + i) % FRAMES];
		if (frame.pending) {
			Collect(frame);
		}
	}
	const int next = (g_state.current + 1) % FRAMES;
	/* GPU more than FRAMES behind: skip this frame instead of reusing queries in flight. */
	g_state.capturing = !g_state.frames[next].pending;
	if (g_state.capturing) {
		g_state.current = next;
		g_state.frames[next].events.clear();
	}
}

const std::vector<Event>& GetEvents()
{
	return g_state.results;
}

MainPass::MainPass(bool active, const std::string& view)
{
	g_state.mainPass = active && g_state.enabled;
	if (g_state.mainPass) {
		g_state.view = view;
	}
}

MainPass::~MainPass()
{
	g_state.mainPass = false;
}

bool InMainPass()
{
	return g_state.mainPass;
}

Draw::Draw(const char *kind, int objects, int triangles, const std::string *material, void *clientObject)
	:m_index(-1),
	m_visible(true)
{
	if (!g_state.mainPass) {
		return;
	}
	const int index = g_state.drawIndex++;
	m_visible = (g_state.limit < 0 || index < g_state.limit);
	if (!g_state.capturing) {
		return;
	}
	Frame& frame = g_state.frames[g_state.current];
	m_index = (int)frame.events.size();
	Event event;
	event.view = g_state.view;
	event.material = material ? *material : std::string();
	event.object = (g_state.resolver && clientObject) ? g_state.resolver(clientObject) : std::string();
	event.kind = kind;
	event.objects = objects;
	event.triangles = triangles;
	event.skipped = !m_visible;
	event.ms = -1.0;
	frame.events.push_back(event);
	if (m_visible) {
		Stamp(frame, m_index * 2);
	}
}

Draw::~Draw()
{
	if (m_index >= 0 && m_visible) {
		Stamp(g_state.frames[g_state.current], m_index * 2 + 1);
	}
}

}  // namespace RAS_DrawDebugger
