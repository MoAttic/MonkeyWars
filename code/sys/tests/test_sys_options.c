/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The malformed command lines sys/sys_options.h refuses, and run line values that must never reach the archive: a too
 * long one, a refused one and the frame caps of a 984 Hz and a 37 Hz run. */
#include "motech/engine.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "sys/sys_options.h"
#include "test_check.h"

#include <string.h>

static char error[256];

static bool parse(SysOptions *options, int argc, char **argv) {
    error[0] = '\0';
    return Sys_OptionsParse(argc, argv, options, error, sizeof error);
}

static const char *value_of(MoTechCvarRegistry *cvars, const char *name) {
    const MoTechCvar *cvar = motech_cvar_find(cvars, name);
    Test_Check(cvar != nullptr, name);
    return cvar->string;
}

static bool apply(MoTechEngine *engine, char *name, char *value) {
    char *argv[] = {"mw", "+set", name, value};
    SysOptions options;
    Test_Check(parse(&options, 4, argv), "the item parses");
    return Sys_OptionsApply(engine, &options, error, sizeof error);
}

int main(void) {
    SysOptions options;
    char *hole[] = {"mw", nullptr};
    Test_Check(!parse(&options, 2, hole) && strstr(error, "missing"), "a missing argument");
    char *empty_rom[] = {"mw", "--rom", ""};
    Test_Check(!parse(&options, 3, empty_rom) && !options.rom, "an empty ROM path");
    char *empty_dir[] = {"mw", "--user-dir", ""};
    Test_Check(!parse(&options, 3, empty_dir) && !options.user_dir, "an empty user folder");
    Test_Check(parse(&options, 0, hole) && !options.item_count, "no arguments at all");

    char *joined[] = {"mw", "--rom=a.z64", "--user-dir=u", "--portable", "+quit"};
    Test_Check(parse(&options, 5, joined) && !strcmp(options.rom, "a.z64") && !strcmp(options.user_dir, "u") &&
                   options.portable && options.quit,
               "the joined forms, --portable and +quit");
    char *bare[] = {"mw", "a.z64"};
    Test_Check(!parse(&options, 2, bare) && strstr(error, "the ROM is passed with --rom PATH"), "a bare ROM path");
    static char *const retired[] = {"--capture",   "--window",        "--retrace",      "--bogus",
                                    "--no-dialog", "--offscreen",     "--fps-unlock",   "--pak",
                                    "--cpak",      "--verify-assets", "--extract-only"};
    for (size_t i = 0; i < sizeof retired / sizeof retired[0]; ++i) {
        char *argv[] = {"mw", retired[i], "off"};
        Test_Check(!parse(&options, 3, argv) && strstr(error, retired[i]), "a retired flag is refused");
    }

    static char *many[1 + 2 * (SYS_RUN_ITEMS + 1)];
    many[0] = "mw";
    for (size_t i = 0; i <= SYS_RUN_ITEMS; ++i) {
        many[1 + 2 * i] = "+exec";
        many[2 + 2 * i] = "a.cfg";
    }
    Test_Check(parse(&options, 1 + 2 * SYS_RUN_ITEMS, many) && options.item_count == SYS_RUN_ITEMS, "the most items");
    Test_Check(!parse(&options, 3 + 2 * SYS_RUN_ITEMS, many) && strstr(error, "too many"), "one too many");

    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "engine");
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    Test_Check(Sys_CvarsRegister(cvars) == MOTECH_OK, "cvars register");

    static char long_name[400];
    memset(long_name, 'a', sizeof long_name - 1);
    static char *const bad_names[] = {long_name, "a\" ; quit ; \"", "a\nquit"};
    for (size_t i = 0; i < sizeof bad_names / sizeof bad_names[0]; ++i) {
        char *argv[] = {"mw", "+exec", bad_names[i]};
        Test_Check(parse(&options, 3, argv) && !Sys_OptionsApply(engine, &options, error, sizeof error) &&
                       strstr(error, "script name"),
                   "a script name that would not run as given");
    }

    static char long_value[200];
    memset(long_value, 'p', sizeof long_value - 1);
    Test_Check(!apply(engine, "in_pak4", long_value) && strstr(error, "too long"), "a value too long to remember");
    Test_Check(!strcmp(value_of(cvars, "in_pak4"), ""), "leaves the cvar as it was");

    /* A refused item remembers nothing, so release keeps what the player picks afterwards. */
    Test_Check(!apply(engine, "r_fullscreen", "9"), "a refused value");
    Test_Check(motech_cvar_set(cvars, "r_fullscreen", "1") == MOTECH_OK, "the player picks borderless");
    Sys_OptionsRelease(cvars);
    Test_Check(!strcmp(value_of(cvars, "r_fullscreen"), "1"), "the pick stays");

    static char *const caps[] = {"984", "37"};
    const char *before = value_of(cvars, "r_fpsCap");
    char archived[32];
    Test_Check(strlen(before) < sizeof archived, "the archived cap fits");
    memcpy(archived, before, strlen(before) + 1);
    for (size_t i = 0; i < 2; ++i) {
        Test_Check(apply(engine, "r_fpsCap", caps[i]) && !strcmp(value_of(cvars, "r_fpsCap"), caps[i]), "the cap applies");
    }
    Sys_OptionsRelease(cvars);
    Test_Check(!strcmp(value_of(cvars, "r_fpsCap"), archived), "release puts the first value back");

    motech_engine_destroy(engine);
    return 0;
}
