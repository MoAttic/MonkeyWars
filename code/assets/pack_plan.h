/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The plan of a pack arena: a picture of its solid mesh seen from above, for the arena page.
 */
#ifndef PACK_PLAN_H
#define PACK_PLAN_H

#include <stddef.h>
#include <stdint.h>

#include "assets/pack_arena.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { PACK_PLAN_SIDE = 128 };

/**
 * Draws the arena from above as RGBA8 rows, PACK_PLAN_SIDE squared, x to the right and z downward: higher floors lighter,
 * water blue, clear where no floor is.
 * @param file A loaded arena.
 * @param rgba Receives the picture.
 * @param size Size of rgba.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a small buffer or MOTECH_ERR_NOMEM.
 */
int Pack_PlanDraw(const Pack_ArenaFile *file, uint8_t *rgba, size_t size);

#ifdef __cplusplus
}
#endif

#endif
