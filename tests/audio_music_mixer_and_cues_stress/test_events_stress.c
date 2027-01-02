/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Stress test of the cue table and the event routing: hostile documents, hostile sources,
 * spatial edges and the open plugin's voice records under churn. The plugin plays on SDL's dummy
 * device.
 */
#include <float.h>
#include <limits.h>
#include <math.h>
#include <string.h>

#include "audio/s_cues.h"
#include "audio/s_events.h"
#include "audio/s_plugin.h"
#include "check.h"
#include "motech/cvar.h"
#include "motech/status.h"
#include "test_bank.h"
#include "qcommon/com_seat.h"

static const MoTechAudioApi *audio_api(void) {
    return S_Plugin().api;
}

#define CUE(id, path, gain, loop, start, end, cents, falloff)                                      \
    "{\"id\":" #id ",\"path\":\"" path "\",\"gain\":" #gain ",\"loop\":" #loop                     \
    ",\"loop_start\":" #start ",\"loop_end\":" #end ",\"cents\":" #cents                           \
    ",\"swing_base\":0,\"swing_reach\":0,\"falloff\":" #falloff ",\"release_us\":0,\"priority\":0}"
#define TRACK(id, path, gain, fade)                                                                \
    "{\"id\":" #id ",\"path\":\"" path "\",\"gain\":" #gain ",\"loop\":true,\"fade_ms\":" #fade "}"

static const char TABLE[] =
    "{\"cues\":[" CUE(10, "a.wav", 1, true, 0, 64, 0, 0) "," CUE(11, "a.wav", 1, true, 0, 64, 0, 1) "," CUE(
        12, "a.wav", 1,
        true, 0, 64, 0,
        2) "," CUE(13, "a.wav", 1, true, 0, 64, 0,
                   3) "," CUE(14, "a.wav", 1, true, 0, 64, 0,
                              4) "," CUE(20, "a.wav", 1, false, 0, 0, 0,
                                         3) "," CUE(30, "gone.wav", 1, false, 0, 0, 0,
                                                    3) "," CUE(31, "cut.wav", 1, false, 0, 0, 0,
                                                               3) "," CUE(32, "a.wav", 1, true, 0,
                                                                          4294967295, 0,
                                                                          3) "," CUE(33, "a.wav",
                                                                                     3e38, true, 0,
                                                                                     64, 0,
                                                                                     3) "," CUE(34,
                                                                                                "a."
                                                                                                "wa"
                                                                                                "v",
                                                                                                0,
                                                                                                true,
                                                                                                0,
                                                                                                64,
                                                                                                0,
                                                                                                3) "," CUE(35,
                                                                                                           "a.wav",
                                                                                                           1,
                                                                                                           true,
                                                                                                           63, 64, 32767, 3) "," CUE(36, "a.wav", 1, true, 0, 1, -32768, 3) "," CUE(65535, "a.wav", 1, true, 0, 64, 0, 3) "],\"tracks\":[" TRACK(1, "song.mid", 1, 0) "," TRACK(2,
                                                                                                                                                                                                                                                                                     "song.mid",
                                                                                                                                                                                                                                                                                     0.5, 4294967295) "," TRACK(3,
                                                                                                                                                                                                                                                                                                                "cut.mid",
                                                                                                                                                                                                                                                                                                                1,
                                                                                                                                                                                                                                                                                                                0) "," TRACK(4,
                                                                                                                                                                                                                                                                                                                             "gone.mid",
                                                                                                                                                                                                                                                                                                                             1,
                                                                                                                                                                                                                                                                                                                             0) "]}";

static const uint8_t SONG[] = {'M', 'T', 'h',  'd',  0,    0,   0, 6, 0,    0,    0, 1,
                               0,   96,  'M',  'T',  'r',  'k', 0, 0, 0,    13,   0, 0x90,
                               60,  100, 0x87, 0x68, 0x80, 60,  0, 0, 0xff, 0x2f, 0};

static int errors;      /* error lines logged */
static size_t borrowed; /* pack reads not yet freed */
static bool cut_bank;   /* the music bank reads as truncated */
static MoTechCvarRegistry *cvars;

/**
 * Counts an error line.
 *
 * @param host The host.
 * @param level The severity.
 * @param message The line.
 */
static void count_error(const MoTechHost *host, int level, const char *message) {
    (void)host;
    CHECK(message != nullptr);
    errors += level == MOTECH_LOG_ERROR;
}

/**
 * Registers a cvar in the test registry.
 *
 * @param host The host.
 * @param name The name.
 * @param def The default.
 * @param flags The flags.
 * @return The cvar.
 */
static const MoTechCvar *register_cvar(const MoTechHost *host, const char *name, const char *def,
                                       uint32_t flags) {
    (void)host;
    return motech_cvar_register(cvars, name, def, flags);
}

/**
 * Accepts a console command.
 *
 * @param host The host.
 * @param name The name.
 * @param fn The handler.
 * @param user Its context.
 * @param help The help line.
 * @return MOTECH_OK.
 */
static int register_command(const MoTechHost *host, const char *name, MoTechCmdFn fn, void *user,
                            const char *help) {
    (void)host;
    (void)name;
    (void)fn;
    (void)user;
    (void)help;
    return MOTECH_OK;
}

/**
 * Hands out a heap copy.
 *
 * @param bytes The bytes.
 * @param count Their number.
 * @param data Receives the copy.
 * @param size Receives the count.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int lend(const void *bytes, size_t count, void **data, size_t *size) {
    void *copy = malloc(count);
    if (!copy)
        return MOTECH_ERR_NOMEM;
    memcpy(copy, bytes, count);
    *data = copy;
    *size = count;
    borrowed++;
    return MOTECH_OK;
}

/**
 * Serves the pack of the test.
 *
 * @param host The host.
 * @param path The pack path.
 * @param data Receives the file.
 * @param size Receives its length.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND.
 */
static int read_pack(const MoTechHost *host, const char *path, void **data, size_t *size) {
    (void)host;
    if (!strcmp(path, "data/audio/cues.json"))
        return lend(TABLE, sizeof TABLE - 1, data, size);
    if (!strcmp(path, "data/music/bank.bin")) {
        uint8_t file[TEST_BANK_FILE_BYTES];
        bank_file(file);
        return lend(file, sizeof file - (cut_bank ? 1u : 0u), data, size);
    }
    if (!strcmp(path, "song.mid"))
        return lend(SONG, sizeof SONG, data, size);
    if (!strcmp(path, "cut.mid"))
        return lend(SONG, sizeof SONG - 1, data, size);
    const bool sample = !strncmp(path, "audio/sfx/", 10);
    if (sample || !strcmp(path, "a.wav") || !strcmp(path, "cut.wav")) {
        /* 64 frames for a cue, the length of the test bank's loops for its samples */
        static uint8_t wav[44 + 2 * TEST_BANK_SAMPLE_FRAMES];
        const uint32_t bytes = 2u * (sample ? (uint32_t)TEST_BANK_SAMPLE_FRAMES : 64u);
        /* a 16 bit mono PCM header, the sizes and rates written below */
        static const uint8_t head[44] = {'R', 'I', 'F', 'F', 0,   0,   0,   0, 'W', 'A', 'V',
                                         'E', 'f', 'm', 't', ' ', 16,  0,   0, 0,   1,   0,
                                         1,   0,   0,   0,   0,   0,   0,   0, 0,   0,   2,
                                         0,   16,  0,   'd', 'a', 't', 'a', 0, 0,   0,   0};
        memcpy(wav, head, sizeof head);
        bank_put32(wav + 4, 36 + bytes);
        bank_put32(wav + 24, TEST_BANK_RATE);
        bank_put32(wav + 28, 2 * TEST_BANK_RATE);
        bank_put32(wav + 40, bytes);
        return lend(wav, !strcmp(path, "cut.wav") ? 20 : 44 + bytes, data, size);
    }
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Takes a file back.
 *
 * @param host The host.
 * @param data The file.
 */
static void free_pack(const MoTechHost *host, void *data) {
    (void)host;
    borrowed--;
    free(data);
}

static const MoTechHost HOST = {.log = count_error,
                                .cvar_register = register_cvar,
                                .cmd_register = register_command,
                                .pack_read = read_pack,
                                .pack_free = free_pack};

/**
 * Parses a document held in a buffer of its exact size and checks that a failure leaves an empty
 * table.
 *
 * @param text The document.
 * @param length Its length.
 * @return The status.
 */
static int parse_cues(const char *text, size_t length) {
    char *copy = malloc(length ? length : 1);
    CHECK(copy != nullptr);
    if (length)
        memcpy(copy, text, length);
    S_CueTable table;
    char why[16];
    const int rc = S_CuesParse(copy, length, &table, why, sizeof why);
    free(copy);
    if (rc != MOTECH_OK)
        CHECK(!table.cues && !table.tracks && !table.cue_count && !table.track_count &&
              memchr(why, 0, sizeof why));
    S_CuesFree(&table);
    return rc;
}

/**
 * Checks truncated, corrupted and out of range cue documents, and the lookups.
 */
static void check_cue_documents(void) {
    const size_t length = sizeof TABLE - 1;
    CHECK(parse_cues(TABLE, length) == MOTECH_OK);
    for (size_t n = 0; n < length; n++)
        CHECK(parse_cues(TABLE, n) == MOTECH_ERR_FORMAT);
    static char copy[sizeof TABLE];
    static const char values[] = {0, '"', '{', '}', '[', ']', '-', '9', 'e', (char)0xff};
    for (size_t at = 0; at < length; at += 3) {
        for (size_t v = 0; v < sizeof values; v++) {
            memcpy(copy, TABLE, sizeof TABLE);
            copy[at] = values[v];
            const int rc = parse_cues(copy, length);
            CHECK(rc == MOTECH_OK || rc == MOTECH_ERR_FORMAT);
        }
    }
    static const char *const bad[] = {
        "{\"cues\":[" CUE(-1, "a", 1, false, 0, 0, 0, 0) "],\"tracks\":[]}",
        "{\"cues\":[" CUE(4294967296, "a", 1, false, 0, 0, 0, 0) "],\"tracks\":[]}",
        "{\"cues\":[" CUE(1.5, "a", 1, false, 0, 0, 0, 0) "],\"tracks\":[]}",
        "{\"cues\":[" CUE(1, "", 1, false, 0, 0, 0, 0) "],\"tracks\":[]}",
        "{\"cues\":[" CUE(1, "a\\u0000b", 1, false, 0, 0, 0, 0) "],\"tracks\":[]}",
        "{\"cues\":[" CUE(1, "a", -1, false, 0, 0, 0, 0) "],\"tracks\":[]}",
        "{\"cues\":[" CUE(1, "a", 1e999, false, 0, 0, 0, 0) "],\"tracks\":[]}",
        "{\"cues\":[" CUE(1, "a", 1, false, -1, 0, 0, 0) "],\"tracks\":[]}",
        "{\"cues\":[" CUE(1, "a", 1, false, 0, 4294967296, 0, 0) "],\"tracks\":[]}",
        "{\"cues\":[" CUE(1, "a", 1, true, 5, 5, 0, 0) "],\"tracks\":[]}",
        "{\"cues\":[" CUE(1, "a", 1, false, 0, 0, 32768, 0) "],\"tracks\":[]}",
        "{\"cues\":[" CUE(1, "a", 1, false, 0, 0, 0, 5) "],\"tracks\":[]}",
        "{\"cues\":[" CUE(1, "a", 1, false, 0, 0, 0, -1) "],\"tracks\":[]}",
        "{\"cues\":[" CUE(7, "a", 1, false, 0, 0, 0, 0) "," CUE(7, "b", 1, false, 0, 0, 0,
                                                                0) "],\"tracks\":[]}",
        "{\"cues\":[],\"tracks\":[" TRACK(1, "a", 1, -1) "]}",
        "{\"cues\":[],\"tracks\":[" TRACK(1, "a", 1, 4294967296) "]}",
        "{\"cues\":[],\"tracks\":[null]}",
        "{\"cues\":{},\"tracks\":[]}",
        "{\"cues\":[]}",
        "[]",
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        CHECK(parse_cues(bad[i], strlen(bad[i])) == MOTECH_ERR_FORMAT);

    static char deep[100000];
    memset(deep, '[', sizeof deep);
    CHECK(parse_cues(deep, sizeof deep) == MOTECH_ERR_FORMAT);

    /* a path of 127 bytes fits and one of 128 does not */
    for (size_t bytes = S_CUE_PATH - 1; bytes <= S_CUE_PATH; bytes++) {
        char path[S_CUE_PATH + 1] = {0};
        char text[512];
        memset(path, 'p', bytes);
        const int n = snprintf(text, sizeof text,
                               "{\"cues\":[],\"tracks\":[{\"id\":1,\"path\":\"%s\",\"gain\":1,"
                               "\"loop\":false,\"fade_ms\":0}]}",
                               path);
        CHECK(parse_cues(text, (size_t)n) == (bytes < S_CUE_PATH ? MOTECH_OK : MOTECH_ERR_FORMAT));
    }

    S_CueTable table;
    CHECK(S_CuesParse(TABLE, length, nullptr, nullptr, 0) == MOTECH_ERR_INVALID);
    CHECK(S_CuesParse(nullptr, length, &table, nullptr, 0) == MOTECH_ERR_INVALID);
    CHECK(S_CuesParse("{", 1, &table, nullptr, SIZE_MAX) == MOTECH_ERR_FORMAT);
    CHECK(S_CuesParse(TABLE, length, &table, nullptr, 0) == MOTECH_OK);
    CHECK(table.cue_count == 14 && table.track_count == 4);
    for (size_t i = 0; i < table.cue_count; i++)
        CHECK(S_CuesCue(&table, table.cues[i].id) == &table.cues[i]);
    CHECK(S_CuesCue(&table, 0) == nullptr && S_CuesCue(&table, 15) == nullptr);
    CHECK(S_CuesCue(&table, INT32_MAX) == nullptr && S_CuesCue(&table, 65535) != nullptr);
    CHECK(S_CuesTrack(&table, 0) == nullptr && S_CuesTrack(&table, 5) == nullptr);
    CHECK(S_CuesTrack(&table, UINT32_MAX) == nullptr && S_CuesTrack(&table, 4) != nullptr);
    CHECK(S_CuesCue(nullptr, 1) == nullptr && S_CuesTrack(nullptr, 1) == nullptr);
    S_CuesFree(&table);
    S_CuesFree(&table);
    S_CuesFree(nullptr);
    CHECK(S_CuesCue(&table, 10) == nullptr);
    CHECK(!S_CuesAbsent(UINT32_MAX) && !S_CuesAbsent(2) && S_CuesAbsent(0));
}

/**
 * Checks the spatial arithmetic over its whole argument range.
 */
static void check_spatial_maths(void) {
    const MoTechSpatialListener ears = {.forward = {0, 0, 1}, .up = {0, 1, 0}};
    static const float distances[] = {0.0f,    FLT_TRUE_MIN, 1.0f,  984.0f, 3071.0f,
                                      3072.0f, 4096.0f,      1e19f, FLT_MAX};
    for (int kind = 0; kind <= UINT8_MAX; kind++) {
        float last = 1.0f;
        for (size_t i = 0; i < sizeof distances / sizeof distances[0]; i++) {
            const float at[3] = {0, 0, distances[i]};
            float gain = NAN;
            float pan = NAN;
            CHECK(S_EventPlace(&ears, 1, at, 1.0f, (S_CueFalloff)kind, &gain, &pan) == MOTECH_OK);
            CHECK(gain >= 0.0f && gain <= last && pan == 0.0f);
            last = gain;
        }
    }
    for (int i = 0; i < 3600; i++) {
        const float turn = (float)i * 0.0017453293f;
        const float at[3] = {cosf(turn) * 500.0f, 7.0f, sinf(turn) * 500.0f};
        float gain = NAN;
        float pan = NAN;
        CHECK(S_EventPlace(&ears, 1, at, 1.0f, S_FALLOFF_NONE, &gain, &pan) == MOTECH_OK);
        CHECK(gain >= 0.707f && gain <= 1.0f && pan >= -1.0f && pan <= 1.0f);
    }

    static const int32_t pairs[][2] = {
        {0, 0}, {INT16_MIN, INT16_MAX}, {INT16_MAX, INT16_MIN}, {1200, 1200}, {-1, 0}};
    MoTechRng rng;
    motech_rng_seed(&rng, 37, 984);
    for (size_t i = 0; i < sizeof pairs / sizeof pairs[0]; i++) {
        S_Cue cue = {.cents = i % 2 ? INT16_MAX : INT16_MIN,
                     .swing_base = pairs[i][0],
                     .swing_reach = pairs[i][1]};
        for (int n = 0; n < 2000; n++) {
            const float cents = S_EventCents(&cue, &rng);
            CHECK(cents >= -6000.0f && cents <= 1200.0f);
        }
    }
}

/**
 * Checks that every hostile source is refused before anything is read or started.
 */
static void check_hostile_sources(void) {
    static const float bad[] = {NAN, INFINITY, -INFINITY, -1.0f, -FLT_TRUE_MIN};
    const S_EventSource good = {.gain = 1.0f, .pitch = 1.0f, .spatial = true};
    uint32_t voice = 984;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        S_EventSource gain = good;
        S_EventSource pitch = good;
        gain.gain = bad[i];
        pitch.pitch = bad[i];
        CHECK(S_EventPlay(10, &gain, &voice) == MOTECH_ERR_INVALID);
        CHECK(S_EventPlay(10, &pitch, &voice) == MOTECH_ERR_INVALID);
        CHECK(S_EventSet(1, &gain) == MOTECH_ERR_INVALID &&
              S_EventSet(1, &pitch) == MOTECH_ERR_INVALID);
    }
    S_EventSource zero = good;
    zero.pitch = 0.0f;
    CHECK(S_EventPlay(10, &zero, &voice) == MOTECH_ERR_INVALID);
    static const int players[] = {INT_MIN, -2, COM_SEAT_MAX, INT_MAX};
    for (size_t i = 0; i < sizeof players / sizeof players[0]; i++) {
        S_EventSource s = good;
        s.player = players[i];
        CHECK(S_EventPlay(10, &s, &voice) == MOTECH_ERR_INVALID);
    }
    for (size_t axis = 0; axis < 3; axis++) {
        S_EventSource s = good;
        s.position[axis] = NAN;
        CHECK(S_EventPlay(10, &s, &voice) == MOTECH_ERR_INVALID);
    }
    CHECK(S_EventPlay(10, nullptr, &voice) == MOTECH_ERR_INVALID);
    CHECK(S_EventSet(1, nullptr) == MOTECH_ERR_INVALID);
    CHECK(voice == 984);
}

/**
 * Checks that the closed plugin answers every call.
 */
static void check_closed(void) {
    const S_EventSource flat = {.gain = 1.0f, .pitch = 1.0f};
    CHECK(S_EventPlay(10, &flat, nullptr) == MOTECH_ERR_CONTRACT);
    CHECK(S_EventStop(1) == MOTECH_ERR_NOT_FOUND && !S_EventState(1));
    CHECK(S_EventSet(1, &flat) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_MusicTrack(1, 1.0f, false) == MOTECH_ERR_CONTRACT);
    CHECK(S_MusicEnd() == MOTECH_OK);
    CHECK(S_MusicFade(1.0f, 0) == MOTECH_ERR_CONTRACT && S_EffectMix(0.5f) == MOTECH_ERR_CONTRACT);
    CHECK(S_PlayFile("a.wav", MOTECH_AUDIO_SFX, 1, 0, false) == MOTECH_ERR_CONTRACT);
    CHECK(S_PlayCue("a.wav", MOTECH_AUDIO_SFX, 1, 0, true, &(S_VoiceStart){.loop_start = 0, .loop_end = 1, .pitch = 1.0f}) == MOTECH_ERR_CONTRACT);
    CHECK(S_VoiceStop(1, 0) == MOTECH_ERR_CONTRACT && !S_VoiceActive(1));
    CHECK(S_CacheFlush() == MOTECH_ERR_CONTRACT && S_MusicStop() == MOTECH_ERR_CONTRACT);
    S_EventsReload();
    S_EventsDetach();
    S_Close();
}

/**
 * Stops a voice through the engine table, which frees its slot at once and lets it fade.
 *
 * @param voice The voice id.
 */
static void cut(uint32_t voice) {
    const MoTechAudioApi *api = audio_api();
    CHECK(api->stop_voice(api->self, (int)voice) == MOTECH_OK);
}

/**
 * Checks cue routing on the open plugin. Each open starts with an empty command ring, and no part
 * posts enough to fill it even when the device never pulls.
 */
static void check_routing(void) {
    const S_EventSource flat = {.gain = 1.0f, .pitch = 1.0f};
    CHECK(S_Open(&HOST) == MOTECH_OK);
    CHECK(S_Open(&HOST) == MOTECH_ERR_EXISTS);

    /* a positioned sound needs the listener it names */
    S_EventSource placed = {.gain = 1.0f, .pitch = 1.0f, .player = 3, .spatial = true};
    uint32_t voice = 0;
    CHECK(S_EventPlay(10, &placed, &voice) == MOTECH_ERR_CONTRACT && voice == 0);
    const float at[3] = {0, 0, 0};
    const float ahead[3] = {0, 0, 1};
    const float broken[3] = {0, NAN, 1};
    errors = 0;
    S_ListenerSet(-1, at, ahead);
    S_ListenerSet(COM_SEAT_MAX, at, ahead);
    S_ListenerSet(INT_MAX, at, ahead);
    S_ListenerSet(3, nullptr, ahead);
    S_ListenerSet(3, at, nullptr);
    S_ListenerSet(3, broken, ahead);
    S_ListenerSet(3, at, broken);
    CHECK(errors == 7);
    CHECK(S_EventPlay(10, &placed, &voice) == MOTECH_ERR_CONTRACT);
    S_ListenerSet(3, at, ahead);
    for (uint32_t cue = 10; cue <= 14; cue++) {
        placed.position[0] = (float)(cue - 10) * 1000.0f;
        CHECK(S_EventPlay(cue, &placed, &voice) == MOTECH_OK && S_EventState(voice));
        placed.position[2] = FLT_MAX;
        CHECK(S_EventSet(voice, &placed) == MOTECH_OK);
        placed.position[2] = 0.0f;
        cut(voice);
        CHECK(!S_EventState(voice));
        CHECK(S_EventSet(voice, &placed) == MOTECH_ERR_NOT_FOUND);
        CHECK(S_EventStop(voice) == MOTECH_ERR_NOT_FOUND);
    }

    /* rows that cannot start report why and take no voice */
    errors = 0;
    voice = 37;
    CHECK(S_EventPlay(30, &flat, &voice) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_EventPlay(31, &flat, &voice) == MOTECH_ERR_FORMAT);
    CHECK(S_EventPlay(32, &flat, &voice) == MOTECH_ERR_INVALID);
    CHECK(S_EventPlay(999, &flat, &voice) == MOTECH_ERR_NOT_FOUND);
    CHECK(voice == 37 && errors == 4);
    static const uint32_t playable[] = {33, 34, 35, 36, 65535};
    for (size_t i = 0; i < sizeof playable / sizeof playable[0]; i++) {
        CHECK(S_EventPlay(playable[i], &flat, &voice) == MOTECH_OK);
        cut(voice);
    }
    /* a pitch no playback rate holds is refused after the start */
    S_EventSource shrill = flat;
    shrill.pitch = FLT_MAX;
    voice = 37;
    CHECK(S_EventPlay(35, &shrill, &voice) == MOTECH_ERR_INVALID && voice == 37);
    static const uint32_t handles[] = {0, 1u << 31u, INT32_MAX, UINT32_MAX};
    for (size_t i = 0; i < sizeof handles / sizeof handles[0]; i++) {
        CHECK(!S_EventState(handles[i]));
        CHECK(S_EventStop(handles[i]) == MOTECH_ERR_NOT_FOUND);
        CHECK(S_EventSet(handles[i], &flat) == MOTECH_ERR_NOT_FOUND);
    }
    S_Close();
    CHECK(borrowed == 0);
}

/**
 * Saturates every voice of every seat, then asks for more: a lesser cue starts no voice and an equal one steals the
 * oldest. No start fails or logs an error, and the records of the voices that gave way are used again.
 */
static void check_saturation(void) {
    static uint32_t ids[COM_SEAT_MAX * S_VOICES_PER_SEAT];
    constexpr size_t VOICES = sizeof ids / sizeof ids[0];
    const S_EventSource flat = {.gain = 1.0f, .pitch = 1.0f};
    const S_EventSource fainter = {.gain = 0.5f, .pitch = 1.0f};
    CHECK(S_Open(&HOST) == MOTECH_OK);
    errors = 0;
    for (size_t i = 0; i < VOICES; i++)
        CHECK(S_EventPlay(10, &flat, &ids[i]) == MOTECH_OK && S_EventState(ids[i]));
    for (size_t i = 0; i < VOICES; i++) {
        uint32_t extra = 37;
        CHECK(S_EventPlay(10, &fainter, &extra) == MOTECH_OK && extra == 0);
    }
    for (size_t i = 0; i < VOICES; i++) {
        uint32_t next = 0;
        CHECK(S_EventPlay(10, &flat, &next) == MOTECH_OK && S_EventState(next));
        CHECK(!S_EventState(ids[i]) && S_EventStop(ids[i]) == MOTECH_ERR_NOT_FOUND);
        CHECK(S_EventSet(next, &flat) == MOTECH_OK); /* the new voice has a record */
    }
    CHECK(errors == 0);
    S_Close();
    CHECK(borrowed == 0);
}

/**
 * Checks the voice records at full polyphony and under start and stop churn across many opens.
 */
static void check_churn(void) {
    const S_EventSource flat = {.gain = 1.0f, .pitch = 1.0f};
    for (int open = 0; open < 8; open++) {
        CHECK(S_Open(&HOST) == MOTECH_OK);
        static uint32_t ids[COM_SEAT_MAX * S_VOICES_PER_SEAT];
        constexpr size_t VOICES = sizeof ids / sizeof ids[0];
        for (size_t i = 0; i < VOICES; i++)
            CHECK(S_EventPlay(10, &flat, &ids[i]) == MOTECH_OK && S_EventState(ids[i]));
        uint32_t extra = 37;
        errors = 0;
        const S_EventSource fainter = {.gain = 0.5f, .pitch = 1.0f};
        CHECK(S_EventPlay(10, &fainter, &extra) == MOTECH_OK && extra == 0 && errors == 0); /* outranked: none starts */
        CHECK(S_PlayFile("a.wav", MOTECH_AUDIO_SFX, 0.1f, 0, true) == MOTECH_ERR_FULL);
        for (size_t i = 0; i < VOICES; i++)
            cut(ids[i]);
        for (int i = 0; i < 100; i++) {
            uint32_t voice = 0;
            CHECK(S_EventPlay(10, &flat, &voice) == MOTECH_OK);
            CHECK(voice > ids[VOICES - 1]);
            /* a released voice holds its slot until the device mixes, so few are released */
            if (i % 8 == 1) {
                CHECK(S_EventStop(voice) == MOTECH_OK);
                CHECK(S_EventStop(voice) == MOTECH_ERR_NOT_FOUND);
            } else {
                cut(voice);
            }
            if (i == 40) {
                S_EventsReload();
                CHECK(S_CacheFlush() == MOTECH_OK);
            }
        }
        S_Close();
        CHECK(borrowed == 0);
    }
}

/**
 * Checks the numbered tracks: bad gains, missing and truncated songs, a truncated bank and
 * restarts.
 */
static void check_music(void) {
    cut_bank = true;
    CHECK(S_Open(&HOST) == MOTECH_OK);
    CHECK(S_MusicTrack(1, 1.0f, false) == MOTECH_ERR_FORMAT);
    cut_bank = false;
    static const float gains[] = {NAN, INFINITY, -1.0f, 1.0001f, FLT_MAX};
    for (size_t i = 0; i < sizeof gains / sizeof gains[0]; i++) {
        CHECK(S_MusicTrack(1, gains[i], false) == MOTECH_ERR_INVALID);
        CHECK(S_MusicFade(gains[i], UINT32_MAX) == MOTECH_ERR_INVALID);
    }
    CHECK(S_MusicTrack(0, 1.0f, false) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_MusicTrack(UINT32_MAX, 1.0f, false) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_MusicTrack(3, 1.0f, false) == MOTECH_ERR_FORMAT);
    CHECK(S_MusicTrack(4, 1.0f, false) == MOTECH_ERR_NOT_FOUND);
    for (int i = 0; i < 100; i++) {
        /* only so many songs live until the device mixes, so a later one may be refused */
        const int first = S_MusicTrack(1 + (uint32_t)(i % 2), i % 3 ? 1.0f : 0.0f, i % 5 == 0);
        CHECK(first == MOTECH_OK || first == MOTECH_ERR_FULL);
        const int again = S_MusicTrack(1 + (uint32_t)(i % 2), FLT_TRUE_MIN, false);
        CHECK(again == MOTECH_OK || again == MOTECH_ERR_FULL);
        S_Frame();
        if (i % 4 == 0)
            CHECK(S_MusicEnd() == MOTECH_OK && S_MusicEnd() == MOTECH_OK);
        if (i % 9 == 0)
            CHECK(S_MusicStop() == MOTECH_OK);
    }
    CHECK(S_MusicPlay(nullptr, 1.0f, false, 0) == MOTECH_ERR_INVALID);
    CHECK(S_MusicPlay("", 1.0f, false, 0) == MOTECH_ERR_INVALID);
    CHECK(S_MusicPlay("song.mid", NAN, false, 0) == MOTECH_ERR_INVALID);
    CHECK(S_PlayFile(nullptr, MOTECH_AUDIO_SFX, 1, 0, false) == MOTECH_ERR_INVALID &&
          S_PlayFile("", MOTECH_AUDIO_SFX, 1, 0, false) == MOTECH_ERR_INVALID);
    CHECK(S_PlayCue(nullptr, MOTECH_AUDIO_SFX, 1, 0, true, &(S_VoiceStart){.loop_start = 0, .loop_end = 1, .pitch = 1.0f}) == MOTECH_ERR_INVALID);
    char path[200] = {0};
    memset(path, 'p', sizeof path - 1);
    CHECK(S_PlayFile(path, MOTECH_AUDIO_SFX, 1, 0, false) == MOTECH_ERR_INVALID);
    S_Close();
    CHECK(borrowed == 0);
}

/**
 * Runs the cue and event stress checks.
 *
 * @return 0 when every check passes.
 */
int main(void) {
    (void)bank_make; /* the test bank's loader is served through the pack instead */
    cvars = motech_cvar_registry_create();
    CHECK(cvars != nullptr);
    check_cue_documents();
    check_spatial_maths();
    check_hostile_sources();
    check_closed();
    check_routing();
    check_saturation();
    check_churn();
    check_music();
    motech_cvar_registry_destroy(cvars);
    return 0;
}
