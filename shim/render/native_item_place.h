/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_ITEM_PLACE_H
#define N64C_NATIVE_ITEM_PLACE_H

/* The placement state a native item was written under, and the hook that places it on a target of any shape.
 *
 * The game brackets a HUD element, a view border, a split screen panel, a full wide quad or a menu zoom section with
 * host markers in its list (the payloads below, the same values as native_markers.h, which the markers test
 * checks). The interpreter keeps them as state while it draws. The native list walker keeps the same state while it
 * reads the list and stamps each item with it, so the standalone presenter places an item as the interpreter does,
 * with no interpreter in it. The state is plain integers: it names no resolution and no frame rate. */

#include <math.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The marker payloads of native_markers.h that carry placement. */
enum {
    N64C_MARK_HUD_LEFT_BEGIN = 1,
    N64C_MARK_HUD_END = 2,
    N64C_MARK_FULL_WIDE_BEGIN = 9,
    N64C_MARK_FULL_WIDE_END = 10,
    N64C_MARK_MENU_ZOOM_BEGIN = 11,
    N64C_MARK_MENU_ZOOM_END = 12,
    N64C_MARK_HUD_RIGHT_BEGIN = 13,
    N64C_MARK_BORDER_LEFT_BEGIN = 14,
    N64C_MARK_BORDER_RIGHT_BEGIN = 15,
    N64C_MARK_BORDER_END = 16,
    N64C_MARK_BORDER_TOP_BEGIN = 17,
    N64C_MARK_BORDER_BOTTOM_BEGIN = 18,
    N64C_MARK_PANEL_END = 19,
    N64C_MARK_HUD_PANEL_LEFT_BEGIN = 20,
    N64C_MARK_HUD_PANEL_RIGHT_BEGIN = 21,
    N64C_MARK_HUD_TOP_BEGIN = 27,
    N64C_MARK_HUD_BOTTOM_BEGIN = 28,
    N64C_MARK_BACKDROP_BEGIN = 29, /* data: the menu rows the backdrop covers, top in bits 0 to 11, bottom in 12 to 23 */
    N64C_MARK_BACKDROP_END = 30,
    N64C_MARK_PANEL_BEGIN_BASE = 0x200,
    N64C_MARK_PANEL_SLOTS = 64
};

/* The view edge a HUD element or a border is placed from. */
enum { N64C_PLACE_NONE = 0, N64C_PLACE_LEFT = 1, N64C_PLACE_RIGHT = 2, N64C_PLACE_TOP = 3, N64C_PLACE_BOTTOM = 4 };

typedef struct {
    uint8_t hud_anchor;  /* N64C_PLACE_NONE, LEFT, RIGHT, TOP or BOTTOM */
    uint8_t border;      /* N64C_PLACE_NONE, LEFT, RIGHT, TOP or BOTTOM */
    bool hud_panel;      /* the HUD element was declared inside a split screen panel */
    bool full_wide;      /* a full screen quad, which keeps the whole picture as its reference */
    bool menu_zoom;      /* inside a menu zoom section */
    bool backdrop;       /* inside a backdrop span: every piece is placed through one aspect cover */
    float backdrop_top;  /* the menu rows (of 222) the backdrop's pieces together cover */
    float backdrop_bottom;
    int16_t panel_slot;  /* the open panel's slot in the run's panel table, -1 when none */
    bool panel_known;    /* the open panel's span came with its begin tag */
    float panel_left;    /* the open panel's left and right edge in the colour image's pixels, when panel_known */
    float panel_right;
    float zoom;          /* the open menu zoom section's factor, 0 when it named none */
    uint16_t image_width; /* the colour image the latest G_SETCIMG named, in pixels, 0 before the first. A fill's edges
                           * are laid out on it (320 by 240 or 480 by 360). */
} N64cListPlace;

/* The reference space a fill of this placement is laid out on: the colour image's size, 4:3. 320 by 240 when the list
 * names none, as the interpreter takes it. */
static inline float n64c_place_fill_ref_width(const N64cListPlace *place)
{
    return place && place->image_width >= 64 ? (float)place->image_width : 320.0f;
}
static inline float n64c_place_fill_ref_height(const N64cListPlace *place)
{
    const float width = n64c_place_fill_ref_width(place);
    return width == 284.0f ? 222.0f : width * 0.75f; /* the menu surface is 284 by 222, every other image 4:3 */
}

/* The extent that takes a quad from `first` to exactly `second`. The quad builder reads an edge as first + extent, so a
 * plain second - first can land an ulp off the neighbour's own edge, and on a pixel centre (a target whose width is a
 * multiple of the reference, such as 7680 or 3840 wide) that crack draws as a one pixel line of the colour behind. The
 * extent is nudged until the sum is the edge itself. Plain float arithmetic: no target size enters. */
static inline float n64c_place_span(float first, float second)
{
    float extent = second - first;
    int step;
    for (step = 0; step < 4 && first + extent != second; ++step)
        extent = nextafterf(extent, first + extent < second ? 3.0e38f : -3.0e38f);
    return extent;
}

/* A coordinate in the RDP's U10.2 units, rounded to the nearest unit with halves away from zero and the sign kept. A
 * rectangle a little above or left of the screen (a HUD icon of a split screen panel placed at its panel's edge) keeps
 * its negative edge, so the placement cuts it at the scissor and the whole icon shows. Clamping the edge to zero instead
 * left the far edge where it was and slid the sprite, which cut its top row. */
static inline int n64c_place_u10_2_round(float value)
{
    if (value < 0.0f)
        return -(int)(0.5f - value);
    return (int)(value + 0.5f);
}

/* Places one rectangle on the target. The rectangle is in the reference space (320 by 240) and comes back in target
 * pixels from the top left. For a fill (fill true) the edges widen to the target edges as the interpreter widens a
 * fill. uv, when given, is the texture area u0 v0 u1 v1 the rectangle shows, in the caller's units, and comes back cut
 * to the part that stays inside the scissor. False when nothing of the rectangle is left to draw. A target of 4:3
 * leaves the rectangle where it is. */
typedef bool (*N64cItemPlaceFn)(const N64cListPlace *place, bool fill, float target_width, float target_height,
                                float rect[4], float uv[4]);

/* Registers the placement. The presenter calls it for every texture rectangle, fill and 2D quad draw. With none set
 * an item is the reference space scaled to the target. */
void n64c_native_present_set_place(N64cItemPlaceFn place);

#ifdef __cplusplus
}
#endif

#endif
