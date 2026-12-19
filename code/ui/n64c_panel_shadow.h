/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_PANEL_SHADOW_H
#define N64C_PANEL_SHADOW_H

/* The soft drop shadow of the Enhanced Menus floating box (the Main Menu panel and every native options panel), drawn
 * on the backdrop around the box before the box itself.
 *
 * The light comes from the upper left, as it does for the Title and the text shadow, so the shadow is the box moved
 * right by N64C_PANEL_SHADOW_OFFSET and down by N64C_PANEL_SHADOW_DROP, feathered over N64C_PANEL_SHADOW_RADIUS pixels
 * with the smooth (1 - t^2)^2 falloff of the distance t outside it. The offsets equal the radius horizontally and
 * leave one pixel under it vertically, so no shadow shows above the box or left of it: a soft directional shadow falls
 * under the bottom edge, the right edge and the bottom right corner only. It is cut into a grid of cells whose edges
 * are the box's edges and the feather's samples. Each cell is one vertex gradient rectangle with the falloff at its four
 * corners. A cell inside the box is never emitted, so the box keeps its own look. Radius, offset and drop follow the
 * draw scale and every alpha follows the draw alpha, so the shadow fades and zooms with the box through the menu
 * transitions. */
enum {
    N64C_PANEL_SHADOW_RADIUS = 5, /* feather width in menu pixels at scale 1 */
    N64C_PANEL_SHADOW_OFFSET = 5, /* how far right of the box the shadow sits, in menu pixels at scale 1 */
    N64C_PANEL_SHADOW_DROP = 6,   /* how far below the box the shadow sits, in menu pixels at scale 1 */
    N64C_PANEL_SHADOW_PEAK = 0x68, /* shadow alpha against the box at full draw alpha */
    N64C_PANEL_SHADOW_STEPS = 4,  /* samples across the feather */
    N64C_PANEL_SHADOW_X_POINTS = 2 * (N64C_PANEL_SHADOW_STEPS + 1) + 2,
    N64C_PANEL_SHADOW_Y_POINTS = 2 * (N64C_PANEL_SHADOW_STEPS + 1) + 2,
    N64C_PANEL_SHADOW_CELLS = (N64C_PANEL_SHADOW_X_POINTS - 1) * (N64C_PANEL_SHADOW_Y_POINTS - 1)
};

typedef struct {
    float x, y, w, h;
    unsigned int alpha[4]; /* corner alphas 0..255: top left, top right, bottom left, bottom right */
} N64cPanelShadowCell;

/* Sorts count points and drops repeats. Returns the number kept. */
static inline int n64c_panel_shadow_points(float *points, int count)
{
    int i, j, kept;
    for (i = 1; i < count; ++i) {
        const float v = points[i];
        for (j = i; j > 0 && points[j - 1] > v; --j) points[j] = points[j - 1];
        points[j] = v;
    }
    kept = count > 0 ? 1 : 0;
    for (i = 1; i < count; ++i)
        if (points[i] - points[kept - 1] > 0.001f) points[kept++] = points[i];
    return kept;
}

/* Shadow alpha at (x, y) for a shadow rectangle [left, right) x [top, bottom) feathered over rx, ry. */
static inline unsigned int n64c_panel_shadow_alpha_at(float x, float y, float left, float top, float right,
                                                      float bottom, float rx, float ry, int alpha)
{
    const float dx = x < left ? left - x : x > right ? x - right : 0.0f;
    const float dy = y < top ? top - y : y > bottom ? y - bottom : 0.0f;
    const float t2 = (dx / rx) * (dx / rx) + (dy / ry) * (dy / ry);
    float f;
    if (t2 >= 1.0f) return 0;
    f = (1.0f - t2) * (1.0f - t2);
    return (unsigned int)((float)alpha * (float)N64C_PANEL_SHADOW_PEAK * f / 255.0f + 0.5f);
}

/* The rectangle a floating box shows: its draw rectangle [left, right) x [top, bottom) cut to the clip box its group
 * draws its children inside. The open and close fade scales the panel about its centre while the group clips its
 * stripes and gradients to the unscaled box, so a panel drawn taller than its box shows only the box, and one drawn
 * smaller shows its draw rectangle. Returns 0 when nothing shows. */
static inline int n64c_panel_shadow_shown(float *left, float *top, float *right, float *bottom, float clip_left,
                                          float clip_top, float clip_right, float clip_bottom)
{
    if (*left < clip_left) *left = clip_left;
    if (*top < clip_top) *top = clip_top;
    if (*right > clip_right) *right = clip_right;
    if (*bottom > clip_bottom) *bottom = clip_bottom;
    return *right > *left && *bottom > *top;
}

/* The cells of the shadow of the box [left, right) x [top, bottom) drawn at scale (sx, sy) and alpha 0..255. Writes at
 * most capacity cells and returns their count, 0 when nothing shows. */
static inline int n64c_panel_shadow_cells(float left, float top, float right, float bottom, float sx, float sy,
                                          int alpha, N64cPanelShadowCell *cells, int capacity)
{
    float xs[N64C_PANEL_SHADOW_X_POINTS], ys[N64C_PANEL_SHADOW_Y_POINTS];
    const float rx = (float)N64C_PANEL_SHADOW_RADIUS * sx, ry = (float)N64C_PANEL_SHADOW_RADIUS * sy;
    const float drop = (float)N64C_PANEL_SHADOW_DROP * sy, offset = (float)N64C_PANEL_SHADOW_OFFSET * sx;
    const float s_left = left + offset, s_right = right + offset, s_top = top + drop, s_bottom = bottom + drop;
    int nx = 0, ny = 0, i, j, count = 0;

    if (alpha <= 0 || !(rx > 0.0f) || !(ry > 0.0f) || !(right > left) || !(bottom > top)) return 0;
    if (alpha > 255) alpha = 255;
    for (i = 0; i <= N64C_PANEL_SHADOW_STEPS; ++i) {
        const float step = (float)i / (float)N64C_PANEL_SHADOW_STEPS;
        xs[nx++] = s_left - rx * (1.0f - step); /* the first sample is the box edge itself at full offset */
        xs[nx++] = s_right + rx * step;
        ys[ny++] = s_top - ry * (1.0f - step);
        ys[ny++] = s_bottom + ry * step;
    }
    xs[nx++] = left;
    xs[nx++] = right;
    ys[ny++] = top;
    ys[ny++] = bottom;
    nx = n64c_panel_shadow_points(xs, nx);
    ny = n64c_panel_shadow_points(ys, ny);
    for (j = 0; j + 1 < ny; ++j) {
        for (i = 0; i + 1 < nx; ++i) {
            const float x0 = xs[i], x1 = xs[i + 1], y0 = ys[j], y1 = ys[j + 1];
            const float cx = 0.5f * (x0 + x1), cy = 0.5f * (y0 + y1);
            N64cPanelShadowCell cell;
            if (cx > left && cx < right && cy > top && cy < bottom) continue; /* inside the box */
            cell.x = x0;
            cell.y = y0;
            cell.w = x1 - x0;
            cell.h = y1 - y0;
            cell.alpha[0] = n64c_panel_shadow_alpha_at(x0, y0, s_left, s_top, s_right, s_bottom, rx, ry, alpha);
            cell.alpha[1] = n64c_panel_shadow_alpha_at(x1, y0, s_left, s_top, s_right, s_bottom, rx, ry, alpha);
            cell.alpha[2] = n64c_panel_shadow_alpha_at(x0, y1, s_left, s_top, s_right, s_bottom, rx, ry, alpha);
            cell.alpha[3] = n64c_panel_shadow_alpha_at(x1, y1, s_left, s_top, s_right, s_bottom, rx, ry, alpha);
            if ((cell.alpha[0] | cell.alpha[1] | cell.alpha[2] | cell.alpha[3]) == 0) continue;
            if (count == capacity) return count;
            cells[count++] = cell;
        }
    }
    return count;
}

#endif
