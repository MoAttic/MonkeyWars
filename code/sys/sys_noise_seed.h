/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_NOISE_SEED_H
#define SYS_NOISE_SEED_H
#include <stdint.h>

/* The seed of the per pixel noise of the noise alpha compare. The console redrew that noise every video frame, so a
 * menu panel crawled with static. The seed steps at the console's 30 hertz on the wall clock, so the crawl runs at the
 * same speed at any render rate and every pass of one frame shows the same noise. */
#define SYS_NOISE_STEP_NS 33333333ull
/* The seed wraps here. Both the shader hash and the float uniform hold it exactly. */
#define SYS_NOISE_SEED_RANGE 65536ull

/* The noise seed at a time on the Sys_Nanoseconds clock, from 0 to SYS_NOISE_SEED_RANGE - 1. */
static inline uint32_t sys_noise_seed(uint64_t now_ns) {
    return (uint32_t)((now_ns / SYS_NOISE_STEP_NS) % SYS_NOISE_SEED_RANGE);
}

#endif
