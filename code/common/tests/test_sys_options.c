/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The command line: options parse or are refused by name, the run line applies for this run only, and release puts the
 * archived values back unless the player changed them since. */
#include "motech/engine.h"
#include "sys/sys_cvars.h"
#include "sys/sys_options.h"
#include "test_check.h"

#include <string.h>

/**
 * Parses a fixed argument list.
 *
 * @param options Receives the options.
 * @param error Receives the refusal line.
 * @param count Argument count.
 * @param arguments Arguments, the program name first.
 * @return True when every word was understood.
 */
static bool parse(SysOptions *options, char *error, int count, char *const *arguments) {
    return Sys_OptionsParse(count, (char **)arguments, options, error, 256);
}

/**
 * Runs the command line checks.
 *
 * @return Zero when every check held.
 */
int main(void) {
    SysOptions options;
    char error[256] = "";

    char *good[] = {"mw", "--window", "800x600", "--pak", "off", "--offscreen", "--fps-unlock", "+set", "r_fov", "90",
                    "+exec", "autoexec.cfg", "--rom=game.z64"};
    Test_Check(parse(&options, error, 13, good) && options.window_width == 800 && options.window_height == 600 &&
                   !strcmp(options.pak, "off") && options.offscreen && options.fps_unlock && options.item_count == 2 &&
                   !options.items[0].exec && !strcmp(options.items[0].name, "r_fov") &&
                   !strcmp(options.items[0].value, "90") && options.items[1].exec &&
                   !strcmp(options.items[1].name, "autoexec.cfg") && !strcmp(options.rom, "game.z64"),
               "a full command line parses");

    char *unknown[] = {"mw", "--bogus"};
    Test_Check(!parse(&options, error, 2, unknown) && strstr(error, "--bogus"), "an unknown option is refused by name");
    char *bare[] = {"mw", "game.z64"};
    Test_Check(!parse(&options, error, 2, bare) && strstr(error, "--rom"), "a bare word is refused and points to --rom");
    char *short_set[] = {"mw", "+set", "r_fov"};
    Test_Check(!parse(&options, error, 3, short_set) && strstr(error, "+set"), "a +set without a value is refused");
    char *bad_window[] = {"mw", "--window", "800"};
    Test_Check(!parse(&options, error, 3, bad_window) && strstr(error, "WIDTHxHEIGHT"), "a window without a height is refused");
    char *bad_pak[] = {"mw", "--pak", "maybe"};
    Test_Check(!parse(&options, error, 3, bad_pak) && strstr(error, "on or off"), "a pak value other than on or off is refused");
    char *removed[] = {"mw", "--retrace", "10"};
    Test_Check(!parse(&options, error, 3, removed), "the retrace option no longer exists");
    char *help[] = {"mw", "--help"};
    Test_Check(parse(&options, error, 2, help) && options.help, "help parses");

    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "engine");
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    Test_Check(Sys_CvarsRegister(cvars) == MOTECH_OK, "cvars register");

    char *run[] = {"mw", "--window", "1024x768", "--pak", "off", "+set", "r_fov", "90"};
    Test_Check(parse(&options, error, 8, run) && Sys_OptionsApply(engine, &options, error, sizeof error), "the run line applies");
    int value = 0;
    Test_Check(Sys_CvarInt(cvars, SYS_CVAR_WINDOW_WIDTH, &value) == MOTECH_OK && value == 1024 &&
                   Sys_CvarInt(cvars, SYS_CVAR_EXPANSION_PAK, &value) == MOTECH_OK && value == 0 &&
                   Sys_CvarInt(cvars, "r_fov", &value) == MOTECH_OK && value == 90,
               "the flags and +set values are in force");

    Test_Check(motech_cvar_set(cvars, "r_fov", "100") == MOTECH_OK, "the player changes r_fov after the run line");
    Sys_OptionsRelease(cvars);
    Test_Check(Sys_CvarInt(cvars, SYS_CVAR_WINDOW_WIDTH, &value) == MOTECH_OK && value == 640 &&
                   Sys_CvarInt(cvars, SYS_CVAR_EXPANSION_PAK, &value) == MOTECH_OK && value == 1,
               "release puts the archived values back");
    Test_Check(Sys_CvarInt(cvars, "r_fov", &value) == MOTECH_OK && value == 100, "release keeps a value the player chose");

    char *missing[] = {"mw", "+set", "r_nope", "1"};
    Test_Check(parse(&options, error, 4, missing) && !Sys_OptionsApply(engine, &options, error, sizeof error) &&
                   strstr(error, "r_nope"),
               "an unknown variable is refused by name");
    char *refused[] = {"mw", "+set", "r_fullscreen", "9"};
    Test_Check(parse(&options, error, 4, refused) && !Sys_OptionsApply(engine, &options, error, sizeof error) &&
                   strstr(error, "r_fullscreen"),
               "a value the cvar refuses is named");
    Sys_OptionsRelease(cvars);

    motech_engine_destroy(engine);
    return 0;
}
