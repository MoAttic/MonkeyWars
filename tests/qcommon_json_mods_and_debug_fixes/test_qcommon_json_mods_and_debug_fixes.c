/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile input and boundary checks. This file stands in for the MoTech file system, the MoTech mod
 * name rule and the SDL main thread call, so it touches no disk and starts no SDL. */
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "debug/dbg_probe.h"
#include "debug/dbg_public.h"
#include "debug/dbg_switches.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "motech/status.h"
#include "qcommon/com_json.h"
#include "qcommon/com_matchspec.h"
#include "qcommon/com_rng.h"
#include "qcommon/com_seat.h"
#include "qcommon/com_sha256.h"
#include "qcommon/com_surface.h"
#include "qcommon/com_tick_shot.h"
#include "qcommon/pack_mods.h"
#include "test_check.h"

/* ---- the stand ins of the mod list ---- */

/* A user directory so long that the folder of the second mod fits the path limit and its mod.json
 * does not. */
enum { LONG_USER = 4075 };

static const char *const mod_folders[] = {"a", "longmodname"};

static bool ends_with(const char *text, const char *end) {
    const size_t length = strlen(text), tail = strlen(end);
    return length >= tail && !strcmp(text + length - tail, end);
}

static MoTechFsKind fake_kind(void *self, const char *path) {
    (void)self;
    return ends_with(path, "/mod.json") ? MOTECH_FS_MISSING : MOTECH_FS_DIR;
}

static int fake_read(void *self, const char *path, size_t max, void **data, size_t *size) {
    (void)self;
    (void)path;
    (void)max;
    (void)data;
    (void)size;
    return MOTECH_ERR_NOT_FOUND;
}

static int fake_list(void *self, const char *dir, MoTechFsNameFn fn, void *user) {
    (void)self;
    (void)dir;
    for (size_t i = 0; i < sizeof mod_folders / sizeof *mod_folders; ++i) {
        const int status = fn(user, mod_folders[i]);
        if (status)
            return status;
    }
    return MOTECH_OK;
}

const MoTechFs *motech_fs_host(void) {
    static const MoTechFs fs = {.kind = fake_kind, .read = fake_read, .list = fake_list};
    return &fs;
}

bool motech_pack_name_valid(const char *name) {
    return *name && strspn(name, "abcdefghijklmnopqrstuvwxyz0123456789_-") == strlen(name);
}

bool SDLCALL SDL_RunOnMainThread(SDL_MainThreadCallback callback, void *userdata,
                                 bool wait_complete) {
    (void)wait_complete;
    callback(userdata);
    return true;
}

static void mods_with_a_long_path(void) {
    static char user[LONG_USER + 1];
    memset(user, 'u', LONG_USER);
    Test_Check(Mods_Open(user, "", nullptr) == MOTECH_OK,
               "one mod past the path limit does not drop the list");
    Test_Check(Mods_Count() == 2 && !strcmp(Mods_Id(1), "a"), "the mod past the limit is left out");
    Test_Check(!Mods_Id(INT_MIN) && !Mods_Name(INT_MAX), "no choice far outside the list");
    Mods_Select(1);
    Test_Check(!Mods_Saving() && Mods_Current() == 0, "no save callback, no choice");
    Test_Check(Mods_Follow("../a") == MOTECH_ERR_NOT_FOUND, "a path names no mod");
    Mods_Close();
}

/* ---- the match console ---- */

static void foreign_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    (void)user;
    (void)argc;
    (void)argv;
}

static void refused_console_owns_nothing(void) {
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    MoTechConsole *console = motech_console_create(cvars);
    Test_Check(cvars && console, "console and registry are made");
    Test_Check(motech_console_register(console, "map", foreign_command, nullptr,
                                       "map : not ours") == MOTECH_OK,
               "another owner takes a name");
    Com_MatchConsole match;
    Test_Check(!Com_MatchConsoleInit(&match, console, nullptr, nullptr, nullptr, nullptr),
               "a taken name refuses the console");
    Com_MatchConsoleShutdown(&match);
    Test_Check(motech_console_has_command(console, "map"),
               "a refused console unregisters nothing of another owner");
    motech_console_destroy(console);
    motech_cvar_registry_destroy(cvars);
}

/* ---- the clean units at their edges ---- */

static bool parses(const char *text) {
    Com_Json *value = Com_JsonParse(text, strlen(text));
    Com_JsonFree(value);
    return value != nullptr;
}

static bool nested(size_t depth) {
    char *text = malloc(depth * 2);
    Test_Check(text != nullptr, "memory for the nesting");
    memset(text, '[', depth);
    memset(text + depth, ']', depth);
    Com_Json *value = Com_JsonParse(text, depth * 2);
    Com_Json *copy = Com_JsonCopy(value);
    char *dump = value ? Com_JsonDump(value, COM_JSON_MAX_INDENT, nullptr) : nullptr;
    const bool ok = value && copy && dump;
    free(dump);
    Com_JsonFree(copy);
    Com_JsonFree(value);
    free(text);
    return ok;
}

static void json_edges(void) {
    Test_Check(nested(COM_JSON_MAX_DEPTH) && !nested(COM_JSON_MAX_DEPTH + 1) && !nested(100000),
               "nesting limit");
    static const char *const bad[] = {
        "",
        "[",
        "{\"a\"",
        "{\"a\":",
        "[1,]",
        "{,}",
        "01",
        "-",
        "1.",
        "1e+",
        "1e999",
        "tru",
        "truex",
        "[] x",
        "\"\\",
        "\"\\u12",
        "\"\\ud800\"",
        "\"\\udc00\"",
        "\"\\q\"",
        "\"\x01\"",
        "\"\xc0\xaf\"",
        "\"\xed\xa0\x80\"",
        "\"\xf4\x90\x80\x80\"",
        "\"\xe2\x82\"",
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        Test_Check(!parses(bad[i]), "hostile text is refused");
    Test_Check(!Com_JsonParse(nullptr, 0) && !Com_JsonParse("1", 0), "no text");
    static const char wide[] = "[18446744073709551615,-9223372036854775809,1e-999]";
    Com_Json *big = Com_JsonParse(wide, sizeof wide - 1);
    Test_Check(big && Com_JsonType(Com_JsonAt(big, 0)) == COM_JSON_UNSIGNED &&
                   Com_JsonGetInteger(Com_JsonAt(big, 1)) == LLONG_MIN &&
                   Com_JsonGetNumber(Com_JsonAt(big, 2)) == 0,
               "numbers past the integer ranges");
    Com_JsonFree(big);
    char out[32] = "x";
    Com_JsonFormatNumber(1.5, out, 0);
    Test_Check(out[0] == 'x', "no capacity, no write");
    Com_JsonFormatNumber(1.5, out, 1);
    Test_Check(!out[0], "room for the terminator only");
    Com_JsonFormatNumber(NAN, out, sizeof out);
    Test_Check(!strcmp(out, "null"), "not a number");
}

static void match_edges(void) {
    Com_MatchSpec spec;
    Com_MatchSpecDefault(&spec);
    char err[64], out[8] = "x";
    Test_Check(!Com_MatchSpecFormat(&spec, out, sizeof out) && !out[0], "a short line buffer");
    Test_Check(!Com_MatchWeaponsFormat(spec.weapons, out, 1) && !out[0], "a short seat buffer");
    static char huge[65536];
    memset(huge, '9', sizeof huge - 1);
    Test_Check(!Com_MatchSpecSet(&spec, COM_MATCH_FIELD_PLAYERS, huge, err, sizeof err),
               "a number too long");
    Test_Check(!Com_MatchSpecSet(&spec, COM_MATCH_FIELD_WEAPONS, huge, err, sizeof err),
               "a list entry too long");
    Test_Check(!Com_MatchSpecSet(&spec, COM_MATCH_FIELD_MAP, huge, err, 1) && !err[0],
               "one byte of reason");
    Test_Check(!Com_MatchSpecParse(&spec, huge, err, sizeof err), "a word too long");
    Test_Check(!Com_MatchSpecParse(&spec, "map=0\nmode=1", err, sizeof err),
               "a control character is not a space");
    Test_Check(!Com_MatchSpecParse(&spec, "=1", err, sizeof err), "no key");
    Test_Check(Com_MatchLevelFind("2147483648") < 0 &&
                   Com_MatchCharacterFind("99999999999999999999") < 0,
               "ids past the integer range");
}

static void random_edges(void) {
    static const uint64_t seeds[] = {0, 1, UINT64_MAX};
    for (size_t i = 0; i < sizeof seeds / sizeof *seeds; ++i) {
        uint8_t bytes[COM_RNG_SNAPSHOT_BYTES];
        Com_RngReseed(seeds[i]);
        Test_Check(Com_RngSharedWrite(bytes) == MOTECH_OK, "snapshot written");
        const uint32_t first = Com_RngSharedEvent();
        Test_Check(first <= 0x7FFF, "an event draw has fifteen bits");
        Test_Check(Com_RngSharedRead(bytes, sizeof bytes) == MOTECH_OK &&
                       Com_RngSharedEvent() == first,
                   "a snapshot replays");
        Test_Check(Com_RngSharedRead(bytes, sizeof bytes - 1) == MOTECH_ERR_FORMAT &&
                       Com_RngSharedRead(nullptr, sizeof bytes) == MOTECH_ERR_INVALID,
                   "a bad snapshot is refused");
    }
}

static void hash_edges(void) {
    char whole[65], parts[65];
    Com_SHA256("abc", 3, whole);
    Test_Check(!strcmp(whole, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"),
               "known answer");
    static const size_t steps[] = {1, 37, 63, 64, 65};
    uint8_t data[200];
    for (size_t i = 0; i < sizeof data; ++i)
        data[i] = (uint8_t)i;
    for (size_t length = 0; length <= sizeof data; length += length < 54 || length > 130 ? 9 : 1) {
        Com_SHA256(data, length, whole);
        for (size_t s = 0; s < sizeof steps / sizeof *steps; ++s) {
            ComSHA256 state;
            Com_SHA256Begin(&state);
            Com_SHA256Update(&state, nullptr, 0);
            for (size_t at = 0; at < length; at += steps[s])
                Com_SHA256Update(&state, data + at,
                                 length - at < steps[s] ? length - at : steps[s]);
            Com_SHA256End(&state, parts);
            Test_Check(!strcmp(whole, parts), "parts give the digest of the whole");
        }
    }
}

static void tick_edges(void) {
    static const uint32_t rates[] = {1, 37, 984};
    for (size_t i = 0; i < sizeof rates / sizeof *rates; ++i) {
        Com_TickTrack track;
        Test_Check(Com_TickTrackParse("0,45,90,108000", &track), "a list up to the last tick");
        size_t taken = 0;
        for (uint32_t tick = 0; tick <= COM_TICK_SHOT_LAST; tick += rates[i])
            taken += Com_TickTrackAt(&track, tick);
        Com_TickTrackEnd(&track);
        Test_Check(Com_TickTrackDone(&track) && taken + track.missed == 4,
                   "every still is taken or missed");
        Test_Check(!Com_TickTrackAt(&track, UINT32_MAX), "nothing after the end");
    }
    Com_TickTrack track;
    static const char *const bad[] = {",",  "1,", "1,,2", "2,1",    "1,1",
                                      "-1", "+1", " 1",   "108001", "4294967296"};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        Test_Check(!Com_TickTrackParse(bad[i], &track), "a bad tick list is refused");
}

static void viewport_edges(void) {
    static const float sizes[][2] = {
        {1, 1}, {1337, 777}, {419, 1999}, {16777216.0f, 1}, {1, 16777216.0f}};
    for (size_t s = 0; s < sizeof sizes / sizeof *sizes; ++s)
        for (int count = 1; count <= COM_SEAT_MAX; ++count) {
            const Com_SurfaceDivision spec = {.width = sizes[s][0],
                                              .height = sizes[s][1],
                                              .ideal_cell_aspect = 4.0f / 3.0f,
                                              .last_row = MOTECH_VIEWPORT_ROW_CENTER,
                                              .count = count};
            Com_ViewRect views[COM_SEAT_MAX];
            Test_Check(Com_SurfaceDivide(&spec, NULL, views) == COM_SURFACE_OK,
                       "a weird surface still divides");
            for (int i = 0; i < count; ++i)
                Test_Check(views[i].width > 0 && views[i].height > 0 && views[i].left >= 0 &&
                               views[i].top >= 0 &&
                               views[i].left + views[i].width <= spec.width * 1.0001f &&
                               views[i].top + views[i].height <= spec.height * 1.0001f,
                           "every view lies on the surface");
        }
    static const float bad[] = {0.0f, -1.0f, NAN, INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        const Com_SurfaceDivision spec = {
            .width = bad[i], .height = bad[i], .ideal_cell_aspect = 1, .count = 2};
        MoTechViewportGridLayout grid;
        Test_Check(Com_SurfaceDivide(&spec, &grid, NULL) == COM_SURFACE_ERR_VIEWPORT, "no surface");
    }
}

static int probed;

static void probe(int slot, int count) {
    probed += slot + count;
}

/* A switch with any number, as a corrupted caller would pass it. */
static const char *switch_numbered(int number) {
    DbgSwitch option;
    static_assert(sizeof option == sizeof number, "a switch is as wide as an int");
    memcpy(&option, &number, sizeof option);
    return dbg_env(option);
}

static void switch_edges(void) {
    Test_Check(!unsetenv("RAGE_DEBUG_SWITCHES") && !setenv("DBG_AMMO_LOG", "1", 1), "environment");
    Dbg_Boot();
    Test_Check(!Dbg_AmmoProbe && !dbg_env(Dbg_DebugAmmoLog), "no gate, no probe");
    Test_Check(!setenv("RAGE_DEBUG_SWITCHES", "1", 1), "gate set");
    Test_Check(!switch_numbered(-1) && !switch_numbered(INT_MAX) &&
                   !switch_numbered(IN_DebugVpadScript + 1),
               "no switch outside the table");
    DBG_AMMO_PROBE(1, 2);
    Dbg_AmmoProbe = probe;
    DBG_AMMO_PROBE(1, 2);
    Test_Check(probed == 3, "only an installed probe is called");
    Dbg_Boot();
    Test_Check(Dbg_AmmoProbe && Dbg_AmmoProbe != probe, "the switch installs the log");
    Dbg_AmmoProbe = nullptr;
}

int main(void) {
    refused_console_owns_nothing();
    mods_with_a_long_path();
    json_edges();
    match_edges();
    random_edges();
    hash_edges();
    tick_edges();
    viewport_edges();
    switch_edges();
    return 0;
}
