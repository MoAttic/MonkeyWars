/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_HUD_H
#define N64C_HUD_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* The view edge a HUD element is placed from, or the side of a view border rectangle. */
enum { N64C_HUD_LEFT = 1, N64C_HUD_RIGHT = 2, N64C_HUD_TOP = 3, N64C_HUD_BOTTOM = 4 };
/* A HUD element declares its anchor: its draws are written between begin and end, root is the task's command list and
 * cursor the write position at each call, and the element is placed from the view's left or right edge (its x is
 * measured from view->x or from view->x + view->width). On a widescreen target with the corner layout the element
 * moves into the pillar beside that edge. An element that declares no anchor stays in the 4:3 frame. A split screen
 * (viewport_count above one) keeps every panel's HUD in its panel: with the corner layout the element moves to that
 * edge of its own panel. One span at a time: a nested begin or an end with none open stops the game with a named
 * stop. */
void n64c_f3d_hud_begin(int anchor, const void *root, const void *cursor, int viewport_count);
void n64c_f3d_hud_end(const void *cursor);
/* One player's view of a split screen (viewport_count above one): the draws the game writes for that view (its world,
 * overlays, HUD and border) between begin and end. left and right are the view's x span in the colour image's pixels.
 * On a widescreen target each panel spreads over its share of the target's width, hor+ inside the panel, and its HUD
 * keeps the panel's centred 4:3 inset (centre layout) or moves to the panel's edges (corner layout). One view has no
 * panel: both calls do nothing. A panel opened inside another, or closed with none open, is a named stop. */
void n64c_f3d_panel_begin(const void *root, const void *cursor, int viewport_count, float left, float right);
void n64c_f3d_panel_begin_player(const void *root, const void *cursor, int viewport_count, int player, float left, float right);
void n64c_f3d_panel_end(const void *root, const void *cursor, int viewport_count);
/* A view's border rectangle at its left or right side, written between begin and end. On a widescreen target it is
 * the edge mask: drawn over a native side edge it moves out to the target edge. Same one span at a time. */
void n64c_f3d_border_begin(int side, const void *root, const void *cursor);
void n64c_f3d_border_end(const void *cursor);
int n64c_hud_corners(void);
int n64c_hud_corners_for(int player);
/* The presented frame rate the match HUD draws as one of its own items, or -1 while Options show_fps is off or the
 * rate is not yet measured. The window owner feeds it once per presented frame. */
int n64c_hud_frame_rate(void);
void n64c_hud_frame_rate_sample(int rate);
/* The rate the counter draws while a TAS movie plays: the movie replays to the same display list as when it was
 * recorded, so the digit count must not follow the host's wall clock. */
enum { N64C_HUD_MOVIE_FRAME_RATE = 60 };
/* The rate the match HUD draws: the measured one, or the fixed one while a movie plays. */
static inline int n64c_hud_frame_rate_for(int measured, int movie_playing)
{
    return movie_playing ? N64C_HUD_MOVIE_FRAME_RATE : measured;
}
/* A complete world draw identifies its camera and the projection used by that list. The list tags the held weapon's
 * commands itself (n64c_dl_tags.h). */
void n64c_f3d_world_range(const void *root, const void *begin, const void *end,
                         const void *camera, const void *projection);
/* The game placed this camera somewhere new (a player placed at a spawn, a camera mode set). The camera's next world range
 * is a camera cut: the frame-rate unlock does not glide the picture from the one before. */
void n64c_f3d_camera_cut(const void *camera);
/* Enhanced Menus: the menu code brackets the display list it writes with begin 1 and begin 0, giving the root list and
 * the write cursor each time. The renderer grades the draws inside the bracket when the option is On. */
void n64c_f3d_menu_section(const void *root, const void *cursor, int begin);
/* The zoom the enhanced pause panel is drawn at (the factor a menu section of the pause root and its confirmation pages
 * carries), 1 for every other page and for the 1:1 edition. The game writes it into its list with the section's begin
 * (PORT/NATIVE_SPAN.H) so the native list walker needs no menu table. */
float n64c_native_menu_zoom(void);
/* Whether the panel a pause page's window view opens is no split screen panel: the interpreter skips it
 * (n64c_f3d_panel_begin_player), so the game does not write its span either. */
int n64c_native_span_panel_skipped(void);
/* Identify a page and each emitted widget primitive within the menu bracket.
 * A null widget identifies the selected choice shared by the rows on that page. */
void n64c_f3d_menu_page(const void *page, const void *cursor);
/* pak_part is the widget's part of the Controller Pak page (N64cPakPart, n64c_pak_part.h), 0 for any other draw. */
void n64c_f3d_menu_item(const void *first, const void *last, const void *widget, unsigned part, unsigned pak_part);
/* The selected choice's top left corner in menu pixels (the 284x222 surface), published once when the menu code draws
 * the choice that has the selection. The first call in a bracket counts, later ones are ignored. Trace evidence only
 * (n64c_f3d_shown_cursor): nothing reads it to decide how a frame is drawn. */
void n64c_f3d_menu_cursor(int x, int y);
/* The front end's rock art and its inset, as menu archive texture ids. Both are CI8 image widgets: the rock is 284x183
 * and sits at row 18, the inset is 67x73 and sits at row 128. They carry these ids on every page that draws them (20
 * pages) in the US, US Rev A, EU and DE archives, read from the four ROMs. */
enum {
    N64C_MENU_ART_ROCK_IMAGE = 1,
    N64C_MENU_ART_INSET_IMAGE = 7
};
/* Tag the draw of the rock or its inset: the commands written from first up to last, the widget's image id, the
 * rows (top, and bottom as the first row below it) and columns (left, and right as the first column past it) the
 * widget covers in menu pixels, and the widget opacity alpha in [0..255]. The renderer takes the rock layer and its
 * console opening from these tags. Any other image id is ignored. */
void n64c_f3d_menu_art(const void *first, const void *last, int image, int top, int bottom, int left, int right,
                       int alpha);
/* Full-screen 2D sprite transitions (whoosh wipes) expand edge to edge in widescreen. */
void n64c_f3d_full_wide_range(const void *root, const void *begin, const void *end);
/* Menu text glyphs flushed from Widget_FlushTextBatches render with nearest-neighbor sampling and integer pixel snapping. */
void n64c_f3d_menu_font_range(const void *root, const void *begin, const void *end);
/* Archive texture ids of the metallic console bezel bars (identical across US, US rev 1, EU, DE and EU-X). */
enum {
    N64C_MENU_FRAME_IMAGE_RIGHT_WIDE = 2,
    N64C_MENU_FRAME_IMAGE_LEFT = 3,
    N64C_MENU_FRAME_IMAGE_RIGHT_NARROW = 6
};
/* Archive texture ids of the yellow C-UP glyph on the divider bar, one for each side of the bar (identical across US,
 * US rev 1, EU, DE and EU-X). The port draws each as the option prompt of the menu's device. */
enum {
    N64C_MENU_IMAGE_CUP_LEFT = 100,
    N64C_MENU_IMAGE_CUP_RIGHT = 101,
    /* Archive texture id of the N64 A glyph on the Controller Pak profile name entry legend (state 12, identical
     * across US, US rev 1, EU, DE and EU-X). Drawn as the seat's confirm steel cap. */
    N64C_MENU_IMAGE_PAK_NAME_A = 183
};
/* Record an outer metallic grey menu border bar edge (right_side 0 = left, 1 = right; native_x in [0..284];
 * alpha in [0..255]) so widescreen Enhanced menus can extrude the outer metallic bezel cleanly into the pillars
 * with the same fade opacity as the bar itself. */
void n64c_f3d_menu_frame_edge(int right_side, int native_x, int alpha);

#ifdef __cplusplus
}
#endif
#endif
