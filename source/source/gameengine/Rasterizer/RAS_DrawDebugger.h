/** \file RAS_DrawDebugger.h
 *  \ingroup bgerast
 *  \brief Draw Call Debugger: lists the draw calls of the main camera pass, times each one on the
 *  GPU and can stop the pass after the first N. Off by default (one bool per draw).
 *  A text object counts as one call, though it submits several.
 */

#ifndef __RAS_DRAW_DEBUGGER_H__
#define __RAS_DRAW_DEBUGGER_H__

#include <string>
#include <vector>

namespace RAS_DrawDebugger {

struct Event {
	std::string view;     // "scene/camera"
	std::string material;
	std::string object;   // first object of the call (instancing and batching cover many)
	const char *kind;     // "single", "instancing", "batch" or "text"
	int objects;          // objects drawn by this call
	int triangles;        // 0 when unknown (text)
	bool skipped;         // above the limit
	double ms;            // GPU time; < 0 when not measured
};

typedef std::string (*NameResolver)(void *clientObject);

void SetNameResolver(NameResolver resolver);
void SetEnabled(bool enabled);
bool IsEnabled();
/// Draw only the first `limit` calls of the main pass; < 0 draws everything.
void SetLimit(int limit);
int GetLimit();
/// Once per presented frame, before any camera renders.
void BeginFrame();
void Reset();
/// Draw calls of the last frame whose times are ready (a few frames behind).
const std::vector<Event>& GetEvents();

/// Marks the main camera pass: shadows, reflections and render-to-texture stay out.
class MainPass
{
public:
	MainPass(bool active, const std::string& view);
	~MainPass();
};
bool InMainPass();

/// Wraps one draw call; submit it only if Visible().
class Draw
{
public:
	Draw(const char *kind, int objects, int triangles, const std::string *material, void *clientObject);
	~Draw();
	bool Visible() const { return m_visible; }

private:
	int m_index;
	bool m_visible;
};

}  // namespace RAS_DrawDebugger

#endif  // __RAS_DRAW_DEBUGGER_H__
