/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The 9-Slice solver. See ninepatch.h. */
#include "ninepatch.h"
#include <math.h>

bool rect_empty(NineRect r)
{
    return !(r.x1 > r.x0 && r.y1 > r.y0);
}

static bool good(double v)
{
    return isfinite(v);
}

/* One axis: the destination span [d0, d1] and the source span of length s with insets a and b. Writes the four edges of
 * the three bands in the destination and in the source. The insets shrink together when the span cannot hold them. */
static void axis(double d0, double d1, double s, double a, double b, double scale, double dedge[4], double sedge[4])
{
    /* The game runs with the divide by zero and invalid traps on, and the compiler may do both axes' divisions side by
     * side before it knows a shrink is needed. So each divisor is the larger of the sum and the span it must fit:
     * never zero, and a factor of one when nothing shrinks. */
    const double need = a + b;
    const double k_src = s / (need > s ? need : s);
    a *= k_src;
    b *= k_src;
    double da = a * scale;
    double db = b * scale;
    const double span = d1 - d0;
    const double need_dst = da + db;
    const double k_dst = span / (need_dst > span ? need_dst : span);
    da *= k_dst;
    db *= k_dst;
    dedge[0] = d0;
    dedge[1] = d0 + da;
    dedge[2] = d1 - db;
    dedge[3] = d1;
    sedge[0] = 0.0;
    sedge[1] = a / s;
    sedge[2] = (s - b) / s;
    sedge[3] = 1.0;
}

int ninepatch_solve(NineRect dst, double src_w, double src_h, NineInsets in, double scale,
                         NineSlice out[NINE_CELLS])
{
    for (int i = 0; i < NINE_CELLS; i++)
        out[i] = (NineSlice){{0, 0, 0, 0}, {0, 0, 0, 0}};
    if (!good(dst.x0) || !good(dst.y0) || !good(dst.x1) || !good(dst.y1) || !good(src_w) || !good(src_h) ||
        !good(scale) || !good(in.left) || !good(in.right) || !good(in.top) || !good(in.bottom))
        return 0;
    if (rect_empty(dst) || !(src_w > 0.0) || !(src_h > 0.0) || !(scale > 0.0) || in.left < 0.0 ||
        in.right < 0.0 || in.top < 0.0 || in.bottom < 0.0)
        return 0;
    double dx[4], sx[4], dy[4], sy[4];
    axis(dst.x0, dst.x1, src_w, in.left, in.right, scale, dx, sx);
    axis(dst.y0, dst.y1, src_h, in.top, in.bottom, scale, dy, sy);
    int count = 0;
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            NineSlice *cell = &out[row * 3 + col];
            const NineRect d = {dx[col], dy[row], dx[col + 1], dy[row + 1]};
            if (rect_empty(d))
                continue;
            cell->dst = d;
            cell->src = (NineRect){sx[col], sy[row], sx[col + 1], sy[row + 1]};
            count++;
        }
    }
    return count;
}
