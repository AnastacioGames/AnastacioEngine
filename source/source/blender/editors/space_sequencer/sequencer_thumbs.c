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
 * Miniaturas das strips de imagem e video na timeline. Vem do mesmo cache em disco do navegador
 * de arquivos; so um arquivo novo e lido por redesenho, para a timeline nao travar.
 */

#include "BLI_blenlib.h"
#include "BLI_ghash.h"
#include "BLI_utildefines.h"

#include "DNA_screen_types.h"
#include "DNA_sequence_types.h"
#include "DNA_space_types.h"

#include "MEM_guardedalloc.h"

#include "BKE_main.h"

#include "IMB_imbuf.h"
#include "IMB_imbuf_types.h"
#include "IMB_thumbs.h"

#include "BIF_gl.h"
#include "BIF_glutil.h"

#include "ED_sequencer.h"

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

static ImBuf *thumb_get(const char *path, ThumbSource source)
{
	ThumbEntry *entry;
	ImBuf *ibuf;

	if (thumbs == NULL) {
		thumbs = BLI_ghash_str_new(__func__);
	}
	entry = BLI_ghash_lookup(thumbs, path);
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

	ibuf = IMB_thumb_manage(path, THB_NORMAL, source);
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
	BLI_ghash_insert(thumbs, BLI_strdup(path), entry);
	return ibuf;
}

/* Desenha a miniatura no comeco da strip, entre x1 e x2 (coordenadas da timeline).
 * Devolve a largura usada. */
float sequencer_thumb_draw(const Main *bmain, const Sequence *seq,
                           float x1, float x2, float y1, float y2, float pixelx, float pixely)
{
	char path[FILE_MAX];
	const float height = y2 - y1;
	float width;
	ImBuf *ibuf;

	if (!ELEM(seq->type, SEQ_TYPE_IMAGE, SEQ_TYPE_MOVIE) || seq->strip == NULL || seq->strip->stripdata == NULL) {
		return 0.0f;
	}
	/* strip baixa ou estreita demais: nada para ver */
	if (height / pixely < 16.0f || (x2 - x1) / pixelx < 48.0f) {
		return 0.0f;
	}

	BLI_join_dirfile(path, sizeof(path), seq->strip->dir, seq->strip->stripdata->name);
	BLI_path_abs(path, BKE_main_blendfile_path(bmain));

	ibuf = thumb_get(path, (seq->type == SEQ_TYPE_MOVIE) ? THB_SOURCE_MOVIE : THB_SOURCE_IMAGE);
	if (ibuf == NULL || ibuf->rect == NULL || ibuf->x < 1 || ibuf->y < 1) {
		return 0.0f;
	}

	/* largura com a proporcao da imagem em pixels da tela, limitada a metade da strip */
	width = (height / pixely) * ((float)ibuf->x / (float)ibuf->y) * pixelx;
	width = MIN2(width, (x2 - x1) * 0.5f);

	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glPixelZoom(width / (float)ibuf->x, height / (float)ibuf->y);
	glaDrawPixelsTex(x1, y1, ibuf->x, ibuf->y, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR, ibuf->rect);
	glPixelZoom(1.0f, 1.0f);

	return width + 6.0f * pixelx; /* folga antes do nome */
}
