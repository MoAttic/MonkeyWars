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

static const char *const names[SYS_GLES3_ROWS] = {
    [SYS_GLES3_PLAIN] = "plain",
    [SYS_GLES3_COMBINER] = "combiner",
    [SYS_GLES3_GLYPH] = "glyph",
    [SYS_GLES3_FXAA] = "fxaa",
    [SYS_GLES3_LIT] = "lit",
    [SYS_GLES3_LIT_COMBINER] = "lit_combiner",
    [SYS_GLES3_LIT_WALL] = "lit_wall",
    [SYS_GLES3_LIT_COMBINER_WALL] = "lit_combiner_wall",
    [SYS_GLES3_LIT_BODY] = "lit_body",
    [SYS_GLES3_LIT_COMBINER_BODY] = "lit_combiner_body",
    [SYS_GLES3_LIT_WEAPON] = "lit_weapon",
    [SYS_GLES3_LIT_COMBINER_WEAPON] = "lit_combiner_weapon",
    [SYS_GLES3_LIT_PREVIEW] = "lit_preview",
    [SYS_GLES3_LIT_COMBINER_PREVIEW] = "lit_combiner_preview",
    [SYS_GLES3_LIT_RIG] = "lit_rig",
    [SYS_GLES3_LIT_COMBINER_RIG] = "lit_combiner_rig",
    [SYS_GLES3_LIT_RIG_WEAPON] = "lit_rig_weapon",
    [SYS_GLES3_LIT_COMBINER_RIG_WEAPON] = "lit_combiner_rig_weapon",
    [SYS_GLES3_LIT_SELF] = "lit_self",
    [SYS_GLES3_LIT_COMBINER_SELF] = "lit_combiner_self",
    [SYS_GLES3_LIT_THING] = "lit_thing",
    [SYS_GLES3_LIT_COMBINER_THING] = "lit_combiner_thing",
    [SYS_GLES3_QUIET_WALL] = "quiet_wall",
    [SYS_GLES3_FLAT] = "flat",
};

/** The number of the program of a row, for a draw that drops pixels or for one that keeps them all. */
static size_t dropping(SysGles3Row row) { return motech_shader_program(Sys_Gles3Programs(), row, false); }
static size_t keeping(SysGles3Row row) { return motech_shader_program(Sys_Gles3Programs(), row, true); }

/** The lines before the text of a program. */
static const char *head_of(size_t program) {
    static char head[SYS_GLES3_HEAD_BYTES];
    Test_Check(motech_shader_head(Sys_Gles3Programs(), program, head, sizeof head) == MOTECH_OK, "a head fits its buffer");
    return head;
}

/** The program of a draw with a combiner, an alpha compare and lights of a shadow tier, or none. */
static size_t program_of(uint32_t combiner, uint32_t compare, const R_LightSet *lights) {
    const Sys_GpuBatchPlan plan = {.state = {.combiner_mode = combiner, .alpha_compare = compare},
                                   .role = lights ? SYS_ROLE_LOOSE : SYS_ROLE_NONE};
    return Sys_Gles3ProgramOf(&plan, lights);
}

static void rules(void) {
    static const uint32_t none = R_ALPHA_COMPARE_NONE, drops = R_ALPHA_COMPARE_NONE + 1;
    Test_Check(program_of(R_COMBINER_MODULATE, none, nullptr) == dropping(SYS_GLES3_FLAT), "a simple draw runs the flat program");
    Test_Check(program_of(R_COMBINER_MODULATE, drops, nullptr) == dropping(SYS_GLES3_PLAIN), "an alpha compare needs the plain program");
    Test_Check(program_of(R_COMBINER_DECAL, none, nullptr) == keeping(SYS_GLES3_PLAIN), "a decal keeps every pixel");
    Test_Check(program_of(R_COMBINER_GUEST, none, nullptr) == keeping(SYS_GLES3_COMBINER), "a combiner that keeps every pixel");
    Test_Check(program_of(R_COMBINER_GUEST, drops, nullptr) == dropping(SYS_GLES3_COMBINER), "a combiner that drops pixels");
    Test_Check(program_of(R_COMBINER_GLYPH, none, nullptr) == dropping(SYS_GLES3_GLYPH), "a glyph");
    Test_Check(program_of(R_COMBINER_FXAA, none, nullptr) == dropping(SYS_GLES3_FXAA), "the edge smoothing");
    for (uint32_t tier = R_SHADOW_OFF; tier < R_SHADOW_LEVELS; ++tier) {
        const R_LightSet lights = {.shadow_quality = tier};
        Test_Check(program_of(R_COMBINER_MODULATE, none, &lights) == keeping(SYS_GLES3_LIT), "a lit wall keeps every pixel");
        Test_Check(program_of(R_COMBINER_MODULATE, drops, &lights) == dropping(SYS_GLES3_LIT), "a lit fence drops pixels");
        Test_Check(program_of(R_COMBINER_GUEST, none, &lights) == keeping(SYS_GLES3_LIT_COMBINER),
                   "a lit wall with a combiner keeps every pixel");
        Test_Check(program_of(R_COMBINER_GUEST, drops, &lights) == dropping(SYS_GLES3_LIT_COMBINER),
                   "a lit fence with a combiner drops pixels");
    }
    Sys_GpuBatchPlan soft = {.state = {.combiner_mode = R_COMBINER_MODULATE, .soft = 1.0f}};
    Test_Check(Sys_Gles3ProgramOf(&soft, nullptr) == keeping(SYS_GLES3_PLAIN), "smoke reads the scene depth in the plain program");
    const R_LightSet level = {.linear = true};
    Sys_GpuBatchPlan wall = {.state = {.combiner_mode = R_COMBINER_GUEST}, .role = SYS_ROLE_QUIET_WALL};
    Test_Check(Sys_Gles3ProgramOf(&wall, &level) == keeping(SYS_GLES3_QUIET_WALL), "a wall that no light reaches");
    wall.state.alpha_compare = drops;
    Test_Check(Sys_Gles3ProgramOf(&wall, &level) == dropping(SYS_GLES3_QUIET_WALL), "a grate that no light reaches drops pixels");
    wall.role = SYS_ROLE_WALL;
    Test_Check(Sys_Gles3ProgramOf(&wall, &level) == dropping(SYS_GLES3_LIT_COMBINER_WALL), "a lit grate of a level");
    wall.state = (R_DrawState){.combiner_mode = R_COMBINER_MODULATE};
    Test_Check(Sys_Gles3ProgramOf(&wall, &level) == keeping(SYS_GLES3_LIT_WALL), "a lit wall of a level");
    wall.role = SYS_ROLE_BODY;
    Test_Check(Sys_Gles3ProgramOf(&wall, &level) == keeping(SYS_GLES3_LIT_BODY), "a body of a level");
    wall.role = SYS_ROLE_WEAPON;
    Test_Check(Sys_Gles3ProgramOf(&wall, &level) == keeping(SYS_GLES3_LIT_WEAPON), "the weapon in the hand");
    /* No lit draw runs a program that holds every role, and no two kinds of draw share one. */
    bool taken[SYS_GLES3_PROGRAMS] = {false};
    for (int role = SYS_ROLE_NONE + 1; role < SYS_ROLES; ++role)
        for (int kind = 0; kind < 4; ++kind) {
            const Sys_GpuBatchPlan draw = {.state = {.combiner_mode = kind & 1 ? R_COMBINER_GUEST : R_COMBINER_MODULATE,
                                                     .alpha_compare = kind & 2 ? drops : none},
                                           .role = (Sys_GpuRole)role};
            const size_t program = Sys_Gles3ProgramOf(&draw, &level);
            const char *const head = head_of(program);
            Test_Check(strstr(head, "RW_ROLE ") != nullptr || strstr(head, "RW_VARIANT 8") != nullptr, "a lit program names its role");
            Test_Check((strstr(head, "RW_KEEPS_ALL") != nullptr) == ((kind & 2) == 0), "and keeps every pixel when the draw does");
            Test_Check(!taken[program] || role == SYS_ROLE_QUIET_WALL, "one program for each kind of draw");
            taken[program] = true;
        }
    for (size_t program = 0; program < SYS_GLES3_PROGRAMS; ++program)
        Test_Check(!motech_shader_exists(Sys_Gles3Programs(), program) ||
                       strncmp(head_of(program), SYS_GLES3_VERSION, strlen(SYS_GLES3_VERSION)) == 0,
                   "the version line stands first");
    Test_Check(motech_shader_count(Sys_Gles3Programs()) == 45, "the device opens with as many programs as its texts are tested");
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
    for (size_t program = 0; program < SYS_GLES3_PROGRAMS; ++program) {
        if (!motech_shader_exists(Sys_Gles3Programs(), program))
            continue;
        char name[64];
        const SysGles3Row row = (SysGles3Row)(program / MOTECH_SHADER_ROW_PROGRAMS);
        const bool solid = program != dropping(row);
        Test_Check(snprintf(name, sizeof name, "%s%s", names[row], solid ? "_solid" : "") < (int)sizeof name, "a name fits");
        join(head_of(program), argv[2], "triangle_frag", argv[3], name);
    }
    static const char *const others[] = {"triangle_vert", "shadow_vert", "shadow_frag"};
    for (size_t i = 0; i < sizeof others / sizeof *others; ++i)
        join(SYS_GLES3_VERSION, argv[2], others[i], argv[3], others[i]);
    return EXIT_SUCCESS;
}
