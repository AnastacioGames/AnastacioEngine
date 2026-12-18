/** \file CcdCookedData.h
 *  \ingroup physbullet
 *  Cooked conversion data ("<game>.cooked"): results of expensive shape computations, keyed by a hash
 *  of the mesh vertices so an edited mesh simply misses the cache. Playing a .blend records new
 *  entries; the exported game only reads the file that Export Game copies next to it.
 *  Also keeps the GL program binaries of the material shaders (GPU_shader_binary_cache_set). They only
 *  work on the GPU and driver that made them, so the exported game also keeps its own shaders in a
 *  per user cache file (the game folder may be read-only), filled while playing and by the warm-up.
 */

#ifndef __CCD_COOKED_DATA_H__
#define __CCD_COOKED_DATA_H__

#include <string>
#include <vector>

#include "LinearMath/btScalar.h"

namespace CcdCookedData
{
/** Loads the cooked file of the main game file (its path without extension + ".cooked") and, for an
 *  exported game, its user shader cache. deviceKey: GPU_shader_binary_device_key(), 0 without binaries.
 */
void Open(const std::string& mainFile, unsigned long long deviceKey);
/// The user shader cache is missing or made by another GPU/driver: every shader should be compiled once.
bool NeedsWarmUp();
/// The warm-up ran without restarting the game: write the user shader cache now, not only on Close().
void FinishWarmUp();
/// Writes the file back when recording and new entries were added, then forgets everything.
void Close();

/** Convex hull points of the given vertices (x, y, z per vertex).
 *  \return false when not cooked: the caller computes the hull and calls AddHull().
 */
bool FindHull(const btScalar *vertices, unsigned int numVertices, std::vector<btScalar>& points);
void AddHull(const btScalar *vertices, unsigned int numVertices, const btScalar *points, unsigned int numPoints);

/// GL program binary of a shader key (GPUShaderBinaryFind/Add signatures), nullptr when not cooked.
const void *FindShader(unsigned long long key, unsigned int *format, int *size);
void AddShader(unsigned long long key, unsigned int format, const void *data, int size);

/** Display arrays of a converted mesh (BL_CookedArrays in BL_BlenderDataConversion.cpp), keyed by a hash of everything the
 *  conversion reads. nullptr when not cooked; the data stays valid until Close().
 */
const std::vector<char> *FindMesh(unsigned long long key);
/// New entries are kept (playing a .blend): only then AddMesh() is worth preparing the data.
bool IsRecording();
void AddMesh(unsigned long long key, const std::vector<char>& data);

/** Serialized triangle mesh BVH (btOptimizedBvh), keyed by the hash of the physics vertex and triangle
 *  arrays (CcdEndBvhBatch). nullptr when not cooked; the data stays valid until Close().
 */
const std::vector<char> *FindBvh(unsigned long long key);
void AddBvh(unsigned long long key, const std::vector<char>& data);

/** Outline of one alpha card (BL_TrimAlphaCards), as x, y pairs in image UV, keyed by a hash of the image file,
 *  the UV rectangle and the atlas grid. An empty outline is also a result: the card stays whole.
 */
bool FindOutline(unsigned long long key, std::vector<float>& points);
void AddOutline(unsigned long long key, const std::vector<float>& points);
/// Something was cooked or will be: only then the image is worth hashing.
bool UsesOutlines();
}

#endif  // __CCD_COOKED_DATA_H__
