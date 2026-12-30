/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_PROGRESS_BAR_H
#define SYS_PROGRESS_BAR_H
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

/* One layout for everything that fills: the boot and loading bar and every level row of the options. The layout is a plain
 * function of a rectangle and a continuous fraction from 0.0 to 1.0, so every bar places the same frame and fill, at any size,
 * with no device. The boot and loading bar draws it as a recessed gunmetal frame lit from the lower right around a dark bed,
 * and a fill in the Rage Wars gold to orange that runs left to right in hard bands, with no filtering and no texture. A level
 * row draws it as the cartridge does, a thin outline and a flat fill in the color of its words (ui_scene.c).
 * Rectangles are in pixels from the top left. */

typedef struct {
    int32_t x, y;
    uint32_t width, height;
} SysBarRect;

typedef struct {
    SysBarRect track; /* the dark outline and back of the bar */
    SysBarRect fill;  /* the filled part, inside the track, empty at 0.0 */
} SysProgressBar;

/* The colours of the loading bar (red, green, blue), from the gunmetal of the cartridge's ramps and its gold. */
static const uint8_t sys_progress_lit[3] = {98, 98, 98};      /* the lower right edge of the frame */
static const uint8_t sys_progress_shade[3] = {8, 0, 0};       /* the upper left edge of the frame */
static const uint8_t sys_progress_bed[3] = {24, 24, 24};      /* behind the fill */
static const uint8_t sys_progress_shine[3] = {255, 236, 160}; /* the top line of the fill */
static const uint8_t sys_progress_gold[3] = {255, 212, 85};   /* the upper half of the fill */
static const uint8_t sys_progress_orange[3] = {232, 166, 44}; /* the lower half of the fill */

/* One flat rectangle of a bar. */
typedef struct {
    SysBarRect rect;
    const uint8_t *rgb;
} SysBarQuad;

/* The most rectangles one bar is drawn with. */
enum { SYS_BAR_QUADS = 6 };

/* A fraction held to 0.0 through 1.0. Not a number is 0.0. */
static inline float sys_progress_clamp(float fraction) {
    if (isnan(fraction) || fraction <= 0.0f)
        return 0.0f;
    return fraction >= 1.0f ? 1.0f : fraction;
}

/* The width of the border of a track: a fifth of its height and at least 1 pixel. */
static inline uint32_t sys_progress_border(SysBarRect track) {
    return track.height / 5u > 0u ? track.height / 5u : 1u;
}

/* The inside of the frame of a track, where its bed lies and its value stands. Empty for a track with no room for one. */
static inline SysBarRect sys_progress_inside(SysBarRect track) {
    const uint32_t edge = (sys_progress_border(track) + 1u) / 2u;
    if (track.width <= 2u * edge || track.height <= 2u * edge)
        return (SysBarRect){0, 0, 0, 0};
    return (SysBarRect){track.x + (int32_t)edge, track.y + (int32_t)edge, track.width - 2u * edge, track.height - 2u * edge};
}

/* The bar in a track rectangle, filled to `fraction` inside the border of the track.
 * A track too small to hold a border and a fill has the track and no fill. */
static inline SysProgressBar sys_progress_bar(SysBarRect track, float fraction) {
    SysProgressBar bar = {track, {0, 0, 0, 0}};
    const uint32_t border = sys_progress_border(track);
    if (track.width <= 2u * border || track.height <= 2u * border)
        return bar;
    const uint32_t inner = track.width - 2u * border;
    bar.fill.x = track.x + (int32_t)border;
    bar.fill.y = track.y + (int32_t)border;
    bar.fill.width = (uint32_t)((double)inner * (double)sys_progress_clamp(fraction) + 0.5);
    bar.fill.height = track.height - 2u * border;
    return bar;
}

/* The rectangles of the loading bar, back to front: the frame, its bed and the fill in its bands. A rectangle with no area is left
 * out. Returns how many there are. */
static inline uint32_t sys_progress_quads(const SysProgressBar *bar, SysBarQuad out[SYS_BAR_QUADS]) {
    const SysBarRect t = bar->track, f = bar->fill;
    if (t.width == 0 || t.height == 0)
        return 0;
    uint32_t count = 0;
    out[count++] = (SysBarQuad){t, sys_progress_lit};
    const SysBarRect inside = sys_progress_inside(t);
    if (inside.width == 0)
        return count;
    const uint32_t edge = (uint32_t)(inside.x - t.x);
    out[count++] = (SysBarQuad){{t.x, t.y, t.width - edge, t.height - edge}, sys_progress_shade};
    out[count++] = (SysBarQuad){inside, sys_progress_bed};
    if (f.width == 0 || f.height == 0)
        return count;
    out[count++] = (SysBarQuad){f, sys_progress_orange};
    if (f.height < 2u)
        return count;
    out[count++] = (SysBarQuad){{f.x, f.y, f.width, f.height / 2u}, sys_progress_gold};
    out[count++] = (SysBarQuad){{f.x, f.y, f.width, f.height / 8u > 0u ? f.height / 8u : 1u}, sys_progress_shine};
    return count;
}

/* The track of the boot bar on a target: a side margin of 5.5 percent of the width on each side, at least 120 pixels and
 * never wider than the target. It is 4 percent of the height, room for its percent, and at least 14 pixels but never taller
 * than the target, with its foot 18 percent of the height above the bottom, where the live text and the prompt stand. An
 * empty target has no track. */
static inline SysBarRect sys_progress_boot_track(uint32_t target_width, uint32_t target_height) {
    SysBarRect track = {0, 0, 0, 0};
    if (target_width == 0 || target_height == 0)
        return track;
    const uint32_t side = (uint32_t)((uint64_t)target_width * 55u / 1000u);
    uint32_t width = target_width - 2u * side;
    if (width < 120u)
        width = 120u;
    if (width > target_width)
        width = target_width;
    uint32_t height = (uint32_t)((uint64_t)target_height * 4u / 100u);
    if (height < 14u)
        height = 14u;
    if (height > target_height)
        height = target_height;
    uint32_t foot = (uint32_t)((uint64_t)target_height * 18u / 100u);
    if (foot > target_height - height)
        foot = target_height - height;
    track.width = width;
    track.height = height;
    track.x = (int32_t)(side < target_width - width ? side : target_width - width);
    track.y = (int32_t)(target_height - foot - height);
    return track;
}

#endif
