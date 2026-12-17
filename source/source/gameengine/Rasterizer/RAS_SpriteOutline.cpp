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

/** \file RAS_SpriteOutline.cpp
 *  \ingroup bgerast
 */

#include "RAS_SpriteOutline.h"

#include <algorithm>
#include <cmath>

namespace {

struct Pt {
	double x, y;
	bool operator<(const Pt &o) const { return x < o.x || (x == o.x && y < o.y); }
	bool operator==(const Pt &o) const { return x == o.x && y == o.y; }
};

double Cross(const Pt &o, const Pt &a, const Pt &b)
{
	return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
}

/// Monotone chain, counter-clockwise, no repeated end point.
std::vector<Pt> ConvexHull(std::vector<Pt> pts)
{
	std::sort(pts.begin(), pts.end());
	pts.erase(std::unique(pts.begin(), pts.end()), pts.end());
	if (pts.size() < 3) {
		return pts;
	}
	std::vector<Pt> hull(2 * pts.size());
	size_t k = 0;
	for (size_t i = 0; i < pts.size(); ++i) {
		while (k >= 2 && Cross(hull[k - 2], hull[k - 1], pts[i]) <= 0.0) {
			--k;
		}
		hull[k++] = pts[i];
	}
	for (size_t i = pts.size() - 1, t = k + 1; i > 0; --i) {
		while (k >= t && Cross(hull[k - 2], hull[k - 1], pts[i - 1]) <= 0.0) {
			--k;
		}
		hull[k++] = pts[i - 1];
	}
	hull.resize(k - 1);
	return hull;
}

double Area(const std::vector<Pt> &p)
{
	double a = 0.0;
	for (size_t i = 0; i < p.size(); ++i) {
		const Pt &q = p[(i + 1) % p.size()];
		a += p[i].x * q.y - q.x * p[i].y;
	}
	return 0.5 * a;
}

/// Fewer corners, still containing the hull: an edge is dropped by extending its two
/// neighbour edges until they meet; each step drops the edge that adds the least area.
void ReduceHull(std::vector<Pt> &poly, size_t maxVerts)
{
	while (poly.size() > maxVerts) {
		const size_t n = poly.size();
		double bestArea = 0.0;
		size_t bestI = n;
		Pt bestQ = {0.0, 0.0};
		for (size_t i = 0; i < n; ++i) {
			const Pt &a = poly[(i + n - 1) % n], &b = poly[i], &c = poly[(i + 1) % n], &d = poly[(i + 2) % n];
			const double d1x = b.x - a.x, d1y = b.y - a.y;
			const double d2x = c.x - d.x, d2y = c.y - d.y;
			const double den = d1x * d2y - d1y * d2x;
			if (std::fabs(den) < 1e-12) {
				continue;
			}
			const double t = ((d.x - a.x) * d2y - (d.y - a.y) * d2x) / den;
			const double s = ((d.x - a.x) * d1y - (d.y - a.y) * d1x) / den;
			if (t < 1.0 || s < 1.0) {  // the extended edges must meet outside, past b and c
				continue;
			}
			const Pt q = {a.x + t * d1x, a.y + t * d1y};
			const double added = 0.5 * std::fabs(Cross(b, q, c));
			if (bestI == n || added < bestArea) {
				bestArea = added;
				bestI = i;
				bestQ = q;
			}
		}
		if (bestI == n) {
			break;
		}
		poly[bestI] = bestQ;
		poly.erase(poly.begin() + (bestI + 1) % n);
	}
}

/// Sutherland-Hodgman against 0..w x 0..h (the texels are inside, so they stay covered).
std::vector<Pt> ClipToRect(std::vector<Pt> poly, double w, double h)
{
	for (int side = 0; side < 4 && !poly.empty(); ++side) {
		const int axis = side / 2;
		const double limit = (side == 1) ? w : (side == 3) ? h : 0.0;
		const bool keepBelow = (side == 1 || side == 3);
		std::vector<Pt> out;
		for (size_t k = 0; k < poly.size(); ++k) {
			const Pt &p = poly[k], &q = poly[(k + 1) % poly.size()];
			const double pv = axis ? p.y : p.x, qv = axis ? q.y : q.x;
			const bool pin = keepBelow ? pv <= limit : pv >= limit;
			const bool qin = keepBelow ? qv <= limit : qv >= limit;
			if (pin) {
				out.push_back(p);
			}
			if (pin != qin) {
				const double f = (limit - pv) / (qv - pv);
				out.push_back({p.x + f * (q.x - p.x), p.y + f * (q.y - p.y)});
			}
		}
		poly.swap(out);
	}
	std::vector<Pt> clean;
	for (const Pt &p : poly) {
		if (clean.empty() || std::fabs(p.x - clean.back().x) + std::fabs(p.y - clean.back().y) > 1e-6) {
			clean.push_back(p);
		}
	}
	if (clean.size() > 1 && std::fabs(clean[0].x - clean.back().x) + std::fabs(clean[0].y - clean.back().y) <= 1e-6) {
		clean.pop_back();
	}
	return clean;
}

}  // namespace

std::vector<float> RAS_SpriteOutline(const unsigned char *alpha, int width, int height, int maxVerts,
                                     int margin, int threshold, float minGain)
{
	std::vector<Pt> points;
	for (int y = 0; y < height; ++y) {
		const unsigned char *row = alpha + (size_t)y * width;
		int first = -1, last = -1;
		for (int x = 0; x < width; ++x) {
			if (row[x] > threshold) {
				if (first < 0) {
					first = x;
				}
				last = x;
			}
		}
		if (first < 0) {
			continue;
		}
		for (const int x : {first, last}) {
			// texel corners pushed out by the margin
			points.push_back({(double)(x - margin), (double)(y - margin)});
			points.push_back({(double)(x + 1 + margin), (double)(y - margin)});
			points.push_back({(double)(x - margin), (double)(y + 1 + margin)});
			points.push_back({(double)(x + 1 + margin), (double)(y + 1 + margin)});
		}
	}
	std::vector<float> result;
	if (points.empty()) {
		return result;
	}
	std::vector<Pt> hull = ConvexHull(points);
	ReduceHull(hull, (size_t)std::max(3, maxVerts));
	hull = ClipToRect(hull, width, height);
	if (hull.size() < 3 || Area(hull) > (1.0 - minGain) * width * height) {
		return result;
	}
	for (const Pt &p : hull) {
		result.push_back((float)(p.x / width));
		result.push_back((float)(p.y / height));
	}
	return result;
}

std::vector<unsigned char> RAS_SpriteAlphaUnion(const unsigned char *alpha, int width, int height,
                                                int cols, int rows, int &cellW, int &cellH)
{
	cols = std::max(cols, 1);
	rows = std::max(rows, 1);
	// Cells smaller than a texel: not worth trimming (and the loop below would grow with cols * rows).
	if (cols > width || rows > height) {
		cellW = cellH = 1;
		return std::vector<unsigned char>(1, 255);
	}
	// The shader cells are exactly 1/cols x 1/rows of the atlas, even when that is not a whole
	// number of texels: every output texel takes all the atlas texels it touches in each frame.
	cellW = (width + cols - 1) / cols;
	cellH = (height + rows - 1) / rows;
	std::vector<unsigned char> u((size_t)cellW * cellH, 0);
	const long long totalW = (long long)cols * cellW;
	const long long totalH = (long long)rows * cellH;
	for (long long gy = 0; gy < totalH; ++gy) {
		const int y0 = (int)(gy * height / totalH);
		const int y1 = (int)(((gy + 1) * height + totalH - 1) / totalH);
		for (long long gx = 0; gx < totalW; ++gx) {
			const int x0 = (int)(gx * width / totalW);
			const int x1 = (int)(((gx + 1) * width + totalW - 1) / totalW);
			unsigned char &d = u[(size_t)(gy % cellH) * cellW + (size_t)(gx % cellW)];
			for (int y = y0; y < y1; ++y) {
				for (int x = x0; x < x1; ++x) {
					d = std::max(d, alpha[(size_t)y * width + x]);
				}
			}
		}
	}
	return u;
}
