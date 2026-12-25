/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_noise_seed.h"

#include <stdatomic.h>

/* The simulation thread writes it and the render thread reads it. It orders no other memory. */
static _Atomic uint32_t noise_seed;

void Sys_NoiseSeedSet(uint32_t draw) {
    atomic_store_explicit(&noise_seed, draw >> 16u,memory_order_relaxed);
}

uint32_t Sys_NoiseSeed(void) {
    return atomic_load_explicit(&noise_seed, memory_order_relaxed);
}
