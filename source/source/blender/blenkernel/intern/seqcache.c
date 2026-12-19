/*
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
 * Peter Schlaile <peter [at] schlaile [dot] de> 2010
 */

/** \file blender/blenkernel/intern/seqcache.c
 *  \ingroup bke
 */

#include <stddef.h>

#include "BLI_sys_types.h"  /* for intptr_t */

#include "MEM_guardedalloc.h"

#include "DNA_sequence_types.h"
#include "DNA_scene_types.h"

#include "IMB_moviecache.h"
#include "IMB_imbuf.h"
#include "IMB_imbuf_types.h"

#include "BLI_listbase.h"

#include "BLI_threads.h"

#include "BKE_sequencer.h"
#include "BKE_scene.h"

typedef struct SeqCacheKey {
	struct Sequence *seq;
	SeqRenderData context;
	float cfra;
	eSeqStripElemIBuf type;
	/* imagem parada: atravessa os quadros do render. Nao entra no hash nem na comparacao. */
	bool keep;
} SeqCacheKey;

typedef struct SeqPreprocessCacheElem {
	struct SeqPreprocessCacheElem *next, *prev;

	struct Sequence *seq;
	SeqRenderData context;
	eSeqStripElemIBuf type;

	ImBuf *ibuf;
} SeqPreprocessCacheElem;

typedef struct SeqPreprocessCache {
	int cfra;
	ListBase elems;
} SeqPreprocessCache;

static struct MovieCache *moviecache = NULL;
/* O prefetch de fundo do preview usa o cache de outra thread. */
static ThreadMutex seqcache_lock = BLI_MUTEX_INITIALIZER;
static struct SeqPreprocessCache *preprocess_cache = NULL;
/* Muda a cada invalidacao: o prefetch so guarda o resultado se nada foi invalidado desde que comecou. */
static unsigned int seqcache_generation = 0;

static void preprocessed_cache_destruct(void);

static bool seq_cmp_render_data(const SeqRenderData *a, const SeqRenderData *b)
{
	return ((a->preview_render_size != b->preview_render_size) ||
	        (a->rectx != b->rectx) ||
	        (a->recty != b->recty) ||
	        (a->bmain != b->bmain) ||
	        (a->scene != b->scene) ||
	        (a->motion_blur_shutter != b->motion_blur_shutter) ||
	        (a->motion_blur_samples != b->motion_blur_samples) ||
	        (a->scene->r.views_format != b->scene->r.views_format) ||
	        (a->view_id != b->view_id));
}

static unsigned int seq_hash_render_data(const SeqRenderData *a)
{
	unsigned int rval = a->rectx + a->recty;

	rval ^= a->preview_render_size;
	rval ^= ((intptr_t) a->bmain) << 6;
	rval ^= ((intptr_t) a->scene) << 6;
	rval ^= (int)(a->motion_blur_shutter * 100.0f) << 10;
	rval ^= a->motion_blur_samples << 16;
	rval ^= ((a->scene->r.views_format * 2) + a->view_id) << 24;

	return rval;
}

static unsigned int seqcache_hashhash(const void *key_)
{
	const SeqCacheKey *key = key_;
	unsigned int rval = seq_hash_render_data(&key->context);

	rval ^= *(const unsigned int *) &key->cfra;
	rval += key->type;
	rval ^= ((intptr_t) key->seq) << 6;

	return rval;
}

static bool seqcache_hashcmp(const void *a_, const void *b_)
{
	const SeqCacheKey *a = a_;
	const SeqCacheKey *b = b_;

	return ((a->seq != b->seq) ||
	        (a->cfra != b->cfra) ||
	        (a->type != b->type) ||
	        seq_cmp_render_data(&a->context, &b->context));
}

void BKE_sequencer_cache_destruct(void)
{
	BLI_mutex_lock(&seqcache_lock);
	seqcache_generation++;
	if (moviecache)
		IMB_moviecache_free(moviecache);
	moviecache = NULL;
	BLI_mutex_unlock(&seqcache_lock);

	preprocessed_cache_destruct();
}

void BKE_sequencer_cache_cleanup(void)
{
	BLI_mutex_lock(&seqcache_lock);
	seqcache_generation++;
	if (moviecache) {
		IMB_moviecache_free(moviecache);
		moviecache = IMB_moviecache_create("seqcache", sizeof(SeqCacheKey), seqcache_hashhash, seqcache_hashcmp);
	}
	BLI_mutex_unlock(&seqcache_lock);

	BKE_sequencer_preprocessed_cache_cleanup();
}

static bool seqcache_key_check_moving(ImBuf *UNUSED(ibuf), void *userkey, void *UNUSED(userdata))
{
	const SeqCacheKey *key = userkey;

	return !key->keep;
}

/* Entre um quadro e outro do render: joga fora o que e do quadro anterior e mantem so as imagens
 * paradas (ja escaladas, servem a strip inteira). */
void BKE_sequencer_cache_cleanup_moving(void)
{
	BLI_mutex_lock(&seqcache_lock);
	seqcache_generation++;
	if (moviecache)
		IMB_moviecache_cleanup(moviecache, seqcache_key_check_moving, NULL);
	BLI_mutex_unlock(&seqcache_lock);

	BKE_sequencer_preprocessed_cache_cleanup();
}

static bool seqcache_key_check_seq(ImBuf *UNUSED(ibuf), void *userkey, void *userdata)
{
	SeqCacheKey *key = (SeqCacheKey *) userkey;
	Sequence *seq = (Sequence *) userdata;

	return key->seq == seq;
}

void BKE_sequencer_cache_cleanup_sequence(Sequence *seq)
{
	BLI_mutex_lock(&seqcache_lock);
	seqcache_generation++;
	if (moviecache)
		IMB_moviecache_cleanup(moviecache, seqcache_key_check_seq, seq);
	BLI_mutex_unlock(&seqcache_lock);
}

struct ImBuf *BKE_sequencer_cache_get(const SeqRenderData *context, Sequence *seq, float cfra, eSeqStripElemIBuf type)
{
	ImBuf *r = NULL;

	BLI_mutex_lock(&seqcache_lock);
	if (moviecache && seq) {
		SeqCacheKey key;

		key.seq = seq;
		key.context = *context;
		key.cfra = cfra - seq->start;
		key.type = type;

		r = IMB_moviecache_get(moviecache, &key);
	}
	BLI_mutex_unlock(&seqcache_lock);

	return r;
}

static void seqcache_put_locked(
        const SeqRenderData *context, Sequence *seq, float cfra, eSeqStripElemIBuf type, ImBuf *i, bool keep)
{
	SeqCacheKey key;

	if (!moviecache) {
		moviecache = IMB_moviecache_create("seqcache", sizeof(SeqCacheKey), seqcache_hashhash, seqcache_hashcmp);
	}

	key.seq = seq;
	key.context = *context;
	key.cfra = cfra - seq->start;
	key.type = type;
	key.keep = keep;

	IMB_moviecache_put(moviecache, &key, i);
}

void BKE_sequencer_cache_put(const SeqRenderData *context, Sequence *seq, float cfra, eSeqStripElemIBuf type, ImBuf *i)
{
	if (i == NULL || context->skip_cache) {
		return;
	}

	/* antes da trava: so le a strip */
	const bool keep = (type == SEQ_STRIPELEM_IBUF && cfra == (float)seq->start &&
	                   BKE_sequencer_is_still_image(context, seq));

	BLI_mutex_lock(&seqcache_lock);
	seqcache_put_locked(context, seq, cfra, type, i, keep);
	BLI_mutex_unlock(&seqcache_lock);
}

unsigned int BKE_sequencer_cache_generation(void)
{
	unsigned int r;

	BLI_mutex_lock(&seqcache_lock);
	r = seqcache_generation;
	BLI_mutex_unlock(&seqcache_lock);

	return r;
}

void BKE_sequencer_cache_put_if_current(
        const SeqRenderData *context, Sequence *seq, float cfra, eSeqStripElemIBuf type, ImBuf *i,
        unsigned int generation)
{
	if (i == NULL || context->skip_cache) {
		return;
	}

	BLI_mutex_lock(&seqcache_lock);
	if (generation == seqcache_generation) {
		/* prefetch do preview: nao precisa atravessar um render */
		seqcache_put_locked(context, seq, cfra, type, i, false);
	}
	BLI_mutex_unlock(&seqcache_lock);
}

void BKE_sequencer_preprocessed_cache_cleanup(void)
{
	SeqPreprocessCacheElem *elem;

	if (!preprocess_cache)
		return;

	for (elem = preprocess_cache->elems.first; elem; elem = elem->next) {
		IMB_freeImBuf(elem->ibuf);
	}
	BLI_freelistN(&preprocess_cache->elems);

	BLI_listbase_clear(&preprocess_cache->elems);
}

static void preprocessed_cache_destruct(void)
{
	if (!preprocess_cache)
		return;

	BKE_sequencer_preprocessed_cache_cleanup();

	MEM_freeN(preprocess_cache);
	preprocess_cache = NULL;
}

ImBuf *BKE_sequencer_preprocessed_cache_get(const SeqRenderData *context, Sequence *seq, float cfra, eSeqStripElemIBuf type)
{
	SeqPreprocessCacheElem *elem;

	if (!preprocess_cache)
		return NULL;

	if (preprocess_cache->cfra != cfra)
		return NULL;

	for (elem = preprocess_cache->elems.first; elem; elem = elem->next) {
		if (elem->seq != seq)
			continue;

		if (elem->type != type)
			continue;

		if (seq_cmp_render_data(&elem->context, context) != 0)
			continue;

		IMB_refImBuf(elem->ibuf);
		return elem->ibuf;
	}

	return NULL;
}

void BKE_sequencer_preprocessed_cache_put(const SeqRenderData *context, Sequence *seq, float cfra, eSeqStripElemIBuf type, ImBuf *ibuf)
{
	SeqPreprocessCacheElem *elem;

	if (!preprocess_cache) {
		preprocess_cache = MEM_callocN(sizeof(SeqPreprocessCache), "sequencer preprocessed cache");
	}
	else {
		if (preprocess_cache->cfra != cfra)
			BKE_sequencer_preprocessed_cache_cleanup();
	}

	elem = MEM_callocN(sizeof(SeqPreprocessCacheElem), "sequencer preprocessed cache element");

	elem->seq = seq;
	elem->type = type;
	elem->context = *context;
	elem->ibuf = ibuf;

	preprocess_cache->cfra = cfra;

	IMB_refImBuf(ibuf);

	BLI_addtail(&preprocess_cache->elems, elem);
}

void BKE_sequencer_preprocessed_cache_cleanup_sequence(Sequence *seq)
{
	SeqPreprocessCacheElem *elem, *elem_next;

	if (!preprocess_cache)
		return;

	for (elem = preprocess_cache->elems.first; elem; elem = elem_next) {
		elem_next = elem->next;

		if (elem->seq == seq) {
			IMB_freeImBuf(elem->ibuf);

			BLI_freelinkN(&preprocess_cache->elems, elem);
		}
	}
}
