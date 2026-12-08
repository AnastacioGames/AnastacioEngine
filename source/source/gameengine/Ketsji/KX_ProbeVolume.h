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

/** \file KX_ProbeVolume.h
 *  \ingroup ketsji
 *  \brief Probe Volume GI: a grid of diffuse probes inside a box Empty, captured a few cube faces
 *  per frame into one shared 16 px cube, each probe keeping only its SH9 (docs/plano-probe-volume-gi.md).
 */

#ifndef __KX_PROBEVOLUME_H__
#define __KX_PROBEVOLUME_H__

#include "KX_CubeMap.h"

#include <unordered_map>
#include <cstdio>
#include <vector>

struct GPUTexture;
struct GPUCubeSH9Reader;

class KX_ProbeVolume : public KX_CubeMap
{
public:
	enum Quality {
		QUALITY_LOW = 0,
		QUALITY_MEDIUM,
		QUALITY_HIGH
	};

	struct Probe {
		mt::vec3 position;
		float sh[9][3];
		/// Share of open sky seen (Range bake), 1 = all.
		float sky = 1.0f;
		/// False until the first SH9 readback of this probe is done.
		bool valid;
		/// Frame of the last finished capture, -1 = never.
		int lastFrame;
		/// An object near it moved: goes before the up-to-date probes (after the overdue ones).
		bool dirty;
		/// Inside or behind a surface (F3): never captured, filled from its neighbors (Dilate).
		bool disabled;
	};

	/// Counters for RANGE_PROBE_VOLUME_LOG, reset by the manager after printing.
	struct Stats {
		int faces = 0;
		int objects = 0;
		int readerWaits = 0;
		int probesDone = 0;
		double cpuMs = 0.0;
		double readMs = 0.0;
		double readMaxMs = 0.0;
		/// Readback request (copy to the PBO) alone, the rest of readMs is the poll.
		double requestMs = 0.0;
		double lastCycleSeconds = 0.0;
	};

private:
	/// SH9 readbacks in flight: the warm up starts a few probes per frame and each read takes some frames.
	enum { NUM_READERS = 12 };

	struct Reader {
		GPUCubeSH9Reader *reader = nullptr;
		/// Probe whose SH9 is in flight, -1 = free.
		int probe = -1;
	};

	std::vector<Probe> m_probes;
	int m_dims[3];
	float m_spacing;
	/// Box corners of the grid (first and last probe), fixed at creation.
	mt::vec3 m_min;
	mt::vec3 m_max;
	float m_clipEnd;
	/// SSGI strength factor with the camera inside the volume (the grid already gives the indirect light).
	float m_ssgiWeight;
	float m_bounce;
	/// SH9 of every probe for the per pixel lookup (PROBE_VOLUME_GRID), rebuilt when a readback lands.
	GPUTexture *m_atlas;
	bool m_atlasDirty;
	std::vector<float> m_atlasData;

	/// Cube shared by every probe of the grid, reused as soon as its readback is requested.
	GPUTexture *m_cube;
	Reader m_readers[NUM_READERS];

	/// Probe being captured (-1 = none), next face to render and its position fixed at start.
	int m_current;
	int m_nextFace;
	mt::vec3 m_capturePos;

	int m_facesPerFrame;
	bool m_freeze;
	/// Freeze mode after the first full cycle: no new capture starts, the readers drain.
	bool m_stopCapture;
	/** Idle: the light stopped changing (2 cycles in a row) and nothing moved, so no capture runs
	 * until Wake() or a moved object marks a probe. */
	bool m_idle = false;
	/// Light read from the saved file: no capture, the moved objects and the World don't wake it.
	bool m_baked = false;
	/// Sky occlusion strength of a Range bake, -1 = our own grid.
	float m_skyOcclusion = -1.0f;
	/// Largest relative change of a probe's light in the current cycle.
	float m_cycleDelta = 0.0f;
	int m_stableCycles = 0;
	/// Until the light settles the first time: big budget and no temporal mix (fast start).
	bool m_warmup = true;
	/// Set once a full cycle with every SH9 read is done in freeze mode: the scheduler stops.
	bool m_frozen;
	/// The probes were pushed out of the surfaces and the buried ones disabled (first frame).
	bool m_classified;
	int m_activeProbes;
	int m_frame;
	/// Probes finished since the cycle start and when it started (seconds), for the log.
	int m_cycleDone;
	double m_cycleStart;

	Stats m_stats;

	int PickNextProbe(const mt::vec3& cameraPos) const;
	/// Disabled probes take the mean SH9 of their captured neighbors.
	void Dilate();
	Reader *FreeReader();

public:
	/** \param box Empty drawn as Cube: its box (display size * scale) holds the grid.
	 * \param spacing Wanted distance between probes, grows until the grid fits the quality limit.
	 */
	KX_ProbeVolume(KX_GameObject *box, float spacing, Quality quality, float clipEnd, int ignoreLayers, bool freeze,
	               float ssgiWeight, float bounce);
	virtual ~KX_ProbeVolume();

	virtual std::string GetName();

	const std::vector<Probe>& GetProbes() const;
	const int *GetDims() const;
	Stats& GetStats();
	int GetFacesPerFrame() const;
	/// Faces to capture this frame: more during the first cycles (warm up), then GetFacesPerFrame().
	int GetFaceBudget() const;
	bool IsIdle() const;
	/// Sky occlusion strength of a Range bake, -1 = our own grid.
	float GetSkyOcclusion() const
	{
		return m_skyOcclusion;
	}
	/// Something the grid sees changed (sun, World): leaves the idle mode.
	void Wake();

	/** Scheduler, called once per frame before the captures: applies the finished readbacks and
	 * returns false when nothing is to be captured (frozen or every reader busy). */
	bool BeginFrame(const mt::vec3& cameraPos, double now);
	/** Face range of the next capture step within the remaining budget; false when the budget is
	 * spent or no reader is free to take a finished probe. */
	bool NextFaceRange(int budget, const mt::vec3& cameraPos, int *r_first, int *r_count);
	/// After rendering r_count faces: a probe with its 6 faces done asks its SH9 readback.
	void FacesDone(int count, double now);

	/** Trilinear SH9 of the 8 probes around pos (only the read ones). Returns its weight: 1 inside
	 * the box, fading to 0 half a spacing outside it, and lower while the probes around are not read yet. */
	float SampleSH(const mt::vec3& pos, float r_sh[9][3]) const;
	/// 1 inside the box, 0 from half a spacing outside it.
	float BoxWeight(const mt::vec3& pos) const;
	/// Distance from pos to the grid box, 0 inside it.
	float BoxDistance(const mt::vec3& pos) const;
	/// Share (0..1) of the world box aabbMin..aabbMax inside the grid box.
	float BoxOverlap(const mt::vec3& aabbMin, const mt::vec3& aabbMax) const;
	float GetSSGIWeight() const;
	/// Gain of the grid light the grid's own captures read (bounces).
	float GetBounce() const;
	/// Mean of the SH9 DC term over the valid probes (log: the bounces must settle, not creep up).
	float AverageLight() const;
	const mt::vec3& GetMin() const;
	const mt::vec3& GetMax() const;
	float GetSpacing() const;
	/** Atlas of the per pixel lookup, uploaded again when an SH9 changed; nullptr on the Web or
	 * before the first readback. Call with the GL context current. */
	GPUTexture *UpdateAtlas();
	GPUTexture *GetAtlas() const;
	/** Moved objects: compares the objects the grid captures with their last position and puts the
	 * probes within clip end of one that moved more than 0.25 m first in the queue. */
	void MarkMoved(const mt::vec3& pos, int layer);

	/// True once every probe has light or is disabled.
	bool IsComplete() const;
	/// Saved light (RANGE_PROBE_VOLUME_BAKE): the grid and its light, read back without any capture.
	void WriteBaked(FILE *file) const;
	/// Reads one record. False only when the file is broken; a record of an older box is skipped.
	bool ReadBaked(FILE *file);
	/** Probe bake of a Range 1.8 file (ID property "_range_probe_bake" of the Empty): replaces the
	 * grid with the baked one, which is never captured again. False, and the grid untouched, when
	 * the data is not a bake this reader understands (docs/plano-gi-range18.md). */
	bool LoadRangeBake(const std::vector<float>& data, float exposure, float skyOcclusion);

	/// True for objects the grid must not capture (moving physics, deformed mesh, probe_volume_skip).
	static bool SkipObject(KX_GameObject *gameobj);

	/** Anti leak: rays along the 6 axes through the static collision meshes. A probe close to a
	 * surface it faces moves out of it; one that sees the back of a surface (inside a wall, under
	 * the floor) is disabled. Needs the physics: run on the first frame. */
	void ClassifyProbes();

	virtual bool SetupCamera(KX_Camera *sceneCamera, KX_Camera *camera);
	virtual void BeginRender(RAS_Rasterizer *rasty);
	virtual void EndRender(RAS_Rasterizer *rasty);
};

#endif  // __KX_PROBEVOLUME_H__
