/* SPDX-License-Identifier: GPL-3.0-or-later */
/* com_matchspec and com_matchcmd against hostile lines. */
#include <stdio.h>
#include <string.h>

#include "../test_text.h"
#include "motech/cvar.h"
#include "qcommon/com_matchspec.h"
#include "test_check.h"

void Test_Match(void);

typedef struct {
    int starts;
    char last[256];
} Capture;

static void test_parse_refusals(void) {
    /* longer than any seat list entry may be */
    static const char long_entry[] = "weapons=000000000000000000000000000000000000000000000000"
                                     "000000000000000000000000000000000000000000000000"
                                     "0000000000000000000000000000000000000000000000001";
    static const char *const bad[] = {
        "map",
        "=1",
        "map=",
        "maps=1",
        "map=36",
        "map=-1",
        "map= 1",
        "map=1 map=1",
        "mode=0",
        "players=9",
        "bots=64",
        "players=0 bots=1",
        "skill=+1",
        "skill=99999999999999999999",
        "min=121",
        "frags=1000",
        "tags=-1",
        "bots=63 views=65",
        "players=0 bots=2 views=3",
        "chars=1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,"
        "1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1",
        "chars=0,",
        "chars=,",
        "chars=19",
        "weapons=22",
        long_entry,
        "map=1\tmode=1",
    };
    Com_MatchSpec spec, before;
    Com_MatchSpecDefault(&spec);
    before = spec;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        char err[128] = "";
        Test_Check(!Com_MatchSpecParse(&spec, bad[i], err, sizeof err) && err[0], bad[i]);
        Test_Check(!memcmp(&spec, &before, sizeof spec), "match: a refusal leaves the spec");
        Test_Check(!Com_MatchSpecParse(&spec, bad[i], NULL, 0),
                   "match: refusal with no error buffer");
    }
    char tiny[4] = "zzz";
    Test_Check(!Com_MatchSpecParse(&spec, "nonsense", tiny, 1) && tiny[0] == '\0' && tiny[1] == 'z',
               "match: a one byte error buffer");
    Test_Check(!Com_MatchSpecParse(&spec, NULL, NULL, 0) && !Com_MatchSpecParse(NULL, "", NULL, 0),
               "match: null arguments");
    Test_Check(Com_MatchSpecParse(&spec, "   ", NULL, 0) && !memcmp(&spec, &before, sizeof spec),
               "match: blanks give the default");
}

static void test_format(void) {
    Com_MatchSpec spec, back;
    char line[256];
    Test_Check(Com_MatchSpecDemo(COM_MATCH_DEMOS - 1, &spec) &&
                   !Com_MatchSpecDemo(COM_MATCH_DEMOS, &spec),
               "match: demo index bounds");
    const size_t length = Com_MatchSpecFormat(&spec, line, sizeof line);
    Test_Check(length > 0 && length == strlen(line), "match: format");
    Test_Check(Com_MatchSpecParse(&back, line, NULL, 0) && !memcmp(&back, &spec, sizeof spec),
               "match: round trip");
    Test_Check(Com_MatchSpecFormat(&spec, line, length) == 0 && line[0] == '\0',
               "match: one byte short");
    Test_Check(Com_MatchSpecFormat(&spec, line, length + 1) == length, "match: exact fit");
    Test_Check(Com_MatchSpecFormat(&spec, line, 0) == 0 &&
                   Com_MatchSpecFormat(NULL, line, sizeof line) == 0,
               "match: nothing to format");
    int seats[COM_MATCH_SEATS];
    for (int i = 0; i < COM_MATCH_SEATS; ++i)
        seats[i] = 0;
    /* A digit for each seat, a comma between them and the end mark. */
    char list[2 * COM_MATCH_SEATS];
    Test_Check(Com_MatchWeaponsFormat(seats, list, sizeof list - 1) == 0 &&
                   Com_MatchWeaponsFormat(seats, list, sizeof list) == sizeof list - 1,
               "match: seat list capacity");
}

static void test_lookups(void) {
    Test_Check(Com_MatchLevelName(-1) == NULL && Com_MatchLevelName(COM_MATCH_LEVELS) == NULL,
               "match: level range");
    Test_Check(Com_MatchLevelFind(" 5") == -1 && Com_MatchLevelFind("-") == -1 &&
                   Com_MatchLevelFind("") == -1,
               "match: odd arena text");
    Test_Check(Com_MatchLevelFind("the___pit") == Com_MatchLevelFind("THE PIT"),
               "match: separators fold");
    Test_Check(Com_MatchWeaponFind("-0") == 0 && Com_MatchWeaponFind("22") == -1,
               "match: weapon numbers");
    Test_Check(Com_MatchModeFind("fragtagfragtagfragtagfragtag") == 0, "match: an overlong mode");
    int out = 7;
    Test_Check(!Com_MatchParseInt("1 ", 0, 9, &out) && !Com_MatchParseInt(NULL, 0, 9, &out) &&
                   out == 7,
               "match: partial numbers");
    Test_Check(Com_MatchCameras(NULL) == 0, "match: cameras of nothing");
}

static void on_output(void *user, const char *text) {
    Capture *capture = user;
    Test_Text(capture->last, sizeof capture->last, "%s", text);
}

static bool on_start(void *context, const Com_MatchSpec *spec, char *err, size_t err_size) {
    (void)spec;
    (void)err;
    (void)err_size;
    ++((Capture *)context)->starts;
    return true;
}

static void test_console(void) {
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    MoTechConsole *console = motech_console_create(cvars);
    Test_Check(cvars && console, "match: console");
    Capture capture = {0};
    Com_MatchConsole match, second;
    motech_console_set_output(console, on_output, &capture);
    Test_Check(Com_MatchConsoleInit(&match, console, on_start, NULL, NULL, &capture),
               "match: init");
    Test_Check(!Com_MatchConsoleInit(&second, console, on_start, NULL, NULL, &capture),
               "match: names are taken");

    const Com_MatchSpec before = match.spec;
    static const char *const hostile[] = {
        "map 36",           "map \"\"",
        "map 1 2",          "mode x",
        "players -1",       "bots 65",
        "weapons ,,,,,",    "skill 1e3",
        "timelimit -0x1",   "fraglimit 99999999999999999999",
        "demo 1",           "demo 4 5",
        "demo 2 1 nowhere", "demo 2 1 0 2 9",
        "endmatch 1",       "endmatch",
    };
    for (size_t i = 0; i < sizeof hostile / sizeof hostile[0]; ++i) {
        capture.last[0] = '\0';
        (void)motech_console_exec(console, hostile[i]);
        Test_Check(capture.last[0], hostile[i]);
        Test_Check(!memcmp(&match.spec, &before, sizeof before) && capture.starts == 0, hostile[i]);
    }
    (void)motech_console_exec(console, "players 0; map \"the pit\"; demo");
    Test_Check(match.spec.players == 0 && match.spec.bots == COM_MATCH_BOTS_MIN + 1 &&
                   capture.starts == 2,
               "match: a demo after the hostile lines");

    Com_MatchConsoleShutdown(&match);
    Com_MatchConsoleShutdown(&match);
    Com_MatchConsoleShutdown(NULL);
    Test_Check(!motech_console_has_command(console, "map"), "match: shutdown removes the commands");
    motech_console_destroy(console);
    motech_cvar_registry_destroy(cvars);
}

void Test_Match(void) {
    test_parse_refusals();
    test_format();
    test_lookups();
    test_console();
}
