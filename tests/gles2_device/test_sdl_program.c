/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module Which mesh program of the desktop device a draw runs, and for which states the start builds those of the walls. */
#include "sys/sys_gpu_sdl_program.h"
#include "sys/sys_pipeline_states.h"
#include "test_check.h"

/** The program of a lit draw of a role, with a combiner and an alpha compare, under a shadow tier. */
static uint32_t lit_program(Sys_GpuRole role, uint32_t combiner, uint32_t compare, uint32_t tier) {
    const R_LightSet lights = {.shadow_quality = tier, .linear = true};
    const Sys_GpuBatchPlan plan = {.state = {.combiner_mode = combiner, .alpha_compare = compare}, .role = role};
    return Sys_SdlProgramOf(&plan, &lights, SYS_GPU_NEAR_ROWS);
}

/** A wall takes the program of its shadow tier, without the discard when it keeps every pixel. */
static void walls(void) {
    static const uint32_t none = R_ALPHA_COMPARE_NONE, drops = R_ALPHA_COMPARE_NONE + 1;
    static const uint32_t tiers[R_SHADOW_LEVELS] = {[R_SHADOW_OFF] = SYS_SDL_WALL_1, [R_SHADOW_LOW] = SYS_SDL_WALL_1,
                                                    [R_SHADOW_MEDIUM] = SYS_SDL_WALL_4, [R_SHADOW_HIGH] = SYS_SDL_WALL_9};
    static const Sys_GpuRole roles[] = {SYS_ROLE_WALL, SYS_ROLE_QUIET_WALL};
    for (size_t i = 0; i < sizeof roles / sizeof *roles; ++i)
        for (uint32_t tier = R_SHADOW_OFF; tier < R_SHADOW_LEVELS; ++tier) {
            Test_Check(lit_program(roles[i], R_COMBINER_MODULATE, drops, tier) == tiers[tier], "a grate drops pixels");
            Test_Check(lit_program(roles[i], R_COMBINER_MODULATE, none, tier) == tiers[tier] + 1u, "a wall keeps every pixel");
            Test_Check(lit_program(roles[i], R_COMBINER_GUEST, drops, tier) == SYS_SDL_WALL_COMBINER, "a grate with a combiner");
            Test_Check(lit_program(roles[i], R_COMBINER_GUEST, none, tier) == SYS_SDL_WALL_COMBINER_SOLID, "a wall with one");
        }
}

/** Every other draw runs the body that MoTech picks for it. */
static void others(void) {
    for (int role = SYS_ROLE_NONE + 1; role < SYS_ROLES; ++role) {
        if (role == SYS_ROLE_WALL || role == SYS_ROLE_QUIET_WALL)
            continue;
        Test_Check(lit_program((Sys_GpuRole)role, R_COMBINER_MODULATE, R_ALPHA_COMPARE_NONE, R_SHADOW_HIGH) == MOTECH_FRAGMENT_LIT_9,
                   "a lit draw that is no wall runs the lit body");
        Test_Check(lit_program((Sys_GpuRole)role, R_COMBINER_GUEST, R_ALPHA_COMPARE_NONE, R_SHADOW_HIGH) ==
                       MOTECH_FRAGMENT_LIT_COMBINER,
                   "and the one with the combiner when it brings one");
    }
    Sys_GpuBatchPlan plan = {.state = {.combiner_mode = R_COMBINER_MODULATE}};
    Test_Check(Sys_SdlProgramOf(&plan, nullptr, 0) == MOTECH_FRAGMENT_FLAT, "a simple draw runs the flat body");
    plan.role = SYS_ROLE_WALL;
    Test_Check(Sys_SdlProgramOf(&plan, nullptr, 0) == MOTECH_FRAGMENT_FLAT, "a draw without lights is no wall");
    const R_LightSet high = {.shadow_quality = R_SHADOW_HIGH, .linear = true};
    Test_Check(Sys_SdlProgramOf(&plan, &high, SYS_GPU_NEAR_ROWS + 1) == MOTECH_FRAGMENT_LIT_9,
               "a wall with more lights than its block holds runs the lit body");
    for (uint32_t body = 0; body < MOTECH_FRAGMENT_BODIES; ++body) {
        const bool lit = body == MOTECH_FRAGMENT_LIT_COMBINER || body == MOTECH_FRAGMENT_LIT_1 || body == MOTECH_FRAGMENT_LIT_4 ||
                         body == MOTECH_FRAGMENT_LIT_9;
        for (uint32_t solid = 0; solid < 2; ++solid) {
            const uint32_t program = Sys_SdlWallProgram((MoTechFragmentBody)body, solid != 0);
            Test_Check(program < SYS_SDL_PROGRAMS, "a wall has a program that exists");
            Test_Check(lit ? program >= SYS_SDL_WALL_COMBINER : program == body, "a lit body alone has one for walls");
        }
    }
}

/** The start builds the walls of both kinds of combiner, in the states of its table. */
static void start(void) {
    bool modulated = false, combined = false;
    for (uint32_t i = 0; i < SYS_PIPELINE_STATES_FIRST; ++i) {
        SysPipelineState wanted;
        Test_Check(sys_pipeline_state(i, &wanted), "a first state is in the table");
        const R_DrawState state = {.combiner_mode = wanted.combiner, .depth_test = wanted.depth_test,
                                   .depth_write = wanted.depth_write, .cull_mode = wanted.cull, .blend_mode = wanted.blend};
        const bool walls_draw = wanted.lit && Sys_SdlWallState(&state);
        modulated = modulated || (walls_draw && wanted.combiner == R_COMBINER_MODULATE);
        combined = combined || (walls_draw && wanted.combiner == R_COMBINER_GUEST);
    }
    Test_Check(modulated && combined, "every start builds the walls of a level");
    const R_DrawState glass = {.depth_test = true, .cull_mode = R_CULL_BACK, .blend_mode = R_BLEND_ALPHA};
    Test_Check(!Sys_SdlWallState(&glass), "glass is built when a level draws it");
}

int main(void) {
    walls();
    others();
    start();
    return EXIT_SUCCESS;
}
