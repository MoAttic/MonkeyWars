/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the deterministic match seed (com_matchspec.h) and the console commands over it. Pure data, no game, no disk. */
#include "qcommon/com_matchspec.h"
#include "client/cl_runner_catalog.h"
#include "client/cl_runner_match.h"
#include "test_check.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool same(const Com_MatchSpec *a, const Com_MatchSpec *b) {
    return !memcmp(a, b, sizeof *a);
}

static void names(void) {
    Test_Check(!strcmp(Com_MatchLevelName(0), "PROVING GROUNDS") && !strcmp(Com_MatchLevelName(27), "HOPELESS") &&
                   !strcmp(Com_MatchLevelName(35), "STARLIGHT") && !Com_MatchLevelName(-1) &&
                   !Com_MatchLevelName(COM_MATCH_LEVELS),
               "arena names and their ends");
    for (int i = 0; i < COM_MATCH_LEVELS; ++i) {
        char id[8];
        (void)snprintf(id, sizeof id, "%d", i);
        Test_Check(Com_MatchLevelFind(id) == i && Com_MatchLevelFind(Com_MatchLevelName(i)) == i,
                   "every arena by id and by name");
    }
    Test_Check(Com_MatchLevelFind("hopeless") == 27 && Com_MatchLevelFind("The Pit") == 18 &&
                   Com_MatchLevelFind("the_pit") == 18 && Com_MatchLevelFind("defcon-5") == 31,
               "arena slugs");
    Test_Check(Com_MatchLevelFind("36") < 0 && Com_MatchLevelFind("-1") < 0 && Com_MatchLevelFind("") < 0 &&
                   Com_MatchLevelFind(NULL) < 0 && Com_MatchLevelFind("nowhere") < 0,
               "no such arena");
    Test_Check(Com_MatchWeaponFind("minigun") == 6 && Com_MatchWeaponFind("Cerebral Bore") == 18 &&
                   Com_MatchWeaponFind("21") == 21 && Com_MatchWeaponFind("boomerang") == 1 &&
                   Com_MatchWeaponFind("22") < 0 && Com_MatchWeaponFind("nothing") < 0 &&
                   !strcmp(Com_MatchWeaponName(21), "Sentry Turret") && !Com_MatchWeaponName(22),
               "weapons");
    Test_Check(Com_MatchModeFind("fragtag") == 1 && Com_MatchModeFind("Blood Lust") == 2 &&
                   Com_MatchModeFind("1") == 1 && Com_MatchModeFind("3") == 0 && Com_MatchModeFind("") == 0 &&
                   !strcmp(Com_MatchModeName(2), "bloodlust") && !Com_MatchModeName(0),
               "modes");
    Test_Check(Com_MatchCharacterFind("0") == 0 && Com_MatchCharacterFind("18") == 18 &&
                   Com_MatchCharacterFind("19") < 0 && Com_MatchCharacterFind("x") < 0,
               "characters");
}

static void demos(void) {
    static const int levels[] = {0, 3, 27, 1};
    Com_MatchSpec demo;
    for (size_t i = 0; i < COM_MATCH_DEMOS; ++i) {
        Test_Check(Com_MatchSpecDemo(i, &demo) && demo.players == 0 && demo.bots == 2 + (int)i / 4 &&
                       demo.map == levels[i % 4] && demo.mode == COM_MATCH_MODE_INDIVIDUAL &&
                       Com_MatchSpecValidate(&demo, NULL, 0),
                   "each cartridge demo is a valid spec");
    }
    Test_Check(!Com_MatchSpecDemo(COM_MATCH_DEMOS, &demo), "no thirteenth demo");
    Test_Check(Com_MatchDemoCharacter(0) == 0 && Com_MatchDemoCharacter(1) == 3 && Com_MatchDemoCharacter(2) == 8 &&
                   Com_MatchDemoCharacter(3) == 5 && Com_MatchDemoCharacter(4) == -1,
               "demo characters");
}

static void setting(void) {
    Com_MatchSpec spec, before;
    char err[128];
    Com_MatchSpecDefault(&spec);
    Test_Check(Com_MatchSpecValidate(&spec, err, sizeof err), "the default is valid");
    Test_Check(spec.mode == COM_MATCH_MODE_INDIVIDUAL, "and plays Blood Lust, the one type that every arena has");
    before = spec;
    Test_Check(Com_MatchSpecSet(&spec, COM_MATCH_FIELD_MAP, "hopeless", err, sizeof err) && spec.map == 27,
               "arena by name");
    Test_Check(Com_MatchSpecSet(&spec, COM_MATCH_FIELD_MODE, "bloodlust", err, sizeof err) && spec.mode == 2 &&
                   Com_MatchSpecSet(&spec, COM_MATCH_FIELD_DIFFICULTY, "4", err, sizeof err) && spec.difficulty == 4 &&
                   Com_MatchSpecSet(&spec, COM_MATCH_FIELD_MINUTES, "120", err, sizeof err) && spec.minutes == 120 &&
                   Com_MatchSpecSet(&spec, COM_MATCH_FIELD_FRAGS, "999", err, sizeof err) && spec.frag_limit == 999 &&
                   Com_MatchSpecSet(&spec, COM_MATCH_FIELD_TAGS, "0", err, sizeof err) && !spec.tag_limit &&
                   Com_MatchSpecSet(&spec, COM_MATCH_FIELD_VIEWPORTS, "4", err, sizeof err) && spec.viewports == 4,
               "scalar fields at their ends");
    Test_Check(Com_MatchSpecSet(&spec, COM_MATCH_FIELD_WEAPONS, "grenade-launcher,cerebral-bore,minigun,razor-wind",
                                err, sizeof err) &&
                   spec.weapons[0] == 10 && spec.weapons[1] == 18 && spec.weapons[2] == 6 && spec.weapons[3] == 1,
               "weapon list");
    Test_Check(Com_MatchSpecSet(&spec, COM_MATCH_FIELD_WEAPONS, "minigun,-", err, sizeof err) && spec.weapons[0] == 6 &&
                   spec.weapons[1] == -1 && spec.weapons[2] == 6,
               "a short list leaves later seats alone");
    Test_Check(Com_MatchSpecSet(&spec, COM_MATCH_FIELD_CHARACTERS, "0,3,random,18", err, sizeof err) &&
                   spec.characters[2] == -1 && spec.characters[3] == 18,
               "character list");
    /* Refusals leave the spec untouched and say why. */
    Com_MatchSpecDefault(&spec);
    before = spec;
    static const struct {
        Com_MatchField field;
        const char *value;
        const char *why;
    } bad[] = {
        {COM_MATCH_FIELD_MAP, "36", "no such arena"},         {COM_MATCH_FIELD_MAP, "nowhere", "nowhere"},
        {COM_MATCH_FIELD_MODE, "3", "no such mode"},          {COM_MATCH_FIELD_PLAYERS, "5", "players take 0 to 4"},
        {COM_MATCH_FIELD_BOTS, "-1", "bots take 0 to 16"},     {COM_MATCH_FIELD_DIFFICULTY, "5", "difficulty"},
        {COM_MATCH_FIELD_MINUTES, "121", "minutes"},          {COM_MATCH_FIELD_FRAGS, "1000", "limits"},
        {COM_MATCH_FIELD_TAGS, "x", "limits"},                {COM_MATCH_FIELD_VIEWPORTS, "17", "viewports"},
        {COM_MATCH_FIELD_WEAPONS, "minigun,nothing", "nothing"},
        {COM_MATCH_FIELD_WEAPONS, "1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17", "weapon list"},
        {COM_MATCH_FIELD_CHARACTERS, "0,19", "character list"}, {COM_MATCH_FIELD_CHARACTERS, "0,,1", "character list"},
        {COM_MATCH_FIELD_MAP, "", "empty seed"},
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        err[0] = '\0';
        Test_Check(!Com_MatchSpecSet(&spec, bad[i].field, bad[i].value, err, sizeof err) && strstr(err, bad[i].why) &&
                       same(&spec, &before),
                   "a bad seed is refused with its reason and changes nothing");
    }
    Test_Check(!Com_MatchSpecSet(&spec, COM_MATCH_FIELDS, "1", NULL, 0) && !Com_MatchSpecSet(NULL, COM_MATCH_FIELD_MAP, "1", NULL, 0) &&
                   !Com_MatchSpecSet(&spec, COM_MATCH_FIELD_MAP, NULL, NULL, 0),
               "no field, no spec, no value");
}

/** A fake arena source with one pack arena at level 64. */
static int yard_find(const char *name) {
    return strcmp(name, "fixture:yard") ? -1 : 64;
}
static const char *yard_name(int level) {
    return level == 64 ? "fixture:yard" : NULL;
}

/** A pack arena is valid only while the source names it, and every text form holds its name. */
static void arenas(void) {
    Com_MatchSpec spec, back;
    char err[128], text[256];
    Com_MatchSpecDefault(&spec);
    spec.map = 64;
    Test_Check(!Com_MatchSpecValidate(&spec, err, sizeof err) && Com_MatchLevelFind("fixture:yard") < 0,
               "no source, no pack arena");
    Com_MatchArenasSet(yard_find, yard_name);
    Test_Check(Com_MatchLevelFind("fixture:yard") == 64 && !strcmp(Com_MatchLevelName(64), "fixture:yard") &&
                   Com_MatchLevelFind("64") < 0 && !Com_MatchLevelName(65),
               "the source names its arena, never its number");
    Test_Check(Com_MatchSpecValidate(&spec, err, sizeof err) && Com_MatchSpecFormat(&spec, text, sizeof text) &&
                   !strncmp(text, "map=fixture:yard mode=", 22) && Com_MatchSpecParse(&back, text, err, sizeof err) &&
                   same(&back, &spec),
               "the text form writes the name and reads it back");
    Com_MatchArenasSet(NULL, NULL);
    Test_Check(!Com_MatchSpecValidate(&spec, err, sizeof err) && !Com_MatchSpecFormat(&spec, text, sizeof text),
               "a cleared source holds no arena");
}

/** The camera count of a demo: any 1 to bots up to four, defaulting to the bots, refused outside. */
static void cameras(void) {
    Com_MatchSpec spec, before;
    char err[128];
    Com_MatchSpecDefault(&spec);
    Test_Check(Com_MatchCameras(&spec) == 3, "a spec with no cameras set renders one per bot");
    spec.bots = 0;
    Test_Check(Com_MatchCameras(&spec) == 1, "and 1 when it has no bots");
    spec.viewports = 2;
    Test_Check(Com_MatchCameras(&spec) == 2, "a set camera count is kept");

    /* Every players and cameras pair of the demo range plans and validates, with no branch of its own. */
    for (int players = COM_MATCH_BOTS_MIN; players <= COM_MATCH_BOTS_MAX; ++players)
        for (int views = 1; views <= COM_MATCH_BOTS_MAX; ++views) {
            char a[8], b[8];
            const char *argv[] = {a, b};
            (void)snprintf(a, sizeof a, "%d", players);
            (void)snprintf(b, sizeof b, "%d", views);
            Com_MatchSpecDefault(&spec);
            before = spec;
            err[0] = '\0';
            if (views <= players && views <= COM_MATCH_VIEWS) {
                Test_Check(Com_MatchSpecDemoArgs(&spec, 2, argv, err, sizeof err) && spec.players == 0 &&
                               spec.bots == players && spec.viewports == views && Com_MatchCameras(&spec) == views &&
                               Com_MatchSpecValidate(&spec, err, sizeof err),
                           "every players and cameras pair with cameras up to players is a valid demo");
            } else {
                Test_Check(!Com_MatchSpecDemoArgs(&spec, 2, argv, err, sizeof err) && strstr(err, "cameras take") &&
                               same(&spec, &before),
                           "more cameras than bots is refused and changes nothing");
            }
        }

    /* A demo spec is refused when it asks for more cameras than it has bots. */
    Com_MatchSpecDefault(&spec);
    spec.players = 0;
    spec.bots = 2;
    spec.viewports = 3;
    Test_Check(!Com_MatchSpecValidate(&spec, err, sizeof err) && strstr(err, "3 cameras need 3 bots, a demo has 2"),
               "validation refuses a camera for no bot");
    spec.viewports = 2;
    Test_Check(Com_MatchSpecValidate(&spec, err, sizeof err), "and takes one per bot");

    /* Argument forms. */
    const char *full[] = {"4", "3", "hopeless", "bloodlust"};
    Com_MatchSpecDefault(&spec);
    spec.players = 2;
    spec.bots = 2;
    spec.weapons[1] = 6;
    spec.difficulty = 4;
    Test_Check(Com_MatchSpecDemoArgs(&spec, 4, full, err, sizeof err) && spec.players == 0 && spec.bots == 4 &&
                   spec.viewports == 3 && spec.map == 27 && spec.mode == COM_MATCH_MODE_INDIVIDUAL &&
                   spec.weapons[1] == 6 && spec.difficulty == 4,
               "four arguments set players, cameras, arena and mode and keep the rest of the pending spec");
    const char *one[] = {"3"};
    Test_Check(Com_MatchSpecDemoArgs(&spec, 1, one, err, sizeof err) && spec.bots == 3 && spec.viewports == 3 &&
                   spec.map == 27,
               "players alone gives one camera per bot and keeps the arena");
    Com_MatchSpecDefault(&spec);
    Test_Check(Com_MatchSpecDemoArgs(&spec, 0, NULL, err, sizeof err) && spec.players == 0 && spec.bots == 3 &&
                   spec.viewports == 3,
               "no arguments run the pending bots as a demo with a camera each");
    spec.players = 3;
    spec.bots = 1;
    spec.viewports = 0;
    Test_Check(Com_MatchSpecDemoArgs(&spec, 0, NULL, err, sizeof err) && spec.bots == COM_MATCH_FILL &&
                   spec.viewports == COM_MATCH_FILL,
               "a spec with too few bots seats four");
    const char *many[] = {"16", "6"};
    Com_MatchSpecDefault(&spec);
    Test_Check(Com_MatchSpecDemoArgs(&spec, 1, many, err, sizeof err) && spec.bots == 16 &&
                   spec.viewports == COM_MATCH_VIEWS_UNASKED,
               "sixteen bots with no camera count share four cameras");
    Test_Check(Com_MatchSpecDemoArgs(&spec, 2, many, err, sizeof err) && spec.bots == 16 && spec.viewports == 6,
               "and show six when asked");
    const char *by_name[] = {"2", "2", "The Pit", "frag-tag"};
    Test_Check(Com_MatchSpecDemoArgs(&spec, 4, by_name, err, sizeof err) && spec.map == 18 &&
                   spec.mode == COM_MATCH_MODE_FRAG_TAG,
               "arena and mode take the names the map and mode commands take");

    /* Refusals leave the spec alone and name the word. */
    Com_MatchSpecDefault(&spec);
    before = spec;
    static const struct {
        const char *words[5];
        int count;
        const char *why;
    } bad[] = {
        {{"1"}, 1, "players take 2 to 16: \"1\""},       {{"17"}, 1, "players take 2 to 16: \"17\""},
        {{""}, 1, "players take 2 to 16: \"\""},         {{"2x"}, 1, "players take"},
        {{"-3"}, 1, "players take"},                     {{"3", "4"}, 2, "cameras take 1 to 3: \"4\""},
        {{"3", "0"}, 2, "cameras take 1 to 3: \"0\""}, {{"3", "-1"}, 2, "cameras take 1 to 3"},
        {{"3", "two"}, 2, "cameras take 1 to 3: \"two\""}, {{"3", "3", "36"}, 3, "no such arena: \"36\""},
        {{"3", "3", "0", "3"}, 4, "no such mode: \"3\""}, {{"3", "3", "0", ""}, 4, "no such mode"},
        {{"2", "2", "0", "1", "1"}, 5, "usage: demo [players [cameras [arena [mode]]]]"},
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        err[0] = '\0';
        Test_Check(!Com_MatchSpecDemoArgs(&spec, bad[i].count, bad[i].words, err, sizeof err) && strstr(err, bad[i].why) &&
                       same(&spec, &before),
                   "a bad demo argument is refused with its reason and changes nothing");
    }
    Test_Check(!Com_MatchSpecDemoArgs(NULL, 0, NULL, err, sizeof err) && !Com_MatchSpecDemoArgs(&spec, 1, NULL, err, sizeof err) &&
                   !Com_MatchSpecDemoArgs(&spec, -1, NULL, NULL, 0),
               "no spec, missing words and a negative count are refused");
}

static void validating(void) {
    Com_MatchSpec spec;
    char err[128];
    Com_MatchSpecDefault(&spec);
    for (int players = 1; players <= 4; ++players) {
        spec.players = players;
        for (spec.bots = 0; spec.bots <= COM_MATCH_SEATS - players; ++spec.bots)
            Test_Check(Com_MatchSpecValidate(&spec, err, sizeof err), "Quickmatch fills every seat");
        Test_Check(!Com_MatchSpecValidate(&spec, err, sizeof err) && strstr(err, "seat"), "one bot too many");
    }
    spec.players = 0;
    for (int bots = 0; bots <= COM_MATCH_SEATS + 1; ++bots) {
        spec.bots = bots;
        Test_Check(Com_MatchSpecValidate(&spec, NULL, 0) == (bots >= 2 && bots <= 16), "a demo seats 2 to 16 bots");
    }
    Test_Check(!Com_MatchSpecValidate(&spec, err, sizeof err) && strstr(err, "2 to 16 bots"), "demo reason");
    Com_MatchSpecDefault(&spec);
    spec.bots = 0;
    spec.viewports = 2;
    Test_Check(!Com_MatchSpecValidate(&spec, err, sizeof err) && strstr(err, "2 views need 2 fighters"),
               "a view needs a fighter");
    Com_MatchSpecDefault(&spec);
    Test_Check(!Com_MatchSpecValidate(NULL, err, sizeof err), "no spec");
#define BAD(field, value, why)                                                                                     \
    do {                                                                                                          \
        Com_MatchSpec copy = spec;                                                                                \
        copy.field = value;                                                                                       \
        err[0] = '\0';                                                                                            \
        Test_Check(!Com_MatchSpecValidate(&copy, err, sizeof err) && strstr(err, why), "refuses " #field);       \
    } while (0)
    BAD(map, -1, "arena");
    BAD(map, 36, "arena");
    BAD(mode, 0, "mode");
    BAD(mode, 3, "mode");
    BAD(players, 5, "players");
    BAD(difficulty, 5, "difficulty");
    BAD(difficulty, -1, "difficulty");
    BAD(minutes, 121, "minutes");
    BAD(frag_limit, 1000, "limit");
    BAD(tag_limit, -1, "limit");
    BAD(viewports, COM_MATCH_VIEWS + 1, "viewports");
    BAD(characters[2], 19, "seat 3 character 19");
    BAD(characters[0], -2, "character");
    BAD(weapons[3], 22, "seat 4 weapon 22");
    BAD(weapons[1], -2, "weapon");
#undef BAD
    /* A refusal with no buffer is still a refusal. */
    spec.map = 99;
    Test_Check(!Com_MatchSpecValidate(&spec, NULL, 0), "no error buffer");
}

static void serialization(void) {
    char text[256], again[256], err[128];
    Com_MatchSpec spec, parsed;
    Com_MatchSpecDefault(&spec);
    Test_Check(Com_MatchSpecFormat(&spec, text, sizeof text) &&
                   !strcmp(text, "map=0 mode=2 players=1 bots=3 skill=2 min=0 frags=0 tags=0 views=0 chars=-,-,-,-,-,-,-,-,-,-,-,-,-,-,-,- weapons=-,-,-,-,-,-,-,-,-,-,-,-,-,-,-,-"),
               "the default's exact bytes");
    Test_Check(Com_MatchSpecDemo(10, &spec) && Com_MatchSpecFormat(&spec, text, sizeof text) &&
                   !strcmp(text, "map=27 mode=2 players=0 bots=4 skill=2 min=0 frags=0 tags=0 views=0 chars=-,-,-,-,-,-,-,-,-,-,-,-,-,-,-,- weapons=-,-,-,-,-,-,-,-,-,-,-,-,-,-,-,-"),
               "demo 10's exact bytes");
    /* Every arena with both modes and every player count: equal specs give equal bytes, and the text parses back. */
    size_t checked = 0;
    for (int map = 0; map < COM_MATCH_LEVELS; ++map)
        for (int mode = 1; mode <= 2; ++mode)
            for (int players = 0; players <= 4; ++players) {
                Com_MatchSpecDefault(&spec);
                spec.map = map;
                spec.mode = mode;
                spec.players = players;
                spec.bots = players ? 4 - players : 2 + map % 3;
                spec.difficulty = map % 5;
                spec.minutes = map;
                spec.frag_limit = map * 7;
                spec.tag_limit = map * 3;
                spec.viewports = players;
                for (int seat = 0; seat < COM_MATCH_SEATS; ++seat) {
                    spec.characters[seat] = (map + seat) % 20 - 1;
                    spec.weapons[seat] = (map * 3 + seat) % 23 - 1;
                }
                Test_Check(Com_MatchSpecValidate(&spec, err, sizeof err), "fixture is valid");
                Test_Check(Com_MatchSpecFormat(&spec, text, sizeof text) && Com_MatchSpecFormat(&spec, again, sizeof again) &&
                               !strcmp(text, again),
                           "formatting twice gives the same bytes");
                Test_Check(Com_MatchSpecParse(&parsed, text, err, sizeof err) && same(&parsed, &spec),
                           "the text parses back to the same spec");
                ++checked;
            }
    Test_Check(checked == 360, "every arena, mode and player count");
    /* Capacity: exact fits, one byte short is refused and leaves an empty string. */
    Com_MatchSpecDefault(&spec);
    size_t length = Com_MatchSpecFormat(&spec, text, sizeof text);
    Test_Check(length && Com_MatchSpecFormat(&spec, again, length + 1) == length && !strcmp(again, text),
               "exact capacity");
    again[0] = 'x';
    Test_Check(Com_MatchSpecFormat(&spec, again, length) == 0 && !again[0] && Com_MatchSpecFormat(&spec, again, 0) == 0,
               "one byte short");
    /* A short text names some fields only; the rest are the default's. */
    Test_Check(Com_MatchSpecParse(&parsed, "map=hopeless  mode=bloodlust", err, sizeof err) && parsed.map == 27 &&
                   parsed.mode == 2 && parsed.players == 1 && parsed.bots == 3,
               "a partial text over the default");
    Test_Check(Com_MatchSpecParse(&parsed, "", err, sizeof err) && !Com_MatchSpecParse(&parsed, NULL, err, sizeof err),
               "an empty text is the default, no text is refused");
    Com_MatchSpecDefault(&spec);
    parsed = spec;
    static const struct {
        const char *text, *why;
    } refused[] = {
        {"map=1 map=2", "seed given twice"},
        {"colour=red", "not a match seed"},
        {"map", "not a match seed"},
        {"map=99", "no such arena"},
        {"players=0 bots=1", "2 to 16 bots"},
        {"players=2 bots=15", "2 players seat 0 to 14 bots"},
        {"weapons=a,b", "weapon list"},
        {"mode=1 mode=2", "seed given twice"},
    };
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i) {
        err[0] = '\0';
        Test_Check(!Com_MatchSpecParse(&parsed, refused[i].text, err, sizeof err) && strstr(err, refused[i].why) &&
                       same(&parsed, &spec),
                   "a bad text is refused with its reason and changes nothing");
    }
}

typedef struct {
    size_t starts;
    Com_MatchSpec last;
    bool refuse;
} Starts;
static bool fake_start(void *context, const Com_MatchSpec *spec, char *err, size_t err_size) {
    Starts *starts = context;
    if (starts->refuse) {
        (void)snprintf(err, err_size, "no level data");
        return false;
    }
    ++starts->starts;
    starts->last = *spec;
    return true;
}
/** A MoTech console over its own cvar registry, with the last printed line kept. */
typedef struct {
    MoTechCvarRegistry *cvars;
    MoTechConsole *console;
    char last[256];
} Host;
static void capture(void *user, const char *text) {
    Host *host = user;
    (void)snprintf(host->last, sizeof host->last, "%s", text);
}
static void host_open(Host *host) {
    host->cvars = motech_cvar_registry_create();
    host->console = motech_console_create(host->cvars);
    host->last[0] = '\0';
    Test_Check(host->cvars && host->console, "console and registry are made");
    motech_console_set_output(host->console, capture, host);
}
static void host_close(Host *host) {
    motech_console_destroy(host->console);
    motech_cvar_registry_destroy(host->cvars);
}
static const char *last_line(const Host *host) {
    return host->last;
}
static void line(Host *host, const char *text) {
    (void)motech_console_exec(host->console, text);
}

static void console(void) {
    Host common;
    host_open(&common);
    const size_t builtin = motech_console_command_count(common.console);
    Com_MatchConsole console;
    Starts starts = {0};
    Test_Check(Com_MatchConsoleInit(&console, common.console, fake_start, nullptr, nullptr, &starts), "console registers");
    Test_Check(motech_console_command_count(common.console) == builtin + 16 &&
                   motech_console_has_command(common.console, "map") &&
                   strstr(motech_console_help(common.console, "demo"), "demo"),
               "its commands register and carry help");
    Test_Check(strstr(motech_console_help(common.console, "demo"), "demo [players [cameras [arena [mode]]]]") &&
                   strstr(motech_console_help(common.console, "demo"), "cameras 1 to players") &&
                   strstr(motech_console_help(common.console, "views"), "camera count"),
               "the demo help names its arguments and the camera range");
    Com_MatchConsole second;
    Test_Check(!Com_MatchConsoleInit(&second, common.console, nullptr, nullptr, nullptr, nullptr) &&
                   motech_console_command_count(common.console) == builtin + 16,
               "a second console is refused and registers nothing");

    line(&common, "map hopeless");
    Test_Check(starts.starts == 1 && starts.last.map == 27 && starts.last.players == 1 && starts.last.bots == 3 &&
                   console.spec.map == 27,
               "map seeds and starts a Quickmatch match");
    line(&common, "mode bloodlust");
    line(&common, "players 3");
    Test_Check(console.spec.mode == 2 && console.spec.players == 3 && console.spec.bots == 1 && starts.starts == 1,
               "mode and players only edit the pending spec");
    line(&common, "bots 14");
    Test_Check(console.spec.bots == 1 && strstr(last_line(&common), "3 players seat 0 to 13 bots"),
               "bots that break the seat rule are refused");
    line(&common, "weapons minigun,-,sentry-turret");
    Test_Check(console.spec.weapons[0] == 6 && console.spec.weapons[1] == -1 && console.spec.weapons[2] == 21,
               "weapons seat by seat");
    line(&common, "weapons");
    Test_Check(!strcmp(last_line(&common), "\"weapons\" is \"6,-,21,-,-,-,-,-,-,-,-,-,-,-,-,-\""), "weapons answers with the list");
    line(&common, "weapons minigun,nothing");
    Test_Check(strstr(last_line(&common), "nothing") && console.spec.weapons[0] == 6, "a bad weapon changes nothing");
    line(&common, "matchspec");
    Test_Check(!strcmp(last_line(&common), "map=27 mode=2 players=3 bots=1 skill=2 min=0 frags=0 tags=0 views=0 chars=-,-,-,-,-,-,-,-,-,-,-,-,-,-,-,- weapons=6,-,21,-,-,-,-,-,-,-,-,-,-,-,-,-"),
               "matchspec prints the pending seed");

    line(&common, "demo");
    Test_Check(starts.starts == 2 && starts.last.players == 0 && starts.last.bots == 4 && starts.last.map == 27 &&
                   starts.last.weapons[2] == 21 && console.spec.players == 3,
               "demo runs the pending seed as a demo and leaves the pending spec alone");
    for (int views = 1; views <= 4; ++views) {
        char text[16];
        (void)snprintf(text, sizeof text, "views %d", views);
        line(&common, text);
        Test_Check(console.spec.viewports == views, "views sets one to four demo views");
        line(&common, "demo 4");
        Test_Check(starts.last.players == 0 && starts.last.bots == 4 && starts.last.viewports == 4 &&
                       console.spec.viewports == views,
                   "a demo with players and no cameras has one camera per bot and leaves the pending spec alone");
        line(&common, "demo");
        Test_Check(starts.last.players == 0 && starts.last.viewports == views, "a pending demo carries the views");
    }
    line(&common, "views");
    Test_Check(!strcmp(last_line(&common), "\"views\" is \"4\""), "views answers");
    line(&common, "views 17");
    Test_Check(strstr(last_line(&common), "viewports take 0 to 16") && console.spec.viewports == 4, "views out of range");
    line(&common, "skill 4");
    Test_Check(console.spec.difficulty == 4, "skill sets the bot rank");
    line(&common, "skill");
    Test_Check(!strcmp(last_line(&common), "\"skill\" is \"4\""), "skill answers");
    line(&common, "skill hard");
    Test_Check(strstr(last_line(&common), "skill:") && console.spec.difficulty == 4, "a bad skill changes nothing");
    line(&common, "views 0");
    starts.starts = 2;
    line(&common, "demo 3");
    Test_Check(starts.starts == 3 && starts.last.map == 27 && starts.last.bots == 3 && starts.last.players == 0 &&
                   starts.last.viewports == 3 && console.spec.players == 3,
               "demo 3 is a 3 bot demo with 3 cameras on the pending arena");
    line(&common, "demo 4 2 the-pit bloodlust");
    Test_Check(starts.starts == 4 && starts.last.bots == 4 && starts.last.viewports == 2 && starts.last.map == 18 &&
                   starts.last.mode == COM_MATCH_MODE_INDIVIDUAL && starts.last.players == 0,
               "demo takes players, cameras, arena and mode");
    line(&common, "demo 2 1 5 fragtag");
    Test_Check(starts.starts == 5 && starts.last.bots == 2 && starts.last.viewports == 1 && starts.last.map == 5 &&
                   starts.last.mode == COM_MATCH_MODE_FRAG_TAG,
               "one camera follows one bot of two");
    static const struct {
        const char *text, *why;
    } refused[] = {
        {"demo 1", "players take 2 to 16"},          {"demo 17", "players take 2 to 16"},
        {"demo x", "players take 2 to 16"},          {"demo 3 4", "cameras take 1 to 3"},
        {"demo 4 0", "cameras take 1 to 4"},        {"demo 4 x", "cameras take 1 to 4"},
        {"demo 4 4 nowhere", "no such arena"},      {"demo 4 4 hopeless nothing", "no such mode"},
        {"demo 2 2 1 1 1", "usage: demo [players [cameras [arena [mode]]]]"},
    };
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i) {
        line(&common, refused[i].text);
        Test_Check(starts.starts == 5 && strstr(last_line(&common), "demo: ") && strstr(last_line(&common), refused[i].why),
                   "a refused demo says why and starts nothing");
    }
    line(&common, "demo 0");
    Test_Check(starts.starts == 5 && strstr(last_line(&common), "players take 2 to 16"), "a demo of no bots is refused");
    starts.starts = 3;
    line(&common, "players 0");
    Test_Check(console.spec.players == 0 && console.spec.bots == 4, "no humans leaves a demo bot count");
    line(&common, "players 9");
    Test_Check(strstr(last_line(&common), "players take 0 to 4") && console.spec.players == 0, "players out of range");
    line(&common, "map");
    Test_Check(!strcmp(last_line(&common), "\"map\" is \"27 HOPELESS\""), "map with no argument answers");
    line(&common, "map 1 2");
    Test_Check(strstr(last_line(&common), "usage") && starts.starts == 3, "too many arguments print the usage");
    line(&common, "map nowhere");
    Test_Check(strstr(last_line(&common), "no such arena") && console.spec.map == 27, "no such arena");
    starts.refuse = true;
    line(&common, "demo 2");
    Test_Check(strstr(last_line(&common), "no level data"), "a start refusal reaches the console");
    starts.refuse = false;

    Com_MatchConsoleShutdown(&console);
    Test_Check(motech_console_command_count(common.console) == builtin && !motech_console_has_command(common.console, "map"),
               "shutdown unregisters them");
    Test_Check(Com_MatchConsoleInit(&console, common.console, nullptr, nullptr, nullptr, nullptr), "and they register again");
    line(&common, "map 0");
    Test_Check(strstr(last_line(&common), "no game is running"), "no game running");
    line(&common, "demo 3 2");
    Test_Check(strstr(last_line(&common), "demo: no game is running"), "a demo with no game running is refused");
    host_close(&common);
}

/* The runner's console scenarios type these lines. Run through the real commands they must give the match each scenario
 * says the game must seat, so the live run (ctest -L slice) checks the game against a seed the commands really make. */
static void runner_console_scenarios(void) {
    static const char *const ids[] = {"console-quickmatch-2p-hopeless", "console-quickmatch-3p-cathedral",
                                      "console-demo-3bot-stronghold"};
    for (size_t i = 0; i < sizeof ids / sizeof *ids; ++i) {
        const RunnerScenario *scenario = runner_scenario_find(ids[i]);
        Test_Check(scenario && runner_scenario_layer(scenario) == RUNNER_LAYER_SLICE && !scenario->gated,
                   "a console scenario is in the default set and holds no frame floor");
        Host ctx;
        host_open(&ctx);
        Com_MatchConsole con;
        Starts starts = {0};
        Test_Check(Com_MatchConsoleInit(&con, ctx.console, fake_start, nullptr, nullptr, &starts), "console registers");
        size_t typed = 0;
        for (const RunnerStep *step = scenario->steps; step->kind != RUNNER_STEP_END; ++step) {
            if (step->kind != RUNNER_STEP_CONSOLE) continue;
            Test_Check(step->note && step->note[0], "a console step carries its line");
            line(&ctx, step->note);
            ++typed;
        }
        RunnerMatch match;
        Test_Check(typed == 3 && starts.starts == 1, "three lines start exactly one match");
        Runner_MatchFromSpec(&match, &starts.last);
        const RunnerMatch *want = &scenario->match;
        Test_Check(match.start == want->start && match.humans == want->humans && match.bots == want->bots &&
                       match.level == want->level && (want->start == RUNNER_ATTRACT || match.kind == want->kind),
                   "the console lines make the match the scenario expects");
        Com_MatchConsoleShutdown(&con);
        host_close(&ctx);
    }
}

/* The clock of a round asks through Runner_TakeRoundEnd. This one serves the endmatch request alone, as the runner does
 * with no scenario. */
int Runner_TakeRoundEnd(int kind) {
    return kind == RUNNER_END_TIME_UP && Runner_TakeConsoleRoundEnd();
}

static void round_end(void) {
    char err[64] = "";
    float clock = 0.0f;
    Test_Check(!Runner_RequestRoundEnd(false, err, sizeof err) && !strcmp(err, "no match is in play"),
               "endmatch is refused outside a match");
    RUNNER_ROUND_CLOCK(clock);
    Test_Check(clock == 0.0f, "a refused endmatch leaves the clock alone");

    Test_Check(!Runner_RoundEndWaiting() && Runner_RequestRoundEnd(true, err, sizeof err) && Runner_RoundEndWaiting(),
               "endmatch is taken in a match and waits");
    RUNNER_ROUND_CLOCK(clock);
    Test_Check(clock == 0.001f && !Runner_RoundEndWaiting(), "a match with no time limit ends too");
    clock = 90.0f;
    RUNNER_ROUND_CLOCK(clock);
    Test_Check(clock == 90.0f, "one request ends one round");

    Test_Check(Runner_RequestRoundEnd(true, err, sizeof err), "endmatch again");
    Runner_CancelRoundEnd();
    RUNNER_ROUND_CLOCK(clock);
    Test_Check(clock == 90.0f, "a new match drops a request no round took");
}

/* The boss and trial launches: the parser, the two commands and the pending request the frontend takes. */
typedef struct {
    size_t starts;
    Com_TrialSpec last;
} Trials;
static bool fake_trial(void *context, const Com_TrialSpec *spec, char *err, size_t err_size) {
    (void)err;
    (void)err_size;
    Trials *trials = context;
    ++trials->starts;
    trials->last = *spec;
    return true;
}

/** One pack boss, whose arena is level 70. */
static int fake_boss_level(const char *name) {
    return strcmp(name, "fixture:warden") == 0 ? 70 : -1;
}

/* A pack boss launches in its own arena, alone or with a second player. */
/** The frontend takes the fight with a bot beside player 1 as a match of two teams. */
static void frontend_takes_the_fight(const Com_TrialSpec *spec) {
    char err[64] = "";
    RunnerMatch match;
    Test_Check(Runner_RequestTrial(spec, err, sizeof err) && Runner_TakeConsoleMatch(RUNNER_OWNER_MAIN_MENU, &match), err);
    Test_Check(match.start == RUNNER_BOSS && match.level == 70 && match.kind == COM_MATCH_TEAMS &&
                   !strcmp(match.pack_boss, "fixture:warden"),
               "the fight is a team match");
    Test_Check(match.humans == 1 && match.bots == 1 && match.characters[0] == 3 && match.characters[1] == -1 &&
                   match.loadouts[0] == -1,
               "it seats the player and the bot");
}

static void pack_boss_launches(void) {
    Host host;
    host_open(&host);
    Com_MatchConsole con;
    Trials trials = {0};
    Test_Check(Com_MatchConsoleInit(&con, host.console, nullptr, nullptr, fake_trial, &trials), "console registers");
    line(&host, "boss fixture:warden");
    Test_Check(trials.starts == 0 && strstr(last_line(&host), "no pack has the boss"), "no pack is open yet");
    Com_MatchBossesSet(fake_boss_level);
    line(&host, "boss fixture:warden");
    Test_Check(trials.starts == 1 && trials.last.trial == 70 && !strcmp(trials.last.pack_boss, "fixture:warden") &&
                   trials.last.partner == COM_PARTNER_NONE && trials.last.character == COM_TRIAL_CHARACTER_AUTO,
               "one player against a pack boss");
    line(&host, "boss fixture:warden 3 human:2");
    Test_Check(trials.starts == 2 && trials.last.character == 3 && trials.last.partner == COM_PARTNER_HUMAN &&
                   trials.last.partner_character == 2,
               "a second person");
    line(&host, "boss fixture:warden 3 bot");
    Test_Check(trials.starts == 3 && trials.last.partner == COM_PARTNER_BOT &&
                   trials.last.partner_character == COM_TRIAL_CHARACTER_AUTO,
               "a bot beside the player");
    frontend_takes_the_fight(&trials.last);
    Com_MatchConsoleShutdown(&con);
    host_close(&host);
}

static void trial_launches(void) {
    Test_Check(Com_BossFind("bastille") == 4 && Com_BossFind("mantid") == 9 && Com_BossFind("symbiont") == 22 &&
                   Com_BossFind("talset") == 35 && Com_BossFind("turok") == -1,
               "the four bosses by name");
    Host host;
    host_open(&host);
    Com_MatchConsole con;
    Trials trials = {0};
    Test_Check(Com_MatchConsoleInit(&con, host.console, nullptr, nullptr, fake_trial, &trials), "console registers");
    line(&host, "boss mantid");
    Test_Check(trials.starts == 1 && trials.last.trial == 9 && trials.last.boss &&
                   trials.last.character == COM_TRIAL_CHARACTER_AUTO,
               "boss launches its trial with the character left to the game");
    line(&host, "trial 0 2");
    Test_Check(trials.starts == 2 && trials.last.trial == 0 && !trials.last.boss && trials.last.character == 2,
               "trial launches with a character");
    line(&host, "trial 35");
    Test_Check(trials.starts == 3 && trials.last.trial == 35, "the last trial");
    static const struct {
        const char *text, *why;
    } refused[] = {
        {"trial", "usage: trial"},
        {"trial 36", "no such trial"},
        {"trial -1", "no such trial"},
        {"trial hopeless", "no such trial"},
        {"trial 1 11", "no such trial character"},
        {"trial 1 14", "no such trial character"},
        {"trial 1 19", "no such trial character"},
        {"boss", "usage: boss"},
        {"boss 4", "no such boss"},
        {"boss talset 1 2", "only a pack boss"},
        {"boss talset 1 bot 2", "usage: boss"},
        {"trial 1 2 bot", "usage: trial"},
        {"boss fixture:nobody", "no pack has the boss"},
        {"boss fixture:warden 0 robot", "no such partner"},
        {"boss fixture:warden 0 bot:99", "no such partner"},
        {"boss fixture:warden 0 bots", "no such partner"},
    };
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i) {
        line(&host, refused[i].text);
        Test_Check(strstr(last_line(&host), refused[i].why) && trials.starts == 3,
                   "a bad launch says why and starts nothing");
    }
    Com_MatchConsoleShutdown(&con);
    host_close(&host);

    char err[64] = "";
    RunnerMatch match;
    const Com_TrialSpec spec = {.trial = 22, .character = COM_TRIAL_CHARACTER_AUTO, .boss = true};
    const Com_TrialSpec outside = {.trial = 36};
    Test_Check(!Runner_RequestTrial(&outside, err, sizeof err) && strstr(err, "no such trial") && !Runner_MatchPending(),
               "a trial outside the arenas queues nothing");
    Test_Check(Runner_RequestTrial(&spec, err, sizeof err) && Runner_MatchPending(), "a trial is queued");
    Test_Check(!Runner_TakeConsoleMatch(RUNNER_OWNER_MAIN_MENU + 1000, &match) && Runner_MatchPending(),
               "it waits for a screen it can start from");
    Test_Check(Runner_TakeConsoleMatch(RUNNER_OWNER_PRESS_ANY_BUTTON, &match) && match.start == RUNNER_TRIAL &&
                   match.level == 22 && match.boss == 1 && match.characters[0] == -1 && match.humans == 1 &&
                   !Runner_MatchPending(),
               "it starts once, from the press prompt too");
}

int main(void) {
    pack_boss_launches();
    trial_launches();
    round_end();
    runner_console_scenarios();
    names();
    demos();
    setting();
    validating();
    arenas();
    cameras();
    serialization();
    console();
    return 0;
}
