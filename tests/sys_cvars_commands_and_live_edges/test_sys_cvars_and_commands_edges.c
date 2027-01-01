/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile names, values, run lines, console lines and config text against sys_cvars.c,
 * sys_options.c and sys_commands.c. */
#include "../test_text.h"
#include "audio/s_mixer.h"
#include "motech/audio_options.h"
#include "motech/config.h"
#include "motech/console.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "sys/sys_commands.h"
#include "sys/sys_cvars.h"
#include "sys/sys_options.h"
#include "test_check.h"

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char last_line[512];
static char error[256];
static int cheat_on[3];
static int script_reads;

static void capture(void *user, const char *text) {
    (void)user;
    Test_Text(last_line, sizeof last_line, "%s", text);
}

static int is_on(int index) {
    return cheat_on[index];
}
static void set_cheat(int index, int on) {
    cheat_on[index] = on != 0;
}
static int no_need(int index) {
    (void)index;
    return 0;
}
static int no_total(void) {
    return 0;
}
static void unlock_all(void) {}
static bool absent(void *context, int profile) {
    (void)context, (void)profile;
    return false;
}
static bool get_award(void *context, int profile, Com_AwardBank bank, int index) {
    (void)context, (void)profile, (void)bank, (void)index;
    return false;
}
static void set_award(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    (void)context, (void)profile, (void)bank, (void)index, (void)on;
}

static const SysCheatOps cheats = {3, is_on, set_cheat, no_need, no_total, no_need, unlock_all};
static const Com_AwardStore awards = {absent, get_award, set_award};
static const SysCommandHooks hooks = {.awards = &awards, .cheats = &cheats};

/* A script that runs itself again. */
static int read_self(void *user, const char *path, char **text) {
    (void)user, (void)path;
    static const char script[] = "cheat toggle 0; exec self.cfg";
    *text = malloc(sizeof script);
    if (!*text)
        return MOTECH_ERR_NOMEM;
    memcpy(*text, script, sizeof script);
    ++script_reads;
    return MOTECH_OK;
}

static const char *value_of(const MoTechCvarRegistry *cvars, const char *name) {
    const MoTechCvar *cvar = motech_cvar_find(cvars, name);
    Test_Check(cvar != nullptr, name);
    return cvar->string;
}

/* Offers a value and checks the answer. A refusal leaves the old text. */
static void offer(MoTechCvarRegistry *cvars, const char *name, const char *value, bool accepted) {
    char before[512];
    Test_Text(before, sizeof before, "%s", value_of(cvars, name));
    const int status = motech_cvar_set(cvars, name, value);
    Test_Check(status == (accepted ? MOTECH_OK : MOTECH_ERR_INVALID), name);
    Test_Check(!strcmp(value_of(cvars, name), accepted ? value : before), name);
}

/* Offers a run of one byte, `length` long. */
static void offer_length(MoTechCvarRegistry *cvars, const char *name, char fill, size_t length,
                         bool accepted) {
    static char text[5000];
    Test_Check(length < sizeof text, "the run fits");
    memset(text, fill, length);
    text[length] = '\0';
    offer(cvars, name, text, accepted);
}

static void text_limits(MoTechCvarRegistry *cvars) {
    offer_length(cvars, SYS_CVAR_NET_NAME, 'n', SYS_NET_NAME_MAX, true);
    offer_length(cvars, SYS_CVAR_NET_NAME, 'n', SYS_NET_NAME_MAX + 1, false);
    offer_length(cvars, SYS_CVAR_ADAPTER, 'a', 127, true);
    offer_length(cvars, SYS_CVAR_ADAPTER, 'a', 128, false);
    offer_length(cvars, MOTECH_CVAR_S_DEVICE, 'd', 4096, false);
    offer_length(cvars, SYS_CVAR_FS_GAME, 'm', 63, true);
    offer_length(cvars, SYS_CVAR_FS_GAME, 'm', 64, false);
    offer_length(cvars, "g_baseVersion", 'b', 15, true);
    offer_length(cvars, "g_baseVersion", 'b', 16, false);
    offer(cvars, "g_language", "abcdefgh-abcdef", true);
    offer(cvars, "g_language", "abcdefgh-abcdefg", false);
    offer(cvars, "g_language", "abcdefghi", false);
    static const char *const bad_tags[] = {"",      "-en",  "en-",      "en--US",
                                           "en_US", "AUTO", "\xc3\xa9n"};
    for (size_t i = 0; i < sizeof bad_tags / sizeof *bad_tags; ++i)
        offer(cvars, "g_language", bad_tags[i], false);
    static const char *const bad_mods[] = {".hidden", "..", "a/b", "a\\b", "a b", "a\nb", "a\"b"};
    for (size_t i = 0; i < sizeof bad_mods / sizeof *bad_mods; ++i)
        offer(cvars, SYS_CVAR_FS_GAME, bad_mods[i], false);
    offer(cvars, SYS_CVAR_NET_NAME, "a\"b", false);
    offer(cvars, SYS_CVAR_NET_NAME, "\x01", false);
    offer(cvars, SYS_CVAR_NET_NAME, "del\x7f", false);
    offer(cvars, SYS_CVAR_NET_NAME, "", false);
    offer(cvars, SYS_CVAR_NET_NAME, "Jos\xc3\xa9", true);
    /* A value ends at its first NUL, so what follows never reaches the validator. */
    static const char cut[] = "ab\0\"\x01";
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_NET_NAME, cut) == MOTECH_OK &&
                   !strcmp(value_of(cvars, SYS_CVAR_NET_NAME), "ab"),
               "a NUL cuts the value");
}

static void number_limits(MoTechCvarRegistry *cvars) {
    static const char *const bad[] = {
        "",    " 1",  "1 ",   "+1",  "1.0",        "1e3",         "0x10",
        "nan", "inf", "-inf", "01",  "4294967297", "99999999999", "18446744073709551617",
        "-",   "--1", "1\n",  "\t1", "1;quit",     "\"1\""};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        offer(cvars, SYS_CVAR_WINDOW_WIDTH, bad[i], false);
        offer(cvars, SYS_CVAR_BADGE_SEED, bad[i], false);
    }
    offer(cvars, SYS_CVAR_WINDOW_WIDTH, "1", true);
    offer(cvars, SYS_CVAR_WINDOW_WIDTH, "100000", true);
    offer(cvars, SYS_CVAR_WINDOW_WIDTH, "100001", false);
    offer(cvars, SYS_CVAR_BADGE_SEED, "2147483648", false);
    offer(cvars, SYS_CVAR_WORKER_THREADS, "-1", true);
    offer(cvars, SYS_CVAR_WORKER_THREADS, "-2", false);
    offer(cvars, SYS_CVAR_NET_PORT, "65535", true);
    offer(cvars, SYS_CVAR_NET_PORT, "65536", false);

    unsigned hz = 9;
    Test_Check(!Sys_FpsCapParse("18446744073709551617", &hz) && hz == 0, "a rate past 64 bits");
    Test_Check(!Sys_FpsCapParse("4294967356", &hz) && hz == 0, "a rate that would wrap to 60");
    Test_Check(!Sys_FpsCapParse("", &hz) && !Sys_FpsCapParse("nan", &hz) &&
                   !Sys_FpsCapParse("60 ", &hz) && !Sys_FpsCapParse("AUTO", &hz) &&
                   !Sys_FpsCapParse("1", &hz),
               "text that is no cap");
    Test_Check(Sys_FpsCapParse("984", &hz) && hz == 984 && Sys_FpsCapParse("37", &hz) && hz == 37,
               "odd rates");

    /* The volumes take any text, and the integer view of a hostile one stays defined. */
    int value = 0;
    offer(cvars, MOTECH_CVAR_S_VOLUME, "99999999999999999999", true);
    Test_Check(Sys_CvarInt(cvars, MOTECH_CVAR_S_VOLUME, &value) == MOTECH_OK && value == INT32_MAX,
               "overflow clamps");
    offer(cvars, MOTECH_CVAR_S_VOLUME, "-99999999999999999999", true);
    Test_Check(Sys_CvarInt(cvars, MOTECH_CVAR_S_VOLUME, &value) == MOTECH_OK && value == INT32_MIN,
               "underflow clamps");
    offer(cvars, MOTECH_CVAR_S_VOLUME, "nan", true);
    Test_Check(Sys_CvarInt(cvars, MOTECH_CVAR_S_VOLUME, &value) == MOTECH_OK && value == 0,
               "no number is 0");
}

static void names_and_registration(void) {
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(cvars && Sys_CvarsRegister(cvars) == MOTECH_OK, "the table registers");
    const size_t count = motech_cvar_count(cvars);
    offer(cvars, "r_fov", "90", true);
    Test_Check(Sys_CvarsRegister(cvars) == MOTECH_OK && motech_cvar_count(cvars) == count &&
                   !strcmp(value_of(cvars, "R_FOV"), "90"),
               "a second registration keeps the player's value and adds nothing");

    static char huge[200];
    memset(huge, 'x', sizeof huge - 1);
    static const char *const names[] = {"", " ", "r_fov ", "r_fov\n", "\"r_fov\"", huge};
    int value = 41;
    for (size_t i = 0; i < sizeof names / sizeof *names; ++i)
        Test_Check(Sys_CvarInt(cvars, names[i], &value) == MOTECH_ERR_NOT_FOUND && value == 41 &&
                       !Sys_CvarText(cvars, names[i]),
                   "a hostile name finds nothing and writes nothing");
    motech_cvar_registry_destroy(cvars);

    MoTechCvarRegistry *taken = motech_cvar_registry_create();
    Test_Check(taken && motech_cvar_register(taken, "r_fov", "wide", 0),
               "a cvar that was there first");
    Test_Check(Sys_CvarsRegister(taken) == MOTECH_ERR_INVALID &&
                   !strcmp(value_of(taken, "r_fov"), "wide"),
               "a value its check refuses stops registration");
    motech_cvar_registry_destroy(taken);
}

static bool run_line(MoTechEngine *engine, int argc, char **argv) {
    SysOptions options;
    error[0] = '\0';
    Test_Check(Sys_OptionsParse(argc, argv, &options, error, sizeof error), "the run line parses");
    return Sys_OptionsApply(engine, &options, error, sizeof error);
}

static bool run_set(MoTechEngine *engine, char *name, char *value) {
    char *argv[] = {"mw", "+set", name, value};
    return run_line(engine, 4, argv);
}

/* The run line keeps a bounded number of values to put back. */
static void override_capacity(MoTechEngine *engine) {
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    enum { KEPT = SYS_RUN_ITEMS + 8 };
    static char names[KEPT + 1][16];
    for (int i = 0; i <= KEPT; ++i) {
        Test_Text(names[i], sizeof names[i], "t_cap%d", i);
        Test_Check(motech_cvar_register(cvars, names[i], "old", 0) != nullptr, "a spare cvar");
    }
    for (int i = 0; i < KEPT; ++i)
        Test_Check(run_set(engine, names[i], "new"), "an item inside the capacity");
    Test_Check(!run_set(engine, names[KEPT], "new") && strstr(error, "cannot keep") &&
                   !strcmp(value_of(cvars, names[KEPT]), "old"),
               "one past the capacity is refused and changes nothing");
    Test_Check(run_set(engine, names[0], "newer"), "a kept cvar takes another value at capacity");
    Sys_OptionsRelease(cvars);
    for (int i = 0; i <= KEPT; ++i)
        Test_Check(!strcmp(value_of(cvars, names[i]), "old"), "release puts every value back");
    Test_Check(run_set(engine, names[KEPT], "new"), "release frees the capacity");
    Sys_OptionsRelease(cvars);
}

static void run_lines(MoTechEngine *engine) {
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    Test_Check(run_set(engine, "R_FOV", "90") && run_set(engine, "r_fov", "100"),
               "one cvar under two spellings");
    Sys_OptionsRelease(cvars);
    Test_Check(!strcmp(value_of(cvars, "r_fov"), "75"), "release puts the first value back");

    static char huge[600];
    memset(huge, 'h', sizeof huge - 1);
    Test_Check(!run_set(engine, huge, "1") && strstr(error, "unknown cvar"), "a huge name");
    Test_Check(!run_set(engine, "", "1") && strstr(error, "unknown cvar"), "an empty name");
    Test_Check(!run_set(engine, "r_fov", huge) && strstr(error, "too long"), "a huge value");

    Test_Check(motech_cvar_set(cvars, "in_pak1", huge) == MOTECH_OK,
               "the archive holds a long card path");
    Test_Check(!run_set(engine, "in_pak1", "off") && strstr(error, "cannot keep") &&
                   !strcmp(value_of(cvars, "in_pak1"), huge),
               "a value too long to put back is never replaced");

    char tiny[4] = "zzz";
    SysOptions options;
    char *bad[] = {"mw", "--\x01\x02"};
    Test_Check(!Sys_OptionsParse(2, bad, &options, tiny, sizeof tiny) && !strcmp(tiny, "mw:"),
               "a cut refusal ends");
    override_capacity(engine);
}

/* Broken config lines change nothing, and the lines after them still run. */
static void config_text(MoTechEngine *engine) {
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    MoTechConfig *config = motech_engine_config(engine);
    static const char broken[] = "seta r_windowWidth 99999999999999999999\n"
                                 "seta r_windowHeight nan\n"
                                 "seta net_name\n"
                                 "seta\n"
                                 "\x01\x02\x03\n"
                                 "seta r_vsync 2 extra\n"
                                 "seta r_brightness \"\"\n"
                                 "seta r_fov 77\n"
                                 "seta r_fpsCap \"1"; /* the file ends inside a quote */
    Test_Check(motech_config_load_text(config, broken) != MOTECH_OK, "a broken config is reported");
    Test_Check(!strcmp(value_of(cvars, "r_windowWidth"), "0") &&
                   !strcmp(value_of(cvars, "r_windowHeight"), "0") &&
                   !strcmp(value_of(cvars, "r_fpsCap"), "max") &&
                   !strcmp(value_of(cvars, "r_vsync"), "1") &&
                   !strcmp(value_of(cvars, "r_brightness"), "50") &&
                   !strcmp(value_of(cvars, "net_name"), "Player"),
               "no broken line changes a setting");
    Test_Check(!strcmp(value_of(cvars, "r_fov"), "77"), "the good line after them runs");
}

static void exec(MoTechConsole *console, const char *line, const char *answer) {
    last_line[0] = '\0';
    (void)motech_console_exec(console, line);
    Test_Check(!strcmp(last_line, answer), line);
}

static void cheat_lines(MoTechConsole *console) {
    static const char *const numbers[] = {
        "-1", "3", "+1", "\" 1\"", "1x", "\"\"", "99999999999999999999", "4294967296", "ALL"};
    for (size_t i = 0; i < sizeof numbers / sizeof *numbers; ++i) {
        char line[64];
        Test_Text(line, sizeof line, "cheat on %s", numbers[i]);
        exec(console, line, "usage: cheat on <0-2|all>");
    }
    Test_Check(!cheat_on[0] && !cheat_on[1] && !cheat_on[2], "no bad number sets a cheat");
    exec(console, "cheat \"on; quit\"", "usage: cheat <list|on|off|toggle|unlock> [n|all]");
    exec(console, "cheat on 0 // ; cheat off 0", "cheat 0: on");
    exec(console, "cheat on 1;;;\n\ncheat off 0;", "cheat 0: off");
    Test_Check(cheat_on[1] == 1, "a chain runs every statement");
    static const char cut[] = "cheat off 1\0; cheat on 2";
    exec(console, cut, "cheat 1: off");
    Test_Check(!cheat_on[2], "a NUL ends the buffer");

    /* The console may refuse or cut a long statement, and either way the cheat stays off. */
    static const char many[] =
        "cheat on 2 x x x x x x x x x x x x x x x x x x x x x x x x x x x x x x";
    (void)motech_console_exec(console, many);
    Test_Check(!cheat_on[2], "33 words never set a cheat");

    motech_console_set_reader(console, read_self, nullptr);
    script_reads = 0;
    cheat_on[0] = 0;
    (void)motech_console_exec(console, "exec self.cfg");
    Test_Check(script_reads == 8 && !cheat_on[0] && !strcmp(last_line, "exec: nested too deep"),
               "a script that runs itself stops at eight deep");
}

/* A command that holds a name. */
static void holder(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console, (void)user, (void)argc, (void)argv;
}

/* A taken name refuses the whole registration and leaves the console as it was. */
static void taken_names(MoTechConsole *console, MoTechEngine *engine) {
    static const char *const names[] = {
        "quit",  "cheat",     "map",       "mode",     "players",    "bots",  "weapons",   "views",
        "skill", "timelimit", "fraglimit", "taglimit", "characters", "demo",  "matchspec", "trial",
        "boss",  "endmatch",  "badge",     "medal",    "icon",       "unlock", "view_next", "view_prev",
        "view_slot", "viewports", "dynamic_light", "content"};
    const size_t builtins = motech_console_command_count(console);
    for (size_t i = 0; i < sizeof names / sizeof *names; ++i) {
        Test_Check(motech_console_register(console, names[i], holder, nullptr, "") == MOTECH_OK,
                   names[i]);
        Test_Check(Sys_CommandsRegister(engine, &hooks) == MOTECH_ERR_EXISTS &&
                       motech_console_command_count(console) == builtins + 1,
                   names[i]);
        Test_Check(motech_console_unregister(console, names[i]) == MOTECH_OK, names[i]);
    }
}

static void commands(MoTechEngine *engine) {
    MoTechConsole *console = motech_engine_console(engine);
    motech_console_set_output(console, capture, nullptr);
    Test_Check(Sys_CommandCvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK,
               "the launch cvars register");
    taken_names(console, engine);
    Test_Check(!Sys_CommandsDemo(0, nullptr, error, sizeof error) &&
                   strstr(error, "not registered"),
               "no demo before registration");
    Test_Check(Sys_CommandsRegister(engine, &hooks) == MOTECH_OK, "the commands register");
    Test_Check(Sys_CommandsRegister(engine, &hooks) == MOTECH_ERR_CONTRACT,
               "a second registration is refused");
    cheat_lines(console);

    static char huge[2000];
    memset(huge, '9', sizeof huge - 1);
    const char *words[] = {huge, "\x01", "\"", ""};
    char one[1] = {'z'};
    Test_Check(!Sys_CommandsDemo(1, words, one, sizeof one) && !one[0],
               "one byte holds only the end");
    Test_Check(!Sys_CommandsDemo(SYS_DEMO_ARGS, words, error, sizeof error) && error[0],
               "hostile demo words");
    Test_Check(!Sys_CommandsDemo(INT_MIN, words, error, sizeof error), "the lowest count");
    Test_Check(!Sys_CommandsDemo(0, nullptr, error, sizeof error) && strstr(error, "no game"),
               "no game is running");

    Sys_CommandsUnregister(engine);
    Sys_CommandsUnregister(engine);
    Test_Check(Sys_CommandsRegister(engine, &hooks) == MOTECH_OK, "the commands register again");
    Sys_CommandsUnregister(engine);
}

int main(void) {
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(cvars && Sys_CvarsRegister(cvars) == MOTECH_OK, "the table registers");
    text_limits(cvars);
    number_limits(cvars);
    motech_cvar_registry_destroy(cvars);
    names_and_registration();

    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "engine");
    config_text(engine);
    Test_Check(motech_cvar_reset(motech_engine_cvars(engine), "r_fov") == MOTECH_OK, "reset");
    run_lines(engine);
    commands(engine);
    motech_engine_destroy(engine);
    return 0;
}
