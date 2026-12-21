/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef HUD_H
#define HUD_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* The view edge a HUD element is placed from, or the side of a view border rectangle. */
enum { HUD_LEFT = 1, HUD_RIGHT = 2, HUD_TOP = 3, HUD_BOTTOM = 4 };
/* The rate the counter draws while a TAS movie plays: the movie replays to the same frames as when it was recorded, so
 * the digit count must not follow the host's wall clock. */
enum { HUD_MOVIE_FRAME_RATE = 60 };
/* Flash art is authored on a 320 by 240 canvas with vertically compressed texels. */
typedef struct {
    float x, y, sx, sy;
    float left, top, right, bottom;
} HudCorner;

static inline HudCorner hud_flash_corner(float x, float y, float width, float height,
                                         float ref_w, float ref_h, float dx, float dy) {
    /* Match the presenter's conversion to 320 by 240 before fitting the panel. */
    const float scale = width / ref_w < height / ref_h ? width / ref_w : height / ref_h;
    const float sx = scale * ref_w / 320.0f, sy = scale * ref_h / 240.0f;
    const float left = dx < 0 ? x : x + width;
    const float top = dy < 0 ? y : y + height;
    HudCorner corner = {left + (dx < 0 ? dx + 160 : dx - 160) * sx,
                        top + (dy < 0 ? dy + 120 : dy - 120) * sy,
                        sx, sy * 1.5f, x, y, x + width, y + height};
    return corner;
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
