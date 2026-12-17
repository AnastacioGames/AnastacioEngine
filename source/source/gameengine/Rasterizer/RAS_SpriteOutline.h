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

/** \file RAS_SpriteOutline.h
 *  \ingroup bgerast
 *
 * Tight convex outline of a sprite's alpha, so the quad drawn for it covers fewer empty
 * pixels (less overdraw). Same algorithm as the LOD impostor bake (anastacio_impostor_trim.py).
 */

#ifndef __RAS_SPRITEOUTLINE_H__
#define __RAS_SPRITEOUTLINE_H__

#include <vector>

/// Convex polygon, counter-clockwise, in 0..1 image coordinates (bottom row first), containing
/// every texel whose alpha is above \a threshold (0..255) plus \a margin texels. Usually
/// \a maxVerts corners, up to 4 more where it is clipped to the image border. Empty when it
/// would save less than \a minGain of the image area or the image is empty.
std::vector<float> RAS_SpriteOutline(const unsigned char *alpha, int width, int height, int maxVerts,
                                     int margin, int threshold, float minGain);

/// Per-texel max alpha over the cols x rows frames of a flipbook atlas (width x height,
/// bottom row first). Writes the cell size to \a cellW / \a cellH.
std::vector<unsigned char> RAS_SpriteAlphaUnion(const unsigned char *alpha, int width, int height,
                                                int cols, int rows, int &cellW, int &cellH);

#endif // __RAS_SPRITEOUTLINE_H__
