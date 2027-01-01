/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The mesh programs of the OpenGL ES 3.0 device and which one a draw runs. A phone GPU works tile by tile and skips a
 * pixel that a nearer surface hides, but only behind a shader that never drops a pixel. So a draw without an alpha compare runs
 * a program with no discard in its text. Every program is made when the device opens, so no frame waits for the driver to
 * compile one.
 */
#ifndef SYS_GLES3_PROGRAM_H
#define SYS_GLES3_PROGRAM_H

#include "sys_gpu_body.h"

/** The mesh programs. LIT without a role is a draw that no level lights. SOLID marks the ones that keep every pixel. The glyph, the edge smoothing and the flat body always do. */
typedef enum SysGles3Program {
    SYS_GLES3_PLAIN = 0,
    SYS_GLES3_PLAIN_SOLID,
    SYS_GLES3_COMBINER,
    SYS_GLES3_COMBINER_SOLID,
    SYS_GLES3_GLYPH,
    SYS_GLES3_FXAA,
    SYS_GLES3_LIT,
    SYS_GLES3_LIT_SOLID,
    SYS_GLES3_LIT_COMBINER,
    SYS_GLES3_LIT_COMBINER_SOLID,
    SYS_GLES3_LIT_WALL,
    SYS_GLES3_LIT_WALL_SOLID,
    SYS_GLES3_LIT_COMBINER_WALL,
    SYS_GLES3_LIT_COMBINER_WALL_SOLID,
    SYS_GLES3_LIT_BODY,
    SYS_GLES3_LIT_BODY_SOLID,
    SYS_GLES3_LIT_COMBINER_BODY,
    SYS_GLES3_LIT_COMBINER_BODY_SOLID,
    SYS_GLES3_LIT_WEAPON,
    SYS_GLES3_LIT_WEAPON_SOLID,
    SYS_GLES3_LIT_COMBINER_WEAPON,
    SYS_GLES3_LIT_COMBINER_WEAPON_SOLID,
    SYS_GLES3_LIT_PREVIEW,
    SYS_GLES3_LIT_PREVIEW_SOLID,
    SYS_GLES3_LIT_COMBINER_PREVIEW,
    SYS_GLES3_LIT_COMBINER_PREVIEW_SOLID,
    SYS_GLES3_LIT_RIG,
    SYS_GLES3_LIT_RIG_SOLID,
    SYS_GLES3_LIT_COMBINER_RIG,
    SYS_GLES3_LIT_COMBINER_RIG_SOLID,
    SYS_GLES3_LIT_RIG_WEAPON,
    SYS_GLES3_LIT_RIG_WEAPON_SOLID,
    SYS_GLES3_LIT_COMBINER_RIG_WEAPON,
    SYS_GLES3_LIT_COMBINER_RIG_WEAPON_SOLID,
    SYS_GLES3_LIT_SELF,
    SYS_GLES3_LIT_SELF_SOLID,
    SYS_GLES3_LIT_COMBINER_SELF,
    SYS_GLES3_LIT_COMBINER_SELF_SOLID,
    SYS_GLES3_LIT_THING,
    SYS_GLES3_LIT_THING_SOLID,
    SYS_GLES3_LIT_COMBINER_THING,
    SYS_GLES3_LIT_COMBINER_THING_SOLID,
    SYS_GLES3_QUIET_WALL,
    SYS_GLES3_QUIET_WALL_SOLID,
    SYS_GLES3_FLAT,
    SYS_GLES3_PROGRAMS
} SysGles3Program;

/** The version line of every text, which a driver wants before anything else. */
#define SYS_GLES3_VERSION "#version 300 es\n"

/**
 * Gives the lines that stand before the body of triangle.frag. Every lit program reads four texels for a shadow edge, which is
 * the count that triangle.frag takes by itself.
 * @param program The program.
 * @return The lines, the version line first.
 */
static inline const char *Sys_Gles3Head(SysGles3Program program) {
    static const char *const heads[SYS_GLES3_PROGRAMS] = {
        [SYS_GLES3_PLAIN] = SYS_GLES3_VERSION "#define RW_VARIANT 1\n",
        [SYS_GLES3_PLAIN_SOLID] = SYS_GLES3_VERSION "#define RW_VARIANT 1\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_COMBINER] = SYS_GLES3_VERSION "#define RW_VARIANT 4\n",
        [SYS_GLES3_COMBINER_SOLID] = SYS_GLES3_VERSION "#define RW_VARIANT 4\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_GLYPH] = SYS_GLES3_VERSION "#define RW_VARIANT 2\n",
        [SYS_GLES3_FXAA] = SYS_GLES3_VERSION "#define RW_VARIANT 5\n",
        [SYS_GLES3_LIT] = SYS_GLES3_VERSION "#define RW_VARIANT 3\n#define RW_ROLE 4\n",
        [SYS_GLES3_LIT_SOLID] = SYS_GLES3_VERSION "#define RW_VARIANT 3\n#define RW_ROLE 4\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_LIT_COMBINER] = SYS_GLES3_VERSION "#define RW_VARIANT 7\n#define RW_ROLE 4\n",
        [SYS_GLES3_LIT_COMBINER_SOLID] = SYS_GLES3_VERSION "#define RW_VARIANT 7\n#define RW_ROLE 4\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_LIT_WALL] = SYS_GLES3_VERSION
            "#define RW_VARIANT 3\n#define RW_ROLE 1\n",
        [SYS_GLES3_LIT_WALL_SOLID] = SYS_GLES3_VERSION
            "#define RW_VARIANT 3\n#define RW_ROLE 1\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_LIT_COMBINER_WALL] = SYS_GLES3_VERSION
            "#define RW_VARIANT 7\n#define RW_ROLE 1\n",
        [SYS_GLES3_LIT_COMBINER_WALL_SOLID] = SYS_GLES3_VERSION
            "#define RW_VARIANT 7\n#define RW_ROLE 1\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_LIT_BODY] = SYS_GLES3_VERSION
            "#define RW_VARIANT 3\n#define RW_ROLE 2\n",
        [SYS_GLES3_LIT_BODY_SOLID] = SYS_GLES3_VERSION
            "#define RW_VARIANT 3\n#define RW_ROLE 2\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_LIT_COMBINER_BODY] = SYS_GLES3_VERSION
            "#define RW_VARIANT 7\n#define RW_ROLE 2\n",
        [SYS_GLES3_LIT_COMBINER_BODY_SOLID] = SYS_GLES3_VERSION
            "#define RW_VARIANT 7\n#define RW_ROLE 2\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_LIT_WEAPON] = SYS_GLES3_VERSION
            "#define RW_VARIANT 3\n#define RW_ROLE 3\n",
        [SYS_GLES3_LIT_WEAPON_SOLID] = SYS_GLES3_VERSION
            "#define RW_VARIANT 3\n#define RW_ROLE 3\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_LIT_COMBINER_WEAPON] = SYS_GLES3_VERSION
            "#define RW_VARIANT 7\n#define RW_ROLE 3\n",
        [SYS_GLES3_LIT_COMBINER_WEAPON_SOLID] = SYS_GLES3_VERSION
            "#define RW_VARIANT 7\n#define RW_ROLE 3\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_LIT_PREVIEW] = SYS_GLES3_VERSION
            "#define RW_VARIANT 3\n#define RW_ROLE 5\n",
        [SYS_GLES3_LIT_PREVIEW_SOLID] = SYS_GLES3_VERSION
            "#define RW_VARIANT 3\n#define RW_ROLE 5\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_LIT_COMBINER_PREVIEW] = SYS_GLES3_VERSION
            "#define RW_VARIANT 7\n#define RW_ROLE 5\n",
        [SYS_GLES3_LIT_COMBINER_PREVIEW_SOLID] = SYS_GLES3_VERSION
            "#define RW_VARIANT 7\n#define RW_ROLE 5\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_LIT_RIG] = SYS_GLES3_VERSION
            "#define RW_VARIANT 3\n#define RW_ROLE 6\n",
        [SYS_GLES3_LIT_RIG_SOLID] = SYS_GLES3_VERSION
            "#define RW_VARIANT 3\n#define RW_ROLE 6\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_LIT_COMBINER_RIG] = SYS_GLES3_VERSION
            "#define RW_VARIANT 7\n#define RW_ROLE 6\n",
        [SYS_GLES3_LIT_COMBINER_RIG_SOLID] = SYS_GLES3_VERSION
            "#define RW_VARIANT 7\n#define RW_ROLE 6\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_LIT_RIG_WEAPON] = SYS_GLES3_VERSION
            "#define RW_VARIANT 3\n#define RW_ROLE 9\n",
        [SYS_GLES3_LIT_RIG_WEAPON_SOLID] = SYS_GLES3_VERSION
            "#define RW_VARIANT 3\n#define RW_ROLE 9\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_LIT_COMBINER_RIG_WEAPON] = SYS_GLES3_VERSION
            "#define RW_VARIANT 7\n#define RW_ROLE 9\n",
        [SYS_GLES3_LIT_COMBINER_RIG_WEAPON_SOLID] = SYS_GLES3_VERSION
            "#define RW_VARIANT 7\n#define RW_ROLE 9\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_LIT_SELF] = SYS_GLES3_VERSION
            "#define RW_VARIANT 3\n#define RW_ROLE 7\n",
        [SYS_GLES3_LIT_SELF_SOLID] = SYS_GLES3_VERSION
            "#define RW_VARIANT 3\n#define RW_ROLE 7\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_LIT_COMBINER_SELF] = SYS_GLES3_VERSION
            "#define RW_VARIANT 7\n#define RW_ROLE 7\n",
        [SYS_GLES3_LIT_COMBINER_SELF_SOLID] = SYS_GLES3_VERSION
            "#define RW_VARIANT 7\n#define RW_ROLE 7\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_LIT_THING] = SYS_GLES3_VERSION
            "#define RW_VARIANT 3\n#define RW_ROLE 8\n",
        [SYS_GLES3_LIT_THING_SOLID] = SYS_GLES3_VERSION
            "#define RW_VARIANT 3\n#define RW_ROLE 8\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_LIT_COMBINER_THING] = SYS_GLES3_VERSION
            "#define RW_VARIANT 7\n#define RW_ROLE 8\n",
        [SYS_GLES3_LIT_COMBINER_THING_SOLID] = SYS_GLES3_VERSION
            "#define RW_VARIANT 7\n#define RW_ROLE 8\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_QUIET_WALL] = SYS_GLES3_VERSION "#define RW_VARIANT 8\n",
        [SYS_GLES3_QUIET_WALL_SOLID] = SYS_GLES3_VERSION "#define RW_VARIANT 8\n#define RW_KEEPS_ALL 1\n",
        [SYS_GLES3_FLAT] = SYS_GLES3_VERSION "#define RW_VARIANT 6\n"};
    return heads[program];
}

/**
 * Picks the program of a draw. Every lit draw has a role, and each role has lit programs of its own. A program that took any of them
 * would hold more values than a phone GPU has registers.
 * @param plan Plan of the batch, with a role when it is lit.
 * @param lights The lights of the pass, or NULL when it is not lit.
 * @return The program.
 */
static inline SysGles3Program Sys_Gles3ProgramOf(const Sys_GpuBatchPlan *plan, const R_LightSet *lights) {
    /* The program of each body without lights, for a draw that drops pixels and for one that keeps them all. */
    static const SysGles3Program programs[SYS_BODY_COUNT][2] = {
        [SYS_BODY_PLAIN] = {SYS_GLES3_PLAIN, SYS_GLES3_PLAIN_SOLID},
        [SYS_BODY_PROGRAM] = {SYS_GLES3_COMBINER, SYS_GLES3_COMBINER_SOLID},
        [SYS_BODY_GLYPH] = {SYS_GLES3_GLYPH, SYS_GLES3_GLYPH},
        [SYS_BODY_FXAA] = {SYS_GLES3_FXAA, SYS_GLES3_FXAA},
        [SYS_BODY_FLAT] = {SYS_GLES3_FLAT, SYS_GLES3_FLAT}};
    const bool solid = Sys_GpuKeepsAll(plan);
    /* The lit programs of each role: for the plain combiners, then for a combiner program. */
    static const SysGles3Program lit[SYS_ROLES][2][2] = {
        [SYS_ROLE_WALL] = {{SYS_GLES3_LIT_WALL, SYS_GLES3_LIT_WALL_SOLID},
                           {SYS_GLES3_LIT_COMBINER_WALL, SYS_GLES3_LIT_COMBINER_WALL_SOLID}},
        [SYS_ROLE_BODY] = {{SYS_GLES3_LIT_BODY, SYS_GLES3_LIT_BODY_SOLID},
                           {SYS_GLES3_LIT_COMBINER_BODY, SYS_GLES3_LIT_COMBINER_BODY_SOLID}},
        [SYS_ROLE_WEAPON] = {{SYS_GLES3_LIT_WEAPON, SYS_GLES3_LIT_WEAPON_SOLID},
                             {SYS_GLES3_LIT_COMBINER_WEAPON, SYS_GLES3_LIT_COMBINER_WEAPON_SOLID}},
        [SYS_ROLE_LOOSE] = {{SYS_GLES3_LIT, SYS_GLES3_LIT_SOLID}, {SYS_GLES3_LIT_COMBINER, SYS_GLES3_LIT_COMBINER_SOLID}},
        [SYS_ROLE_PREVIEW] = {{SYS_GLES3_LIT_PREVIEW, SYS_GLES3_LIT_PREVIEW_SOLID},
            {SYS_GLES3_LIT_COMBINER_PREVIEW, SYS_GLES3_LIT_COMBINER_PREVIEW_SOLID}},
        [SYS_ROLE_RIG] = {{SYS_GLES3_LIT_RIG, SYS_GLES3_LIT_RIG_SOLID},
            {SYS_GLES3_LIT_COMBINER_RIG, SYS_GLES3_LIT_COMBINER_RIG_SOLID}},
        [SYS_ROLE_RIG_WEAPON] = {{SYS_GLES3_LIT_RIG_WEAPON, SYS_GLES3_LIT_RIG_WEAPON_SOLID},
            {SYS_GLES3_LIT_COMBINER_RIG_WEAPON, SYS_GLES3_LIT_COMBINER_RIG_WEAPON_SOLID}},
        [SYS_ROLE_SELF] = {{SYS_GLES3_LIT_SELF, SYS_GLES3_LIT_SELF_SOLID},
            {SYS_GLES3_LIT_COMBINER_SELF, SYS_GLES3_LIT_COMBINER_SELF_SOLID}},
        [SYS_ROLE_THING] = {{SYS_GLES3_LIT_THING, SYS_GLES3_LIT_THING_SOLID},
            {SYS_GLES3_LIT_COMBINER_THING, SYS_GLES3_LIT_COMBINER_THING_SOLID}},
        [SYS_ROLE_QUIET_WALL] = {{SYS_GLES3_QUIET_WALL, SYS_GLES3_QUIET_WALL_SOLID},
                                 {SYS_GLES3_QUIET_WALL, SYS_GLES3_QUIET_WALL_SOLID}}};
    if (lights) {
        const size_t program = plan->state.combiner_mode > R_COMBINER_DECAL ? 1 : 0;
        return lit[plan->role][program][solid ? 1 : 0];
    }
    return programs[Sys_GpuBodyOf(plan, NULL)][solid ? 1 : 0];
}

#endif
