/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef HUD_H
#define HUD_H
#include <stdint.h>

#include "qcommon/com_seat.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The view edge a HUD element is placed from, or the middle of the view. */
enum { HUD_CENTRE = 0, HUD_LEFT = 1, HUD_RIGHT = 2, HUD_TOP = 3, HUD_BOTTOM = 4 };
/* The rate the counter draws while a TAS movie plays: the movie replays to the same frames as when it was recorded, so
 * the digit count must not follow the host's wall clock. */
enum { HUD_MOVIE_FRAME_RATE = 60 };
/* Flash art is authored on a 320 by 240 canvas with vertically compressed texels. */
typedef struct {
    float x, y, sx, sy;
    float left, top, right, bottom;
    int ends_at_x; /* x is where the art ends and not where it starts */
} HudCorner;

/* The seats the per seat HUD corner cvars name, r_hudCorners1 for the first. */
enum { HUD_CORNER_SEATS = COM_SEAT_MAX };

/**
 * Names the HUD corner cvar of a seat.
 * @param seat Zero based seat.
 * @return The cvar name, or null for a seat outside the table.
 */
static inline const char *hud_corners_cvar(int seat) {
    static const char *const names[] = {
        "r_hudCorners1",  "r_hudCorners2",  "r_hudCorners3",  "r_hudCorners4",  "r_hudCorners5",  "r_hudCorners6",
        "r_hudCorners7",  "r_hudCorners8",  "r_hudCorners9",  "r_hudCorners10", "r_hudCorners11", "r_hudCorners12",
        "r_hudCorners13", "r_hudCorners14", "r_hudCorners15", "r_hudCorners16"};
    static_assert(sizeof names / sizeof *names == HUD_CORNER_SEATS, "every seat has a HUD corner cvar");
    return seat >= 0 && seat < HUD_CORNER_SEATS ? names[seat] : 0;
}

/**
 * Tells whether a seat draws its HUD to the corners of its view. The global r_hudCorners switch and the seat switch
 * must both be on, so the global one turns every seat to the centred inset.
 * @param global Value of r_hudCorners.
 * @param seat Value of the r_hudCorners cvar of the seat.
 * @return Non zero for corners.
 */
static inline int hud_corners_on(int global, int seat) {
    return global != 0 && seat != 0;
}

/**
 * Fits the 4:3 inset of a rectangle, centred.
 * @param x Left edge, updated.
 * @param y Top edge, updated.
 * @param width Width, updated.
 * @param height Height, updated.
 * @param aspect Width over height of the inset.
 */
static inline void hud_centre_inset(float *x, float *y, float *width, float *height, float aspect) {
    if (*width > *height * aspect) {
        const float fitted = *height * aspect;
        *x += (*width - fitted) * 0.5f;
        *width = fitted;
    } else {
        const float fitted = *width / aspect;
        *y += (*height - fitted) * 0.5f;
        *height = fitted;
    }
}

/**
 * Places one flash corner of a view. With corners on, the art stands against the side of the view that the sign of dx
 * names, whatever the shape of the view. With corners off, it keeps the cartridge's place in the centred 4:3 inset.
 * The rows are the cartridge's in both.
 * @param x Left edge of the view.
 * @param y Top edge of the view.
 * @param width Width of the view.
 * @param height Height of the view.
 * @param ref_w Width of the reference viewport.
 * @param ref_h Height of the reference viewport.
 * @param dx Cartridge offset of the corner across from the middle of the view.
 * @param dy Cartridge offset of the corner down from the middle of the view.
 * @param corners Value of hud_corners_on.
 * @return The place, the texel scale and the clip rectangle of the corner.
 */
static inline HudCorner hud_flash_corner(float x, float y, float width, float height,
                                         float ref_w, float ref_h, float dx, float dy, int corners) {
    if (!corners) {
        hud_centre_inset(&x, &y, &width, &height, ref_w / ref_h);
    }
    /* Match the presenter's conversion to 320 by 240 before fitting the panel. */
    const float scale = width / ref_w < height / ref_h ? width / ref_w : height / ref_h;
    const float sx = scale * ref_w / 320.0f, sy = scale * ref_h / 240.0f;
    const float left = dx < 0 ? x : x + width;
    const float top = dy < 0 ? y : y + height;
    const float offset_x = dx < 0 ? dx + 160 : dx - 160;
    const float offset_y = dy < 0 ? dy + 120 : dy - 120;
    HudCorner corner = {corners ? left : left + offset_x * sx,
                        top + offset_y * sy,
                        sx, sy * 1.5f, x, y, x + width, y + height,
                        corners && dx >= 0};
    return corner;
}

/**
 * Gives the column the art of a flash corner starts on.
 * @param corner The corner.
 * @param art_width Width of its art in texels.
 * @return The left edge of the art.
 */
static inline float hud_flash_left(const HudCorner *corner, float art_width) {
    return corner->ends_at_x ? corner->x - art_width * corner->sx : corner->x;
}

static inline uint32_t hud_damage_tint(float fade) {
    return 0xfd000000u | (uint32_t)fade;
}

/* The game subtracts twelve before drawing, so fade ranges from zero through 243. */
static inline uint32_t hud_hurt_tint(int toxic, float fade) {
    const uint32_t r = (uint32_t)(toxic ? 253.0f - (128.0f - fade * 0.512f) : fade * 1.012f);
    const uint32_t g = (uint32_t)(toxic ? 198.0f - fade * 0.792f : 105.0f - fade * 0.42f);
    const uint32_t b = (uint32_t)(toxic ? 34.0f - fade * 0.136f : 179.0f - fade * 0.716f);
    return (r << 24u) | (g << 16u) | (b << 8u) | 250u;
}
/* The rate the match HUD draws: the measured one, or the fixed one while a movie plays. */
static inline int hud_frame_rate_for(int measured, int movie_playing)
{
    return movie_playing ? HUD_MOVIE_FRAME_RATE : measured;
}

#ifdef __cplusplus
}
#endif
#endif
