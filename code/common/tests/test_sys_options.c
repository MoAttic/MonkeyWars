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

    char *good[] = {"mw", "--portable", "--user-dir", "u", "+set", "r_fov", "90", "+exec", "autoexec.cfg", "--rom=game.z64"};
    Test_Check(parse(&options, error, 10, good) && options.portable && !strcmp(options.user_dir, "u") &&
                   options.item_count == 2 &&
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
    static const char *const removed_flags[] = {"--no-dialog", "--offscreen",    "--fps-unlock", "--window", "--pak",
                                                "--cpak",       "--verify-assets", "--extract-only"};
    for (size_t i = 0; i < sizeof removed_flags / sizeof removed_flags[0]; ++i) {
        char *bare_flag[] = {"mw", (char *)removed_flags[i]};
        char *valued_flag[] = {"mw", (char *)removed_flags[i], "800x600"};
        error[0] = '\0';
        Test_Check(!parse(&options, error, 2, bare_flag) && strstr(error, removed_flags[i]),
                   "a removed flag is refused by name");
        error[0] = '\0';
        Test_Check(!parse(&options, error, 3, valued_flag) && strstr(error, removed_flags[i]),
                   "a removed flag with a value is refused by name");
    }
    char *quit_item[] = {"mw", "+quit"};
    Test_Check(parse(&options, error, 2, quit_item) && options.quit, "+quit parses");
    char *equals_flag[] = {"mw", "--window=800x600"};
    Test_Check(!parse(&options, error, 2, equals_flag) && strstr(error, "--window"), "a removed flag with = is refused");
    char *removed[] = {"mw", "--retrace", "10"};
    Test_Check(!parse(&options, error, 3, removed), "the retrace option no longer exists");
    char *demo_full[] = {"mw", "+demo", "4", "3", "hopeless", "bloodlust", "--portable"};
    Test_Check(parse(&options, error, 7, demo_full) && options.demo && options.demo_count == 4 &&
                   !strcmp(options.demo_args[0], "4") && !strcmp(options.demo_args[1], "3") &&
                   !strcmp(options.demo_args[2], "hopeless") && !strcmp(options.demo_args[3], "bloodlust") &&
                   options.portable,
               "+demo takes its words up to the next option");
    char *demo_bare[] = {"mw", "+demo", "+set", "r_fov", "90"};
    Test_Check(parse(&options, error, 5, demo_bare) && options.demo && options.demo_count == 0 && options.item_count == 1,
               "a bare +demo takes no words and the next + item still parses");
    char *demo_none[] = {"mw", "--portable"};
    Test_Check(parse(&options, error, 2, demo_none) && !options.demo, "no +demo means no demo");
    char *demo_many[] = {"mw", "+demo", "4", "4", "hopeless", "bloodlust", "extra"};
    Test_Check(!parse(&options, error, 7, demo_many) && strstr(error, "+demo takes at most 4"),
               "a fifth +demo word is refused");
    char *demo_twice[] = {"mw", "+demo", "2", "+demo", "3"};
    Test_Check(!parse(&options, error, 5, demo_twice) && strstr(error, "+demo is given once"), "two +demo are refused");
    char *demo_flag[] = {"mw", "+demo", "3", "--bogus"};
    Test_Check(!parse(&options, error, 4, demo_flag) && strstr(error, "--bogus"), "a bad option after +demo is refused");
    char usage[4096] = "";
    FILE *text = tmpfile();
    Test_Check(text != nullptr, "usage stream");
    Sys_OptionsUsage(text, "mw");
    Test_Check(fseek(text, 0, SEEK_SET) == 0, "usage stream rewinds");
    usage[fread(usage, 1, sizeof usage - 1, text)] = '\0';
    Test_Check(fclose(text) == 0, "usage stream closes");
    Test_Check(strstr(usage, "+demo [PLAYERS [CAMERAS [ARENA [MODE]]]]") != nullptr, "the usage names +demo");

    char *hole[] = {"mw", nullptr};
    Test_Check(!parse(&options, error, 2, hole) && strstr(error, "argument 1 is missing"), "a missing argument is named");
    Test_Check(parse(&options, error, 0, hole) && options.item_count == 0 && !options.help, "no arguments are no options");
    char *empty_values[] = {"mw", "--rom="};
    Test_Check(!parse(&options, error, 2, empty_values) && strstr(error, "--rom="), "an empty ROM path is refused");

    char *help[] = {"mw", "--help"};
    Test_Check(parse(&options, error, 2, help) && options.help, "help parses");

    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "engine");
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    Test_Check(Sys_CvarsRegister(cvars) == MOTECH_OK, "cvars register");

    char *run[] = {"mw",    "+set", "r_windowWidth", "1024", "+set", "r_windowHeight", "768",
                   "+set", "com_expansionPak", "0", "+set", "r_fov", "90"};
    Test_Check(parse(&options, error, 13, run) && Sys_OptionsApply(engine, &options, error, sizeof error), "the run line applies");
    int value = 0;
    Test_Check(Sys_CvarInt(cvars, SYS_CVAR_WINDOW_WIDTH, &value) == MOTECH_OK && value == 1024 &&
                   Sys_CvarInt(cvars, SYS_CVAR_EXPANSION_PAK, &value) == MOTECH_OK && value == 0 &&
                   Sys_CvarInt(cvars, "r_fov", &value) == MOTECH_OK && value == 90,
               "the flags and +set values are in force");

    Test_Check(motech_cvar_set(cvars, "r_fov", "100") == MOTECH_OK, "the player changes r_fov after the run line");
    Sys_OptionsRelease(cvars);
    Test_Check(Sys_CvarInt(cvars, SYS_CVAR_WINDOW_WIDTH, &value) == MOTECH_OK && value == 0 &&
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

    /* The run line is read before any plugin exists, so the card cvars, the uncapped frame rate and the dialog switch
     * must already be registered with the table alone. */
    char *early[] = {"mw",   "+set", "in_pak1", "off",  "+set", "in_pak4", "/tmp/card.mpk", "+set",
                     "r_fpsUnlock", "1", "+set", "r_fpsCap", "0", "+set", "r_windowWidth", "1",
                     "+set", "r_windowHeight", "3", "+set", "com_noDialog", "1"};
    Test_Check(parse(&options, error, (int)(sizeof early / sizeof *early), early) &&
                   Sys_OptionsApply(engine, &options, error, sizeof error),
               "in_pak1 to in_pak4, an uncapped rate, a tiny window and the dialog switch apply before the plugins");
    const MoTechCvar *card = motech_cvar_find(cvars, "in_pak1");
    Test_Check(card && !strcmp(card->string, "off") && !strcmp(motech_cvar_find(cvars, "in_pak4")->string, "/tmp/card.mpk"),
               "the card cvars hold the run line values");
    Test_Check(!strcmp(motech_cvar_find(cvars, "r_fpsCap")->string, "0") &&
                   Sys_CvarInt(cvars, SYS_CVAR_NO_DIALOG, &value) == MOTECH_OK && value == 1,
               "r_fpsCap 0 and com_noDialog 1 are in force");
    Sys_OptionsRelease(cvars);
    Test_Check(!strcmp(motech_cvar_find(cvars, "in_pak1")->string, "") &&
                   Sys_CvarInt(cvars, SYS_CVAR_NO_DIALOG, &value) == MOTECH_OK && value == 0,
               "release puts the card and dialog values back");

    motech_engine_destroy(engine);
    return 0;
}
