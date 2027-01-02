/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The way of a triangle from the matrix to the screen: the cut at the near and the far
 * plane, the division by w and how its values change from pixel to pixel. The picture
 * (soft_view.c) and the shadows (soft_shadow.c) both go it.
 */
#ifndef SOFT_SETUP_H
#define SOFT_SETUP_H

#include <stddef.h>

#include "soft/soft_raster.h"

/** The most corners that the cuts at the near and the far plane leave, and the triangles of them.
 */
enum { CUT_CORNERS = 5, CUT_TRIANGLES = CUT_CORNERS - 2 };

/** A vertex after the matrix. */
typedef struct Point {
    float clip[4];
    float uv[2];
    float color[CHANNELS];
    float lit[LIT_VALUES]; /* of a lit pass alone */
} Point;

/**
 * Moves a place through a matrix.
 * @param m The matrix, one column after the other.
 * @param p The place.
 * @param out Receives the place in clip space.
 */
static inline void Soft_ToClip(const float m[16], const float p[3], float out[4]) {
    for (size_t row = 0; row < 4u; row++)
        out[row] = m[row] * p[0] + m[4u + row] * p[1] + m[8u + row] * p[2] + m[12u + row];
}

/**
 * Cuts a triangle to what the eye can see.
 * @param corner The three corners, with room for CUT_CORNERS. Receives those that are left.
 * @return Their count, 0 for a triangle that lies outside.
 */
size_t Soft_CutTriangle(Point corner[CUT_CORNERS]);

/**
 * Puts a point on the screen.
 * @param paint Where the pass stands.
 * @param point The point.
 * @param out Receives the corner.
 * @return False for a point at the eye.
 */
bool Soft_ToScreen(const Paint *paint, const Point *point, Corner *out);

/**
 * Sets a triangle up for its rows.
 * @param paint The state of the batch, for the side that it hides and the rows that may change.
 * @param corner The corners.
 * @param out Receives the triangle.
 * @param face Receives how the values of its light change, or nullptr for a draw that is not lit.
 * @return False for a triangle that does not show.
 */
bool Soft_SetTriangle(const Paint *paint, const Corner *const corner[CORNERS], Triangle *out,
                      LitTriangle *face);

#endif
