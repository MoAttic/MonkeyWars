/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Which mesh program of the OpenGL ES 3.0 device a draw runs. It needs no GPU.
 *
 *   rules                      checks the choice
 *   texts <folder> <folder>    joins each program of the first folder's shader bodies as the driver gets it, into the second
 */
#include "sys/sys_gles3_program.h"
#include "test_check.h"

#include <string.h>

static const char *const names[SYS_GLES3_PROGRAMS] = {
    [SYS_GLES3_PLAIN] = "plain",       [SYS_GLES3_PLAIN_SOLID] = "plain_solid",
    [SYS_GLES3_COMBINER] = "combiner", [SYS_GLES3_COMBINER_SOLID] = "combiner_solid",
    [SYS_GLES3_GLYPH] = "glyph",       [SYS_GLES3_FXAA] = "fxaa",         [SYS_GLES3_LIT] = "lit",
    [SYS_GLES3_LIT_SOLID] = "lit_solid", [SYS_GLES3_LIT_COMBINER] = "lit_combiner",
    [SYS_GLES3_LIT_COMBINER_SOLID] = "lit_combiner_solid", [SYS_GLES3_QUIET_WALL] = "quiet_wall",
    [SYS_GLES3_LIT_WALL] = "lit_wall",
    [SYS_GLES3_LIT_WALL_SOLID] = "lit_wall_solid",
    [SYS_GLES3_LIT_COMBINER_WALL] = "lit_combiner_wall",
    [SYS_GLES3_LIT_COMBINER_WALL_SOLID] = "lit_combiner_wall_solid",
    [SYS_GLES3_LIT_BODY] = "lit_body",
    [SYS_GLES3_LIT_BODY_SOLID] = "lit_body_solid",
    [SYS_GLES3_LIT_COMBINER_BODY] = "lit_combiner_body",
    [SYS_GLES3_LIT_COMBINER_BODY_SOLID] = "lit_combiner_body_solid",
    [SYS_GLES3_LIT_WEAPON] = "lit_weapon",
    [SYS_GLES3_LIT_WEAPON_SOLID] = "lit_weapon_solid",
    [SYS_GLES3_LIT_COMBINER_WEAPON] = "lit_combiner_weapon",
    [SYS_GLES3_LIT_COMBINER_WEAPON_SOLID] = "lit_combiner_weapon_solid",
    [SYS_GLES3_LIT_PREVIEW] = "lit_preview",
    [SYS_GLES3_LIT_PREVIEW_SOLID] = "lit_preview_solid",
    [SYS_GLES3_LIT_COMBINER_PREVIEW] = "lit_combiner_preview",
    [SYS_GLES3_LIT_COMBINER_PREVIEW_SOLID] = "lit_combiner_preview_solid",
    [SYS_GLES3_LIT_RIG] = "lit_rig",
    [SYS_GLES3_LIT_RIG_SOLID] = "lit_rig_solid",
    [SYS_GLES3_LIT_COMBINER_RIG] = "lit_combiner_rig",
    [SYS_GLES3_LIT_COMBINER_RIG_SOLID] = "lit_combiner_rig_solid",
    [SYS_GLES3_LIT_RIG_WEAPON] = "lit_rig_weapon",
    [SYS_GLES3_LIT_RIG_WEAPON_SOLID] = "lit_rig_weapon_solid",
    [SYS_GLES3_LIT_COMBINER_RIG_WEAPON] = "lit_combiner_rig_weapon",
    [SYS_GLES3_LIT_COMBINER_RIG_WEAPON_SOLID] = "lit_combiner_rig_weapon_solid",
    [SYS_GLES3_LIT_SELF] = "lit_self",
    [SYS_GLES3_LIT_SELF_SOLID] = "lit_self_solid",
    [SYS_GLES3_LIT_COMBINER_SELF] = "lit_combiner_self",
    [SYS_GLES3_LIT_COMBINER_SELF_SOLID] = "lit_combiner_self_solid",
    [SYS_GLES3_LIT_THING] = "lit_thing",
    [SYS_GLES3_LIT_THING_SOLID] = "lit_thing_solid",
    [SYS_GLES3_LIT_COMBINER_THING] = "lit_combiner_thing",
    [SYS_GLES3_LIT_COMBINER_THING_SOLID] = "lit_combiner_thing_solid",
    [SYS_GLES3_QUIET_WALL_SOLID] = "quiet_wall_solid", [SYS_GLES3_FLAT] = "flat"};

/** The program of a draw with a combiner, an alpha compare and lights of a shadow tier, or none. */
static SysGles3Program program_of(uint32_t combiner, uint32_t compare, const R_LightSet *lights) {
    const Sys_GpuBatchPlan plan = {.state = {.combiner_mode = combiner, .alpha_compare = compare},
                                   .role = lights ? SYS_ROLE_LOOSE : SYS_ROLE_NONE};
    return Sys_Gles3ProgramOf(&plan, lights);
}

static void rules(void) {
    static const uint32_t none = R_ALPHA_COMPARE_NONE, drops = R_ALPHA_COMPARE_NONE + 1;
    Test_Check(program_of(R_COMBINER_MODULATE, none, nullptr) == SYS_GLES3_FLAT, "a simple draw runs the flat program");
    Test_Check(program_of(R_COMBINER_MODULATE, drops, nullptr) == SYS_GLES3_PLAIN, "an alpha compare needs the plain program");
    Test_Check(program_of(R_COMBINER_DECAL, none, nullptr) == SYS_GLES3_PLAIN_SOLID, "a decal keeps every pixel");
    Test_Check(program_of(R_COMBINER_GUEST, none, nullptr) == SYS_GLES3_COMBINER_SOLID, "a combiner that keeps every pixel");
    Test_Check(program_of(R_COMBINER_GUEST, drops, nullptr) == SYS_GLES3_COMBINER, "a combiner that drops pixels");
    Test_Check(program_of(R_COMBINER_GLYPH, none, nullptr) == SYS_GLES3_GLYPH, "a glyph");
    Test_Check(program_of(R_COMBINER_FXAA, none, nullptr) == SYS_GLES3_FXAA, "the edge smoothing");
    for (uint32_t tier = R_SHADOW_OFF; tier < R_SHADOW_LEVELS; ++tier) {
        const R_LightSet lights = {.shadow_quality = tier};
        Test_Check(program_of(R_COMBINER_MODULATE, none, &lights) == SYS_GLES3_LIT_SOLID, "a lit wall keeps every pixel");
        Test_Check(program_of(R_COMBINER_MODULATE, drops, &lights) == SYS_GLES3_LIT, "a lit fence drops pixels");
        Test_Check(program_of(R_COMBINER_GUEST, none, &lights) == SYS_GLES3_LIT_COMBINER_SOLID,
                   "a lit wall with a combiner keeps every pixel");
        Test_Check(program_of(R_COMBINER_GUEST, drops, &lights) == SYS_GLES3_LIT_COMBINER,
                   "a lit fence with a combiner drops pixels");
    }
    Sys_GpuBatchPlan soft = {.state = {.combiner_mode = R_COMBINER_MODULATE, .soft = 1.0f}};
    Test_Check(Sys_Gles3ProgramOf(&soft, nullptr) == SYS_GLES3_PLAIN_SOLID, "smoke reads the scene depth in the plain program");
    const R_LightSet level = {.linear = true};
    Sys_GpuBatchPlan wall = {.state = {.combiner_mode = R_COMBINER_GUEST}, .role = SYS_ROLE_QUIET_WALL};
    Test_Check(Sys_Gles3ProgramOf(&wall, &level) == SYS_GLES3_QUIET_WALL_SOLID, "a wall that no light reaches");
    wall.state.alpha_compare = drops;
    Test_Check(Sys_Gles3ProgramOf(&wall, &level) == SYS_GLES3_QUIET_WALL, "a grate that no light reaches drops pixels");
    wall.role = SYS_ROLE_WALL;
    Test_Check(Sys_Gles3ProgramOf(&wall, &level) == SYS_GLES3_LIT_COMBINER_WALL, "a lit grate of a level");
    wall.state = (R_DrawState){.combiner_mode = R_COMBINER_MODULATE};
    Test_Check(Sys_Gles3ProgramOf(&wall, &level) == SYS_GLES3_LIT_WALL_SOLID, "a lit wall of a level");
    wall.role = SYS_ROLE_BODY;
    Test_Check(Sys_Gles3ProgramOf(&wall, &level) == SYS_GLES3_LIT_BODY_SOLID, "a body of a level");
    wall.role = SYS_ROLE_WEAPON;
    Test_Check(Sys_Gles3ProgramOf(&wall, &level) == SYS_GLES3_LIT_WEAPON_SOLID, "the weapon in the hand");
    /* No lit draw runs a program that holds every role, and no two kinds of draw share one. */
    bool taken[SYS_GLES3_PROGRAMS] = {false};
    for (int role = SYS_ROLE_NONE + 1; role < SYS_ROLES; ++role)
        for (int kind = 0; kind < 4; ++kind) {
            const Sys_GpuBatchPlan draw = {.state = {.combiner_mode = kind & 1 ? R_COMBINER_GUEST : R_COMBINER_MODULATE,
                                                     .alpha_compare = kind & 2 ? drops : none},
                                           .role = (Sys_GpuRole)role};
            const SysGles3Program program = Sys_Gles3ProgramOf(&draw, &level);
            const char *const head = Sys_Gles3Head(program);
            Test_Check(strstr(head, "RW_ROLE ") != nullptr || strstr(head, "RW_VARIANT 8") != nullptr, "a lit program names its role");
            Test_Check((strstr(head, "RW_KEEPS_ALL") != nullptr) == ((kind & 2) == 0), "and keeps every pixel when the draw does");
            Test_Check(!taken[program] || role == SYS_ROLE_QUIET_WALL, "one program for each kind of draw");
            taken[program] = true;
        }
    for (int program = 0; program < SYS_GLES3_PROGRAMS; ++program)
        Test_Check(strncmp(Sys_Gles3Head((SysGles3Program)program), SYS_GLES3_VERSION, strlen(SYS_GLES3_VERSION)) == 0,
                   "the version line stands first");
}

/** Writes a head and a shader body into a file. */
static void join(const char *head, const char *from, const char *body, const char *to, const char *name) {
    char path[4096], chunk[4096];
    Test_Check(snprintf(path, sizeof path, "%s/%s.glsl", from, body) < (int)sizeof path, "the path of a body fits");
    FILE *in = fopen(path, "rb");
    Test_Check(in != nullptr, path);
    Test_Check(snprintf(path, sizeof path, "%s/%s.glsl", to, name) < (int)sizeof path, "the path of a text fits");
    FILE *out = fopen(path, "wb");
    Test_Check(out != nullptr && fputs(head, out) >= 0, path);
    for (size_t got = fread(chunk, 1, sizeof chunk, in); got; got = fread(chunk, 1, sizeof chunk, in))
        Test_Check(fwrite(chunk, 1, got, out) == got, "the text is written");
    Test_Check(!ferror(in) && fclose(in) == 0 && fclose(out) == 0, "the text is stored");
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "rules") == 0) {
        rules();
        return EXIT_SUCCESS;
    }
    Test_Check(argc == 4 && strcmp(argv[1], "texts") == 0, "usage: rules | texts <folder> <folder>");
    for (int program = 0; program < SYS_GLES3_PROGRAMS; ++program)
        join(Sys_Gles3Head((SysGles3Program)program), argv[2], "triangle_frag", argv[3], names[program]);
    static const char *const others[] = {"triangle_vert", "shadow_vert", "shadow_frag"};
    for (size_t i = 0; i < sizeof others / sizeof *others; ++i)
        join(SYS_GLES3_VERSION, argv[2], others[i], argv[3], others[i]);
    return EXIT_SUCCESS;
}
