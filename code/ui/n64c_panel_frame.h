/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_PANEL_FRAME_H
#define N64C_PANEL_FRAME_H

/* The framing of the Enhanced Menus floating box (the Main Menu panel and every native options panel).
 *
 * The cartridge draws the box as scanline stripes over one flat translucent gradient, which on the stone wallpaper reads
 * as a plain dark rectangle. The original frame is lit from above: a warm amber glow settles down from the top edge, the
 * box deepens toward its bottom and sides, and a thin amber rim catches the top edge while a darker one closes the
 * bottom. The frame is six vertex gradient cells laid over the box after its children, inside the box's own clip, so
 * they take the stripes and the gradient under them and leave the words alone: each is faint enough that the rows
 * keep their contrast. Sizes follow the draw scale and every alpha follows the draw alpha, so the frame fades and zooms
 * with the box through the menu transitions, exactly as its drop shadow (n64c_panel_shadow.h) does. */
#include <stdint.h>

enum {
    N64C_PANEL_FRAME_CELLS = 6,
    N64C_PANEL_FRAME_GLOW_H = 14,  /* the amber glow under the top edge, menu pixels at scale 1 */
    N64C_PANEL_FRAME_SHADE_H = 16, /* the deepening above the bottom edge */
    N64C_PANEL_FRAME_SIDE_W = 6,   /* the deepening inside each side edge */
    N64C_PANEL_FRAME_GLOW_ALPHA = 0x3A,
    N64C_PANEL_FRAME_SHADE_ALPHA = 0x52,
    N64C_PANEL_FRAME_SIDE_ALPHA = 0x44,
    N64C_PANEL_FRAME_RIM_TOP_ALPHA = 0xB0,
    N64C_PANEL_FRAME_RIM_BOTTOM_ALPHA = 0x78
};

#define N64C_PANEL_FRAME_AMBER 0x00D08C24u     /* the lit top rim and the glow */
#define N64C_PANEL_FRAME_AMBER_DARK 0x008A5A16u /* the bottom rim */

typedef struct {
    float x, y, w, h;
    uint32_t argb[4]; /* corner colours 0xAARRGGBB: top left, top right, bottom left, bottom right */
} N64cPanelFrameCell;

static inline uint32_t n64c_panel_frame_argb(uint32_t rgb, unsigned int alpha, int draw_alpha)
{
    unsigned int a = alpha * (unsigned int)(draw_alpha < 0 ? 0 : draw_alpha > 255 ? 255 : draw_alpha) / 255u;
    return (a << 24) | (rgb & 0x00FFFFFFu);
}

static inline void n64c_panel_frame_cell(N64cPanelFrameCell *c, float x, float y, float w, float h, uint32_t tl,
                                         uint32_t tr, uint32_t bl, uint32_t br)
{
    c->x = x;
    c->y = y;
    c->w = w;
    c->h = h;
    c->argb[0] = tl;
    c->argb[1] = tr;
    c->argb[2] = bl;
    c->argb[3] = br;
}

/* The cells of the frame of the box [left, right) x [top, bottom) drawn at scale (sx, sy) and alpha 0..255. Writes at
 * most capacity cells and returns their count, 0 for an empty box. A box shorter than the glow and the shade together
 * shares its height between them. */
static inline int n64c_panel_frame_cells(float left, float top, float right, float bottom, float sx, float sy,
                                         int alpha, N64cPanelFrameCell *cells, int capacity)
{
    const float w = right - left, h = bottom - top;
    float glow_h = N64C_PANEL_FRAME_GLOW_H * sy, shade_h = N64C_PANEL_FRAME_SHADE_H * sy;
    const float side_w = N64C_PANEL_FRAME_SIDE_W * sx;
    const float rim = sy < 1.0f ? 1.0f : sy;
    int n = 0;
    if (!(w > 0.0f) || !(h > 0.0f) || capacity < N64C_PANEL_FRAME_CELLS || alpha <= 0) return 0;
    if (glow_h + shade_h > h) {
        glow_h = h * 0.5f;
        shade_h = h * 0.5f;
    }
    {
        const uint32_t amber = n64c_panel_frame_argb(N64C_PANEL_FRAME_AMBER, N64C_PANEL_FRAME_GLOW_ALPHA, alpha);
        const uint32_t clear = n64c_panel_frame_argb(N64C_PANEL_FRAME_AMBER, 0, alpha);
        n64c_panel_frame_cell(&cells[n++], left, top, w, glow_h, amber, amber, clear, clear);
    }
    {
        const uint32_t dark = n64c_panel_frame_argb(0, N64C_PANEL_FRAME_SHADE_ALPHA, alpha);
        const uint32_t clear = n64c_panel_frame_argb(0, 0, alpha);
        n64c_panel_frame_cell(&cells[n++], left, bottom - shade_h, w, shade_h, clear, clear, dark, dark);
    }
    {
        const float sw = side_w < w * 0.5f ? side_w : w * 0.5f;
        const uint32_t dark = n64c_panel_frame_argb(0, N64C_PANEL_FRAME_SIDE_ALPHA, alpha);
        const uint32_t clear = n64c_panel_frame_argb(0, 0, alpha);
        n64c_panel_frame_cell(&cells[n++], left, top, sw, h, dark, clear, dark, clear);
        n64c_panel_frame_cell(&cells[n++], right - sw, top, sw, h, clear, dark, clear, dark);
    }
    {
        const float r = rim < h * 0.25f ? rim : h * 0.25f;
        const uint32_t lit = n64c_panel_frame_argb(N64C_PANEL_FRAME_AMBER, N64C_PANEL_FRAME_RIM_TOP_ALPHA, alpha);
        const uint32_t shut = n64c_panel_frame_argb(N64C_PANEL_FRAME_AMBER_DARK, N64C_PANEL_FRAME_RIM_BOTTOM_ALPHA, alpha);
        n64c_panel_frame_cell(&cells[n++], left, top, w, r, lit, lit, lit, lit);
        n64c_panel_frame_cell(&cells[n++], left, bottom - r, w, r, shut, shut, shut, shut);
    }
    return n;
}

#endif
