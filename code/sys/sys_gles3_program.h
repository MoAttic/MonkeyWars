/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The mesh programs of the OpenGL ES 3.0 device and which one a draw runs. Each row names the defines of triangle.frag
 * for one kind of draw, and MoTech makes the programs of the rows (motech/shader_set.h): one with a discard and one without, so
 * a phone GPU skips the pixels behind a draw that keeps all of its own. Every program is made when the device opens, so no
 * frame waits for the driver to compile one.
 */
#ifndef SYS_GLES3_PROGRAM_H
#define SYS_GLES3_PROGRAM_H

#include "motech/shader_set.h"
#include "sys_gpu_body.h"

/** The kinds of draw. LIT without a role is a draw that no level lights. */
typedef enum SysGles3Row {
    SYS_GLES3_PLAIN = 0,
    SYS_GLES3_COMBINER,
    SYS_GLES3_GLYPH,
    SYS_GLES3_FXAA,
    SYS_GLES3_LIT,
    SYS_GLES3_LIT_COMBINER,
    SYS_GLES3_LIT_WALL,
    SYS_GLES3_LIT_COMBINER_WALL,
    SYS_GLES3_LIT_BODY,
    SYS_GLES3_LIT_COMBINER_BODY,
    SYS_GLES3_LIT_WEAPON,
    SYS_GLES3_LIT_COMBINER_WEAPON,
    SYS_GLES3_LIT_PREVIEW,
    SYS_GLES3_LIT_COMBINER_PREVIEW,
    SYS_GLES3_LIT_RIG,
    SYS_GLES3_LIT_COMBINER_RIG,
    SYS_GLES3_LIT_RIG_WEAPON,
    SYS_GLES3_LIT_COMBINER_RIG_WEAPON,
    SYS_GLES3_LIT_SELF,
    SYS_GLES3_LIT_COMBINER_SELF,
    SYS_GLES3_LIT_THING,
    SYS_GLES3_LIT_COMBINER_THING,
    SYS_GLES3_QUIET_WALL,
    SYS_GLES3_FLAT,
    SYS_GLES3_ROWS
} SysGles3Row;

/* The numbers that a program can have. Some stand for none (motech_shader_exists). */
enum { SYS_GLES3_PROGRAMS = SYS_GLES3_ROWS * MOTECH_SHADER_ROW_PROGRAMS, SYS_GLES3_HEAD_BYTES = 128 };

/** The version line of every text, which a driver wants before anything else, and the line of a text with no discard. */
#define SYS_GLES3_VERSION "#version 300 es\n"
#define SYS_GLES3_KEEPS_ALL "#define RW_KEEPS_ALL 1\n"

/**
 * Gives the mesh programs. Every lit one reads four texels for a shadow edge, which triangle.frag takes by itself.
 * @return The set, whose rows are those of SysGles3Row.
 */
static inline const MoTechShaderSet *Sys_Gles3Programs(void) {
    static const MoTechShaderRow rows[SYS_GLES3_ROWS] = {
        [SYS_GLES3_PLAIN] = {"#define RW_VARIANT 1\n", true},
        [SYS_GLES3_COMBINER] = {"#define RW_VARIANT 4\n", true},
        [SYS_GLES3_GLYPH] = {"#define RW_VARIANT 2\n", false},
        [SYS_GLES3_FXAA] = {"#define RW_VARIANT 5\n", false},
        [SYS_GLES3_LIT] = {"#define RW_VARIANT 3\n#define RW_ROLE 4\n", true},
        [SYS_GLES3_LIT_COMBINER] = {"#define RW_VARIANT 7\n#define RW_ROLE 4\n", true},
        [SYS_GLES3_LIT_WALL] = {"#define RW_VARIANT 3\n#define RW_ROLE 1\n", true},
        [SYS_GLES3_LIT_COMBINER_WALL] = {"#define RW_VARIANT 7\n#define RW_ROLE 1\n", true},
        [SYS_GLES3_LIT_BODY] = {"#define RW_VARIANT 3\n#define RW_ROLE 2\n", true},
        [SYS_GLES3_LIT_COMBINER_BODY] = {"#define RW_VARIANT 7\n#define RW_ROLE 2\n", true},
        [SYS_GLES3_LIT_WEAPON] = {"#define RW_VARIANT 3\n#define RW_ROLE 3\n", true},
        [SYS_GLES3_LIT_COMBINER_WEAPON] = {"#define RW_VARIANT 7\n#define RW_ROLE 3\n", true},
        [SYS_GLES3_LIT_PREVIEW] = {"#define RW_VARIANT 3\n#define RW_ROLE 5\n", true},
        [SYS_GLES3_LIT_COMBINER_PREVIEW] = {"#define RW_VARIANT 7\n#define RW_ROLE 5\n", true},
        [SYS_GLES3_LIT_RIG] = {"#define RW_VARIANT 3\n#define RW_ROLE 6\n", true},
        [SYS_GLES3_LIT_COMBINER_RIG] = {"#define RW_VARIANT 7\n#define RW_ROLE 6\n", true},
        [SYS_GLES3_LIT_RIG_WEAPON] = {"#define RW_VARIANT 3\n#define RW_ROLE 9\n", true},
        [SYS_GLES3_LIT_COMBINER_RIG_WEAPON] = {"#define RW_VARIANT 7\n#define RW_ROLE 9\n", true},
        [SYS_GLES3_LIT_SELF] = {"#define RW_VARIANT 3\n#define RW_ROLE 7\n", true},
        [SYS_GLES3_LIT_COMBINER_SELF] = {"#define RW_VARIANT 7\n#define RW_ROLE 7\n", true},
        [SYS_GLES3_LIT_THING] = {"#define RW_VARIANT 3\n#define RW_ROLE 8\n", true},
        [SYS_GLES3_LIT_COMBINER_THING] = {"#define RW_VARIANT 7\n#define RW_ROLE 8\n", true},
        [SYS_GLES3_QUIET_WALL] = {"#define RW_VARIANT 8\n", true},
        [SYS_GLES3_FLAT] = {"#define RW_VARIANT 6\n", false}};
    static const MoTechShaderSet set = {
        .version = SYS_GLES3_VERSION, .keeps_all = SYS_GLES3_KEEPS_ALL, .rows = rows, .row_count = SYS_GLES3_ROWS};
    return &set;
}

/**
 * Picks the row of a draw. Every lit draw has a role, and each role has lit programs of its own. A program that took any of them
 * would hold more values than a phone GPU has registers.
 * @param plan Plan of the batch, with a role when it is lit.
 * @param lights The lights of the pass, or NULL when it is not lit.
 * @return The row.
 */
static inline SysGles3Row Sys_Gles3RowOf(const Sys_GpuBatchPlan *plan, const R_LightSet *lights) {
    /* The row of each body without lights. */
    static const SysGles3Row unlit[MOTECH_FRAGMENT_BODIES] = {
        [MOTECH_FRAGMENT_PLAIN] = SYS_GLES3_PLAIN,
        [MOTECH_FRAGMENT_COMBINER] = SYS_GLES3_COMBINER,
        [MOTECH_FRAGMENT_GLYPH] = SYS_GLES3_GLYPH,
        [MOTECH_FRAGMENT_SMOOTHING] = SYS_GLES3_FXAA,
        [MOTECH_FRAGMENT_FLAT] = SYS_GLES3_FLAT};
    /* The lit rows of each role: for the plain combiners, then for a combiner program. */
    static const SysGles3Row lit[SYS_ROLES][2] = {
        [SYS_ROLE_WALL] = {SYS_GLES3_LIT_WALL, SYS_GLES3_LIT_COMBINER_WALL},
        [SYS_ROLE_BODY] = {SYS_GLES3_LIT_BODY, SYS_GLES3_LIT_COMBINER_BODY},
        [SYS_ROLE_WEAPON] = {SYS_GLES3_LIT_WEAPON, SYS_GLES3_LIT_COMBINER_WEAPON},
        [SYS_ROLE_LOOSE] = {SYS_GLES3_LIT, SYS_GLES3_LIT_COMBINER},
        [SYS_ROLE_PREVIEW] = {SYS_GLES3_LIT_PREVIEW, SYS_GLES3_LIT_COMBINER_PREVIEW},
        [SYS_ROLE_RIG] = {SYS_GLES3_LIT_RIG, SYS_GLES3_LIT_COMBINER_RIG},
        [SYS_ROLE_RIG_WEAPON] = {SYS_GLES3_LIT_RIG_WEAPON, SYS_GLES3_LIT_COMBINER_RIG_WEAPON},
        [SYS_ROLE_SELF] = {SYS_GLES3_LIT_SELF, SYS_GLES3_LIT_COMBINER_SELF},
        [SYS_ROLE_THING] = {SYS_GLES3_LIT_THING, SYS_GLES3_LIT_COMBINER_THING},
        [SYS_ROLE_QUIET_WALL] = {SYS_GLES3_QUIET_WALL, SYS_GLES3_QUIET_WALL}};
    if (lights)
        return lit[plan->role][plan->state.combiner_mode > R_COMBINER_DECAL ? 1 : 0];
    return unlit[Sys_GpuBodyOf(plan, NULL)];
}

/**
 * Picks the program of a draw.
 * @param plan Plan of the batch, with a role when it is lit.
 * @param lights The lights of the pass, or NULL when it is not lit.
 * @return The number of the program, under SYS_GLES3_PROGRAMS.
 */
static inline size_t Sys_Gles3ProgramOf(const Sys_GpuBatchPlan *plan, const R_LightSet *lights) {
    return motech_shader_program(Sys_Gles3Programs(), Sys_Gles3RowOf(plan, lights), Sys_GpuKeepsAll(plan));
}

#endif
