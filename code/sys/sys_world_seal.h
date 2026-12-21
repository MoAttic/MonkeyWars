/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The world seal of the GPU devices (sys_video.c finds the runs, and sys_gpu_sdl.c and sys_gpu_gles3.c draw them).
 *
 * The cartridge clears a 3D view with a fill rectangle in the fog colour and draws level meshes that meet at T junctions
 * whose vertices sit a fraction of a pixel off the long edge. The RDP writes a partly covered pixel under its coverage
 * anti aliasing, so the console never shows those gaps. A GPU writes a pixel only when its centre is covered, so each gap
 * leaves a thin line of the fog colour (red on Hopeless) down a wall seam or a corner.
 *
 * After each run of passes that draws the world, and before the weapon's depth clear or the HUD, the backend runs one
 * full screen pass cut to that run's scissor: a pixel whose depth lies behind the surfaces on both sides of it along one
 * axis, by more than the step those two surfaces make plus one 16 bit depth unit, is a gap, and it takes the colour of
 * those surfaces. Up to two pixels across are sealed. A real edge, where one side is farther, a concave crease and a
 * wide opening are left as they are. The shader (shaders/seal.frag, one body for both devices) applies the rule below; this
 * header is its plain C statement for the unit test. Nothing here has a fixed count. */
#ifndef SYS_WORLD_SEAL_H
#define SYS_WORLD_SEAL_H

#include "renderer/r_public.h"

#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* One unit of a 16 bit depth buffer, the finest step the cartridge's own depth resolves. */
#define SYS_SEAL_DEPTH_EPSILON (1.0f / 65536.0f)
/* The widest gap sealed, in pixels. */
#define SYS_SEAL_MAX_GAP 2

/* Whether depth d lies behind the two surfaces a and b around it (depth grows away from the eye): farther than the nearer
 * plane the two make by more than their own step, so a slope through d is not a gap. */
static inline bool Sys_SealBehind(float d, float a, float b)
{
    const float far_side = a > b ? a : b;
    return d - far_side > fabsf(a - b) + SYS_SEAL_DEPTH_EPSILON;
}

/* Whether a pass draws the 3D world: one of its batches tests depth. */
bool Sys_SealPassIsWorld(const R_Pass *pass);

/* A run of world passes to seal: after pass last_pass, cut to the union of the run's scissors (x0, y0 inclusive, x1, y1
 * exclusive, target pixels). */
typedef struct {
    size_t last_pass;
    int32_t x0, y0, x1, y1;
} SysSealRange;

/* The runs to seal in a frame of pass_count passes on a width by height target, in pass order. A run ends at the first
 * pass after it that draws no world or that clears depth, and at the end of the frame. ranges grows by doubling and the
 * caller keeps it across frames (it frees it with SDL_free or free, as it allocated it with realloc_fn). False when
 * memory ran out. */
bool Sys_WorldSealRanges(const R_Pass *passes, size_t pass_count, uint32_t width, uint32_t height,
                         SysSealRange **ranges, size_t *count, size_t *capacity, void *(*realloc_fn)(void *, size_t));

/* The rule on an RGBA8 image and its depth (rows from the top, width by height), inside [x0, x1) by [y0, y1): the
 * reference the shaders follow, for the unit test. out receives the sealed image and may not alias in. */
void Sys_SealImage(const uint8_t *in, const float *depth, uint32_t width, uint32_t height, int32_t x0, int32_t y0,
                   int32_t x1, int32_t y1, uint8_t *out);

#ifdef __cplusplus
}
#endif
#endif
