/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The 9-Slice solver. See n64c_ninepatch.h. */
#include "n64c_ninepatch.h"
#include <math.h>

bool n64c_rect_empty(N64cRect r)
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
    if (a + b > s) {
        const double k = s / (a + b);
        a *= k;
        b *= k;
    }
    double da = a * scale;
    double db = b * scale;
    const double span = d1 - d0;
    if (da + db > span) {
        const double k = span / (da + db);
        da *= k;
        db *= k;
    }
    dedge[0] = d0;
    dedge[1] = d0 + da;
    dedge[2] = d1 - db;
    dedge[3] = d1;
    sedge[0] = 0.0;
    sedge[1] = a / s;
    sedge[2] = (s - b) / s;
    sedge[3] = 1.0;
}

int n64c_ninepatch_solve(N64cRect dst, double src_w, double src_h, N64cNineInsets in, double scale,
                         N64cNineSlice out[N64C_NINE_CELLS])
{
    for (int i = 0; i < N64C_NINE_CELLS; i++)
        out[i] = (N64cNineSlice){{0, 0, 0, 0}, {0, 0, 0, 0}};
    if (!good(dst.x0) || !good(dst.y0) || !good(dst.x1) || !good(dst.y1) || !good(src_w) || !good(src_h) ||
        !good(scale) || !good(in.left) || !good(in.right) || !good(in.top) || !good(in.bottom))
        return 0;
    if (n64c_rect_empty(dst) || !(src_w > 0.0) || !(src_h > 0.0) || !(scale > 0.0) || in.left < 0.0 ||
        in.right < 0.0 || in.top < 0.0 || in.bottom < 0.0)
        return 0;
    double dx[4], sx[4], dy[4], sy[4];
    axis(dst.x0, dst.x1, src_w, in.left, in.right, scale, dx, sx);
    axis(dst.y0, dst.y1, src_h, in.top, in.bottom, scale, dy, sy);
    int count = 0;
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            N64cNineSlice *cell = &out[row * 3 + col];
            const N64cRect d = {dx[col], dy[row], dx[col + 1], dy[row + 1]};
            if (n64c_rect_empty(d))
                continue;
            cell->dst = d;
            cell->src = (N64cRect){sx[col], sy[row], sx[col + 1], sy[row + 1]};
            count++;
        }
    }
    return count;
}
