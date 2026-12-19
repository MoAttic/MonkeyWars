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

/* The gold at the top of the fill, the orange at its foot, and the dark track, as the menu cursor palette has them
 * (red, green, blue, alpha). */
static const float sys_progress_gold[4] = {255.0f / 255.0f, 212.0f / 255.0f, 85.0f / 255.0f, 1.0f};
static const float sys_progress_orange[4] = {232.0f / 255.0f, 166.0f / 255.0f, 44.0f / 255.0f, 1.0f};
static const float sys_progress_track[4] = {29.0f / 255.0f, 17.0f / 255.0f, 9.0f / 255.0f, 1.0f};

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

/* The track of the boot bar on a target: 40 percent of the width, at least 120 pixels and never wider than the target,
 * 2.5 percent of the height and at least 10 pixels but never taller than the target, centred, with its foot 8 percent of
 * the height above the bottom. The foot always leaves room: below 13 lines it is 0. An empty target has no track. */
static inline SysBarRect sys_progress_boot_track(uint32_t target_width, uint32_t target_height) {
    SysBarRect track = {0, 0, 0, 0};
    if (target_width == 0 || target_height == 0)
        return track;
    uint32_t width = (uint32_t)((uint64_t)target_width * 40u / 100u);
    if (width < 120u)
        width = 120u;
    if (width > target_width)
        width = target_width;
    uint32_t height = (uint32_t)((uint64_t)target_height * 25u / 1000u);
    if (height < 10u)
        height = 10u;
    if (height > target_height)
        height = target_height;
    const uint32_t foot = (uint32_t)((uint64_t)target_height * 8u / 100u);
    track.width = width;
    track.height = height;
    track.x = (int32_t)((target_width - width) / 2u);
    track.y = (int32_t)(target_height - foot - height);
    return track;
}

#endif
