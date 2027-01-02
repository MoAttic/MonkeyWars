/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the cue table parser for data/audio/cues.json.
 */
#include <stdio.h>
#include <string.h>

#include "audio/s_cues.h"
#include "check.h"
#include "motech/status.h"
#include "../../../tests/test_text.h"

/**
 * Parses a literal and returns the status.
 *
 * @param text The document.
 * @param table Receives the table.
 * @param why Receives the problem text.
 * @return The parse status.
 */
static int parse(const char *text, S_CueTable *table, char *why)
{
    return S_CuesParse(text, strlen(text), table, why, 160);
}

/* The members of a cue that keeps its recorded pitch and does not loop. */
#define PLAIN \
    "\"loop_start\":0,\"loop_end\":0,\"cents\":0,\"swing_base\":0,\"swing_reach\":0,\"falloff\":0,\"release_us\":0,\"priority\":0"

/**
 * Parses a table of one cue and tells whether it is refused with a word in the reason.
 *
 * @param members The members of the cue after its id, path and gain.
 * @param word The word.
 * @return True for a format refusal that names it.
 */
static bool cue_refused(const char *members, const char *word)
{
    char text[512], why[160];
    S_CueTable table;
    Test_Text(text, sizeof text, "{\"cues\":[{\"id\":1,\"path\":\"a\",\"gain\":1,%s}],\"tracks\":[]}", members);
    return parse(text, &table, why) == MOTECH_ERR_FORMAT && strstr(why, word) != nullptr;
}

/**
 * Parses a table of one cue row and one path and returns the status.
 *
 * @param id The id as written.
 * @param path The path as written, between its quotes.
 * @param gain The gain as written.
 * @return The parse status. A table is released.
 */
static int parse_row(const char *id, const char *path, const char *gain)
{
    char text[1024], why[160];
    S_CueTable table;
    Test_Text(text, sizeof text,
                   "{\"cues\":[{\"id\":%s,\"path\":\"%s\",\"gain\":%s,\"loop\":false," PLAIN "}],\"tracks\":[]}", id, path,
                   gain);
    const int rc = parse(text, &table, why);
    CHECK(rc == MOTECH_OK || (table.cues == nullptr && table.cue_count == 0));
    S_CuesFree(&table);
    return rc;
}

/**
 * Checks values at and past the limits of every member, and calls with missing arguments.
 */
static void check_limits(void)
{
    char why[160];
    S_CueTable table;

    CHECK(parse_row("65535", "a", "0") == MOTECH_OK);
    CHECK(parse_row("65536", "a", "1") == MOTECH_ERR_FORMAT);
    CHECK(parse_row("4294967296", "a", "1") == MOTECH_ERR_FORMAT);
    CHECK(parse_row("1.5", "a", "1") == MOTECH_ERR_FORMAT);
    CHECK(parse_row("1", "a", "1e39") == MOTECH_ERR_FORMAT);
    CHECK(parse_row("1", "a", "1e999") == MOTECH_ERR_FORMAT);
    CHECK(parse_row("1", "a", "NaN") == MOTECH_ERR_FORMAT);
    CHECK(parse_row("1", "a", "Infinity") == MOTECH_ERR_FORMAT);
    CHECK(parse_row("1", "a\\u0000b", "1") == MOTECH_ERR_FORMAT);

    char path[S_CUE_PATH + 1];
    memset(path, 'p', sizeof path);
    path[S_CUE_PATH - 1] = '\0';
    CHECK(parse_row("1", path, "1") == MOTECH_OK);
    path[S_CUE_PATH - 1] = 'p';
    path[S_CUE_PATH] = '\0';
    CHECK(parse_row("1", path, "1") == MOTECH_ERR_FORMAT);

    CHECK(cue_refused("\"loop\":true,\"loop_start\":984,\"loop_end\":984", "loop_end"));
    CHECK(cue_refused("\"loop\":false,\"loop_start\":-1,\"loop_end\":0", "loop_start"));
    CHECK(cue_refused("\"loop\":false,\"loop_start\":4294967296,\"loop_end\":0", "loop_start"));
    CHECK(cue_refused("\"loop\":false,\"loop_start\":0,\"loop_end\":0,\"cents\":32768", "cents"));
    CHECK(cue_refused("\"loop\":false,\"loop_start\":0,\"loop_end\":0,\"cents\":0,\"swing_base\":-32769", "swing_base"));
    CHECK(cue_refused("\"loop\":false,\"loop_start\":0,\"loop_end\":0,\"cents\":0,\"swing_base\":0,"
                      "\"swing_reach\":32768",
                      "swing_reach"));
    CHECK(cue_refused("\"loop\":false,\"loop_start\":0,\"loop_end\":0,\"cents\":0,\"swing_base\":0,\"swing_reach\":0,"
                      "\"falloff\":-1",
                      "falloff"));
    CHECK(parse("{\"cues\":[],\"tracks\":[{\"id\":5,\"path\":\"a\",\"gain\":1,\"loop\":false,\"fade_ms\":-1}]}", &table,
                why) == MOTECH_ERR_FORMAT &&
          strstr(why, "fade_ms"));
    CHECK(parse("{\"cues\":[7],\"tracks\":[]}", &table, why) == MOTECH_ERR_FORMAT && strstr(why, "object"));

    /* the problem text is optional and is cut to its room */
    CHECK(S_CuesParse("[]", 2, &table, nullptr, 0) == MOTECH_ERR_FORMAT);
    char tiny[4] = "xyz";
    CHECK(S_CuesParse("[]", 2, &table, tiny, 0) == MOTECH_ERR_FORMAT && strcmp(tiny, "xyz") == 0);
    CHECK(S_CuesParse("[]", 2, &table, tiny, sizeof tiny) == MOTECH_ERR_FORMAT && strlen(tiny) == sizeof tiny - 1);
    CHECK(S_CuesParse("", 0, &table, why, sizeof why) == MOTECH_ERR_FORMAT);

    CHECK(S_CuesCue(nullptr, 0) == nullptr && S_CuesTrack(nullptr, 0) == nullptr);
    S_CuesFree(nullptr);
}

/**
 * Runs the cue table checks.
 *
 * @return 0 when every check passes.
 */
int main(void)
{
    char why[160];
    S_CueTable table;

    /* rows come back sorted and findable */
    CHECK(parse("{\"cues\":[{\"id\":9,\"path\":\"audio/sfx/b.wav\",\"gain\":0.5,\"loop\":true,\"loop_start\":32,"
                "\"loop_end\":640,\"cents\":-700,\"swing_base\":-50,\"swing_reach\":50,\"falloff\":2,"
                "\"release_us\":400000,\"priority\":200},"
                "{\"id\":3,\"path\":\"audio/sfx/a.wav\",\"gain\":1,\"loop\":false," PLAIN "}],"
                "\"tracks\":[{\"id\":2,\"path\":\"audio/music/t.mid\",\"gain\":0.75,\"loop\":true,\"fade_ms\":2500}]}",
                &table, why) == MOTECH_OK);
    CHECK(table.cue_count == 2 && table.track_count == 1);
    CHECK(table.cues[0].id == 3 && table.cues[1].id == 9);
    const S_Cue *nine = S_CuesCue(&table, 9);
    CHECK(nine && strcmp(nine->path, "audio/sfx/b.wav") == 0 && nine->loop && nine->gain == 0.5f);
    CHECK(nine->loop_start == 32 && nine->loop_end == 640 && nine->cents == -700 && nine->swing_base == -50 &&
          nine->swing_reach == 50 && nine->falloff == S_FALLOFF_PLAIN && nine->release_us == 400000 && nine->priority == 200);
    CHECK(S_CuesTrack(&table, 2)->fade_ms == 2500);
    CHECK(S_CuesCue(&table, 4) == nullptr);
    CHECK(S_CuesCue(&table, 2) == nullptr);
    const S_Cue *track = S_CuesTrack(&table, 2);
    CHECK(track && strcmp(track->path, "audio/music/t.mid") == 0 && track->gain == 0.75f);
    CHECK(S_CuesTrack(&table, 3) == nullptr);
    S_CuesFree(&table);
    CHECK(table.cues == nullptr && table.tracks == nullptr);

    /* the Cerebral Bore asks for 1840, which no cartridge holds: a missing id finds nothing, never the id next to it */
    CHECK(parse("{\"cues\":[{\"id\":1820,\"path\":\"a\",\"gain\":1,\"loop\":false," PLAIN "},"
                "{\"id\":1850,\"path\":\"b\",\"gain\":1,\"loop\":false," PLAIN "}],\"tracks\":[]}",
                &table, why) == MOTECH_OK);
    CHECK(S_CuesCue(&table, 1820) && S_CuesCue(&table, 1850) && S_CuesCue(&table, 1840) == nullptr);
    S_CuesFree(&table);

    /* the ids the game asks for and no cartridge has, and the ids of the cartridge next to them */
    static const uint32_t absent[] = {0,    1,    350,  351,  352,  353,  354,  355,  356,
                                      357,  358,  359,  360,  361,  362,  416,  420,  454,
                                      513,  540,  552,  810,  905,  1032, 1120, 1610, 1622,
                                      1840, 1930, 2423, 2510, 2524, 2622, 2960, 2995, 3120, 3130, 6805, 6815};
    static const uint32_t present[] = {256,  530,  560,  748,  820,  900,  1000, 1030, 1040,
                                       1110, 1130, 1600, 1620, 1621, 1623, 1820, 1850, 1920,
                                       1940, 2220, 2422, 2424, 2500, 2520, 2523, 2530, 2620,
                                       2630, 2920, 2980, 2990, 3100, 3135, 3140, 6720, 6905, 6915};
    for (size_t i = 0; i < sizeof absent / sizeof absent[0]; i++)
        CHECK(S_CuesAbsent(absent[i]));
    for (size_t i = 0; i < sizeof present / sizeof present[0]; i++)
        CHECK(!S_CuesAbsent(present[i]));

    /* a pack that adds 0, 1032, 1120 or 1930 has its own rows found, from the first place of the table to the last */
    CHECK(parse("{\"cues\":[{\"id\":1930,\"path\":\"d\",\"gain\":1,\"loop\":false," PLAIN "},"
                "{\"id\":1120,\"path\":\"c\",\"gain\":1,\"loop\":false," PLAIN "},"
                "{\"id\":0,\"path\":\"a\",\"gain\":1,\"loop\":false," PLAIN "},"
                "{\"id\":1032,\"path\":\"b\",\"gain\":1,\"loop\":false," PLAIN "}],\"tracks\":[]}",
                &table, why) == MOTECH_OK);
    static const uint32_t added[] = {0, 1032, 1120, 1930};
    static const char *const paths[] = {"a", "b", "c", "d"};
    for (size_t i = 0; i < sizeof added / sizeof added[0]; i++) {
        const S_Cue *row = S_CuesCue(&table, added[i]);
        CHECK(row && row->id == added[i] && strcmp(row->path, paths[i]) == 0);
    }
    CHECK(S_CuesCue(&table, 1) == nullptr && S_CuesCue(&table, 1931) == nullptr &&
          S_CuesCue(&table, UINT32_MAX) == nullptr);
    S_CuesFree(&table);

    /* empty arrays are a valid pack */
    CHECK(parse("{\"cues\":[],\"tracks\":[]}", &table, why) == MOTECH_OK);
    CHECK(table.cue_count == 0 && S_CuesCue(&table, 0) == nullptr);
    S_CuesFree(&table);

    /* the numbers from 0x10000 up belong to the packs */
    CHECK(parse("{\"cues\":[{\"id\":65536,\"path\":\"a\",\"gain\":1,\"loop\":false," PLAIN "}],\"tracks\":[]}", &table,
                why) == MOTECH_ERR_FORMAT &&
          strstr(why, "id"));

    /* every fault is fatal and named */
    CHECK(parse("not json", &table, why) == MOTECH_ERR_FORMAT);
    CHECK(parse("[]", &table, why) == MOTECH_ERR_FORMAT);
    CHECK(parse("{\"cues\":[]}", &table, why) == MOTECH_ERR_FORMAT && strstr(why, "tracks"));
    CHECK(parse("{\"cues\":[{\"id\":1,\"gain\":1,\"loop\":false}],\"tracks\":[]}", &table, why) == MOTECH_ERR_FORMAT &&
          strstr(why, "path"));
    CHECK(parse("{\"cues\":[{\"id\":-1,\"path\":\"a\",\"gain\":1,\"loop\":false}],\"tracks\":[]}", &table, why) ==
              MOTECH_ERR_FORMAT &&
          strstr(why, "id"));
    CHECK(parse("{\"cues\":[{\"id\":1,\"path\":\"a\",\"gain\":-1,\"loop\":false}],\"tracks\":[]}", &table, why) ==
              MOTECH_ERR_FORMAT &&
          strstr(why, "gain"));
    CHECK(parse("{\"cues\":[{\"id\":1,\"path\":\"a\",\"gain\":1}],\"tracks\":[]}", &table, why) == MOTECH_ERR_FORMAT &&
          strstr(why, "loop"));
    CHECK(parse("{\"cues\":[{\"id\":1,\"path\":\"\",\"gain\":1,\"loop\":false}],\"tracks\":[]}", &table, why) ==
          MOTECH_ERR_FORMAT);
    /* a table an older importer wrote has no pitch: it is refused, never played at the wrong one */
    CHECK(cue_refused("\"loop\":false", "loop_start"));
    CHECK(cue_refused("\"loop\":true," PLAIN, "loop_end"));
    CHECK(cue_refused("\"loop\":false,\"loop_start\":0,\"loop_end\":0", "cents"));
    CHECK(cue_refused("\"loop\":false,\"loop_start\":0,\"loop_end\":0,\"cents\":0,\"swing_base\":0,\"swing_reach\":0,"
                      "\"falloff\":5",
                      "falloff"));
    /* nor has it a release time: it is refused, never played with a cut in place of the tail */
    CHECK(cue_refused("\"loop\":false,\"loop_start\":0,\"loop_end\":0,\"cents\":0,\"swing_base\":0,\"swing_reach\":0,"
                      "\"falloff\":0",
                      "release_us"));
    CHECK(cue_refused("\"loop\":false,\"loop_start\":0,\"loop_end\":0,\"cents\":0,\"swing_base\":0,\"swing_reach\":0,"
                      "\"falloff\":0,\"release_us\":-1",
                      "release_us"));
    CHECK(cue_refused("\"loop\":false,\"loop_start\":0,\"loop_end\":0,\"cents\":0,\"swing_base\":0,\"swing_reach\":0,"
                      "\"falloff\":0,\"release_us\":10000001",
                      "release_us"));
    /* nor a priority: it is refused, never ranked as the lowest */
    CHECK(cue_refused("\"loop\":false,\"loop_start\":0,\"loop_end\":0,\"cents\":0,\"swing_base\":0,\"swing_reach\":0,"
                      "\"falloff\":0,\"release_us\":0",
                      "priority"));
    CHECK(cue_refused("\"loop\":false,\"loop_start\":0,\"loop_end\":0,\"cents\":0,\"swing_base\":0,\"swing_reach\":0,"
                      "\"falloff\":0,\"release_us\":0,\"priority\":256",
                      "priority"));
    CHECK(parse("{\"cues\":[],\"tracks\":[{\"id\":5,\"path\":\"a\",\"gain\":1,\"loop\":false}]}", &table, why) ==
              MOTECH_ERR_FORMAT &&
          strstr(why, "fade_ms"));
    CHECK(parse("{\"cues\":[],\"tracks\":[{\"id\":5,\"path\":\"a\",\"gain\":1,\"loop\":false,\"fade_ms\":0},"
                "{\"id\":5,\"path\":\"b\",\"gain\":1,\"loop\":false,\"fade_ms\":0}]}",
                &table, why) == MOTECH_ERR_FORMAT &&
          strstr(why, "twice"));
    CHECK(table.cues == nullptr && table.tracks == nullptr);

    CHECK(S_CuesParse(nullptr, 0, &table, why, sizeof why) == MOTECH_ERR_INVALID);
    CHECK(S_CuesParse("{}", 2, nullptr, why, sizeof why) == MOTECH_ERR_INVALID);
    check_limits();
    return 0;
}
