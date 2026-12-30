/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The outline of a menu preview: which part of the picture its whole body covers, as its own eye sees it.
 *
 * The light behind a preview shows where the body ends against the open background. The normal of a surface alone does not tell
 * that: the side of a strap that lies on a chest turns away from the eye just as a shoulder does. So the triangles of every
 * part of the body are drawn on the processor into one small coverage mask, and the shader asks the mask whether the background
 * is open beside a surface. The mask fits the body, so it is as fine for a small bay in a wide picture as for a large one. It
 * goes to the device behind the light rows of the frame. It is no shadow: no light and no setting has a part in it, so the
 * outline is the same at every setting.
 */
#ifndef R_OUTLINE_H
#define R_OUTLINE_H

#include "renderer/r_public.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Cells on a side of the mask. */
enum { R_OUTLINE_CELLS = 64 };
static_assert(R_OUTLINE_ROWS == 1 + R_OUTLINE_CELLS * R_OUTLINE_CELLS * sizeof(float) / sizeof(MoTechLightRow),
              "one row places the mask and the others hold its cells");

/** The triangles of one part of a body. */
typedef struct R_OutlinePart {
    const struct R_OutlinePart *next;
    const R_Vertex *vertices;
    const uint32_t *indices; /* three a triangle, each inside the vertices */
    uint32_t index_count;
} R_OutlinePart;

/**
 * Writes the outline of a body as the shader reads it. The first row holds what gives a place its column, its row and its depth
 * in the mask, before the divide by depth, and how far apart the places beside a surface lie where the background has to be
 * open, in cells. The others hold the soft coverage of each cell from 0 to 1. A triangle that reaches behind the eye covers nothing.
 * @param view Matrix from the space of the vertices to clip space, column major.
 * @param parts The parts of the body, nullptr for a body that covers nothing.
 * @param rows Receives R_OUTLINE_ROWS rows.
 */
void R_OutlineDraw(const float view[16], const R_OutlinePart *parts, MoTechLightRow *rows);

#ifdef __cplusplus
}
#endif

#endif
