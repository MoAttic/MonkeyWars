/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef HUD_H
#define HUD_H
#include "renderer/r_marks.h"
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* The view edge a HUD element is placed from, or the side of a view border rectangle. */
enum { HUD_LEFT = 1, HUD_RIGHT = 2, HUD_TOP = 3, HUD_BOTTOM = 4 };
int mwui_hud_corners(void);
int hud_corners_for(int player);
/* The presented frame rate the match HUD draws as one of its own items, or -1 while Options show_fps is off or the
 * rate is not yet measured. The window owner feeds it once per presented frame. */
int mwui_hud_frame_rate(void);
void hud_frame_rate_sample(int rate);
/* The rate the counter draws while a TAS movie plays: the movie replays to the same display list as when it was
 * recorded, so the digit count must not follow the host's wall clock. */
enum { HUD_MOVIE_FRAME_RATE = 60 };
/* The size of a damage, toxic or frozen flash corner (sprite 520). The corner is placed by the view scale times the mode's
 * layout factor (kx, ky: 1 in the low resolution mode, 1.5 in the high one) and drawn 1.5 times as tall as wide. The width
 * takes the same layout factor as the height, so the corner keeps its proportions in every mode: the width over the
 * height is 1 over 1.5 in both. The width of the high resolution mode was the view scale alone, 1 against a height of
 * 2.25, which drew the corner a third too narrow. */
static inline float hud_flash_width_scale(float view_scale_x, float layout_x)
{
    return view_scale_x * layout_x;
}
static inline float hud_flash_height_scale(float view_scale_y, float layout_y)
{
    return view_scale_y * layout_y * 1.5f;
}
/* The rate the match HUD draws: the measured one, or the fixed one while a movie plays. */
static inline int hud_frame_rate_for(int measured, int movie_playing)
{
    return movie_playing ? HUD_MOVIE_FRAME_RATE : measured;
}
/* The zoom the enhanced pause panel is drawn at (the factor a menu section of the pause root and its confirmation pages
 * carries), 1 for every other page and for the 1:1 edition. The game writes it into its list with the section's begin
 * (PORT/RENDER_SPAN.H) so the native list walker needs no menu table. */
float UI_MenuZoom(void);
/* Whether the panel a pause page's window view opens is no split screen panel: the interpreter skips it
 * (R_MarkPanelBeginPlayer), so the game does not write its span either. */
int UI_SpanPanelSkipped(void);
/* The front end's rock art and its inset, as menu archive texture ids. Both are CI8 image widgets: the rock is 284x183
 * and sits at row 18, the inset is 67x73 and sits at row 128. They carry these ids on every page that draws them (20
 * pages) in the US, US Rev A, EU and DE archives, read from the four ROMs. */
enum {
    MENU_ART_ROCK_IMAGE = 1,
    MENU_ART_INSET_IMAGE = 7
};
/* Archive texture ids of the metallic console bezel bars (identical across US, US rev 1, EU, DE and EU-X). */
enum {
    MENU_FRAME_IMAGE_RIGHT_WIDE = 2,
    MENU_FRAME_IMAGE_LEFT = 3,
    MENU_FRAME_IMAGE_RIGHT_NARROW = 6,
    MENU_IMAGE_MEDALLION_BAR = 10
};
/* Archive texture ids of the yellow C-UP glyph on the divider bar, one for each side of the bar (identical across US,
 * US rev 1, EU, DE and EU-X). The port draws each as the option prompt of the menu's device. */
enum {
    MENU_IMAGE_CUP_LEFT = 100,
    MENU_IMAGE_CUP_RIGHT = 101,
    /* Archive texture id of the N64 A glyph on the Controller Pak profile name entry legend (state 12, identical
     * across US, US rev 1, EU, DE and EU-X). Drawn as the seat's confirm steel cap. */
    MENU_IMAGE_PAK_NAME_A = 183
};

#ifdef __cplusplus
}
#endif
#endif
