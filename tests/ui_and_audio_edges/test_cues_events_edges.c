/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the cue table parser and of the audio event layer with the mixer closed. */
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "audio/s_cues.h"
#include "audio/s_events.h"
#include "motech/status.h"
#include "test_check.h"
#include "../test_text.h"

#define CHECK(cond) Test_Check((cond), #cond)
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

#define PLAIN                                                                                      \
    "\"loop\":false,\"loop_start\":0,\"loop_end\":0,\"cents\":0,\"swing_base\":0,"                 \
    "\"swing_reach\":0,\"falloff\":0"
#define CUE(id) "{\"id\":" #id ",\"path\":\"a\",\"gain\":1," PLAIN "}"
#define TABLE(cues) "{\"cues\":[" cues "],\"tracks\":[]}"

/* Parses a document that must be refused and leave the table empty. */
static void refused(const char *text) {
    S_CueTable table = {.cue_count = 37, .track_count = 984};
    char why[160] = "stale";
    CHECK(S_CuesParse(text, strlen(text), &table, why, sizeof why) == MOTECH_ERR_FORMAT);
    Test_Check(why[0] != '\0' && strcmp(why, "stale") != 0, text);
    CHECK(table.cues == nullptr && table.tracks == nullptr);
    CHECK(table.cue_count == 0 && table.track_count == 0);
}

static int parsed(const char *text, S_CueTable *table) {
    return S_CuesParse(text, strlen(text), table, nullptr, 0);
}

static void parser_refuses_malformed_documents(void) {
    static const char *const documents[] = {
        "",
        " ",
        "null",
        "[]",
        "37",
        "{",
        "{}",
        "{\"cues\":[]}",
        "{\"tracks\":[]}",
        "{\"cues\":{},\"tracks\":[]}",
        "{\"cues\":[],\"tracks\":null}",
        "{\"cues\":[],\"tracks\":[]} x",
        TABLE("1"),
        TABLE("null"),
        TABLE("{}"),
        TABLE(CUE(-1)),
        TABLE(CUE(65536)),
        TABLE(CUE(4294967296)),
        TABLE(CUE(1.5)),
        TABLE(CUE("1")),
        TABLE(CUE(7) "," CUE(7)),
        TABLE("{\"id\":1,\"path\":\"\",\"gain\":1," PLAIN "}"),
        TABLE("{\"id\":1,\"path\":\"a\\u0000b\",\"gain\":1," PLAIN "}"),
        TABLE("{\"id\":1,\"path\":5,\"gain\":1," PLAIN "}"),
        TABLE("{\"id\":1,\"path\":\"a\",\"gain\":-1," PLAIN "}"),
        TABLE("{\"id\":1,\"path\":\"a\",\"gain\":1e39," PLAIN "}"),
        TABLE("{\"id\":1,\"path\":\"a\",\"gain\":1e999," PLAIN "}"),
        TABLE("{\"id\":1,\"path\":\"a\",\"gain\":NaN," PLAIN "}"),
        TABLE("{\"id\":1,\"path\":\"a\",\"gain\":\"1\"," PLAIN "}"),
        "{\"cues\":[],\"tracks\":[{\"id\":1,\"path\":\"a\",\"gain\":1,\"loop\":0,\"fade_ms\":0}]}",
        "{\"cues\":[],\"tracks\":[{\"id\":1,\"path\":\"a\",\"gain\":1,\"loop\":true}]}",
        "{\"cues\":[],\"tracks\":[{\"id\":1,\"path\":\"a\",\"gain\":1,\"loop\":true,\"fade_ms\":-1}"
        "]}",
        "{\"cues\":[" CUE(1) "],\"tracks\":[{}]}",
    };
    for (size_t i = 0; i < COUNT(documents); i++)
        refused(documents[i]);

    static char deep[4096];
    memset(deep, '[', sizeof deep - 1);
    refused(deep);
}

/* One cue whose numbers are given, to walk each bound. */
static int with_numbers(const char *loop, long long start, long long end, long long cents,
                        long long falloff) {
    char text[512];
    Test_Text(text, sizeof text,
                   TABLE("{\"id\":1,\"path\":\"a\",\"gain\":0,\"loop\":%s,\"loop_start\":%lld,"
                         "\"loop_end\":%lld,\"cents\":%lld,\"swing_base\":%lld,"
                         "\"swing_reach\":%lld,\"falloff\":%lld}"),
                   loop, start, end, cents, cents, cents, falloff);
    S_CueTable table;
    const int rc = parsed(text, &table);
    S_CuesFree(&table);
    return rc;
}

static void parser_holds_each_bound(void) {
    CHECK(with_numbers("false", 0, 0, 0, 0) == MOTECH_OK);
    CHECK(with_numbers("false", 984, 37, 0, 0) == MOTECH_OK);
    CHECK(with_numbers("true", 0, 1, 0, 0) == MOTECH_OK);
    CHECK(with_numbers("true", 37, 37, 0, 0) == MOTECH_ERR_FORMAT);
    CHECK(with_numbers("true", 984, 37, 0, 0) == MOTECH_ERR_FORMAT);
    CHECK(with_numbers("true", 0, UINT32_MAX, 0, 0) == MOTECH_OK);
    CHECK(with_numbers("false", -1, 0, 0, 0) == MOTECH_ERR_FORMAT);
    CHECK(with_numbers("false", 0, (long long)UINT32_MAX + 1, 0, 0) == MOTECH_ERR_FORMAT);
    CHECK(with_numbers("false", 0, 0, INT16_MIN, 0) == MOTECH_OK);
    CHECK(with_numbers("false", 0, 0, INT16_MAX, 0) == MOTECH_OK);
    CHECK(with_numbers("false", 0, 0, INT16_MIN - 1, 0) == MOTECH_ERR_FORMAT);
    CHECK(with_numbers("false", 0, 0, INT16_MAX + 1, 0) == MOTECH_ERR_FORMAT);
    CHECK(with_numbers("false", 0, 0, 0, S_FALLOFF_COUNT - 1) == MOTECH_OK);
    CHECK(with_numbers("false", 0, 0, 0, S_FALLOFF_COUNT) == MOTECH_ERR_FORMAT);
    CHECK(with_numbers("false", 0, 0, 0, -1) == MOTECH_ERR_FORMAT);

    /* the longest path leaves room for its NUL */
    for (size_t length = S_CUE_PATH - 1; length <= S_CUE_PATH; length++) {
        char path[S_CUE_PATH + 1] = {0};
        memset(path, 'p', length);
        char text[512];
        Test_Text(text, sizeof text, TABLE("{\"id\":1,\"path\":\"%s\",\"gain\":1," PLAIN "}"),
                       path);
        S_CueTable table;
        const int rc = parsed(text, &table);
        CHECK(rc == (length < S_CUE_PATH ? MOTECH_OK : MOTECH_ERR_FORMAT));
        if (rc == MOTECH_OK)
            CHECK(strlen(S_CuesCue(&table, 1)->path) == length);
        S_CuesFree(&table);
    }
}

static void parser_takes_arguments_and_lookups_at_the_edges(void) {
    static const char good[] = "{\"cues\":[" CUE(65535) "," CUE(0) "," CUE(
        37) "],\"tracks\":["
            "{\"id\":37,\"path\":\"t\",\"gain\":1,\"loop\":false,\"fade_ms\":0}]}";
    S_CueTable table;
    char why[160];
    CHECK(S_CuesParse(good, sizeof good - 1, nullptr, why, sizeof why) == MOTECH_ERR_INVALID);
    CHECK(S_CuesParse(nullptr, 0, &table, why, sizeof why) == MOTECH_ERR_INVALID);
    CHECK(table.cues == nullptr && why[0] == '\0');
    CHECK(S_CuesParse(good, 0, &table, why, sizeof why) == MOTECH_ERR_FORMAT);
    CHECK(S_CuesParse(good, sizeof good - 2, &table, why, sizeof why) == MOTECH_ERR_FORMAT);

    /* the reason is cut to the room given and nothing past it is written */
    char tight[4] = {'x', 'x', 'x', 'x'};
    CHECK(S_CuesParse("{}", 2, &table, tight, 3) == MOTECH_ERR_FORMAT);
    CHECK(tight[2] == '\0' && tight[3] == 'x');
    CHECK(S_CuesParse("{}", 2, &table, tight, 0) == MOTECH_ERR_FORMAT && tight[3] == 'x');

    CHECK(parsed(good, &table) == MOTECH_OK && table.cue_count == 3 && table.track_count == 1);
    CHECK(S_CuesCue(&table, 0) && S_CuesCue(&table, 37) && S_CuesCue(&table, UINT16_MAX));
    CHECK(!S_CuesCue(&table, 1) && !S_CuesCue(&table, 36) && !S_CuesCue(&table, UINT16_MAX - 1));
    CHECK(S_CuesTrack(&table, 37) && !S_CuesTrack(&table, 0));
    S_CuesFree(&table);
    S_CuesFree(&table);
    S_CuesFree(nullptr);
    CHECK(!S_CuesCue(&table, 0) && !S_CuesTrack(&table, 37));
    CHECK(!S_CuesCue(nullptr, 0) && !S_CuesTrack(nullptr, 0));

    CHECK(parsed(TABLE(""), &table) == MOTECH_OK && table.cue_count == 0);
    CHECK(!S_CuesCue(&table, 0));
    S_CuesFree(&table);

    static const uint32_t absent[] = {0,    1,    350,  416,  420,  454,  513,  552,  810,  905,  1032,
                                      1120, 1610, 1622, 1840, 1930, 2510, 2524, 2622, 2960, 2995};
    size_t listed = 0;
    for (uint32_t id = 0; id <= 4096; id++)
        listed += S_CuesAbsent(id);
    CHECK(listed == COUNT(absent));
    for (size_t i = 0; i < COUNT(absent); i++)
        CHECK(S_CuesAbsent(absent[i]));
    CHECK(!S_CuesAbsent(UINT32_MAX));
}

static void maths_stays_in_range(void) {
    static const float origin[3] = {0.0f, 0.0f, 0.0f};
    static const float ahead[3] = {0.0f, 0.0f, 1.0f};
    static const float long_ahead[3] = {0.0f, 0.0f, 984.0f};
    static const float up[3] = {0.0f, 1.0f, 0.0f};
    static const float still[3] = {0.0f, 0.0f, 0.0f};
    static const float overhead[3] = {0.0f, 1e30f, 0.0f};
    static const float touching[3] = {1e-4f, 0.0f, 0.0f};
    static const float side[3] = {-37.0f, 0.0f, 0.0f};
    static const float far_side[3] = {-1e30f, 0.0f, 0.0f};
    CHECK(S_EventPan(origin, ahead, overhead) == 0.0f);
    CHECK(S_EventPan(origin, ahead, touching) == 0.0f);
    CHECK(S_EventPan(origin, still, side) == 0.0f && S_EventPan(origin, up, side) == 0.0f);
    CHECK(S_EventPan(origin, ahead, side) == 1.0f && S_EventPan(origin, long_ahead, side) == 1.0f);
    const float huge = S_EventPan(origin, ahead, far_side);
    CHECK(isfinite(huge) && huge >= -1.0f && huge <= 1.0f);

    static const float distances[] = {0.0f,    1.0f,    37.0f,   984.0f,  3071.0f, 3072.0f,
                                      3434.0f, 3435.0f, 3762.0f, 3763.0f, 1e30f,   FLT_MAX};
    for (int kind = 0; kind < S_FALLOFF_COUNT; kind++) {
        float last = 1.0f;
        for (size_t i = 0; i < COUNT(distances); i++) {
            const float factor = S_EventFalloff(distances[i], (S_CueFalloff)kind);
            CHECK(factor >= 0.0f && factor <= last);
            last = factor;
        }
        const float unmeasured = S_EventFalloff(NAN, (S_CueFalloff)kind);
        CHECK(unmeasured >= 0.0f && unmeasured <= 1.0f);
        CHECK(S_EventFalloff(INFINITY, (S_CueFalloff)kind) ==
              (kind == S_FALLOFF_NONE ? 1.0f : 0.0f));
        CHECK(S_EventFalloff(-INFINITY, (S_CueFalloff)kind) ==
              (kind == S_FALLOFF_SILENT ? 0.0f : 1.0f));
    }
    CHECK(S_EventFalloff(0.0f, S_FALLOFF_COUNT) == 0.0f);
    CHECK(S_EventFalloff(0.0f, (S_CueFalloff)UINT8_MAX) == 0.0f);

    static const float pans[] = {-INFINITY, -FLT_MAX, -37.0f, -1.0f,   -0.5f,    -0.0f, 0.0f,
                                 0.5f,      1.0f,     984.0f, FLT_MAX, INFINITY, NAN};
    for (size_t i = 0; i < COUNT(pans); i++) {
        float gain = -1.0f, balance = -37.0f;
        S_EventBalance(pans[i], &gain, &balance);
        CHECK(gain >= 0.7071f && gain <= 1.0f);
        CHECK(balance >= -1.0f && balance <= 1.0f);
        if (pans[i] >= 1.0f)
            CHECK(gain == 1.0f && balance == 1.0f);
        if (pans[i] <= -1.0f)
            CHECK(gain == 1.0f && balance == -1.0f);
    }

    MoTechRng rng;
    motech_rng_seed(&rng, 37, 984);
    const S_Cue widest = {.cents = INT16_MAX, .swing_base = INT16_MIN, .swing_reach = INT16_MAX};
    const S_Cue reversed = {.cents = INT16_MIN, .swing_base = INT16_MAX, .swing_reach = INT16_MIN};
    for (int i = 0; i < 256; i++) {
        const float a = S_EventCents(&widest, &rng);
        const float b = S_EventCents(&reversed, &rng);
        CHECK(a >= -6000.0f && a <= 1200.0f && b >= -6000.0f && b <= 1200.0f);
    }
}

typedef struct FakePack {
    const char *table;
    int status;
    int reads, frees, errors;
} FakePack;

static FakePack pack;

static void fake_log(const MoTechHost *host, int level, const char *message) {
    (void)host;
    (void)message;
    pack.errors += level == MOTECH_LOG_ERROR;
}

static int fake_read(const MoTechHost *host, const char *path, void **data, size_t *size) {
    static char bytes[1024];
    (void)host;
    (void)path;
    pack.reads++;
    if (pack.status != MOTECH_OK)
        return pack.status;
    Test_Text(bytes, sizeof bytes, "%s", pack.table);
    *data = bytes;
    *size = strlen(bytes);
    return MOTECH_OK;
}

static void fake_free(const MoTechHost *host, void *data) {
    (void)host;
    (void)data;
    pack.frees++;
}

static const MoTechHost fake_host = {
    .log = fake_log, .pack_read = fake_read, .pack_free = fake_free};

static void attach(const char *table) {
    S_EventsDetach();
    pack = (FakePack){.table = table, .status = MOTECH_OK};
    S_EventsAttach(&fake_host);
}

static void table_load_failures_are_retried(void) {
    static const S_EventSource flat = {.gain = 1.0f, .pitch = 1.0f};
    uint32_t voice = 37;
    S_EventsDetach();
    CHECK(S_EventPlay(1, &flat, &voice) == MOTECH_ERR_CONTRACT);
    S_EventsAttach(nullptr);
    CHECK(S_EventPlay(1, &flat, &voice) == MOTECH_ERR_CONTRACT);
    static const MoTechHost mute = {.log = fake_log};
    S_EventsAttach(&mute);
    CHECK(S_EventPlay(1, &flat, &voice) == MOTECH_ERR_CONTRACT && voice == 37);

    attach(TABLE(""));
    pack.status = MOTECH_ERR_NOT_FOUND;
    CHECK(S_EventPlay(1, &flat, &voice) == MOTECH_ERR_NOT_FOUND);
    CHECK(pack.errors == 1 && pack.frees == 0 && voice == 37);
    pack.status = MOTECH_OK;
    pack.table = "{";
    CHECK(S_EventPlay(1, &flat, &voice) == MOTECH_ERR_FORMAT);
    CHECK(S_MusicTrack(1, 1.0f, false) == MOTECH_ERR_FORMAT);
    CHECK(pack.errors == 3 && pack.reads == 3 && pack.frees == 2);
    pack.table = TABLE("");
    CHECK(S_EventPlay(1, &flat, &voice) == MOTECH_OK && voice == 0);
    CHECK(S_EventPlay(1, &flat, &voice) == MOTECH_OK && pack.reads == 4);
    S_EventsReload();
    S_EventsReload();
    CHECK(S_EventPlay(1, &flat, &voice) == MOTECH_OK && pack.reads == 5 && pack.frees == 4);
    CHECK(S_EventPlay(UINT32_MAX, &flat, &voice) == MOTECH_ERR_NOT_FOUND);
}

/* Cue 1840 has no row in an empty table, so a source that passes the checks answers MOTECH_OK and
 * starts nothing. */
static void sources_are_checked(void) {
    const S_EventSource good = {.gain = 1.0f, .pitch = 1.0f};
    attach(TABLE(""));
    static const float bad_gains[] = {-1.0f, -FLT_MIN, NAN, INFINITY, -INFINITY};
    static const float bad_pitches[] = {0.0f, -0.0f, -1.0f, NAN, INFINITY, -INFINITY};
    static const float good_gains[] = {0.0f, -0.0f, 1.0f, 984.0f, FLT_MAX};
    for (size_t i = 0; i < COUNT(bad_gains); i++) {
        S_EventSource source = good;
        source.gain = bad_gains[i];
        CHECK(S_EventPlay(1840, &source, nullptr) == MOTECH_ERR_INVALID);
        CHECK(S_EventSet(1, &source) == MOTECH_ERR_INVALID);
        CHECK(S_EventAnim(1840, 1.0f, &source, nullptr) == MOTECH_ERR_INVALID);
        CHECK(S_EventAnim(1840, bad_gains[i], &good, nullptr) == MOTECH_ERR_INVALID);
    }
    for (size_t i = 0; i < COUNT(bad_pitches); i++) {
        S_EventSource source = good;
        source.pitch = bad_pitches[i];
        CHECK(S_EventPlay(1840, &source, nullptr) == MOTECH_ERR_INVALID);
    }
    for (size_t i = 0; i < COUNT(good_gains); i++) {
        S_EventSource source = good;
        source.gain = good_gains[i];
        CHECK(S_EventPlay(1840, &source, nullptr) == MOTECH_OK);
    }
    S_EventSource loud = good;
    loud.gain = FLT_MAX;
    CHECK(S_EventAnim(1840, FLT_MAX, &loud, nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_EventAnim(1840, 0.0f, &loud, nullptr) == MOTECH_OK);

    static const int bad_players[] = {INT_MIN, S_EVENT_NEAREST - 1, S_EVENT_PLAYERS, INT_MAX};
    for (size_t i = 0; i < COUNT(bad_players); i++) {
        S_EventSource source = good;
        source.player = bad_players[i];
        /* a flat sound names no listener */
        CHECK(S_EventPlay(1840, &source, nullptr) == MOTECH_OK);
        source.spatial = true;
        CHECK(S_EventPlay(1840, &source, nullptr) == MOTECH_ERR_INVALID);
    }
    static const float bad_places[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < COUNT(bad_places); i++) {
        for (int axis = 0; axis < 3; axis++) {
            S_EventSource source = good;
            source.position[axis] = bad_places[i];
            CHECK(S_EventPlay(1840, &source, nullptr) == MOTECH_OK);
            source.spatial = true;
            CHECK(S_EventPlay(1840, &source, nullptr) == MOTECH_ERR_INVALID);
        }
    }
}

/* A row that is found reaches the closed mixer, which logs the refusal. With no listener nothing
 * gets that far. */
static void listeners_are_checked(void) {
    static const float origin[3] = {0.0f, 0.0f, 0.0f};
    static const float ahead[3] = {0.0f, 0.0f, 1.0f};
    static const float broken[3] = {0.0f, NAN, 0.0f};
    static const float endless[3] = {INFINITY, 0.0f, 0.0f};
    const S_EventSource placed = {.position = {FLT_MAX, -FLT_MAX, FLT_MAX},
                                  .gain = 1.0f,
                                  .pitch = 1.0f,
                                  .player = 3,
                                  .spatial = true};
    attach(TABLE(CUE(5)));
    S_ListenerSet(INT_MIN, origin, ahead);
    S_ListenerSet(INT_MAX, origin, ahead);
    S_ListenerSet(3, nullptr, ahead);
    S_ListenerSet(3, origin, nullptr);
    S_ListenerSet(3, broken, ahead);
    S_ListenerSet(3, origin, endless);
    CHECK(pack.errors == 6);
    CHECK(S_EventPlay(5, &placed, nullptr) == MOTECH_ERR_CONTRACT && pack.errors == 6);
    S_ListenerSet(2, origin, ahead);
    CHECK(S_EventPlay(5, &placed, nullptr) == MOTECH_ERR_CONTRACT && pack.errors == 6);
    S_ListenerSet(3, origin, ahead);
    CHECK(S_EventPlay(5, &placed, nullptr) == MOTECH_ERR_CONTRACT && pack.errors == 7);
}

static void voices_and_music_refuse_bad_values(void) {
    static const uint32_t handles[] = {0, 1, 984, INT32_MAX, (uint32_t)INT32_MAX + 1u, UINT32_MAX};
    const S_EventSource flat = {.gain = 1.0f, .pitch = 1.0f};
    attach("{\"cues\":[],\"tracks\":[{\"id\":65535,\"path\":\"t\",\"gain\":1,\"loop\":false,"
           "\"fade_ms\":4294967295}]}");
    for (size_t i = 0; i < COUNT(handles); i++) {
        CHECK(S_EventStop(handles[i]) == MOTECH_ERR_NOT_FOUND);
        CHECK(S_EventState(handles[i]) == 0);
        CHECK(S_EventSet(handles[i], &flat) == MOTECH_ERR_NOT_FOUND);
    }
    static const float bad[] = {-1.0f, -FLT_MIN, 1.0001f, FLT_MAX, NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < COUNT(bad); i++)
        CHECK(S_MusicTrack(1, bad[i], true) == MOTECH_ERR_INVALID);
    CHECK(pack.reads == 0);
    CHECK(S_MusicTrack(0, -0.0f, false) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_MusicTrack(37, 1.0f, true) == MOTECH_ERR_NOT_FOUND && pack.errors == 2);
    /* the closed mixer refuses the song, so no track comes into force */
    CHECK(S_MusicTrack(UINT16_MAX, 1.0f, false) == MOTECH_ERR_CONTRACT);
    CHECK(S_MusicEnd() == MOTECH_OK);
    CHECK(S_MusicFade(NAN, UINT32_MAX) == MOTECH_ERR_CONTRACT);
    CHECK(S_EffectMix(INFINITY) == MOTECH_ERR_CONTRACT);
}

int main(void) {
    parser_refuses_malformed_documents();
    parser_holds_each_bound();
    parser_takes_arguments_and_lookups_at_the_edges();
    maths_stays_in_range();
    table_load_failures_are_retried();
    sources_are_checked();
    listeners_are_checked();
    voices_and_music_refuse_bad_values();
    S_EventsDetach();
    return 0;
}
