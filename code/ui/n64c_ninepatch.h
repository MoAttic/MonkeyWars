/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The 9-Slice (NinePatchRect) solver. Pure C, no SDL, no GL, no file reads.
 *
 * A source image is cut by four insets (source pixels) into nine cells. The four corners keep their source size times one
 * uniform scale, the four edges stretch along one axis and the centre stretches along both. A 3-Slice is a 9-Slice with
 * two insets of zero: the cells of the empty row or column come out empty. When the destination is smaller than the
 * scaled corners on an axis, the two insets of that axis shrink together so they still meet, and the centre closes.
 *
 * Source rects come back normalized 0.0 to 1.0 of the source image, so the caller never needs the image size twice. */
#ifndef N64C_NINEPATCH_H
#define N64C_NINEPATCH_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double x0, y0, x1, y1; /* right and bottom exclusive. Empty when x1 <= x0 or y1 <= y0 */
} N64cRect;

typedef struct {
    double left, right, top, bottom; /* source pixels */
} N64cNineInsets;

typedef struct {
    N64cRect dst; /* in the units of the destination rect */
    N64cRect src; /* normalized 0.0 to 1.0 of the source image */
} N64cNineSlice;

/* Cells in row major order: top left, top, top right, left, centre, right, bottom left, bottom, bottom right. */
enum { N64C_NINE_CELLS = 9 };

bool n64c_rect_empty(N64cRect r);

/* Solves the cells. scale is destination units per source pixel for the fixed parts. Returns how many cells are not
 * empty. A source with no area, a destination with no area, a scale that is not above zero, a non finite number or a
 * negative inset answers 0 and nine empty cells. Insets that overrun the source are held inside it. */
int n64c_ninepatch_solve(N64cRect dst, double src_w, double src_h, N64cNineInsets insets, double scale,
                         N64cNineSlice out[N64C_NINE_CELLS]);

#ifdef __cplusplus
}
#endif

#endif
