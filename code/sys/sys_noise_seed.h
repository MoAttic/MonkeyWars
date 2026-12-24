/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_NOISE_SEED_H
#define SYS_NOISE_SEED_H
#include <stdint.h>

/* The seed of the per pixel noise of the noise alpha compare. The console redrew that noise every
 * video frame, so a menu panel crawled with static. The game sets a new seed for each cartridge
 * frame it builds, at most 30 a second, so the crawl runs at the same speed at any render rate. A
 * GPU device loads the seed once a frame, so every pass of one frame shows the same noise. */

/* The seed stays below this. Both the shader hash and the float uniform hold it exactly. */
#define SYS_NOISE_SEED_RANGE 65536u

/* Stores the top 16 bits of one 32 bit random draw as the seed. The simulation thread calls it. */
void Sys_NoiseSeedSet(uint32_t draw);

/* The stored seed, from 0 to SYS_NOISE_SEED_RANGE - 1, and 0 before the first set. Any thread calls
 * it. */
uint32_t Sys_NoiseSeed(void);

#endif
