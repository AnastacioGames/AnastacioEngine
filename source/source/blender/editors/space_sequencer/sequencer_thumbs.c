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
 * ***** END GPL LICENSE BLOCK *****
 */

/** \file blender/editors/space_sequencer/sequencer_thumbs.c
 *  \ingroup spseq
 *
 * Fita de miniaturas das strips de imagem e video na timeline. A imagem vem do mesmo cache em disco
 * do navegador de arquivos; o video e lido no quadro de cada ponto. So uma miniatura nova e lida por
 * redesenho, para a timeline nao travar.
 */

#include <math.h>
#include <string.h>

#include "BLI_blenlib.h"
#include "BLI_ghash.h"
#include "BLI_utildefines.h"

#include "DNA_screen_types.h"
#include "DNA_view2d_types.h"
#include "DNA_sequence_types.h"
#include "DNA_space_types.h"

#include "MEM_guardedalloc.h"

#include "BKE_main.h"
#include "BKE_sequencer.h"

#include "IMB_imbuf.h"
#include "IMB_imbuf_types.h"
#include "IMB_thumbs.h"

#include "BIF_gl.h"
#include "BIF_glutil.h"

#include "ED_sequencer.h"

#include "UI_view2d.h"

#include "WM_api.h"
#include "WM_types.h"

#include "sequencer_intern.h"

#define THUMB_HEIGHT 64
#define THUMB_MAX 512

typedef struct ThumbEntry {
	ImBuf *ibuf; /* NULL quando o arquivo nao pode ser lido */
	int used;    /* ultimo redesenho que a mostrou */
} ThumbEntry;

/* caminho -> ThumbEntry */
static GHash *thumbs = NULL;
static int thumbs_redraw = 0;
static int thumbs_budget = 0;
static bool thumbs_busy = false;

/* o ultimo video lido fica aberto: abrir custa mais que ler um quadro */
static struct anim *thumbs_anim = NULL;
static char thumbs_anim_key[FILE_MAX + 16] = "";

static void thumb_anim_close(void)
{
	if (thumbs_anim) {
		IMB_free_anim(thumbs_anim);
		thumbs_anim = NULL;
	}
	thumbs_anim_key[0] = '\0';
}

static void thumb_free(void *value)
{
	ThumbEntry *entry = value;
	if (entry->ibuf) {
		IMB_freeImBuf(entry->ibuf);
	}
	MEM_freeN(entry);
}

void ED_sequencer_thumbs_free(void)
{
	if (thumbs) {
		BLI_ghash_free(thumbs, MEM_freeN, thumb_free);
		thumbs = NULL;
	}
	thumb_anim_close();
}

/* busy: tocando ou arrastando, nada de ler arquivo agora */
void sequencer_thumbs_begin(const bool busy)
{
	thumbs_redraw++;
	thumbs_busy = busy;
	thumbs_budget = busy ? 0 : 1;
}

/* Abre espaco tirando o que nao foi mostrado neste redesenho nem no anterior. */
static bool thumbs_make_room(void)
{
	while (BLI_ghash_len(thumbs) >= THUMB_MAX) {
		GHashIterator iter;
		const char *old = NULL;
		GHASH_ITER (iter, thumbs) {
			const ThumbEntry *entry = BLI_ghashIterator_getValue(&iter);
			if (entry->used < thumbs_redraw - 1) {
				old = BLI_ghashIterator_getKey(&iter);
				break;
			}
		}
		if (old == NULL) {
			return false;
		}
		BLI_ghash_remove(thumbs, old, MEM_freeN, thumb_free);
	}
	return true;
}

static ImBuf *thumb_read_frame(const char *path, const int streamindex, const int frame)
{
	char key[sizeof(thumbs_anim_key)];
	ImBuf *frame_ibuf, *ibuf;

	BLI_snprintf(key, sizeof(key), "%d:%s", streamindex, path);
	if (thumbs_anim == NULL || !STREQ(key, thumbs_anim_key)) {
		thumb_anim_close();
		thumbs_anim = IMB_open_anim(path, IB_rect, streamindex, NULL);
		if (thumbs_anim == NULL) {
			return NULL;
		}
		BLI_strncpy(thumbs_anim_key, key, sizeof(thumbs_anim_key));
	}
	frame_ibuf = IMB_anim_absolute(thumbs_anim, frame, IMB_TC_NONE, IMB_PROXY_NONE);
	if (frame_ibuf == NULL) {
		return NULL;
	}
	/* copia: o decodificador pode reaproveitar o proprio quadro */
	ibuf = IMB_dupImBuf(frame_ibuf);
	IMB_freeImBuf(frame_ibuf);
	return ibuf;
}

/* frame < 0: imagem parada */
static ImBuf *thumb_get(const char *path, const int streamindex, const int frame)
{
	ThumbEntry *entry;
	ImBuf *ibuf;
	char key[FILE_MAX + 32];

	BLI_snprintf(key, sizeof(key), "%s|%d|%d", path, streamindex, frame);
	if (thumbs == NULL) {
		thumbs = BLI_ghash_str_new(__func__);
	}
	entry = BLI_ghash_lookup(thumbs, key);
	if (entry) {
		entry->used = thumbs_redraw;
		return entry->ibuf;
	}
	if (thumbs_budget <= 0) {
		if (!thumbs_busy) {
			/* fica para o proximo redesenho; marcar a regiao durante o desenho nao tem efeito */
			WM_main_add_notifier(NC_SPACE | ND_SPACE_SEQUENCER, NULL);
		}
		return NULL;
	}
	/* mais arquivos na tela do que cabem no cache: os que sobram ficam sem miniatura */
	if (!thumbs_make_room()) {
		return NULL;
	}
	thumbs_budget--;

	ibuf = (frame < 0) ? IMB_thumb_manage(path, THB_NORMAL, THB_SOURCE_IMAGE) :
	                     thumb_read_frame(path, streamindex, frame);
	if (ibuf) {
		if (ibuf->rect == NULL) {
			IMB_rect_from_float(ibuf);
		}
		if (ibuf->y > THUMB_HEIGHT) {
			IMB_scaleImBuf(ibuf, MAX2(1, ibuf->x * THUMB_HEIGHT / ibuf->y), THUMB_HEIGHT);
		}
	}
	entry = MEM_mallocN(sizeof(*entry), __func__);
	entry->ibuf = ibuf;
	entry->used = thumbs_redraw;
	BLI_ghash_insert(thumbs, BLI_strdup(key), entry);
	return ibuf;
}

/* Miniatura do ponto cfra da strip. step agrupa os quadros do video, para o zoom reaproveitar os lidos. */
static ImBuf *thumb_at(const Main *bmain, Sequence *seq, const int cfra, const int step)
{
	char path[FILE_MAX];
	const StripElem *elem = seq->strip->stripdata;
	int frame = -1;

	if (seq->type == SEQ_TYPE_IMAGE) {
		elem = BKE_sequencer_give_stripelem(seq, cfra);
		if (elem == NULL) {
			return NULL;
		}
	}
	else {
		const int first = seq->startdisp - seq->start;
		int local = cfra - seq->start;
		local = MAX2(first, local - local % step);
		CLAMP(local, 0, MAX2(0, seq->len - 1));
		if (seq->type == SEQ_TYPE_MOVIE && seq->playback_speed > 0.0f) {
			local = (int)(local * seq->playback_speed);
		}
		frame = local + seq->anim_startofs;
	}

	BLI_join_dirfile(path, sizeof(path), seq->strip->dir, elem->name);
	BLI_path_abs(path, BKE_main_blendfile_path(bmain));

	return thumb_get(path, (frame < 0) ? 0 : seq->streamindex, frame);
}

/* Desenha entre x1 e x2 (coordenadas da timeline): a fita inteira, ou so a primeira miniatura nas strips
 * baixas. Devolve a largura da primeira, 0 quando nao cabe. */
float sequencer_thumb_draw(const Main *bmain, View2D *v2d, Sequence *seq,
                          float x1, float x2, float y1, float y2, float pixelx, float pixely, const bool filmstrip)
{
	const float height = y2 - y1;
	const float start = MAX2(x1, v2d->cur.xmin), end = MIN2(x2, v2d->cur.xmax);
	float tile, x;
	int step = 1;
	int sx1, sy1, sx2, sy2;
	GLint scissor[4];
	ImBuf *ibuf;

	if (!ELEM(seq->type, SEQ_TYPE_IMAGE, SEQ_TYPE_MOVIE) || seq->strip == NULL || seq->strip->stripdata == NULL) {
		return 0.0f;
	}
	/* strip baixa ou estreita demais: nada para ver */
	if (height / pixely < 16.0f || (x2 - x1) / pixelx < 48.0f || end <= start) {
		return 0.0f;
	}

	/* todas com a largura da primeira, na proporcao da imagem em pixels da tela */
	ibuf = thumb_at(bmain, seq, seq->startdisp, 1);
	if (ibuf == NULL || ibuf->rect == NULL || ibuf->x < 1 || ibuf->y < 1) {
		return 0.0f;
	}
	tile = (height / pixely) * ((float)ibuf->x / (float)ibuf->y) * pixelx;
	if (tile < 8.0f * pixelx) {
		return 0.0f;
	}
	while (step < (int)tile) {
		step *= 2;
	}
	if (!filmstrip) {
		/* uma so, limitada a metade da strip */
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		tile = MIN2(tile, (x2 - x1) * 0.5f);
		glPixelZoom(tile / (float)ibuf->x, height / (float)ibuf->y);
		glaDrawPixelsTex(x1, y1, ibuf->x, ibuf->y, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR, ibuf->rect);
		glPixelZoom(1.0f, 1.0f);
		return tile + 6.0f * pixelx; /* folga antes do nome */
	}

	UI_view2d_view_to_region(v2d, start, y1, &sx1, &sy1);
	UI_view2d_view_to_region(v2d, end, y2, &sx2, &sy2);
	glGetIntegerv(GL_SCISSOR_BOX, scissor);
	CLAMP_MIN(sx1, 0);
	CLAMP_MAX(sx2, scissor[2]);
	CLAMP_MIN(sy1, 0);
	CLAMP_MAX(sy2, scissor[3]);
	if (sx2 <= sx1 || sy2 <= sy1) {
		return 0.0f;
	}
	glScissor(scissor[0] + sx1, scissor[1] + sy1, sx2 - sx1, sy2 - sy1);

	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	/* so os pedacos visiveis */
	for (x = x1 + floorf((start - x1) / tile) * tile; x < end; x += tile) {
		ibuf = thumb_at(bmain, seq, (x <= x1) ? seq->startdisp : (int)x, step);
		if (ibuf == NULL || ibuf->rect == NULL || ibuf->x < 1 || ibuf->y < 1) {
			continue;
		}
		glPixelZoom((tile - pixelx) / (float)ibuf->x, height / (float)ibuf->y);
		glaDrawPixelsTex(x, y1, ibuf->x, ibuf->y, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR, ibuf->rect);
	}
	glPixelZoom(1.0f, 1.0f);
	glScissor(scissor[0], scissor[1], scissor[2], scissor[3]);

	return tile;
}
