/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Unified menu Container placement and procedural Rev 4 shader textures (MonkeyWarsMenuAspectScaling Rev 4).
 *
 * Pure C, no SDL, no GL, no file reads, no magic pixel tables: every screen layout flows from n64c_container_solve,
 * every shade flows from n64c_shade_*, and every cartridge proportion comes from n64c_design.h. Both 2D menu items
 * and 3D preview bays share the exact same solved console/rail/glass/bay geometry at every resolution and aspect
 * (4:3, 16:9, 21:9, 64:9, 9:32 portrait, 8K, 100K) and every frame rate.
 *
 * On landscape one map takes the cartridge's page to the window. Its sources are where the cartridge drew its own art
 * (the rail art rects and the rows of the healed rock, read off the frame's list), so every item keeps its place against
 * that art: the left rail art lands on layout->left_rail and whatever the cartridge drew over it (bay text, the trophy,
 * weapon icons, the bay previews) lands with it; the right rail or bezel likewise; the glass between them is stretched
 * across layout->glass along x with no break at either rail edge, so the curved glass strips that straddle a rail edge
 * stay flush against it; and the rock rows fill the glass top to bottom, so its scanlines reach both edges. */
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

/* How far the glass reaches under a rail, as a fraction of that rail's width (the narrow right bezel takes twice it). */
#define N64C_MENU_GLASS_TUCK 0.05f
/* The solid black band behind the page header and footer text, and its soft edge, as fractions of the glass height. */
#define N64C_MENU_BAND_SOLID 0.085f
#define N64C_MENU_BAND_FADE 0.045f
#define N64C_MENU_BAND_ALPHA 0.82
/* A glass sized art piece whose edges lie within this fraction of the glass width of the glass edges is stretched out to
 * them, so the page's dark panel and its scanlines reach the rails instead of stopping short and leaving an amber strip. */
#define N64C_MENU_GLASS_SNAP 0.12f
/* The nine rect page (N64C_SCREEN_CONTAINER_NINE_PAGE): the share of the page's width that each side column keeps at the
 * cartridge's proportion, and the share of the page an art piece must reach to stretch rather than keep its size. */
#define N64C_MENU_NINE_SIDE 0.34f
#define N64C_MENU_NINE_ART 0.25f
/* The rows of the page (fractions of its height) that the wood covers: the stone above and below them is the cartridge's
 * overscan margin and is cut off, so the wood reaches the top and bottom of any window. Inside those rows the page keeps a
 * top band and a bottom band (fractions of the wood's height) at the corner scale, and the rows between them take all
 * the extra height. */
#define N64C_MENU_NINE_WOOD_Y0 0.082f
#define N64C_MENU_NINE_WOOD_Y1 0.905f
#define N64C_MENU_NINE_BAND_TOP 0.23f
#define N64C_MENU_NINE_BAND_BOTTOM 0.19f

/* The screen owner id of the Controller Pak page (n64c_screens.h). */
#define N64C_PAK_PAGE_OWNER 19

/* The room the nine rect page keeps above its content, as a share of the window's height (28 px at 1080 lines): a glyph, an
 * icon or a checkbox is placed this far down from the top of the window and the rest of the page is squeezed into the room
 * below, so the first slot of the Controller Pak page clears the screen edge. The wood still reaches the edge. */
#define N64C_MENU_NINE_TOP_PAD (28.0f / 1080.0f)
/* The inner rect of the Controller Pak page's centre well in the page's 320 by 240 reference, a little past the silver frame's
 * inner edge so the frame covers the seam: one dark scanline panel fills it from edge to edge. */
#define N64C_MENU_PAK_WELL_X0 115.0f
#define N64C_MENU_PAK_WELL_Y0 59.0f
#define N64C_MENU_PAK_WELL_X1 207.0f
#define N64C_MENU_PAK_WELL_Y1 177.0f

/* Solved target pixel rects [x0, y0, x1, y1] derived from N64cContainerLayout. */
typedef struct {
    bool active;
    int screen_kind; /* N64C_SCREEN_CONTAINER_* */
    float target_w, target_h;
    N64cContainerLayout container;
    float console[4];
    float glass[4];
    /* The glass as it is filled: the glass tucked N64C_MENU_GLASS_TUCK of a rail under each rail so the amber feeds into
     * the chrome with no strip of the backdrop between them. The rock and its shading fill this, the item maps use glass. */
    float glass_fill[4];
    /* The black bands behind the header and footer text of a split rail page, across the filled glass: the solid part
     * ends at the band's far edge and N64C_MENU_BAND_FADE of the glass height past it softens into the amber. */
    float title_band[4];
    float footer_band[4];
    float left_rail[4];
    float right_rail[4];
    float upper_bay[4];
    float lower_bay[4];
    float right_upper_bay[4];
    float right_lower_bay[4];
    float medallion_bar[4];
    /* Where the cartridge drew its art, as fractions of its page (0 to 1 across and down): the left rail art rect, the
     * right rail or bezel rect [x0, y0, x1, y1], and the top and bottom rows of the healed rock (the glass). */
    float src_left[4];
    float src_right[4];
    float src_glass_rows[2];
    /* How far each rail art is from its settled place in window pixels [x, y], while the cartridge slides it in or out. The
     * rails and their bays are already moved by it: the layout keeps the cartridge's own slide instead of pinning every
     * rail to its final position. Zero when the rails stand. */
    float slide_left[2];
    float slide_right[2];
} N64cMenuLayout;

/* A rail art within this fraction of its page of its settled place counts as standing, so a rail at rest never drifts by
 * the rounding of the cartridge's art. */
#define N64C_MENU_SLIDE_DEADZONE 0.02f

/* Solves a menu layout for a screen container kind and target size, with the cartridge's settled art positions
 * (n64c_design.h) as the sources. Returns false and zeroes out for NONE or bad size. */
bool n64c_menu_layout_solve(N64cMenuLayout *out, int screen_container_kind, float target_w, float target_h);

/* Takes the sources from the art the frame drew, as fractions of the page. Any of them NULL, empty or not finite keeps
 * what the layout holds. */
void n64c_menu_layout_set_sources(N64cMenuLayout *layout, const float left[4], const float right[4],
                                  const float glass_rows[2]);

/* The whole rectangle a texture rectangle covers when nothing cuts it: the RDP starts a clipped one part way into its
 * texture, so the start texel (s, t, in texels) over the step per pixel (texels) says how far the art reaches past the
 * drawn edge. rect is [x0, y0, x1, y1] in pixels and comes back as the uncut art rect. False for a step that is not
 * positive or a texture with no area. */
bool n64c_menu_layout_uncut_rect(float rect[4], float s, float t, float step_s, float step_t, float tex_w, float tex_h);

/* Places a rectangle [x0, y0, x1, y1] (in reference space ref_w by ref_h) inside the solved Container layout.
 *   role   N64C_MENU_ROLE_* (ROCK goes strictly into layout->glass with aspect-preserving cover UVs;
 *          RAIL_LEFT / RAIL_RIGHT go into layout->left_rail / right_rail on landscape and hide on portrait;
 *          GLASS_PANEL strips take the glass map, straddling a rail edge as the cartridge drew them).
 *   On landscape an item over the left or right rail art takes that rail's map, an item that spans the whole glass is
 *   stretched across it, and any other glass item keeps the rail's scale, centred where the glass map puts its centre.
 *   is_backdrop  true when the item came from a backdrop span or full-surface rock draw.
 *   uv     optional 4-float texture area [u0, v0, u1, v1], cropped to match any clipping or aspect cover.
 * Returns false when the item is hidden or clipped away. */
bool n64c_menu_layout_place_2d(const N64cMenuLayout *layout, int role, bool is_backdrop, float ref_w, float ref_h,
                               float rect[4], float uv[4]);

/* The nine rect page's rect in window pixels for a rect in its reference space (the same map the draws take), so a
 * pointer test lands on what was drawn. False when the layout is not the nine rect page or nothing of the rect is left. */
bool n64c_menu_layout_nine_place(const N64cMenuLayout *layout, float ref_w, float ref_h, float rect[4]);

/* The Controller Pak centre well's inner rect in window pixels: false when the layout is not the nine rect page. */
bool n64c_menu_layout_pak_well(const N64cMenuLayout *layout, float rect[4]);

/* Computes the target pixel frame_box [fx, fy, fw, fh] for a 3D menu preview draw (given its cartridge design surface
 * ref_w by ref_h and its cartridge scissor or viewport [x, y, w, h]) so the draw's bay lands inside the solved
 * Container bay rect without distortion or rail overlap. Returns false if the preview has no valid bay. */
bool n64c_menu_layout_preview_frame_box(const N64cMenuLayout *layout, float ref_w, float ref_h, const float clip[4],
                                        float frame_box[4]);

/* Procedural Rev 4 RGBA8 texture generators backed directly by n64c_shade.h. */
void n64c_menu_layout_backdrop_rgba(uint8_t *rgba, int w, int h);
/* One column of the black band behind the header (from_bottom false: solid at the top, soft at the bottom) or the footer
 * (from_bottom true: the mirror), h texels tall. The black is opaque to N64C_MENU_BAND_ALPHA and the soft edge takes the
 * share of the texture that the fade has of band plus fade. */
void n64c_menu_layout_band_rgba(uint8_t *rgba, int h, bool from_bottom);
void n64c_menu_layout_scan_mul_rgba(uint8_t *rgba, int h, double glass_h);
void n64c_menu_layout_amber_add_rgba(uint8_t *rgba, int w, int h, double glass_h);
void n64c_menu_layout_sheen_rgba(uint8_t *rgba, int w, int h, double dt_phase);
void n64c_menu_layout_medallion_rgba(uint8_t *rgba, int size);

#ifdef __cplusplus
}
#endif

#endif
