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
 * The Original Code is Copyright (C) 2026 by Range Engine.
 * All rights reserved.
 *
 * The Original Code is: all of this file.
 *
 * ***** END GPL LICENSE BLOCK *****
 */

/** \file BL_TrimAlphaCards.cpp
 *  \ingroup bgeconv
 */

#include "BL_TrimAlphaCards.h"

#include "RAS_SpriteOutline.h"

#ifdef WITH_BULLET
#  include "CcdCookedData.h"
#endif

extern "C" {
#include "BKE_DerivedMesh.h"
#include "BKE_cdderivedmesh.h"
}
#include "BKE_customdata.h"
#include "BKE_global.h"
#include "BKE_image.h"
#include "BKE_library.h"
#include "BKE_main.h"
#include "BKE_material.h"

#include "DNA_customdata_types.h"
#include "DNA_image_types.h"
#include "DNA_material_types.h"
#include "DNA_mesh_types.h"
#include "DNA_meshdata_types.h"
#include "DNA_object_types.h"
#include "DNA_packedFile_types.h"
#include "DNA_texture_types.h"

#include "IMB_imbuf_types.h"

#include "BLI_fileops.h"
#include "BLI_math.h"
#include "BLI_path_util.h"
#include "MEM_guardedalloc.h"
#include "BLI_string.h"

#include "bmesh.h"

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <tuple>
#include <vector>

namespace {

struct AlphaImage {
	std::vector<unsigned char> alpha;  // bottom row first
	int w = 0, h = 0;
};

struct Cache {
	const void *owner = nullptr;
	std::map<Image *, AlphaImage> images;
	std::map<Image *, uint64_t> hashes;  // image file, for the cooked outlines
	std::map<std::tuple<Image *, int, int>, AlphaImage> unions;  // multi-angle atlas: union of the cells
	// outline (in 0..1 of the sub-rectangle) per image and texel rectangle
	std::map<std::tuple<const AlphaImage *, int, int, int, int>, std::vector<float> > outlines;
	int trimmed = 0;
	int cards = 0;
	double ms = 0.0;
};

// One per thread: async LibLoad converts scenes in parallel with the main thread.
thread_local Cache cache;
// Atlas grid of the LOD level being converted (KX_LodManager), 1 x 1 otherwise.
thread_local int atlasCols = 1, atlasRows = 1;

Cache &GetCache(const void *owner)
{
	if (cache.owner != owner) {
		cache = Cache();
		cache.owner = owner;
	}
	return cache;
}

const AlphaImage *ImageAlpha(Cache &cache, Image *ima)
{
	auto it = cache.images.find(ima);
	if (it != cache.images.end()) {
		return it->second.w ? &it->second : nullptr;
	}
	AlphaImage &a = cache.images[ima];
	ImBuf *ibuf = BKE_image_acquire_ibuf(ima, nullptr, nullptr);
	if (ibuf && ibuf->x > 0 && ibuf->y > 0 && ibuf->planes == 32 && (ibuf->rect || ibuf->rect_float)) {
		const size_t count = (size_t)ibuf->x * ibuf->y;
		a.alpha.resize(count);
		for (size_t i = 0; i < count; ++i) {
			a.alpha[i] = ibuf->rect ? ((const unsigned char *)ibuf->rect)[i * 4 + 3] :
			             (unsigned char)(CLAMPIS(ibuf->rect_float[i * 4 + 3], 0.0f, 1.0f) * 255.0f + 0.5f);
		}
		a.w = ibuf->x;
		a.h = ibuf->y;
	}
	BKE_image_release_ibuf(ima, ibuf, nullptr);
	return a.w ? &a : nullptr;
}

#ifdef WITH_BULLET
uint64_t HashBytes(uint64_t hash, const void *data, size_t size)
{
	const unsigned char *bytes = (const unsigned char *)data;
	for (size_t i = 0; i < size; i += 8) {
		uint64_t word = 0;
		memcpy(&word, bytes + i, (size - i < 8) ? size - i : 8);
		hash = (hash ^ word) * 1099511628211ULL;
		hash ^= hash >> 29;
	}
	return (hash ^ size) * 1099511628211ULL;
}

/** Hash of the file the image is loaded from (not of the pixels: hashing avoids decoding it).
 *  0: generated, sequence, movie or unreadable image, its outlines are not cooked. */
uint64_t ImageHash(Cache &cache, Image *ima)
{
	auto it = cache.hashes.find(ima);
	if (it != cache.hashes.end()) {
		return it->second;
	}
	uint64_t &result = cache.hashes[ima];
	result = 0;
	if (ima->source != IMA_SRC_FILE) {
		return result;
	}
	const uint64_t seed = HashBytes(14695981039346656037ULL, &ima->alpha_mode, sizeof(ima->alpha_mode)) ^
	                      (uint64_t)(ima->flag & IMA_IGNORE_ALPHA);
	const ImagePackedFile *packed = (const ImagePackedFile *)ima->packedfiles.first;
	if (packed && packed->packedfile) {
		result = HashBytes(seed, packed->packedfile->data, packed->packedfile->size);
		return result;
	}
	char path[FILE_MAX];
	BLI_strncpy(path, ima->name, sizeof(path));
	BLI_path_abs(path, ID_BLEND_PATH(G.main, &ima->id));
	size_t size = 0;
	void *data = BLI_file_read_binary_as_mem(path, 0, &size);
	if (data) {
		result = HashBytes(seed, data, size);
		MEM_freeN(data);
	}
	return result;
}
#endif

/** Outline of the opaque texels inside the UV rectangle, as x, y pairs in image UV.
 *  \return false when the image has no readable alpha; an empty outline keeps the card whole. */
bool CardOutline(Cache &cache, Image *ima, float umin, float vmin, float umax, float vmax, std::vector<float> &result)
{
	result.clear();
#ifdef WITH_BULLET
	uint64_t key = 0;
	if (CcdCookedData::UsesOutlines()) {
		const uint64_t hash = ImageHash(cache, ima);
		if (hash) {
			// Bump the version when the outline computation changes.
			const uint32_t version = 1;
			const float rect[4] = {umin, vmin, umax, vmax};
			const int grid[2] = {atlasCols, atlasRows};
			key = HashBytes(HashBytes(HashBytes(hash, &version, sizeof(version)), rect, sizeof(rect)), grid, sizeof(grid));
			if (CcdCookedData::FindOutline(key, result)) {
				return true;
			}
		}
	}
#endif
	const AlphaImage *img = ImageAlpha(cache, ima);
	if (!img) {
		return false;
	}
	const AlphaImage *source = img;
	if (atlasCols * atlasRows > 1) {
		// The runtime shows any cell of the atlas on this face (KX_ImpostorAtlasDeformer maps
		// its 0..1 UV into the cell): trim to the union of every cell.
		const auto ukey = std::make_tuple(ima, atlasCols, atlasRows);
		auto uit = cache.unions.find(ukey);
		if (uit == cache.unions.end()) {
			AlphaImage u;
			u.alpha = RAS_SpriteAlphaUnion(img->alpha.data(), img->w, img->h, atlasCols, atlasRows, u.w, u.h);
			uit = cache.unions.emplace(ukey, std::move(u)).first;
		}
		source = &uit->second;
	}
	const int w = source->w, h = source->h;
	const int x0 = max_ii(0, (int)floorf(umin * w)), x1 = min_ii(w, (int)ceilf(umax * w));
	const int y0 = max_ii(0, (int)floorf(vmin * h)), y1 = min_ii(h, (int)ceilf(vmax * h));
	const int sw = x1 - x0, sh = y1 - y0;
	if (sw >= 2 && sh >= 2) {
		const auto okey = std::make_tuple((const AlphaImage *)source, x0, y0, x1, y1);
		auto oit = cache.outlines.find(okey);
		if (oit == cache.outlines.end()) {
			std::vector<unsigned char> sub((size_t)sw * sh);
			for (int y = 0; y < sh; ++y) {
				memcpy(&sub[(size_t)y * sw], &source->alpha[(size_t)(y0 + y) * w + x0], sw);
			}
			// Any alpha counts (blended cards add up faint texels); mipmaps spread it a bit more.
			const int margin = max_ii(1, min_ii(sw, sh) / 128);
			oit = cache.outlines.emplace(okey, RAS_SpriteOutline(sub.data(), sw, sh, 8, margin, 0, 0.05f)).first;
		}
		const std::vector<float> &poly = oit->second;
		if (poly.size() >= 6) {
			result.resize(poly.size());
			for (size_t k = 0; k + 1 < poly.size(); k += 2) {
				result[k] = (x0 + poly[k] * sw) / (float)w;
				result[k + 1] = (y0 + poly[k + 1] * sh) / (float)h;
			}
		}
	}
#ifdef WITH_BULLET
	if (key) {
		CcdCookedData::AddOutline(key, result);
	}
#endif
	return true;
}

/// The image whose alpha is the whole alpha of the material, or nullptr when anything else can
/// change it (nodes, shader code, material alpha, a blend factor, a second alpha texture...).
Image *AlphaOnlyFromImage(const Material *ma, const char **uvname)
{
	if (!ma || ma->use_nodes || ma->fragcode || ma->vertcode || ma->geomcode) {
		return nullptr;
	}
	const bool blended = (ma->game.alpha_blend & (GEMAT_ALPHA | GEMAT_CLIP | GEMAT_ALPHA_SORT | GEMAT_ALPHA_TO_COVERAGE)) ||
	                     ((ma->mode & MA_TRANSP) && (ma->mode & MA_ZTRANSP));
	if (!blended || !(ma->mode & MA_TRANSP) || ma->alpha > 0.0f || ma->fresnel_tra != 0.0f) {
		return nullptr;
	}
	Image *found = nullptr;
	for (int i = 0; i < MAX_MTEX; ++i) {
		const MTex *mtex = ma->mtex[i];
		if (!mtex || !mtex->tex) {
			continue;
		}
		if (ma->septex & (1 << i)) {  // slot switched off
			continue;
		}
		if (!(mtex->mapto & MAP_ALPHA)) {
			continue;
		}
		if (found || mtex->tex->type != TEX_IMAGE || !mtex->tex->ima || mtex->texco != TEXCO_UV ||
		    mtex->blendtype != MTEX_BLEND || mtex->alphafac < 0.999f || (mtex->maptoneg & MAP_ALPHA) ||
		    mtex->ofs[0] != 0.0f || mtex->ofs[1] != 0.0f || mtex->size[0] != 1.0f || mtex->size[1] != 1.0f)
		{
			return nullptr;
		}
		found = mtex->tex->ima;
		*uvname = mtex->uvname;
	}
	return found;
}

bool ObjectDeforms(const Object *ob, const Mesh *me)
{
	// Deformers (shape keys, vertex groups, soft body, modifiers) index the original vertices.
	if (me->key || (ob && ((me->dvert && ob->defbase.first) || (ob->gameflag & OB_SOFT_BODY)))) {
		return true;
	}
	return ob && ob->modifiers.first;
}

}  // namespace

DerivedMesh *BL_TrimAlphaCards(DerivedMesh *dm, Mesh *me, Object *ob, const void *cacheOwner)
{
	const char *env = getenv("ANASTACIO_TRIM_CARDS");
	if (env && env[0] == '0') {
		return nullptr;
	}
	if (!me || ObjectDeforms(ob, me) || dm->getNumPolys(dm) == 0) {
		return nullptr;
	}
	// Cheap exit for the common case: no material with alpha from an image.
	const int totmat = max_ii(me->totcol, 1);
	std::vector<Image *> matImage(totmat, nullptr);
	std::vector<int> matUv(totmat, -1);
	bool any = false;
	for (int i = 0; i < totmat; ++i) {
		Material *ma = ob ? give_current_material(ob, i + 1) : (me->mat ? me->mat[i] : nullptr);
		const char *uvname = "";
		matImage[i] = AlphaOnlyFromImage(ma, &uvname);
		if (matImage[i]) {
			const int n = uvname[0] ? CustomData_get_named_layer(&dm->loopData, CD_MLOOPUV, uvname) :
			                          CustomData_get_active_layer(&dm->loopData, CD_MLOOPUV);
			matUv[i] = n;
			any = any || n >= 0;
		}
	}
	if (!any) {
		return nullptr;
	}
	// Already trimmed (tools/trim_alpha_cards.py leaves polygons) or never made of quads: nothing to do.
	const MPoly *mpoly = dm->getPolyArray(dm);
	bool quad = false;
	for (int i = 0, num = dm->getNumPolys(dm); i < num && !quad; ++i) {
		const int mat = mpoly[i].mat_nr;
		quad = mpoly[i].totloop == 4 && mat < totmat && matUv[mat] >= 0;
	}
	if (!quad) {
		return nullptr;
	}

	Cache &cache = GetCache(cacheOwner);
	const auto start = std::chrono::steady_clock::now();
	BMesh *bm = DM_to_bmesh(dm, true);  // face normals: BM_loop_interp_from_face projects along them
	std::vector<BMFace *> faces;
	BMIter iter;
	BMFace *f;
	BM_ITER_MESH (f, &iter, bm, BM_FACES_OF_MESH) {
		if (f->len == 4 && f->mat_nr < totmat && matImage[f->mat_nr] && matUv[f->mat_nr] >= 0) {
			faces.push_back(f);
		}
	}

	bool changed = false;
	for (BMFace *face : faces) {
		const int uvOffset = CustomData_get_n_offset(&bm->ldata, CD_MLOOPUV, matUv[face->mat_nr]);
		Image *ima = matImage[face->mat_nr];
		float co[4][3], uv[4][2];
		BMLoop *l = BM_FACE_FIRST_LOOP(face);
		for (int k = 0; k < 4; ++k, l = l->next) {
			copy_v3_v3(co[k], l->v->co);
			copy_v2_v2(uv[k], ((const MLoopUV *)BM_ELEM_CD_GET_VOID_P(l, uvOffset))->uv);
		}
		++cache.cards;
		// Planar parallelogram in space and in UV: then position and UV are both affine in (s, t).
		float d[3], ex[3], ey[3];
		sub_v3_v3v3(ex, co[1], co[0]);
		sub_v3_v3v3(ey, co[3], co[0]);
		add_v3_v3v3(d, co[1], co[3]);
		sub_v3_v3(d, co[0]);
		sub_v3_v3(d, co[2]);
		const float scale = max_ff(len_v3(ex), len_v3(ey));
		if (scale <= 0.0f || len_v3(d) > 1e-4f * scale) {
			continue;
		}
		const float eu[2] = {uv[1][0] - uv[0][0], uv[1][1] - uv[0][1]};
		const float ev[2] = {uv[3][0] - uv[0][0], uv[3][1] - uv[0][1]};
		if (fabsf(uv[2][0] - (uv[1][0] + uv[3][0] - uv[0][0])) + fabsf(uv[2][1] - (uv[1][1] + uv[3][1] - uv[0][1])) > 1e-4f) {
			continue;
		}
		const float det = eu[0] * ev[1] - eu[1] * ev[0];
		if (fabsf(det) < 1e-10f) {
			continue;
		}
		float umin = 1e9f, umax = -1e9f, vmin = 1e9f, vmax = -1e9f;
		for (int k = 0; k < 4; ++k) {
			umin = min_ff(umin, uv[k][0]);
			umax = max_ff(umax, uv[k][0]);
			vmin = min_ff(vmin, uv[k][1]);
			vmax = max_ff(vmax, uv[k][1]);
		}
		if (umin < -1e-4f || vmin < -1e-4f || umax > 1.0001f || vmax > 1.0001f) {
			continue;  // repeated texture
		}
		std::vector<float> poly;
		if (!CardOutline(cache, ima, umin, vmin, umax, vmax, poly) || poly.size() < 6) {
			continue;
		}

		// Outline corners: image UV -> (s, t) of the face -> position.
		const int n = (int)poly.size() / 2;
		std::vector<BMVert *> verts(n);
		std::vector<float> st(n * 2);
		float area = 0.0f;
		for (int k = 0; k < n; ++k) {
			const float du = poly[k * 2] - uv[0][0];
			const float dv = poly[k * 2 + 1] - uv[0][1];
			const float s = CLAMPIS((du * ev[1] - dv * ev[0]) / det, 0.0f, 1.0f);
			const float t = CLAMPIS((eu[0] * dv - eu[1] * du) / det, 0.0f, 1.0f);
			st[k * 2] = s;
			st[k * 2 + 1] = t;
		}
		for (int k = 0; k < n; ++k) {
			const int j = (k + 1) % n;
			area += st[k * 2] * st[j * 2 + 1] - st[j * 2] * st[k * 2 + 1];
		}
		for (int k = 0; k < n; ++k) {
			// keep the winding of the original face (the UV may be mirrored)
			const int src = (area < 0.0f) ? (n - 1 - k) : k;
			float p[3];
			madd_v3_v3v3fl(p, co[0], ex, st[src * 2]);
			madd_v3_v3fl(p, ey, st[src * 2 + 1]);
			verts[k] = BM_vert_create(bm, p, l->v, BM_CREATE_NOP);
		}
		BMFace *nf = BM_face_create_verts(bm, verts.data(), n, face, BM_CREATE_NOP, true);
		if (!nf) {
			continue;
		}
		// UV, vertex color... of each new corner interpolated in the old face (exact: all affine).
		BMLoop *nl = BM_FACE_FIRST_LOOP(nf);
		for (int k = 0; k < n; ++k, nl = nl->next) {
			BM_loop_interp_from_face(bm, nl, face, false, false);
		}
		copy_v3_v3(nf->no, face->no);
		BM_face_kill_loose(bm, face);
		++cache.trimmed;
		changed = true;
	}

	DerivedMesh *result = nullptr;
	if (changed) {
		BM_mesh_normals_update(bm);
		result = CDDM_from_bmesh(bm, false);
	}
	BM_mesh_free(bm);
	cache.ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
	return result;
}

void BL_TrimAlphaCardsSetAtlas(int cols, int rows)
{
	atlasCols = max_ii(cols, 1);
	atlasRows = max_ii(rows, 1);
}

void BL_TrimAlphaCardsStats(int &trimmed, int &cards, double &ms)
{
	ms = cache.ms;
	trimmed = cache.trimmed;
	cards = cache.cards;
}
