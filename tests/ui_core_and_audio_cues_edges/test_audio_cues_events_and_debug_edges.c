/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edges of the audio cue table, the event layer on a closed and on an open plugin, and the debug
 * switches. */
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio/s_cues.h"
#include "audio/s_events.h"
#include "audio/s_plugin.h"
#include "debug/dbg_probe.h"
#include "debug/dbg_public.h"
#include "debug/dbg_switches.h"
#include "motech/cvar.h"
#include "motech/status.h"
#include "test_check.h"

#define CHECK(condition) Test_Check((condition), #condition)
#define COUNT(a) (sizeof(a) / sizeof *(a))

#define CUE_AT(id, path, gain, loop, start, end, cents, falloff)                                   \
    "{\"id\":" id ",\"path\":\"" path "\",\"gain\":" gain ",\"loop\":" loop                        \
    ",\"loop_start\":" start ",\"loop_end\":" end ",\"cents\":" cents                              \
    ",\"swing_base\":0,\"swing_reach\":0,\"falloff\":" falloff "}"
#define CUE(id) CUE_AT(id, "a.wav", "1", "false", "0", "0", "0", "0")
#define TABLE(rows) "{\"cues\":[" rows "],\"tracks\":[]}"

/* Reads an out of range enum value back from text, so it arrives as input does, at run time. */
static int hostile(int value) {
    char text[16];
    (void)snprintf(text, sizeof text, "%d", value);
    return (int)strtol(text, nullptr, 10);
}

static int parse(const char *json) {
    S_CueTable table;
    char why[160];
    const int rc = S_CuesParse(json, strlen(json), &table, why, sizeof why);
    CHECK((rc == MOTECH_OK) == (why[0] == '\0'));
    CHECK(rc == MOTECH_OK ||
          (!table.cues && !table.tracks && !table.cue_count && !table.track_count));
    S_CuesFree(&table);
    return rc;
}

static void check_cue_table(void) {
    static const char text[] = TABLE(CUE("65535") "," CUE("0") "," CUE(
        "32767") "," CUE_AT("7", "quiet.wav", "0", "false", "0", "0", "0", "4"));
    S_CueTable table;
    CHECK(S_CuesParse(text, strlen(text), &table, nullptr, 0) == MOTECH_OK && table.cue_count == 4);
    static const uint32_t ids[] = {0, 7, INT16_MAX, UINT16_MAX};
    for (size_t i = 0; i < COUNT(ids); i++) {
        const S_Cue *cue = S_CuesCue(&table, ids[i]);
        CHECK(cue && cue->id == ids[i]);
        CHECK(!S_CuesTrack(&table, ids[i]));
    }
    CHECK(S_CuesCue(&table, 7)->gain == 0.0f && S_CuesCue(&table, 7)->falloff == S_FALLOFF_SILENT);
    CHECK(!S_CuesCue(&table, 1) && !S_CuesCue(&table, (uint32_t)INT32_MAX + 1u) &&
          !S_CuesCue(nullptr, 0));
    CHECK(S_CuesAbsent(0) && S_CuesAbsent(1930) && !S_CuesAbsent(INT32_MAX) &&
          !S_CuesAbsent(UINT32_MAX));
    S_CuesFree(&table);
    S_CuesFree(&table);
    S_CuesFree(nullptr);

    static const char *const refused[] = {
        "",
        "[]",
        "{",
        "{\"cues\":{},\"tracks\":[]}",
        "{\"cues\":[]}",
        TABLE("7"),
        TABLE(CUE("-1")),
        TABLE(CUE("65536")),
        TABLE(CUE("4294967296")),
        TABLE(CUE("1.5")),
        TABLE(CUE("\"1\"")),
        TABLE(CUE("1") "," CUE("1")),
        TABLE(CUE_AT("1", "", "1", "false", "0", "0", "0", "0")),
        TABLE(CUE_AT("1", "a\\u0000b", "1", "false", "0", "0", "0", "0")),
        TABLE(CUE_AT("1", "a", "-1", "false", "0", "0", "0", "0")),
        TABLE(CUE_AT("1", "a", "null", "false", "0", "0", "0", "0")),
        TABLE(CUE_AT("1", "a", "1", "1", "0", "0", "0", "0")),
        TABLE(CUE_AT("1", "a", "1", "true", "8", "8", "0", "0")),
        TABLE(CUE_AT("1", "a", "1", "false", "-1", "0", "0", "0")),
        TABLE(CUE_AT("1", "a", "1", "false", "0", "0", "32768", "0")),
        TABLE(CUE_AT("1", "a", "1", "false", "0", "0", "0", "5")),
    };
    for (size_t i = 0; i < COUNT(refused); i++)
        CHECK(parse(refused[i]) == MOTECH_ERR_FORMAT);

    /* The longest path fits and one more byte does not. */
    static const size_t lengths[] = {S_CUE_PATH - 1, S_CUE_PATH};
    for (size_t i = 0; i < COUNT(lengths); i++) {
        char path[S_CUE_PATH + 1] = {0};
        memset(path, 'p', lengths[i]);
        char json[512];
        (void)snprintf(json, sizeof json,
                       TABLE(CUE_AT("1", "%s", "1", "false", "0", "0", "0", "0")), path);
        CHECK(parse(json) == (lengths[i] < S_CUE_PATH ? MOTECH_OK : MOTECH_ERR_FORMAT));
    }

    char why[2] = {'x', 'x'};
    CHECK(S_CuesParse("[]", 2, &table, why, 1) == MOTECH_ERR_FORMAT && why[0] == '\0' &&
          why[1] == 'x');
    CHECK(S_CuesParse(nullptr, 0, &table, why, 0) == MOTECH_ERR_INVALID);
    CHECK(S_CuesParse(text, strlen(text), nullptr, nullptr, 0) == MOTECH_ERR_INVALID);
    CHECK(S_CuesParse(text, 0, &table, nullptr, 0) == MOTECH_ERR_FORMAT);
}

static void check_maths(void) {
    CHECK(S_EventFalloff(-1.0e9f, S_FALLOFF_STEEP) == 1.0f &&
          S_EventFalloff(0.0f, S_FALLOFF_PLAIN) == 1.0f);
    CHECK(S_EventFalloff(INFINITY, S_FALLOFF_SQUARE) == 0.0f &&
          S_EventFalloff(FLT_MAX, S_FALLOFF_PLAIN) == 0.0f);
    CHECK(S_EventFalloff(FLT_MAX, S_FALLOFF_NONE) == 1.0f &&
          S_EventFalloff(0.0f, (S_CueFalloff)hostile(255)) == 0.0f);

    const float origin[3] = {0, 0, 0}, forward[3] = {0, 0, 1}, flat[3] = {0, 1, 0},
                side[3] = {-5, 0, 0};
    CHECK(S_EventPan(origin, forward, origin) == 0.0f && S_EventPan(origin, flat, side) == 0.0f);
    CHECK(S_EventPan(origin, forward, side) == 1.0f);

    static const float pans[] = {-FLT_MAX, -1.0f, 0.0f, 1.0f, FLT_MAX};
    for (size_t i = 0; i < COUNT(pans); i++) {
        float gain = 0.0f, balance = 2.0f;
        S_EventBalance(pans[i], &gain, &balance);
        CHECK(gain > 0.7f && gain <= 1.0f && balance >= -1.0f && balance <= 1.0f);
    }

    MoTechRng rng;
    motech_rng_seed(&rng, 1, 2);
    S_Cue cue = {.cents = INT16_MAX};
    CHECK(S_EventCents(&cue, &rng) == 1200.0f);
    cue.cents = INT16_MIN;
    CHECK(S_EventCents(&cue, &rng) == -6000.0f);
    cue = (S_Cue){.swing_base = INT16_MIN, .swing_reach = INT16_MAX};
    for (int i = 0; i < 64; i++) {
        const float cents = S_EventCents(&cue, &rng);
        CHECK(cents >= -6000.0f && cents <= 1200.0f);
    }
}

static int g_errors;
static const char *g_table;
static int g_read_status;
static uint8_t g_wav[44 + 128];
static MoTechCvarRegistry *g_cvars;

static void host_log(const MoTechHost *host, int level, const char *message) {
    (void)host;
    (void)message;
    g_errors += level == MOTECH_LOG_ERROR;
}

/* Serves the cue table in g_table, a short sound for a.wav and 3 bytes of junk for any other path.
 */
static int host_read(const MoTechHost *host, const char *path, void **data, size_t *size) {
    (void)host;
    if (g_read_status != MOTECH_OK)
        return g_read_status;
    const void *source = "bad";
    size_t length = 3;
    if (!strcmp(path, "data/audio/cues.json")) {
        source = g_table;
        length = strlen(g_table);
    } else if (!strcmp(path, "a.wav")) {
        source = g_wav;
        length = sizeof g_wav;
    }
    void *copy = malloc(length);
    if (!copy)
        return MOTECH_ERR_NOMEM;
    memcpy(copy, source, length);
    *data = copy;
    *size = length;
    return MOTECH_OK;
}

static void host_free(const MoTechHost *host, void *data) {
    (void)host;
    free(data);
}

static const MoTechCvar *host_cvar(const MoTechHost *host, const char *name, const char *value,
                                   uint32_t flags) {
    (void)host;
    return motech_cvar_register(g_cvars, name, value, flags);
}

static int host_command(const MoTechHost *host, const char *name, MoTechCmdFn command, void *user,
                        const char *help) {
    (void)host;
    (void)name;
    (void)command;
    (void)user;
    (void)help;
    return MOTECH_OK;
}

static const MoTechHost k_host = {.log = host_log,
                                  .pack_read = host_read,
                                  .pack_free = host_free,
                                  .cvar_register = host_cvar,
                                  .cmd_register = host_command};

static const S_EventSource k_flat = {.gain = 1.0f, .pitch = 1.0f};

static void check_bad_sources(void) {
    static const S_EventSource bad[] = {
        {.gain = NAN, .pitch = 1},
        {.gain = INFINITY, .pitch = 1},
        {.gain = -1, .pitch = 1},
        {.gain = 1, .pitch = 0},
        {.gain = 1, .pitch = -1},
        {.gain = 1, .pitch = NAN},
        {.gain = 1, .pitch = 1, .spatial = true, .player = -2},
        {.gain = 1, .pitch = 1, .spatial = true, .player = S_EVENT_PLAYERS},
        {.gain = 1, .pitch = 1, .spatial = true, .player = INT_MAX},
        {.gain = 1, .pitch = 1, .spatial = true, .position = {0, NAN, 0}},
        {.gain = 1, .pitch = 1, .spatial = true, .position = {0, 0, INFINITY}},
    };
    for (size_t i = 0; i < COUNT(bad); i++) {
        CHECK(S_EventPlay(7, &bad[i], nullptr) == MOTECH_ERR_INVALID);
        CHECK(S_EventSet(1, &bad[i]) == MOTECH_ERR_INVALID);
    }
    CHECK(S_EventPlay(7, nullptr, nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_EventAnim(7, 1.0f, nullptr, nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_EventAnim(7, NAN, &k_flat, nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_EventAnim(7, -0.5f, &k_flat, nullptr) == MOTECH_ERR_INVALID);
    const S_EventSource loud = {.gain = FLT_MAX, .pitch = 1.0f};
    CHECK(S_EventAnim(7, FLT_MAX, &loud, nullptr) == MOTECH_ERR_INVALID);

    static const uint32_t voices[] = {0, 1, INT32_MAX, (uint32_t)INT32_MAX + 1u, UINT32_MAX};
    for (size_t i = 0; i < COUNT(voices); i++) {
        CHECK(S_EventStop(voices[i]) == MOTECH_ERR_NOT_FOUND);
        CHECK(!S_EventState(voices[i]));
        CHECK(S_EventSet(voices[i], &k_flat) == MOTECH_ERR_NOT_FOUND);
    }
    static const float gains[] = {NAN, INFINITY, -0.001f, 1.001f};
    for (size_t i = 0; i < COUNT(gains); i++)
        CHECK(S_MusicTrack(1, gains[i], false) == MOTECH_ERR_INVALID);
    CHECK(S_MusicEnd() == MOTECH_OK);
}

static void check_closed_events(void) {
    CHECK(S_EventPlay(7, &k_flat, nullptr) == MOTECH_ERR_CONTRACT); /* no host yet */
    check_bad_sources();

    S_EventsAttach(&k_host);
    const float origin[3] = {0, 0, 0}, forward[3] = {0, 0, 1};
    static const int players[] = {INT_MIN, -1, S_EVENT_PLAYERS, INT_MAX};
    g_errors = 0;
    for (size_t i = 0; i < COUNT(players); i++)
        S_ListenerSet(players[i], origin, forward);
    S_ListenerSet(0, nullptr, forward);
    S_ListenerSet(0, origin, nullptr);
    CHECK(g_errors == 6);

    g_read_status = MOTECH_ERR_IO;
    CHECK(S_EventPlay(7, &k_flat, nullptr) == MOTECH_ERR_IO);
    g_read_status = MOTECH_OK;
    g_table = "{\"cues\":[";
    CHECK(S_EventPlay(7, &k_flat, nullptr) == MOTECH_ERR_FORMAT);
    CHECK(S_MusicTrack(1, 1.0f, false) == MOTECH_ERR_FORMAT);
    g_table = TABLE(CUE("7"));
    g_errors = 0;
    CHECK(S_EventPlay(INT32_MAX, &k_flat, nullptr) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_EventPlay(UINT32_MAX, &k_flat, nullptr) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_EventPlay((uint32_t)-5, &k_flat, nullptr) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_MusicTrack(UINT32_MAX, 0.0f, true) == MOTECH_ERR_NOT_FOUND);
    CHECK(g_errors == 4);
    S_EventsDetach();
}

static void put_le(uint8_t *at, uint32_t value, int bytes) {
    for (int i = 0; i < bytes; i++)
        at[i] = (uint8_t)(value >> (8u * (unsigned)i));
}

/* 64 frames of one channel 16 bit PCM at 22050 Hz. */
static void put_tag(uint8_t *at, const char *tag) {
    for (int i = 0; i < 4; i++)
        at[i] = (uint8_t)tag[i];
}

static void build_wav(void) {
    put_tag(g_wav, "RIFF");
    put_le(g_wav + 4, sizeof g_wav - 8, 4);
    put_tag(g_wav + 8, "WAVE");
    put_tag(g_wav + 12, "fmt ");
    put_le(g_wav + 16, 16, 4);
    put_le(g_wav + 20, 1, 2);
    put_le(g_wav + 22, 1, 2);
    put_le(g_wav + 24, 22050, 4);
    put_le(g_wav + 28, 44100, 4);
    put_le(g_wav + 32, 2, 2);
    put_le(g_wav + 34, 16, 2);
    put_tag(g_wav + 36, "data");
    put_le(g_wav + 40, 128, 4);
}

/* Looping voices never end by themselves, so the voice table fills and the next start is refused.
 */
static void check_capacity(void) {
    CHECK(setenv("SDL_AUDIO_DRIVER", "dummy", 1) == 0 &&
          setenv("SDL_AUDIODRIVER", "dummy", 1) == 0);
    /* Closing waits out one device buffer, so a short one keeps the run fast. */
    CHECK(setenv("SDL_AUDIO_DEVICE_SAMPLE_FRAMES", "64", 1) == 0);
    build_wav();
    g_cvars = motech_cvar_registry_create();
    CHECK(g_cvars != nullptr);
    g_table = TABLE(CUE_AT("7", "a.wav", "1", "true", "0", "64", "0", "3") "," CUE_AT(
        "8", "junk.wav", "1", "false", "0", "0", "0", "3") "," CUE_AT("9", "a.wav", "0", "true",
                                                                      "0", "64", "0", "4"));
    CHECK(S_Open(&k_host) == MOTECH_OK);
    CHECK(S_Open(&k_host) == MOTECH_ERR_EXISTS);

    /* A sound that does not decode takes no voice. */
    for (int i = 0; i < 100; i++)
        CHECK(S_EventPlay(8, &k_flat, nullptr) < 0);
    const S_EventSource placed = {
        .gain = 1, .pitch = 1, .spatial = true, .player = S_EVENT_NEAREST};
    CHECK(S_EventPlay(7, &placed, nullptr) == MOTECH_ERR_CONTRACT); /* no listener */

    uint32_t voices[128] = {0};
    size_t playing = 0;
    int rc = MOTECH_OK;
    while (playing < COUNT(voices)) {
        rc = S_EventPlay(playing % 2 ? 9 : 7, &k_flat, &voices[playing]);
        if (rc != MOTECH_OK)
            break;
        CHECK(voices[playing] != 0 && S_EventState(voices[playing]));
        playing++;
    }
    CHECK(rc == MOTECH_ERR_FULL && playing > 1 && playing < COUNT(voices) && voices[playing] == 0);
    CHECK(S_EventPlay(7, &k_flat, nullptr) == MOTECH_ERR_FULL);
    CHECK(S_EventPlay(0, &k_flat, nullptr) == MOTECH_OK); /* an absent cue needs no voice */

    CHECK(S_EventStop(voices[0]) == MOTECH_OK);
    CHECK(S_EventStop(voices[0]) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_EventSet(voices[0], &k_flat) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_EventStop(voices[1] + 100000u) == MOTECH_ERR_NOT_FOUND && S_EventState(voices[1]));

    S_Close();
    CHECK(!S_EventState(voices[1]) && S_EventStop(voices[1]) == MOTECH_ERR_NOT_FOUND);
    motech_cvar_registry_destroy(g_cvars);
}

static void check_debug(void) {
    static char huge[65536];
    memset(huge, '0', sizeof huge - 1);
    CHECK(setenv("DBG_AMMO_LOG", "1", 1) == 0 && setenv("RAGE_DEBUG_SWITCHES", "0", 1) == 0);
    Dbg_Boot();
    CHECK(!Dbg_SwitchesOn() && !Dbg_AmmoProbe);
    /* Only the exact text 0 and the empty text shut the gate. */
    const char *const on[] = {" ", "0 ", " 0", "false", "\x01", huge};
    for (size_t i = 0; i < COUNT(on); i++) {
        CHECK(setenv("RAGE_DEBUG_SWITCHES", on[i], 1) == 0);
        CHECK(Dbg_SwitchesOn());
    }
    CHECK(setenv("IN_KEY_SCRIPT", huge, 1) == 0);
    const char *value = dbg_env(IN_DebugKeyScript);
    CHECK(value && strlen(value) == sizeof huge - 1);
    static volatile int unknown[] = {INT_MIN, -1, IN_DebugVpadScript + 1, INT_MAX};
    for (size_t i = 0; i < COUNT(unknown); i++)
        CHECK(!dbg_env((DbgSwitch)unknown[i]));

    Dbg_Boot();
    const DbgAmmoProbe installed = Dbg_AmmoProbe;
    Dbg_Boot();
    CHECK(installed && Dbg_AmmoProbe == installed);
    DBG_AMMO_PROBE(INT_MAX, INT_MIN);
    DBG_AMMO_PROBE(INT_MIN, INT_MAX);
    Dbg_AmmoProbe = nullptr;
}

int main(void) {
    check_cue_table();
    check_maths();
    check_closed_events();
    check_capacity();
    check_debug();
    return 0;
}
