/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The qcommon text units: number, name and seed parsing, one line formatting into short buffers,
 * the console output lines and the JSON text rules. */
#include "suite.h"

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_text.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "qcommon/com_json.h"
#include "qcommon/com_matchspec.h"
#include "qcommon/com_seat.h"
#include "sys/sys_commands.h"
#include "sys/sys_options.h"

static void check_numbers(void) {
    static const char *const refused[] = {
        "",  " 1",  "1 ", "+1",  "1.0", "0x10", "--1",
        "-", "1\n", "a",  "\t1", "101", "-101", "99999999999999999999"};
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i) {
        int out = 77;
        Test_Check(!Com_MatchParseInt(refused[i], -100, 100, &out) && out == 77,
                   "a refused number");
    }
    int out = 0;
    Test_Check(Com_MatchParseInt("-100", -100, 100, &out) && out == -100, "the low end");
    Test_Check(Com_MatchParseInt("100", -100, 100, &out) && out == 100, "the high end");
    Test_Check(Com_MatchParseInt("007", 0, 100, &out) && out == 7, "leading zeros read as decimal");
    Test_Check(!Com_MatchParseInt(nullptr, 0, 1, &out) && !Com_MatchParseInt("1", 0, 1, nullptr),
               "no argument");
}

static void check_names(void) {
    for (int i = 0; i < COM_MATCH_LEVELS; ++i) {
        Test_Check(Com_MatchLevelFind(Com_MatchLevelName(i)) == i, "every arena name reads back");
        Suite_Note(Com_MatchLevelName(i));
    }
    for (int i = 0; i < COM_MATCH_WEAPONS; ++i) {
        Test_Check(Com_MatchWeaponFind(Com_MatchWeaponName(i)) == i,
                   "every weapon name reads back");
        Suite_Note(Com_MatchWeaponName(i));
    }
    Test_Check(Com_MatchLevelFind("the__PIT") == 18 && Com_MatchLevelFind("The -_ Pit") == 18,
               "case, spaces and underscores fold to one dash");
    Test_Check(Com_MatchWeaponFind("tek-bow") == 2 && Com_MatchWeaponFind("BOOMERANG") == 1,
               "aliases");
    static char huge[5000];
    memset(huge, 'a', sizeof huge - 1);
    memcpy(huge, "The Pit", 7);
    Test_Check(Com_MatchLevelFind(huge) == -1 && Com_MatchWeaponFind(huge) == -1 &&
                   Com_MatchModeFind(huge) == 0,
               "a long text never matches its prefix");
    Test_Check(Com_MatchLevelFind("36") == -1 && Com_MatchLevelFind("-1") == -1 &&
                   Com_MatchLevelFind("") == -1 && Com_MatchLevelFind(nullptr) == -1,
               "no such arena");
    Test_Check(Com_MatchLevelFind("the\tpit") == -1 && Com_MatchLevelFind("the pit\n") == -1 &&
                   Com_MatchLevelFind("th\xc3\xa9 pit") == -1,
               "control and non-ASCII bytes are not folded");
    Test_Check(Com_MatchModeFind("Frag_Tag") == COM_MATCH_MODE_FRAG_TAG &&
                   Com_MatchModeFind("BLOOD LUST") == COM_MATCH_MODE_INDIVIDUAL &&
                   !Com_MatchModeFind("frag tag "),
               "mode names");
}

static size_t longest_seen;

static int measure(const char *entry) {
    const size_t length = strlen(entry);
    if (length > longest_seen)
        longest_seen = length;
    return 1;
}

static void check_seat_lists(void) {
    int seats[COM_MATCH_SEATS] = {9, 9, 9, 9, 9, 9};
    char err[64];
    enum { LONGEST = COM_MATCH_NAME_BYTES - 1 };
    char entry[LONGEST + 2];
    memset(entry, 'w', sizeof entry);
    entry[LONGEST] = '\0';
    longest_seen = 0;
    Test_Check(Com_MatchParseSeats(entry, measure, seats, "list", err, sizeof err) &&
                   longest_seen == LONGEST,
               "the longest entry is passed whole");
    entry[LONGEST] = 'w';
    entry[LONGEST + 1] = '\0';
    seats[0] = 9;
    longest_seen = 0;
    Suite_Poison(err, sizeof err);
    Test_Check(!Com_MatchParseSeats(entry, measure, seats, "list", err, 12) && !longest_seen &&
                   seats[0] == 9,
               "an entry one byte longer is refused, not cut");
    Test_Check(!strcmp(err, "list: \"wwww"), "the refusal is cut and ends");
    Suite_Untouched(err, 12, sizeof err, "nothing past the refusal buffer");
    Suite_Note(err);
    Test_Check(!Com_MatchParseSeats("1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,"
                                    "1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1",
                                    Com_MatchCharacterFind, seats, "list", nullptr, 0),
               "a seventeenth seat");
    Test_Check(!Com_MatchParseSeats("1,,3", Com_MatchCharacterFind, seats, "list", nullptr, 0),
               "an empty entry");
    Test_Check(!Com_MatchParseSeats("1,", Com_MatchCharacterFind, seats, "list", nullptr, 0),
               "a trailing comma");
    Test_Check(Com_MatchParseSeats("-,random", Com_MatchCharacterFind, seats, "list", nullptr, 0) &&
                   seats[0] == -1 && seats[1] == -1 && seats[2] == 9,
               "unnamed seats keep their value");
}

/* Every capacity from none to the whole line: the text is whole or empty, and nothing lands past
 * the capacity. */
static void check_format_bounds(void) {
    Com_MatchSpec spec;
    Suite_Poison(&spec, sizeof spec);
    Com_MatchSpecDefault(&spec);
    spec.minutes = COM_MATCH_MINUTES_MAX;
    spec.frag_limit = spec.tag_limit = COM_MATCH_LIMIT_MAX;
    char whole[256];
    const size_t length = Com_MatchSpecFormat(&spec, whole, sizeof whole);
    Test_Check(length > 0 && length == strlen(whole), "the seed formats");
    Suite_Note(whole);
    for (size_t capacity = 0; capacity <= length + 1; ++capacity) {
        char out[256];
        Suite_Poison(out, sizeof out);
        const size_t written = Com_MatchSpecFormat(&spec, out, capacity);
        if (capacity > length)
            Test_Check(written == length && !strcmp(out, whole), "it fits exactly");
        else
            Test_Check(!written && (!capacity || !out[0]), "a short buffer holds an empty text");
        Suite_Untouched(out, capacity, sizeof out, "nothing past the seed buffer");
    }
    int seats[COM_MATCH_SEATS] = {18, -1, 0, 21};
    for (int seat = 4; seat < COM_MATCH_SEATS; ++seat)
        seats[seat] = -1;
    static const char list[] = "18,-,0,21";
    for (size_t capacity = 0; capacity <= sizeof list; ++capacity) {
        char out[64];
        Suite_Poison(out, sizeof out);
        const size_t written = Com_MatchWeaponsFormat(seats, out, capacity);
        Test_Check(capacity >= sizeof list ? written == sizeof list - 1 && !strcmp(out, list)
                                           : !written && (!capacity || !out[0]),
                   "the seat list is whole or empty");
        Suite_Untouched(out, capacity, sizeof out, "nothing past the seat list buffer");
    }
    Com_MatchSpec back;
    Suite_Poison(&back, sizeof back);
    char err[128];
    Test_Check(Com_MatchSpecParse(&back, whole, err, sizeof err) &&
                   !memcmp(&back, &spec, sizeof spec),
               "the line reads back");
}

static void check_seed_refusals(void) {
    static const char *const refused[] = {
        "map=1\nmode=1", "map=1\tmode=1", "map",      "=1",     "map=",    "Map=1",
        "map=1 map=1",   "map=\"1\"",     "colour=1", "map==1", "map=1\\", "\x01"};
    Com_MatchSpec spec;
    Com_MatchSpecDefault(&spec);
    const Com_MatchSpec before = spec;
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i) {
        char err[96];
        Suite_Poison(err, sizeof err);
        Test_Check(!Com_MatchSpecParse(&spec, refused[i], err, sizeof err) &&
                       !memcmp(&spec, &before, sizeof spec),
                   "a malformed seed changes nothing");
        Suite_Note(err);
    }
    static char huge[20000];
    memset(huge, 'k', sizeof huge - 1);
    char err[32];
    Suite_Poison(err, sizeof err);
    Test_Check(!Com_MatchSpecParse(&spec, huge, err, 16) && strlen(err) == 15,
               "a huge word is refused and cut");
    Suite_Untouched(err, 16, sizeof err, "nothing past the refusal");
    Suite_Note(err);
    Test_Check(Com_MatchSpecParse(&spec, "   ", nullptr, 0) && !memcmp(&spec, &before, sizeof spec),
               "blanks alone give the default seed");
}

static void check_seat_names(void) {
    for (size_t capacity = 0; capacity <= 8; ++capacity) {
        char out[16];
        Suite_Poison(out, sizeof out);
        const int status = Com_PakCvarName(3, out, capacity);
        Test_Check(status == (capacity >= 8 ? COM_SEAT_OK : COM_SEAT_ERR_RANGE),
                   "in_pak4 needs eight bytes");
        if (capacity) {
            Test_Check(memchr(out, '\0', capacity) != nullptr, "a cut name still ends");
            Suite_Note(out);
        }
        Suite_Untouched(out, capacity, sizeof out, "nothing past the cvar name");
    }
    Com_SeatTable table;
    Suite_Poison(&table, sizeof table);
    Test_Check(Com_SeatTableInit(&table, 2) == COM_SEAT_OK, "two seats");
    char name[COM_SEAT_PROFILE_BYTES + 1];
    memset(name, 'n', sizeof name);
    name[COM_SEAT_PROFILE_BYTES - 1] = '\0';
    Test_Check(Com_SeatSetProfile(&table, 0, name) == COM_SEAT_OK, "the longest profile name");
    name[COM_SEAT_PROFILE_BYTES - 1] = 'n';
    name[COM_SEAT_PROFILE_BYTES] = '\0';
    Test_Check(Com_SeatSetProfile(&table, 0, name) == COM_SEAT_ERR_INVALID &&
                   strlen(Com_SeatGet(&table, 0)->profile) == COM_SEAT_PROFILE_BYTES - 1,
               "one byte longer is refused and the old name stays");
    Test_Check(Com_SeatSetProfile(&table, 0, "\xc3\xa9\"\\") == COM_SEAT_OK,
               "quotes and non-ASCII are stored");
    Suite_Record(Com_SeatGet(&table, 0)->profile, COM_SEAT_PROFILE_BYTES);
}

typedef struct Capture {
    char last[1024];
    size_t longest;
    Com_MatchSpec started;
    int starts;
} Capture;

static void capture_line(void *user, const char *text) {
    Capture *capture = user;
    const size_t length = strlen(text);
    Test_Text(capture->last, sizeof capture->last, "%s", text);
    if (length > capture->longest)
        capture->longest = length;
    Suite_Note(text);
}

static bool start_match(void *context, const Com_MatchSpec *spec, char *err, size_t err_size) {
    Capture *capture = context;
    (void)err, (void)err_size;
    capture->started = *spec;
    ++capture->starts;
    return true;
}

static int cheat_zero(void) {
    return 0;
}
static int cheat_zero_of(int index) {
    (void)index;
    return 0;
}
static void cheat_set(int index, int on) {
    (void)index, (void)on;
}
static void cheat_unlock(void) {}
static bool profile_present(void *context, int profile) {
    (void)context, (void)profile;
    return false;
}
static bool award_get(void *context, int profile, Com_AwardBank bank, int index) {
    (void)context, (void)profile, (void)bank, (void)index;
    return false;
}
static void award_set(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    (void)context, (void)profile, (void)bank, (void)index, (void)on;
}

static void run_line(MoTechConsole *console, const char *line) {
    Suite_Number(motech_console_exec(console, line));
}

static void check_console(void) {
    static Capture capture;
    capture = (Capture){0};
    const SysCheatOps cheats = {2,          cheat_zero_of, cheat_set,   cheat_zero_of,
                                cheat_zero, cheat_zero_of, cheat_unlock};
    const Com_AwardStore awards = {profile_present, award_get, award_set};
    const SysCommandHooks hooks = {.start_match = start_match,
                                   .match_context = &capture,
                                   .awards = &awards,
                                   .cheats = &cheats};
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "engine");
    MoTechConsole *console = motech_engine_console(engine);
    motech_console_set_output(console, capture_line, &capture);
    Test_Check(Sys_CommandCvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK,
               "launch cvars register");
    Test_Check(Sys_CommandsRegister(engine, &hooks) == MOTECH_OK, "commands register");

    run_line(console, "map \"the pit\" // a comment");
    Test_Check(capture.starts == 1 && capture.started.map == 18, "a quoted name is one word");
    run_line(console, "matchspec");
    Com_MatchSpec printed;
    Test_Check(Com_MatchSpecParse(&printed, capture.last, nullptr, 0) && printed.map == 18,
               "the printed seed reads back");

    static char line[2048];
    static const char *const commands[] = {"map",        "mode",        "players",
                                           "characters", "badge grant", "cheat on"};
    for (size_t i = 0; i < sizeof commands / sizeof *commands; ++i) {
        const int used = snprintf(line, sizeof line, "%s \"", commands[i]);
        memset(line + used, 'z', 1500);
        memcpy(line + used + 1500, "\"", 2);
        capture.longest = 0;
        run_line(console, line);
        Test_Check(capture.longest > 0 && capture.longest < 256,
                   "a long word prints as one bounded line");
    }
    run_line(console, "map \"a;b // c\"");
    Test_Check(!strcmp(capture.last, "map: no such arena: \"a;b // c\""), "quotes keep ; and //");

    for (size_t capacity = 1; capacity <= 8; ++capacity) {
        char error[64];
        Suite_Poison(error, sizeof error);
        Test_Check(!Sys_CommandsDemo(SYS_DEMO_ARGS + 1, nullptr, error, capacity) &&
                       strlen(error) == capacity - 1,
                   "a refusal is cut to the buffer");
        Suite_Untouched(error, capacity, sizeof error, "nothing past the demo refusal");
        Suite_Note(error);
    }
    Test_Check(!Sys_CommandsDemo(0, nullptr, nullptr, 0), "no room for a reason");
    Sys_CommandsUnregister(engine);
    motech_engine_destroy(engine);
}

static void json_round_trip(const char *bytes, size_t length) {
    Com_Json *value = Com_JsonStringN(bytes, length);
    size_t size = 0;
    char *text = Com_JsonDump(value, -1, &size);
    Test_Check(text && size == strlen(text), "the string writes");
    Suite_Record(text, size);
    Com_Json *back = Com_JsonParse(text, size);
    size_t back_length = 0;
    const char *back_bytes = Com_JsonGetString(back, &back_length);
    Test_Check(back_bytes && back_length == length && !memcmp(back_bytes, bytes, length) &&
                   !back_bytes[length],
               "the string reads back byte for byte");
    Com_JsonFree(back);
    Com_JsonFree(value);
    free(text);
}

static void check_json_strings(void) {
    char controls[32];
    for (size_t i = 0; i < sizeof controls; ++i)
        controls[i] = (char)i;
    json_round_trip(controls, sizeof controls);
    json_round_trip("", 0);
    static const char mixed[] = "q\"b\\s/\x7f \xc3\xa9 \xe2\x82\xac \xf0\x9f\x90\x92";
    json_round_trip(mixed, sizeof mixed - 1);
    static char huge[70000];
    memset(huge, '\\', sizeof huge);
    json_round_trip(huge, sizeof huge);

    static const char *const bad_utf8[] = {"\x80", "\xc0\xaf", "\xed\xa0\x80", "\xf4\x90\x80\x80",
                                           "\xc3"};
    for (size_t i = 0; i < sizeof bad_utf8 / sizeof *bad_utf8; ++i) {
        Com_Json *value = Com_JsonString(bad_utf8[i]);
        Test_Check(value && !Com_JsonDump(value, -1, nullptr),
                   "bytes that are not UTF-8 are not written");
        Com_JsonFree(value);
    }
}

static void check_json_documents(void) {
    static const char *const refused[] = {
        "",   "{",  "{}x", "[1,]",  "{\"a\":1,}", "\"a\nb\"", "\"\\x\"", "\"\\ud800\"", "01", "+1",
        "1.", ".5", "1e",  "1e999", "nul",        "/*c*/{}",  "{a:1}",   "\"\xff\"",    "'a'"};
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i)
        Test_Check(!Com_JsonParse(refused[i], strlen(refused[i])), "a malformed document");

    static const char document[] =
        "\xef\xbb\xbf{\"b\":1,\"a\":-0.0,\"b\":[18446744073709551615,\"\\u0000\"],"
        "\"\":null,\"aa\":true}";
    Com_Json *value = Com_JsonParse(document, sizeof document - 1);
    char *text = Com_JsonDump(value, 2, nullptr);
    Test_Check(text &&
                   !strcmp(text, "{\n  \"\": null,\n  \"a\": -0.0,\n  \"aa\": true,\n  \"b\": [\n"
                                 "    18446744073709551615,\n    \"\\u0000\"\n  ]\n}"),
               "keys sort, the last duplicate wins");
    Suite_Note(text);
    free(text);
    Test_Check(!Com_JsonDump(value, COM_JSON_MAX_INDENT + 1, nullptr), "too wide an indent");
    Com_JsonFree(value);

    static char nested[2 * COM_JSON_MAX_DEPTH + 2];
    for (int depth = COM_JSON_MAX_DEPTH; depth <= COM_JSON_MAX_DEPTH + 1; ++depth) {
        memset(nested, '[', (size_t)depth);
        memset(nested + depth, ']', (size_t)depth);
        Com_Json *tree = Com_JsonParse(nested, 2 * (size_t)depth);
        Test_Check((tree != nullptr) == (depth == COM_JSON_MAX_DEPTH), "the nesting limit");
        Com_JsonFree(tree);
    }
}

static void check_json_numbers(void) {
    static const double values[] = {0.0,       -0.0, 1.0,  -1.5, 0.1,    1e-4,
                                    1e-5,      1e14, 1e15, 1e16, 5e-324, 1.7976931348623157e308,
                                    123456.789};
    for (size_t i = 0; i < sizeof values / sizeof *values; ++i) {
        char whole[64];
        Suite_Poison(whole, sizeof whole);
        Com_JsonFormatNumber(values[i], whole, sizeof whole);
        const double back = strtod(whole, nullptr);
        uint64_t back_bits = 0, value_bits = 0;
        memcpy(&back_bits, &back, sizeof back_bits);
        memcpy(&value_bits, &values[i], sizeof value_bits);
        Test_Check(back_bits == value_bits, "a number reads back bit for bit");
        Suite_Note(whole);
        for (size_t capacity = 1; capacity < 8; ++capacity) {
            char out[64];
            Suite_Poison(out, sizeof out);
            Com_JsonFormatNumber(values[i], out, capacity);
            const size_t expected = strlen(whole) < capacity ? strlen(whole) : capacity - 1;
            Test_Check(strlen(out) == expected && !memcmp(out, whole, expected),
                       "a cut number ends");
            Suite_Untouched(out, capacity, sizeof out, "nothing past the number buffer");
        }
    }
    char none = (char)suite_fill;
    Com_JsonFormatNumber(1.0, &none, 0);
    Com_JsonFormatNumber(1.0, nullptr, 8);
    Test_Check(none == (char)suite_fill, "no capacity writes nothing");
}

void Suite_Strings(void) {
    check_numbers();
    check_names();
    check_seat_lists();
    check_format_bounds();
    check_seed_refusals();
    check_seat_names();
    check_console();
    check_json_strings();
    check_json_documents();
    check_json_numbers();
}
