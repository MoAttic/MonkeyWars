/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Unified menu Container placement and procedural Rev 4 shader textures (MonkeyWarsMenuAspectScaling Rev 4).
 *
 * Pure C, no SDL, no GL, no file reads, no magic pixel tables: every screen layout flows from n64c_container_solve,
 * every shade flows from n64c_shade_*, and every cartridge proportion comes from n64c_design.h. Both 2D menu items
 * and 3D preview bays share the exact same solved console/rail/glass/bay geometry at every resolution and aspect
 * (4:3, 16:9, 21:9, 64:9, 9:32 portrait, 8K, 100K) and every frame rate. */
#ifndef N64C_MENU_LAYOUT_H
#define N64C_MENU_LAYOUT_H

#include "n64c_container.h"
#include "n64c_screens.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Explicit semantic role carried by a native textured rectangle packet (N64cDlTexRect.flags bits 1..3). */
enum {
    N64C_MENU_ROLE_NONE = 0,
    N64C_MENU_ROLE_ROCK = 1,
    N64C_MENU_ROLE_RAIL_LEFT = 2,
    N64C_MENU_ROLE_RAIL_RIGHT = 3,
    N64C_MENU_ROLE_GLASS_PANEL = 4
};

/* Solved target pixel rects [x0, y0, x1, y1] derived from N64cContainerLayout. */
typedef struct {
    bool active;
    int screen_kind; /* N64C_SCREEN_CONTAINER_* */
    float target_w, target_h;
    N64cContainerLayout container;
    float console[4];
    float glass[4];
    float left_rail[4];
    float right_rail[4];
    float upper_bay[4];
    float lower_bay[4];
    float right_upper_bay[4];
    float right_lower_bay[4];
    float medallion_bar[4];
    bool has_floating_src;
    float floating_src[4];
} N64cMenuLayout;

/* Solves a menu layout for a screen container kind and target size. Returns false and zeroes out for NONE or bad size. */
bool n64c_menu_layout_solve(N64cMenuLayout *out, int screen_container_kind, float target_w, float target_h);

/* Refines a FLOATING_PANEL layout around the tight reference-space bounding box content_ref[4] of its foreground items.
 * On landscape, shrinks layout->glass snugly around the padded content so only one 9-Slice amber panel surrounds the menu
 * text; on portrait (9:32), maps the padded content across the full safe width so text scales cleanly without wasted 4:3
 * side margins. No-op for non-floating layouts or empty boxes. */
void n64c_menu_layout_fit_floating_content(N64cMenuLayout *layout, const float content_ref[4], float ref_w, float ref_h);

/* Places a rectangle [x0, y0, x1, y1] (in reference space ref_w by ref_h) inside the solved Container layout.
 *   role   N64C_MENU_ROLE_* (ROCK goes strictly into layout->glass with aspect-preserving cover UVs;
 *          RAIL_LEFT / RAIL_RIGHT go into layout->left_rail / right_rail on landscape and hide on portrait).
 *   is_backdrop  true when the item came from a backdrop span or full-surface rock draw.
 *   uv     optional 4-float texture area [u0, v0, u1, v1], cropped to match any clipping or aspect cover.
 * Returns false when the item is hidden or clipped away. */
bool n64c_menu_layout_place_2d(const N64cMenuLayout *layout, int role, bool is_backdrop, float ref_w, float ref_h,
                               float rect[4], float uv[4]);

/* Computes the target pixel frame_box [fx, fy, fw, fh] for a 3D menu preview draw (given its cartridge design surface
 * ref_w by ref_h and its cartridge scissor or viewport [x, y, w, h]) so the draw's bay lands inside the solved
 * Container bay rect without distortion or rail overlap. Returns false if the preview has no valid bay. */
bool n64c_menu_layout_preview_frame_box(const N64cMenuLayout *layout, float ref_w, float ref_h, const float clip[4],
                                        float frame_box[4]);

/* Procedural Rev 4 RGBA8 texture generators backed directly by n64c_shade.h. */
void n64c_menu_layout_backdrop_rgba(uint8_t *rgba, int w, int h);
void n64c_menu_layout_scan_mul_rgba(uint8_t *rgba, int h, double glass_h);
void n64c_menu_layout_amber_add_rgba(uint8_t *rgba, int w, int h, double glass_h);
void n64c_menu_layout_sheen_rgba(uint8_t *rgba, int w, int h, double dt_phase);
void n64c_menu_layout_medallion_rgba(uint8_t *rgba, int size);

#ifdef __cplusplus
}
#endif

#endif
