/** \file gameengine/Physics/Bullet/CcdCookedData.cpp
 *  \ingroup physbullet
 */

#include "CcdCookedData.h"

#include "CM_Message.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <mutex>
#include <utility>
#include <algorithm>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

extern "C" {
#  include "BLI_fileops.h"
#  include "BLI_fileops_types.h"
#  include "BLI_string.h"
#  include "BLI_path_util.h"
}

namespace CcdCookedData
{
/// Cook target as UTF-8 (BLI_fopen expects UTF-8; Windows getenv returns the ANSI code page).
static std::string CookTargetPath()
{
#ifdef _WIN32
	const wchar_t *wide = _wgetenv(L"ANASTACIO_COOK");
	if (!wide || !wide[0]) {
		return std::string();
	}
	const int size = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
	if (size <= 1) {
		return std::string();
	}
	std::string result(size - 1, char(0));
	WideCharToMultiByte(CP_UTF8, 0, wide, -1, &result[0], size, nullptr, nullptr);
	return result;
#else
	const char *path = getenv("ANASTACIO_COOK");
	return path ? std::string(path) : std::string();
#endif
}

static const char magic[8] = {'A', 'N', 'A', 'C', 'O', 'O', 'K', '2'};
static const uint32_t kindHull = 1;
static const uint32_t kindShader = 2;
static const uint32_t kindMesh = 3;
static const uint32_t kindBvh = 4;
// User cache shader record that also keeps the open (see userOpens) it was last used in.
static const uint32_t kindShaderIdle = 5;
// Written last: older players stop reading at a kind they don't know.
static const uint32_t kindOutline = 6;
static const char userMagic[8] = {'A', 'N', 'A', 'S', 'H', 'A', 'D', '2'};
static const char userMagicOld[8] = {'A', 'N', 'A', 'S', 'H', 'A', 'D', '1'};
/* A shader left unused for this many opens leaves the user cache (it grew forever: binaries of old shader
 * versions stayed). One that is needed again compiles when first drawn and comes back. */
static const uint32_t maxIdleOpens = 8;
// Whole user cache files (one per game path): removed after this long unused, oldest first past the size limit.
static const int64_t maxUnusedSeconds = 60 * 24 * 60 * 60;
static const uint64_t maxUserCacheBytes = 2048ULL * 1024 * 1024;

// Key: hash of the vertex bytes and the vertex count.
typedef std::pair<uint64_t, uint32_t> Key;

static std::mutex mutex;
static std::map<Key, std::vector<btScalar> > hulls;
/* Shaders, meshes and BVHs are read from the file when first asked for: opening reads only where each record
 * is (the shader binaries alone were hundreds of MB, read whole at every start). The files stay open until
 * Close() or until they are rewritten. */
static FILE *mainHandle = nullptr;
static FILE *userHandle = nullptr;
struct Shader
{
	uint32_t format;
	std::vector<char> data;
	// From or for the user shader cache.
	bool user;
	// User cache: open it was last used in; used: found or added in this open.
	uint32_t lastOpen;
	bool used;
	// Not read yet: where its data is in the file (user cache or main file, see user).
	int64_t offset = -1;
	uint32_t size = 0;
};
/// Mesh or BVH record, from the main cooked file.
struct Blob
{
	std::vector<char> data;
	// Not read yet: where its data is in the main file.
	int64_t offset = -1;
	uint32_t size = 0;
};
static std::map<uint64_t, Shader> shaders;
static std::map<uint64_t, Blob> meshes;
static std::map<uint64_t, Blob> bvhs;
static std::map<uint64_t, std::vector<float> > outlines;
static std::string filePath;
static bool record = false;
// Cook button: the file is rewritten even with nothing in it (removed then).
static bool cooking = false;
// Exported game: its own shaders go to this file (empty otherwise).
static std::string userPath;
static uint64_t device = 0;
// User cache: opens counted in its header (this one included).
static uint32_t userOpens = 0;
// Read from the old format (no open count): rewritten whole once.
static bool userOldFormat = false;
static bool warmUp = false;
static unsigned int numLoaded = 0, numHits = 0, numAdded = 0;
static unsigned int numShadersLoaded = 0, numShaderHits = 0, numShadersAdded = 0;
static unsigned int numMeshesLoaded = 0, numMeshHits = 0, numMeshesAdded = 0;
static unsigned int numBvhsLoaded = 0, numBvhHits = 0, numBvhsAdded = 0;
static unsigned int numOutlinesLoaded = 0, numOutlineHits = 0, numOutlinesAdded = 0;

static_assert(sizeof(btScalar) == sizeof(uint32_t), "the vertex hash reads floats");

static uint64_t Mix(uint64_t x)
{
	// splitmix64 finalizer.
	x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
	x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
	return x ^ (x >> 31);
}

/* The display arrays don't keep the vertices in the same order for the same mesh,
 * so the hash only depends on the set of vertices: per vertex hashes are summed. */
static Key MakeKey(const btScalar *vertices, unsigned int numVertices)
{
	uint64_t sum = 0, sumMixed = 0;
	for (unsigned int i = 0; i < numVertices; ++i) {
		uint64_t hash = 0;
		for (unsigned int j = 0; j < 3; ++j) {
			uint32_t bits;
			memcpy(&bits, &vertices[i * 3 + j], sizeof(bits));
			hash = Mix(hash ^ bits);
		}
		sum += hash;
		sumMixed += Mix(hash);
	}
	return Key(sum ^ Mix(sumMixed), numVertices);
}

static int Seek64(FILE *file, int64_t offset, int origin)
{
#ifdef _WIN32
	return _fseeki64(file, offset, origin);
#else
	return fseeko(file, (off_t)offset, origin);
#endif
}

static int64_t Tell64(FILE *file)
{
#ifdef _WIN32
	return _ftelli64(file);
#else
	return (int64_t)ftello(file);
#endif
}

static bool ReadAt(FILE *file, int64_t offset, uint32_t size, std::vector<char>& data)
{
	if (!file) {
		return false;
	}
	data.resize(size);
	return Seek64(file, offset, SEEK_SET) == 0 && fread(data.data(), 1, size, file) == size;
}

static bool LoadShader(Shader& shader)
{
	if (shader.offset < 0) {
		return true;
	}
	if (!ReadAt(shader.user ? userHandle : mainHandle, shader.offset, shader.size, shader.data)) {
		return false;
	}
	shader.offset = -1;
	return true;
}

static bool LoadBlob(Blob& blob)
{
	if (blob.offset < 0) {
		return true;
	}
	if (!ReadAt(mainHandle, blob.offset, blob.size, blob.data)) {
		return false;
	}
	blob.offset = -1;
	return true;
}

static void CloseHandles(bool user)
{
	FILE *&handle = user ? userHandle : mainHandle;
	if (handle) {
		fclose(handle);
		handle = nullptr;
	}
}

/** Reads what is still on disk before a file is rewritten (it is replaced under its open handle) and closes
 *  it. user: only the user cache shaders, for a user cache rewrite; otherwise everything. Records that can't be
 *  read are dropped. */
static void LoadAll(bool user)
{
	for (auto it = shaders.begin(); it != shaders.end();) {
		if ((!user || it->second.user) && !LoadShader(it->second)) {
			it = shaders.erase(it);
		}
		else {
			++it;
		}
	}
	if (!user) {
		for (std::map<uint64_t, Blob> *blobs : {&meshes, &bvhs}) {
			for (auto it = blobs->begin(); it != blobs->end();) {
				if (!LoadBlob(it->second)) {
					it = blobs->erase(it);
				}
				else {
					++it;
				}
			}
		}
		CloseHandles(false);
	}
	CloseHandles(true);
}

/** Every record: kind, hash, two counts, then its data (hull: count2 points; shader: format, count2 bytes;
 *  mesh: count2 bytes). Only hulls are read here; the others keep where their data is (see LoadShader()).
 *  \return true when the file must stay open for those reads. */
static bool ReadRecords(FILE *file, bool user)
{
	int64_t fileSize = -1;
	const int64_t start = Tell64(file);
	if (Seek64(file, 0, SEEK_END) == 0) {
		fileSize = Tell64(file);
	}
	if (fileSize < 0 || Seek64(file, start, SEEK_SET) != 0) {
		return false;
	}
	bool lazy = false;
	uint32_t kind, count1, count2;
	uint64_t hash;
	while (fread(&kind, 4, 1, file) == 1 && fread(&hash, 8, 1, file) == 1 && fread(&count1, 4, 1, file) == 1 &&
	       fread(&count2, 4, 1, file) == 1)
	{
		if (kind == kindHull && !user) {
			// A damaged count would ask for gigabytes and abort the game.
			const int64_t offset = Tell64(file);
			if (offset < 0 || offset + (int64_t)count2 * 3 * (int64_t)sizeof(btScalar) > fileSize) {
				break;
			}
			std::vector<btScalar> points((size_t)count2 * 3);
			if (fread(points.data(), sizeof(btScalar), points.size(), file) != points.size()) {
				break;
			}
			hulls[Key(hash, count1)] = std::move(points);
			++numLoaded;
		}
		else if (kind == kindShader || (kind == kindShaderIdle && user)) {
			uint32_t lastOpen = userOpens;
			if (kind == kindShaderIdle && fread(&lastOpen, 4, 1, file) != 1) {
				break;
			}
			const int64_t offset = Tell64(file);
			// A truncated record ends the file, as a short read did.
			if (offset < 0 || offset + count2 > fileSize || Seek64(file, offset + count2, SEEK_SET) != 0) {
				break;
			}
			Shader& shader = shaders[hash];
			shader.format = count1;
			shader.user = user;
			shader.lastOpen = lastOpen;
			shader.used = false;
			shader.data.clear();
			shader.offset = offset;
			shader.size = count2;
			lazy = true;
			++numShadersLoaded;
		}
		else if ((kind == kindMesh || kind == kindBvh) && !user) {
			const int64_t offset = Tell64(file);
			if (offset < 0 || offset + count2 > fileSize || Seek64(file, offset + count2, SEEK_SET) != 0) {
				break;
			}
			Blob& blob = ((kind == kindMesh) ? meshes : bvhs)[hash];
			blob.data.clear();
			blob.offset = offset;
			blob.size = count2;
			lazy = true;
			++((kind == kindMesh) ? numMeshesLoaded : numBvhsLoaded);
		}
		else if (kind == kindOutline && !user) {
			// count2: number of floats.
			if (count2 > 4096) {
				break;
			}
			std::vector<float> points(count2);
			if (fread(points.data(), sizeof(float), points.size(), file) != points.size()) {
				break;
			}
			outlines[hash] = std::move(points);
			++numOutlinesLoaded;
		}
		else {
			break;
		}
	}
	return lazy;
}

static std::string UserCacheDir()
{
#ifdef _WIN32
	const char *base = getenv("LOCALAPPDATA");
	return (base && base[0]) ? std::string(base) + "\\AnastacioEngine\\ShaderCache" : std::string();
#else
	const char *base = getenv("XDG_CACHE_HOME");
	if (base && base[0]) {
		return std::string(base) + "/AnastacioEngine/ShaderCache";
	}
	base = getenv("HOME");
	return (base && base[0]) ? std::string(base) + "/.cache/AnastacioEngine/ShaderCache" : std::string();
#endif
}

/** The caches of games moved, deleted or no longer played would stay forever: their modification time is the
 *  last time they were used (every close writes at least the open count). The one of this game and the editor's
 *  (its own limit, only written when it changes) are kept. A removed cache is rebuilt by the next warm-up. */
static void PruneUserCaches(const std::string& dir, const std::string& currentName)
{
	struct CacheFile
	{
		std::string path;
		int64_t time;
		uint64_t size;
	};
	std::vector<CacheFile> files;
	uint64_t total = 0;
	unsigned int numRemoved = 0;
	uint64_t removedBytes = 0;
	const int64_t now = (int64_t)time(nullptr);

	auto remove = [&](const std::string& path, uint64_t size) {
		if (BLI_delete(path.c_str(), false, false) != 0) {
			return false;
		}
		++numRemoved;
		removedBytes += size;
		return true;
	};

	struct direntry *entries = nullptr;
	const unsigned int numEntries = BLI_filelist_dir_contents(dir.c_str(), &entries);
	for (unsigned int i = 0; i < numEntries; ++i) {
		const std::string name = entries[i].relname;
		auto endsWith = [&name](const char *suffix) {
			const size_t length = strlen(suffix);
			return name.size() >= length && name.compare(name.size() - length, length, suffix) == 0;
		};
		// Also what interrupted writes and warm-ups left behind.
		const bool cache = endsWith(".shaders");
		if (!(cache || endsWith(".shaders.tmp") || endsWith(".shaders.warming")) || name == "editor.shaders" ||
		    name.compare(0, currentName.size(), currentName) == 0)
		{
			continue;
		}
		const std::string path = dir + SEP_STR + name;
		if (BLI_is_dir(path.c_str())) {
			continue;
		}
		const int64_t used = (int64_t)entries[i].s.st_mtime;
		const uint64_t size = (uint64_t)entries[i].s.st_size;
		if (now - used > maxUnusedSeconds) {
			remove(path, size);
		}
		else if (cache) {
			files.push_back({path, used, size});
			total += size;
		}
	}
	BLI_filelist_free(entries, numEntries);

	std::sort(files.begin(), files.end(), [](const CacheFile& a, const CacheFile& b) { return a.time < b.time; });
	for (const CacheFile& file : files) {
		if (total <= maxUserCacheBytes) {
			break;
		}
		if (remove(file.path, file.size)) {
			total -= file.size;
		}
	}

	if (numRemoved) {
		CM_Message("[Cooked] shader cache cleanup: " << numRemoved << " old files removed ("
		           << (removedBytes / (1024 * 1024)) << " MB)");
	}
}

/// Shader cache of the exported game: its name plus a hash of its path (two games may share a name).
static void OpenUserCache(const char *gamePath)
{
	const std::string dir = UserCacheDir();
	if (dir.empty()) {
		return;
	}
	uint64_t pathHash = 14695981039346656037ULL;
	for (const char *c = gamePath; *c; ++c) {
		unsigned char ch = (unsigned char)*c;
#ifdef _WIN32
		// The editor gives "D:/game\x.blend", the player "D:\game\x.blend": one cache for both.
		if (ch == '/') {
			ch = '\\';
		}
#endif
		pathHash = (pathHash ^ ch) * 1099511628211ULL;
	}
	char name[FILE_MAX], hex[32];
	BLI_strncpy(name, BLI_path_basename(gamePath), sizeof(name));
	BLI_path_extension_replace(name, sizeof(name), "");
	BLI_snprintf(hex, sizeof(hex), "-%016llx.shaders", (unsigned long long)pathHash);
	userPath = dir + SEP_STR + name + hex;
	// Once per process: scene restarts and file changes reopen the cache.
	static bool pruned = false;
	if (!pruned) {
		pruned = true;
		PruneUserCaches(dir, std::string(name) + hex);
	}
	record = false;
	warmUp = true;

	FILE *file = BLI_fopen(userPath.c_str(), "rb");
	if (!file) {
		return;
	}
	char head[8];
	uint64_t fileDevice;
	if (fread(head, 1, 8, file) == 8 && (memcmp(head, userMagic, 8) == 0 || memcmp(head, userMagicOld, 8) == 0) &&
	    fread(&fileDevice, 8, 1, file) == 1 &&
	    fileDevice == device)
	{
		uint32_t opens = 0;
		if (memcmp(head, userMagic, 8) == 0 && fread(&opens, 4, 1, file) != 1) {
			fclose(file);
			return;
		}
		userOpens = opens + 1;
		userOldFormat = memcmp(head, userMagicOld, 8) == 0;
		const bool lazy = ReadRecords(file, true);
		warmUp = false;
		if (lazy) {
			userHandle = file;
			return;
		}
	}
	fclose(file);
}

/// Marker kept on disk while a warm-up runs: if it is still there, the last one never finished.
static std::string WarmUpMarker()
{
	return userPath + ".warming";
}

/** A warm-up compiles every shader of the game, also ones a scene may never draw. When it kills the
 *  process (an old GPU driver crashing on one shader), the next start skips it instead of crashing
 *  again in the same place: shaders then compile when first drawn, as in the editor. */
static void GuardWarmUp()
{
	if (!warmUp) {
		return;
	}
	const std::string marker = WarmUpMarker();
	if (BLI_exists(marker.c_str())) {
		warmUp = false;
		CM_Warning("[Cooked] the last shader warm-up did not finish (game closed during it, or GPU driver crash?): skipping it, shaders "
		           "compile when first drawn");
		return;
	}
	char dir[FILE_MAX];
	BLI_split_dir_part(marker.c_str(), dir, sizeof(dir));
	BLI_dir_create_recursive(dir);
	FILE *file = BLI_fopen(marker.c_str(), "wb");
	if (file) {
		fclose(file);
	}
}

void Open(const std::string& mainFile, unsigned long long deviceKey)
{
	std::lock_guard<std::mutex> lock(mutex);
	CloseHandles(false);
	CloseHandles(true);
	hulls.clear();
	shaders.clear();
	meshes.clear();
	bvhs.clear();
	outlines.clear();
	numOutlinesLoaded = numOutlineHits = numOutlinesAdded = 0;
	numLoaded = numHits = numAdded = 0;
	numShadersLoaded = numShaderHits = numShadersAdded = 0;
	numMeshesLoaded = numMeshHits = numMeshesAdded = 0;
	numBvhsLoaded = numBvhHits = numBvhsAdded = 0;
	filePath.clear();
	userPath.clear();
	record = cooking = warmUp = false;
	userOpens = 0;
	userOldFormat = false;
	device = deviceKey;
	if (mainFile.empty()) {
		return;
	}

	// Cook button: the game runs from a temporary copy and writes a clean file next to the real .blend.
	const std::string cookPath = CookTargetPath();
	if (!cookPath.empty()) {
		filePath = cookPath;
		record = cooking = true;
		return;
	}

	char path[FILE_MAX];
	BLI_strncpy(path, mainFile.c_str(), sizeof(path));
	record = BLI_path_extension_check(path, ".blend");
	BLI_path_extension_replace(path, sizeof(path), ".cooked");
	filePath = path;

	FILE *file = BLI_fopen(path, "rb");
	if (file) {
		char head[8];
		uint32_t version;
		bool lazy = false;
		if (fread(head, 1, 8, file) == 8 && memcmp(head, magic, 8) == 0 && fread(&version, 4, 1, file) == 1 &&
		    version == sizeof(btScalar))
		{
			lazy = ReadRecords(file, false);
		}
		else {
			CM_Warning("[Cooked] ignoring " << path << ": unknown format");
		}
		if (lazy) {
			mainHandle = file;
		}
		else {
			fclose(file);
		}
	}

	// Exported game: the cooked file is read-only, its own shaders go to the user cache (read after it).
	if (!record && device) {
		OpenUserCache(mainFile.c_str());
		GuardWarmUp();
	}
}

/// Writes a complete file next to the old one, then replaces it. user: only the user shader cache records.
static bool WriteFile(const std::string& path, bool user)
{
	// The data still on disk is read first: the file is replaced under its open handle.
	LoadAll(user);
	const std::string tmpPath = path + ".tmp";
	FILE *file = BLI_fopen(tmpPath.c_str(), "wb");
	bool ok = file != nullptr;
	if (ok) {
		if (user) {
			ok = fwrite(userMagic, 1, 8, file) == 8 && fwrite(&device, 8, 1, file) == 1 &&
			     fwrite(&userOpens, 4, 1, file) == 1;
		}
		else {
			const uint32_t version = sizeof(btScalar);
			ok = fwrite(magic, 1, 8, file) == 8 && fwrite(&version, 4, 1, file) == 1;
			for (const auto& item : hulls) {
				const uint32_t numPoints = (uint32_t)(item.second.size() / 3);
				ok = ok && fwrite(&kindHull, 4, 1, file) == 1 && fwrite(&item.first.first, 8, 1, file) == 1 &&
				     fwrite(&item.first.second, 4, 1, file) == 1 && fwrite(&numPoints, 4, 1, file) == 1 &&
				     fwrite(item.second.data(), sizeof(btScalar), item.second.size(), file) == item.second.size();
			}
			const uint32_t zero = 0;
			for (const auto& item : bvhs) {
				const uint32_t size = (uint32_t)item.second.data.size();
				ok = ok && fwrite(&kindBvh, 4, 1, file) == 1 && fwrite(&item.first, 8, 1, file) == 1 &&
				     fwrite(&zero, 4, 1, file) == 1 && fwrite(&size, 4, 1, file) == 1 &&
				     fwrite(item.second.data.data(), 1, size, file) == size;
			}
			for (const auto& item : meshes) {
				const uint32_t size = (uint32_t)item.second.data.size();
				ok = ok && fwrite(&kindMesh, 4, 1, file) == 1 && fwrite(&item.first, 8, 1, file) == 1 &&
				     fwrite(&zero, 4, 1, file) == 1 && fwrite(&size, 4, 1, file) == 1 &&
				     fwrite(item.second.data.data(), 1, size, file) == size;
			}
		}
		for (const auto& item : shaders) {
			if (user && !item.second.user) {
				continue;
			}
			const uint32_t lastOpen = item.second.used ? userOpens : item.second.lastOpen;
			if (user && userOpens - lastOpen > maxIdleOpens) {
				continue;
			}
			const uint32_t size = (uint32_t)item.second.data.size();
			ok = ok && fwrite(user ? &kindShaderIdle : &kindShader, 4, 1, file) == 1 &&
			     fwrite(&item.first, 8, 1, file) == 1 && fwrite(&item.second.format, 4, 1, file) == 1 &&
			     fwrite(&size, 4, 1, file) == 1 && (!user || fwrite(&lastOpen, 4, 1, file) == 1) &&
			     fwrite(item.second.data.data(), 1, size, file) == size;
		}
		if (!user) {
			const uint32_t zero = 0;
			for (const auto& item : outlines) {
				const uint32_t size = (uint32_t)item.second.size();
				ok = ok && fwrite(&kindOutline, 4, 1, file) == 1 && fwrite(&item.first, 8, 1, file) == 1 &&
				     fwrite(&zero, 4, 1, file) == 1 && fwrite(&size, 4, 1, file) == 1 &&
				     fwrite(item.second.data(), sizeof(float), size, file) == size;
			}
		}
		ok = (fclose(file) == 0) && ok;
	}
	if (ok) {
		if (BLI_exists(path.c_str())) {
			BLI_delete(path.c_str(), false, false);
		}
		ok = BLI_rename(tmpPath.c_str(), path.c_str()) == 0;
	}
	if (!ok) {
		BLI_delete(tmpPath.c_str(), false, false);
		CM_Warning("[Cooked] could not write " << path);
	}
	return ok;
}

/** The whole user cache is rewritten only when a shader leaves it or a used one has an old stamp (refreshed
 *  halfway, so a game played often doesn't rewrite it on every close). */
static bool UserCacheStale()
{
	if (userOldFormat) {
		return true;
	}
	for (const auto& item : shaders) {
		const Shader& shader = item.second;
		if (shader.user && userOpens - shader.lastOpen > (shader.used ? maxIdleOpens / 2 : maxIdleOpens)) {
			return true;
		}
	}
	return false;
}

/// Otherwise only the open count in the header changes, written in place.
static void WriteUserOpens()
{
	FILE *file = BLI_fopen(userPath.c_str(), "r+b");
	if (file) {
		if (fseek(file, 16, SEEK_SET) != 0 || fwrite(&userOpens, 4, 1, file) != 1) {
			CM_Warning("[Cooked] could not update " << userPath);
		}
		fclose(file);
	}
}

void Close()
{
	std::lock_guard<std::mutex> lock(mutex);
	const bool added = numAdded || numShadersAdded || numMeshesAdded || numBvhsAdded || numOutlinesAdded;
	if (!filePath.empty() && (numLoaded || numShadersLoaded || numMeshesLoaded || numBvhsLoaded || numOutlinesLoaded || added)) {
		CM_Message("[Cooked] " << filePath << ": hulls " << numLoaded << " loaded, " << numHits << " used, "
		           << numAdded << " new; shaders " << numShadersLoaded << " loaded, " << numShaderHits << " used, "
		           << numShadersAdded << " new; meshes " << numMeshesLoaded << " loaded, " << numMeshHits << " used, "
		           << numMeshesAdded << " new; bvh " << numBvhsLoaded << " loaded, " << numBvhHits << " used, "
		           << numBvhsAdded << " new; card outlines " << numOutlinesLoaded << " loaded, " << numOutlineHits
		           << " used, " << numOutlinesAdded << " new" << (userPath.empty() ? "" : " (user cache " + userPath + ")"));
	}
	if (cooking && !added) {
		if (BLI_exists(filePath.c_str())) {
			BLI_delete(filePath.c_str(), false, false);
		}
	}
	else if (record && added) {
		WriteFile(filePath, false);
	}
	// Written after a warm-up even when empty, so it isn't done again on every start.
	if (!userPath.empty() && (numShadersAdded || warmUp || UserCacheStale())) {
		char dir[FILE_MAX];
		BLI_split_dir_part(userPath.c_str(), dir, sizeof(dir));
		BLI_dir_create_recursive(dir);
		WriteFile(userPath, true);
		const std::string marker = WarmUpMarker();
		if (BLI_exists(marker.c_str())) {
			BLI_delete(marker.c_str(), false, false);
		}
	}
	else if (!userPath.empty() && userOpens) {
		CloseHandles(true);
		WriteUserOpens();
	}
	CloseHandles(false);
	CloseHandles(true);
	hulls.clear();
	shaders.clear();
	meshes.clear();
	bvhs.clear();
	outlines.clear();
	filePath.clear();
	userPath.clear();
	record = cooking = warmUp = false;
}

void FinishWarmUp()
{
	std::lock_guard<std::mutex> lock(mutex);
	if (!warmUp || userPath.empty()) {
		return;
	}
	char dir[FILE_MAX];
	BLI_split_dir_part(userPath.c_str(), dir, sizeof(dir));
	BLI_dir_create_recursive(dir);
	if (!WriteFile(userPath, true)) {
		return;  /* Close() tries again */
	}
	const std::string marker = WarmUpMarker();
	if (BLI_exists(marker.c_str())) {
		BLI_delete(marker.c_str(), false, false);
	}
	/* Close() writes the file again only for shaders compiled from now on. */
	warmUp = false;
	numShadersAdded = 0;
}

bool NeedsWarmUp()
{
	std::lock_guard<std::mutex> lock(mutex);
	return warmUp;
}

bool FindHull(const btScalar *vertices, unsigned int numVertices, std::vector<btScalar>& points)
{
	const Key key = MakeKey(vertices, numVertices);
	std::lock_guard<std::mutex> lock(mutex);
	const auto it = hulls.find(key);
	if (it == hulls.end()) {
		return false;
	}
	points = it->second;
	++numHits;
	return true;
}

void AddHull(const btScalar *vertices, unsigned int numVertices, const btScalar *points, unsigned int numPoints)
{
	if (!record) {
		return;
	}
	const Key key = MakeKey(vertices, numVertices);
	std::lock_guard<std::mutex> lock(mutex);
	if (record && hulls.emplace(key, std::vector<btScalar>(points, points + (size_t)numPoints * 3)).second) {
		++numAdded;
	}
}

const void *FindShader(unsigned long long key, unsigned int *format, int *size)
{
	std::lock_guard<std::mutex> lock(mutex);
	const auto it = shaders.find(key);
	if (it == shaders.end()) {
		return nullptr;
	}
	if (!LoadShader(it->second)) {
		shaders.erase(it);
		return nullptr;
	}
	++numShaderHits;
	it->second.used = true;
	*format = it->second.format;
	*size = (int)it->second.data.size();
	return it->second.data.data();
}

void AddShader(unsigned long long key, unsigned int format, const void *data, int size)
{
	std::lock_guard<std::mutex> lock(mutex);
	if (!(record || !userPath.empty()) || size <= 0) {
		return;
	}
	Shader& shader = shaders[key];
	shader.user = !userPath.empty();
	shader.lastOpen = userOpens;
	shader.used = true;
	// A binary the driver rejected is replaced by the new one.
	shader.format = format;
	shader.data.assign((const char *)data, (const char *)data + size);
	shader.offset = -1;
	++numShadersAdded;
}

const std::vector<char> *FindMesh(unsigned long long key)
{
	std::lock_guard<std::mutex> lock(mutex);
	const auto it = meshes.find(key);
	if (it == meshes.end()) {
		return nullptr;
	}
	if (!LoadBlob(it->second)) {
		meshes.erase(it);
		return nullptr;
	}
	++numMeshHits;
	return &it->second.data;
}

bool IsRecording()
{
	std::lock_guard<std::mutex> lock(mutex);
	return record;
}

void AddMesh(unsigned long long key, const std::vector<char>& data)
{
	std::lock_guard<std::mutex> lock(mutex);
	if (record && !data.empty() && meshes.emplace(key, Blob{data}).second) {
		++numMeshesAdded;
	}
}

const std::vector<char> *FindBvh(unsigned long long key)
{
	std::lock_guard<std::mutex> lock(mutex);
	const auto it = bvhs.find(key);
	if (it == bvhs.end()) {
		return nullptr;
	}
	if (!LoadBlob(it->second)) {
		bvhs.erase(it);
		return nullptr;
	}
	++numBvhHits;
	return &it->second.data;
}

void AddBvh(unsigned long long key, const std::vector<char>& data)
{
	std::lock_guard<std::mutex> lock(mutex);
	if (!record || data.empty()) {
		return;
	}
	const auto it = bvhs.emplace(key, Blob{data});
	if (it.second) {
		++numBvhsAdded;
	}
	else if (!LoadBlob(it.first->second) || it.first->second.data != data) {
		/* A loaded BVH was rejected (other compiler/version) and rebuilt: replace it. */
		it.first->second.data = data;
		it.first->second.offset = -1;
		++numBvhsAdded;
	}
}
bool FindOutline(unsigned long long key, std::vector<float>& points)
{
	std::lock_guard<std::mutex> lock(mutex);
	const auto it = outlines.find(key);
	if (it == outlines.end()) {
		return false;
	}
	points = it->second;
	++numOutlineHits;
	return true;
}

void AddOutline(unsigned long long key, const std::vector<float>& points)
{
	std::lock_guard<std::mutex> lock(mutex);
	if (record && outlines.emplace(key, points).second) {
		++numOutlinesAdded;
	}
}

bool UsesOutlines()
{
	std::lock_guard<std::mutex> lock(mutex);
	return record || !outlines.empty();
}
}
