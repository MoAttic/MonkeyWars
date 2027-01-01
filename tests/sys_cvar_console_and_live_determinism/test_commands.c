/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The console commands of sys/sys_commands.c on the engine console: registration and rollback,
 * tokens, quotes, chains, unknown, empty and overlong lines, the cheat and match dispatch, and
 * repeatability. */
#include "digest.h"
#include "sys/sys_commands.h"
#include "sys/sys_cvars.h"
#include "sys/sys_frame.h"
#include "sys/sys_options.h"

#include "../test_text.h"
#include "motech/status.h"

#include <stdio.h>

enum { CHEATS = 4, LOCKED = 2 };

static struct {
    int on[CHEATS];
    bool all_unlocked;
    Digest digest;
    char last[640];
    int argc;
    char argv[32][64];
    size_t starts, ends;
} game;

static int is_on(int index) {
    return game.on[index];
}
static void set_cheat(int index, int on) {
    game.on[index] = on;
}
static int need(int index) {
    return index * 10;
}
static int total(void) {
    return 7;
}
static int locked(int index) {
    return index == LOCKED && !game.all_unlocked;
}
static void unlock_all(void) {
    game.all_unlocked = true;
}
static bool present(void *context, int profile) {
    (void)context;
    return profile == 0;
}
static bool get_award(void *context, int profile, Com_AwardBank bank, int index) {
    (void)context, (void)profile, (void)bank, (void)index;
    return false;
}
static void set_award(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    (void)context, (void)profile, (void)bank, (void)index, (void)on;
}
static bool start_match(void *context, const Com_MatchSpec *spec, char *error, size_t capacity) {
    (void)context, (void)error, (void)capacity;
    char text[256];
    Test_Check(Com_MatchSpecFormat(spec, text, sizeof text) > 0, "the spec has a text form");
    digest_text(&game.digest, text);
    ++game.starts;
    return true;
}
static bool end_match(void *context, char *error, size_t capacity) {
    (void)context;
    ++game.ends;
    Test_Text(error, capacity, "no match in play");
    return false;
}
static void capture(void *user, const char *text) {
    (void)user;
    digest_text(&game.digest, text);
    Test_Text(game.last, sizeof game.last, "%s", text);
}
static void probe(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console, (void)user;
    game.argc = argc;
    digest_number(&game.digest, (uint64_t)argc);
    for (int i = 0; i < argc; ++i) {
        digest_text(&game.digest, argv[i]);
        Test_Text(game.argv[i], sizeof game.argv[i], "%s", argv[i]);
    }
}
static void squatter(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console, (void)user, (void)argc, (void)argv;
}

static const SysCheatOps cheats = {CHEATS, is_on, set_cheat, need, total, locked, unlock_all};
static const Com_AwardStore awards = {present, get_award, set_award};
static const SysCommandHooks hooks = {
    .start_match = start_match, .end_match = end_match, .awards = &awards, .cheats = &cheats};

static int run(MoTechConsole *console, const char *line) {
    const int status = motech_console_exec(console, line);
    digest_number(&game.digest, (uint64_t)(int64_t)status);
    return status;
}

static void tokens(MoTechConsole *console) {
    Test_Check(run(console, "probe \"a b;c // d\" e//f") == MOTECH_OK && game.argc == 3 &&
                   !strcmp(game.argv[1], "a b;c // d") && !strcmp(game.argv[2], "e"),
               "quotes group and a comment ends the line");
    Test_Check(run(console, "probe \"\" \"open ; quit") == MOTECH_OK && game.argc == 3 &&
                   !game.argv[1][0] && !strcmp(game.argv[2], "open ; quit"),
               "an empty and an unclosed quote");
    Test_Check(run(console, "PROBE one;probe two\nprobe three four") == MOTECH_OK &&
                   game.argc == 3 && !strcmp(game.argv[2], "four"),
               "statements chain on semicolon and newline");

    game.last[0] = '\0';
    game.argc = -1;
    Test_Check(run(console, "") == MOTECH_OK && run(console, " \t\r\n;;;\n// probe") == MOTECH_OK &&
                   game.argc == -1 && !game.last[0],
               "empty lines run nothing");

    Test_Check(run(console, "nosuch; probe after") == MOTECH_ERR_NOT_FOUND && game.argc == 2 &&
                   !strcmp(game.last, "unknown command \"nosuch\""),
               "an unknown name fails and the chain goes on");
    Test_Check(run(console, "\"\"") == MOTECH_ERR_NOT_FOUND, "an empty name is unknown");

    char many[256] = "probe";
    for (size_t at = 5; at < 105; at += 2) {
        many[at] = ' ';
        many[at + 1] = 'x';
    }
    game.argc = -1;
    Test_Check(run(console, many) == MOTECH_ERR_INVALID && game.argc == -1 &&
                   strstr(game.last, "at most 32 words") != NULL,
               "a command with more than 32 words is refused by name and does not run");

    static char huge[20000];
    memset(huge, 'q', sizeof huge - 1u);
    huge[sizeof huge - 1u] = '\0';
    Test_Check(run(console, huge) == MOTECH_ERR_NOT_FOUND && strlen(game.last) == 511,
               "an overlong name is refused with a cut message");

    motech_console_input_text(console, huge);
    Test_Check(strlen(motech_console_input_line(console)) == MOTECH_CONSOLE_LINE_MAX - 1u,
               "the typed line is bounded");
    Test_Check(motech_console_submit(console) == MOTECH_ERR_NOT_FOUND &&
                   !motech_console_input_line(console)[0],
               "submit clears the line");
}

static void cvar_statements(MoTechConsole *console, const MoTechCvarRegistry *cvars) {
    Test_Check(run(console, "R_VSYNC 0") == MOTECH_OK &&
                   !strcmp(Sys_CvarText(cvars, SYS_CVAR_VSYNC), "0"),
               "a name with a value sets the cvar");
    Test_Check(run(console, "r_vsync 2") == MOTECH_ERR_INVALID &&
                   !strcmp(Sys_CvarText(cvars, SYS_CVAR_VSYNC), "0"),
               "a refused value leaves the cvar");
    Test_Check(run(console, "net_name \"Mo Jr\"; toggle r_vsync; r_vsync") == MOTECH_OK &&
                   !strcmp(Sys_CvarText(cvars, SYS_CVAR_NET_NAME), "Mo Jr") &&
                   !strcmp(game.last, "\"r_vsync\" is \"1\" (default \"1\")"),
               "quoted value, toggle and print");
}

static void cheat_dispatch(MoTechConsole *console) {
    (void)run(console, "cheat on 1");
    Test_Check(game.on[1] == 1 && !strcmp(game.last, "cheat 1: on"), "cheat on");
    (void)run(console, "cheat toggle 1");
    Test_Check(!game.on[1], "cheat toggle");
    (void)run(console, "cheat on 2");
    Test_Check(!game.on[2] && !strcmp(game.last, "cheat 2: locked until 20 unlocks (have 7)"),
               "a locked cheat stays");
    (void)run(console, "cheat on all");
    Test_Check(game.on[0] && game.on[1] && !game.on[2] && game.on[3], "all skips the locked one");
    static const char *const hostile[] = {
        "cheat on",        "cheat on 4",  "cheat on -1",  "cheat on +1",
        "cheat on \" 1\"", "cheat on 1x", "cheat on 1 2", "cheat off 99999999999999999999"};
    for (size_t i = 0; i < sizeof hostile / sizeof *hostile; ++i) {
        (void)run(console, hostile[i]);
        Test_Check(!strcmp(game.last, "usage: cheat off <0-3|all>") ||
                       !strcmp(game.last, "usage: cheat on <0-3|all>"),
                   hostile[i]);
    }
    Test_Check(game.on[0] && game.on[1] && !game.on[2] && game.on[3], "no refused line writes");
    (void)run(console, "cheat ON 1");
    Test_Check(!strcmp(game.last, "usage: cheat <list|on|off|toggle|unlock> [n|all]"),
               "verbs are lower case");
    (void)run(console, "cheat unlock; cheat toggle all; cheat");
    Test_Check(!game.on[0] && !game.on[1] && game.on[2] && !game.on[3] &&
                   !strcmp(game.last, "4 cheats, 7 unlocks earned"),
               "unlock, toggle and list");
}

static void match_dispatch(MoTechConsole *console) {
    const size_t starts = game.starts, ends = game.ends;
    (void)run(console, "quit now");
    Test_Check(!strcmp(game.last, "usage: quit"), "quit takes no argument");
    (void)run(console, "endmatch extra");
    Test_Check(!strcmp(game.last, "usage: endmatch") && game.ends == ends, "endmatch usage");
    (void)run(console, "endmatch");
    Test_Check(!strcmp(game.last, "endmatch: no match in play") && game.ends == ends + 1,
               "endmatch passes the refusal on");
    (void)run(console, "skill 3; timelimit 10; matchspec");
    Test_Check(strstr(game.last, "skill=3 min=10") != NULL, "the pending spec");
    (void)run(console, "demo 99");
    Test_Check(!strncmp(game.last, "demo: ", 6) && game.starts == starts, "a refused demo");
    char error[128];
    Test_Check(Sys_CommandsDemo(0, NULL, error, sizeof error) && !error[0] &&
                   game.starts == starts + 1,
               "the +demo option starts a match");
}

static uint64_t session(unsigned char poison) {
    memset(&game, 0, sizeof game);
    memset(game.argv, poison, sizeof game.argv);
    game.digest = digest_start();
    MoTechEngine *engine = motech_engine_create(NULL);
    Test_Check(engine != NULL, "engine");
    MoTechConsole *console = motech_engine_console(engine);
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    Test_Check(Sys_CvarsRegister(cvars) == MOTECH_OK &&
                   Sys_CommandCvarsRegister(cvars) == MOTECH_OK,
               "cvars");
    motech_console_set_output(console, capture, NULL);
    Test_Check(motech_console_register(console, "probe", probe, NULL, "probe") == MOTECH_OK,
               "probe");
    const size_t before = motech_console_command_count(console);

    /* A taken name refuses the whole set and leaves no command behind. */
    static const char *const taken[] = {"quit", "view_next", "view_slot", "viewports", "cheat", "map", "endmatch", "badge", "unlock"};
    for (size_t i = 0; i < sizeof taken / sizeof *taken; ++i) {
        Test_Check(motech_console_register(console, taken[i], squatter, NULL, "") == MOTECH_OK,
                   taken[i]);
        Test_Check(Sys_CommandsRegister(engine, &hooks) == MOTECH_ERR_EXISTS, taken[i]);
        Test_Check(motech_console_command_count(console) == before + 1, "no command left");
        Test_Check(motech_console_unregister(console, taken[i]) == MOTECH_OK, taken[i]);
    }

    SysCommandHooks broken = hooks;
    broken.awards = NULL;
    Test_Check(Sys_CommandsRegister(engine, &broken) == MOTECH_ERR_CONTRACT &&
                   Sys_CommandsRegister(engine, NULL) == MOTECH_ERR_CONTRACT,
               "missing hooks");
    char error[128];
    Test_Check(!Sys_CommandsDemo(0, NULL, error, sizeof error), "no demo before registration");

    Test_Check(Sys_CommandsRegister(engine, &hooks) == MOTECH_OK, "register");
    const size_t registered = motech_console_command_count(console);
    Test_Check(registered == before + 37, "thirty seven game commands");
    Test_Check(Sys_CommandsRegister(engine, &hooks) == MOTECH_ERR_CONTRACT &&
                   motech_console_command_count(console) == registered,
               "a second registration is refused");

    tokens(console);
    cvar_statements(console, cvars);
    cheat_dispatch(console);
    match_dispatch(console);

    Sys_CommandsUnregister(engine);
    Sys_CommandsUnregister(engine);
    Test_Check(motech_console_command_count(console) == before, "unregistered");
    Test_Check(run(console, "cheat list") == MOTECH_ERR_NOT_FOUND, "a removed command is unknown");
    motech_engine_destroy(engine);
    return game.digest.value;
}

static void quit_requests_the_end(void) {
    memset(&game, 0, sizeof game);
    MoTechEngine *engine = motech_engine_create(NULL);
    Test_Check(engine && Sys_CommandCvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK &&
                   Sys_CommandsRegister(engine, &hooks) == MOTECH_OK,
               "register again");
    MoTechConsole *console = motech_engine_console(engine);
    Test_Check(!Sys_FrameQuitRequested(), "no quit yet");
    (void)motech_console_exec(console, "quit");
    Test_Check(Sys_FrameQuitRequested(), "quit ends the frame loop");
    Sys_CommandsUnregister(engine);
    motech_engine_destroy(engine);
}

int main(void) {
    digest_repeats(session, "the console session repeats bit for bit");
    quit_requests_the_end();
    return 0;
}
