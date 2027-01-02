/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The mesh fragment programs of the desktop device and which one a draw runs. It needs no GPU.
 *
 * MoTech picks the smallest body that holds what a draw asks for (sys_gpu_body.h). A lit body can light every kind of surface,
 * and a pixel pays for that in registers and branches. Walls with baked light cover most of a picture, so they have programs of
 * their own, one with a discard and one without. On an RTX 5070 at 15360x8640 that took a picture from 24.5 to 15.4 ms. Programs
 * for bodies, the weapon and the rest gained nothing more, so those draws keep the lit body and a start builds no more than it
 * needs. The count of views plays no part in the choice.
 */
#ifndef SYS_GPU_SDL_PROGRAM_H
#define SYS_GPU_SDL_PROGRAM_H

#include <stdbool.h>
#include <stdint.h>

#include "sys_gpu_body.h"
#include "sys_gpu_sdl_near.h"

/** The programs: one for each body of MoTech, by its number, and behind them those of the walls in pairs. */
typedef enum SysSdlProgram : uint32_t {
    SYS_SDL_WALL_COMBINER = MOTECH_FRAGMENT_BODIES,
    SYS_SDL_WALL_COMBINER_SOLID, /* a solid one has no discard */
    SYS_SDL_WALL_1,              /* by the texels that a shadow edge reads */
    SYS_SDL_WALL_1_SOLID,
    SYS_SDL_WALL_4,
    SYS_SDL_WALL_4_SOLID,
    SYS_SDL_WALL_9,
    SYS_SDL_WALL_9_SOLID,
    SYS_SDL_PROGRAMS
} SysSdlProgram;

/**
 * Gives the program of a wall with baked light in place of a lit body.
 * @param body The body that MoTech picked for a lit draw.
 * @param solid Whether the draw keeps every pixel that it covers.
 * @return The program, or the body itself when it is no lit one.
 */
static inline uint32_t Sys_SdlWallProgram(MoTechFragmentBody body, bool solid) {
    const uint32_t second = solid ? 1u : 0u;
    switch (body) {
    case MOTECH_FRAGMENT_LIT_COMBINER: return SYS_SDL_WALL_COMBINER + second;
    case MOTECH_FRAGMENT_LIT_1: return SYS_SDL_WALL_1 + second;
    case MOTECH_FRAGMENT_LIT_4: return SYS_SDL_WALL_4 + second;
    case MOTECH_FRAGMENT_LIT_9: return SYS_SDL_WALL_9 + second;
    case MOTECH_FRAGMENT_PLAIN:
    case MOTECH_FRAGMENT_COMBINER:
    case MOTECH_FRAGMENT_GLYPH:
    case MOTECH_FRAGMENT_SMOOTHING:
    case MOTECH_FRAGMENT_FLAT:
    case MOTECH_FRAGMENT_BODIES: break;
    }
    return body;
}

/**
 * Tells whether the walls of a level draw in a state, so the start builds their programs for it ahead. They are opaque and seen
 * from the front alone. Any other state of a wall is built when a draw first asks for it.
 * @param state A lit draw state.
 * @return True when they do.
 */
static inline bool Sys_SdlWallState(const R_DrawState *state) {
    const bool opaque = state->depth_test && state->depth_write && state->blend_mode == R_BLEND_NONE;
    return opaque && state->cull_mode == R_CULL_BACK;
}

/**
 * Picks the program of a draw. A wall that no light reaches shows its bake alone, which the program of a wall gives it too. The
 * programs of walls read the lights from the block of the draw, so a wall with more than it holds runs the lit body.
 * @param plan Plan of the batch, with a role when it is lit.
 * @param lights The lights of the pass, or NULL when it is not lit.
 * @param near_rows The rows that the lights of the draw take in its block (Sys_GpuNearRows), read for a wall alone.
 * @return The program, under SYS_SDL_PROGRAMS.
 */
static inline uint32_t Sys_SdlProgramOf(const Sys_GpuBatchPlan *plan, const R_LightSet *lights, size_t near_rows) {
    const MoTechFragmentBody body = Sys_GpuBodyOf(plan, lights);
    const bool wall = plan->role == SYS_ROLE_WALL || plan->role == SYS_ROLE_QUIET_WALL;
    return lights && wall && near_rows <= SYS_GPU_NEAR_ROWS ? Sys_SdlWallProgram(body, Sys_GpuKeepsAll(plan)) : body;
}

#endif
