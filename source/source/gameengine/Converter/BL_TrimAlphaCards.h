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

/** \file BL_TrimAlphaCards.h
 *  \ingroup bgeconv
 *
 * Load-time trimming of alpha cards (foliage cards, LOD impostor quads): each 4-sided face whose
 * material takes its alpha only from an image is replaced by a convex polygon around the image's
 * non-transparent texels, so fewer empty pixels are drawn (less overdraw). Old games gain it just
 * by playing; nothing is written back to the file.
 */

#ifndef __BL_TRIMALPHACARDS_H__
#define __BL_TRIMALPHACARDS_H__

struct DerivedMesh;
struct Mesh;
struct Object;

/// New DerivedMesh with the eligible faces trimmed, or nullptr when nothing changed (the caller
/// keeps \a dm). \a cacheOwner scopes the per-image cache to one conversion (a new owner clears it).
struct DerivedMesh *BL_TrimAlphaCards(struct DerivedMesh *dm, struct Mesh *me, struct Object *ob,
                                      const void *cacheOwner);

/// Atlas grid (columns x rows) of the LOD level whose mesh is converted next: the face UV then
/// shows any cell, so the outline is taken over their union. 1 x 1 resets it.
void BL_TrimAlphaCardsSetAtlas(int cols, int rows);

/// Faces trimmed and faces looked at since the cache was last cleared (load statistics).
void BL_TrimAlphaCardsStats(int &trimmed, int &cards, double &ms);

#endif // __BL_TRIMALPHACARDS_H__
