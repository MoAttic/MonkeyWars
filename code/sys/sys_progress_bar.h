/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_PROGRESS_BAR_H
#define SYS_PROGRESS_BAR_H
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

/* One progress bar for everything that fills: a dark track with a border, and a fill that runs left to right in the
 * Rage Wars gold to orange. The layout is a plain function of a rectangle and a continuous fraction from 0.0 to 1.0, so
 * any bar (the boot shader loading bar, a slider) places the same track, border and fill, at any size, with no device.
 * Rectangles are in pixels from the top left. */

typedef struct {
    int32_t x, y;
    uint32_t width, height;
} SysBarRect;

typedef struct {
    SysBarRect track; /* the dark outline and back of the bar */
    SysBarRect fill;  /* the filled part, inside the track, empty at 0.0 */
} SysProgressBar;

/* The silver fill and the dark track (red, green, blue, alpha). */
static const float sys_progress_silver[4] = {214.0f / 255.0f, 214.0f / 255.0f, 220.0f / 255.0f, 1.0f};
static const float sys_progress_track[4] = {18.0f / 255.0f, 24.0f / 255.0f, 30.0f / 255.0f, 1.0f}; /* dark steel, as the slider */

/* A fraction held to 0.0 through 1.0. Not a number is 0.0. */
static inline float sys_progress_clamp(float fraction) {
    if (isnan(fraction) || fraction <= 0.0f)
        return 0.0f;
    return fraction >= 1.0f ? 1.0f : fraction;
}

/* The bar in a track rectangle, filled to `fraction`. The border is a fifth of the track's height and at least 1 pixel.
 * A track too small to hold a border and a fill has the track and no fill. */
static inline SysProgressBar sys_progress_bar(SysBarRect track, float fraction) {
    SysProgressBar bar = {track, {0, 0, 0, 0}};
    const uint32_t border = track.height / 5u > 0u ? track.height / 5u : 1u;
    if (track.width <= 2u * border || track.height <= 2u * border)
        return bar;
    const uint32_t inner = track.width - 2u * border;
    bar.fill.x = track.x + (int32_t)border;
    bar.fill.y = track.y + (int32_t)border;
    bar.fill.width = (uint32_t)((double)inner * (double)sys_progress_clamp(fraction) + 0.5);
    bar.fill.height = track.height - 2u * border;
    return bar;
}

/* The track of the boot bar on a target: a side margin of 5.5 percent of the width on each side, and room for the whole
 * percent between its right end and the right margin, 14 percent of the height and at most a fifth of the width. It is at
 * least 120 pixels and never wider than the target. It is 2.5 percent of the height and at least 10 pixels but never taller
 * than the target, with its foot 18 percent of the height above the bottom, where the live text and the prompt stand. An
 * empty target has no track. */
static inline SysBarRect sys_progress_boot_track(uint32_t target_width, uint32_t target_height) {
    SysBarRect track = {0, 0, 0, 0};
    if (target_width == 0 || target_height == 0)
        return track;
    const uint32_t side = (uint32_t)((uint64_t)target_width * 55u / 1000u);
    uint32_t room = (uint32_t)((uint64_t)target_height * 14u / 100u);
    if (room > target_width / 5u)
        room = target_width / 5u;
    uint32_t width = target_width - 2u * side - room;
    if (width < 120u)
        width = 120u;
    if (width > target_width)
        width = target_width;
    uint32_t height = (uint32_t)((uint64_t)target_height * 25u / 1000u);
    if (height < 10u)
        height = 10u;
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
