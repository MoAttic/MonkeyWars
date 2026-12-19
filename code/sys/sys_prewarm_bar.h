/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_PREWARM_BAR_H
#define SYS_PREWARM_BAR_H
#include <stdbool.h>
#include <stdint.h>

/* The loading bar the pipeline prewarm shows while it works: a dark track with a gold to orange fill, centred at the
 * bottom of a black target. The layout and the step arithmetic are plain functions of the target size and the count of
 * steps, so they hold for any window size and are tested without a device. Rectangles are in pixels from the top left. */

typedef struct {
    int32_t x, y;
    uint32_t width, height;
} SysBarRect;

typedef struct {
    SysBarRect track; /* the dark outline and back of the bar */
    SysBarRect fill;  /* the filled part, inside the track, empty at 0 steps */
} SysPrewarmBar;

/* The gold at the top of the fill and the orange at its foot, and the dark track, as the menu's cursor palette has them
 * (red, green, blue, alpha). */
static const float sys_prewarm_gold[4] = {255.0f / 255.0f, 212.0f / 255.0f, 85.0f / 255.0f, 1.0f};
static const float sys_prewarm_orange[4] = {232.0f / 255.0f, 166.0f / 255.0f, 44.0f / 255.0f, 1.0f};
static const float sys_prewarm_track[4] = {29.0f / 255.0f, 17.0f / 255.0f, 9.0f / 255.0f, 1.0f};

/* The steps a prewarm of `states` states is shown in: about one step per eighth of the work, never more than the states
 * and at least one. */
static inline uint32_t sys_prewarm_steps(uint32_t states) {
    if (states == 0)
        return 1;
    const uint32_t steps = states < 8 ? states : 8;
    return steps;
}

/* The states that step `step` (counted from 0) draws, so the steps together cover every state exactly once. The first
 * state is the one `step * states / steps`, and the step ends where the next begins. */
static inline void sys_prewarm_step_range(uint32_t states, uint32_t steps, uint32_t step, uint32_t *first,
                                          uint32_t *count) {
    if (steps == 0 || step >= steps) {
        *first = states;
        *count = 0;
        return;
    }
    const uint64_t begin = (uint64_t)states * step / steps;
    const uint64_t end = (uint64_t)states * (step + 1) / steps;
    *first = (uint32_t)begin;
    *count = (uint32_t)(end - begin);
}

/* The bar for a target, with `done` of `total` steps finished. The bar is 40 percent of the width, at least 120 pixels
 * and never wider than the target, 2.5 percent of the height and at least 10 pixels, with its foot 8 percent of the
 * height above the bottom. The fill sits inside a border of a fifth of the bar's height and grows left to right. A done
 * past total is a full bar, a total of 0 an empty one. */
static inline SysPrewarmBar sys_prewarm_bar(uint32_t target_width, uint32_t target_height, uint32_t done,
                                            uint32_t total) {
    SysPrewarmBar bar = {{0, 0, 0, 0}, {0, 0, 0, 0}};
    if (target_width == 0 || target_height == 0)
        return bar;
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
    /* The foot is at most 8 percent of the height and the bar at most the larger of 2.5 percent and 10 pixels, which a
     * target that has room for the bar always fits with the foot: below 13 lines the foot is 0. */
    const uint32_t foot = (uint32_t)((uint64_t)target_height * 8u / 100u);
    bar.track.width = width;
    bar.track.height = height;
    bar.track.x = (int32_t)((target_width - width) / 2u);
    bar.track.y = (int32_t)(target_height - foot - height);
    const uint32_t border = height / 5u > 0u ? height / 5u : 1u;
    if (width <= 2u * border || height <= 2u * border)
        return bar;
    const uint32_t inner = width - 2u * border;
    const uint32_t shown = total == 0 ? 0 : (done >= total ? inner : (uint32_t)((uint64_t)inner * done / total));
    bar.fill.x = bar.track.x + (int32_t)border;
    bar.fill.y = bar.track.y + (int32_t)border;
    bar.fill.width = shown;
    bar.fill.height = height - 2u * border;
    return bar;
}

#endif
