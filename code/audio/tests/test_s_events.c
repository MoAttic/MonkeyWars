/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the audio event layer: pan and falloff maths, argument refusal and the closed plugin.
 */
#include <math.h>

#include "audio/s_events.h"
#include "check.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"

/**
 * Tells whether two floats are close.
 *
 * @param a The first value.
 * @param b The second value.
 * @return True when they differ by under 1e-4.
 */
static bool near(float a, float b)
{
    return fabsf(a - b) < 1e-4f;
}

static int errors; /* the error lines the event layer logged */

/* a head at the origin that looks along +Z */
static const MoTechSpatialListener EARS = {.forward = {0.0f, 0.0f, 1.0f}, .up = {0.0f, 1.0f, 0.0f}};
static const float CENTRE = 0.70710678f; /* the share of each channel for a sound dead ahead */

/**
 * Places a sound for that head.
 *
 * @param x Sideways, positive to the left.
 * @param z Ahead.
 * @param volume The volume control.
 * @param falloff The falloff of the cue.
 * @param pan Receives the mixer pan.
 * @return The gain of the louder channel.
 */
static float placed(float x, float z, float volume, S_CueFalloff falloff, float *pan)
{
    const float position[3] = {x, 0.0f, z};
    float gain = -1.0f;
    CHECK(S_EventPlace(&EARS, 1, position, volume, falloff, &gain, pan) == MOTECH_OK);
    return gain;
}

/**
 * Checks the pan, the fade of every kind of cue and the choice of the nearest listener.
 */
static void check_placing(void)
{
    float pan = 9.0f;
    CHECK(near(placed(-100.0f, 0.0f, 1.0f, S_FALLOFF_NONE, &pan), 1.0f) && near(pan, 1.0f));
    CHECK(near(placed(100.0f, 0.0f, 1.0f, S_FALLOFF_NONE, &pan), 1.0f) && near(pan, -1.0f));
    CHECK(near(placed(0.0f, 10.0f, 1.0f, S_FALLOFF_NONE, &pan), CENTRE) && pan == 0.0f);
    CHECK(near(placed(0.0f, 0.0f, 1.0f, S_FALLOFF_STEEP, &pan), CENTRE) && pan == 0.0f);

    /* at half the range the closeness is 1 - 1/4, each kind takes its own power and range of it and the volume squares */
    const float half = S_EVENT_RANGE * 0.5f;
    const float steep = powf(0.75f, 8.0f);
    const float square = powf(1.0f - 0.25f / 1.25f, 2.0f);
    const float plain = 1.0f - 0.25f / 1.5f;
    CHECK(near(placed(0.0f, half, 1.0f, S_FALLOFF_STEEP, &pan), CENTRE * steep * steep));
    CHECK(near(placed(0.0f, half, 1.0f, S_FALLOFF_SQUARE, &pan), CENTRE * square * square));
    CHECK(near(placed(0.0f, half, 1.0f, S_FALLOFF_PLAIN, &pan), CENTRE * plain * plain));
    CHECK(near(placed(0.0f, half, 0.5f, S_FALLOFF_NONE, &pan), CENTRE * 0.25f));
    CHECK(placed(0.0f, S_EVENT_RANGE, 1.0f, S_FALLOFF_STEEP, &pan) == 0.0f);
    CHECK(placed(0.0f, S_EVENT_RANGE * 4.0f, 1.0f, S_FALLOFF_PLAIN, &pan) == 0.0f);
    CHECK(placed(0.0f, 0.0f, 1.0f, S_FALLOFF_SILENT, &pan) == 0.0f);
    CHECK(placed(0.0f, 0.0f, 1.0f, S_FALLOFF_COUNT, &pan) == 0.0f);

    /* the nearest of the listeners hears the sound */
    MoTechSpatialListener two[2] = {EARS, EARS};
    two[1].position.x = 1000.0f;
    const float beside[3] = {900.0f, 0.0f, 0.0f};
    float gain = -1.0f;
    CHECK(S_EventPlace(two, 2, beside, 1.0f, S_FALLOFF_NONE, &gain, &pan) == MOTECH_OK && near(pan, 1.0f));

    gain = 7.0f;
    CHECK(S_EventPlace(&EARS, 0, beside, 1.0f, S_FALLOFF_NONE, &gain, &pan) == MOTECH_ERR_INVALID);
    CHECK(S_EventPlace(&EARS, 1, nullptr, 1.0f, S_FALLOFF_NONE, &gain, &pan) == MOTECH_ERR_INVALID);
    CHECK(S_EventPlace(&EARS, 1, beside, NAN, S_FALLOFF_NONE, &gain, &pan) == MOTECH_ERR_INVALID);
    CHECK(gain == 7.0f);
}

/**
 * Counts an error line.
 *
 * @param host The host.
 * @param level The severity.
 * @param message The line.
 */
static void count_error(const MoTechHost *host, int level, const char *message)
{
    (void)host;
    (void)message;
    errors += level == MOTECH_LOG_ERROR;
}

/**
 * Serves a cue table with one cue, 1840, as a pack that adds it does.
 *
 * @param host The host.
 * @param path The pack path.
 * @param data Receives the table.
 * @param size Receives its length.
 * @return MOTECH_OK.
 */
static int read_table(const MoTechHost *host, const char *path, void **data, size_t *size)
{
    static char table[] = "{\"cues\":[{\"id\":1840,\"path\":\"a\",\"gain\":1,\"loop\":false,\"loop_start\":0,\"loop_end\":0,"
                          "\"cents\":0,\"swing_base\":0,\"swing_reach\":0,\"falloff\":0,\"release_us\":0,\"priority\":0}],\"tracks\":[]}";
    (void)host;
    (void)path;
    *data = table;
    *size = sizeof table - 1;
    return MOTECH_OK;
}

/**
 * Takes the static table back.
 *
 * @param host The host.
 * @param data The table.
 */
static void keep_table(const MoTechHost *host, void *data)
{
    (void)host;
    (void)data;
}

/**
 * Checks what a cue with no row answers: an id no cartridge has starts nothing and is no failure, as on the cartridge, any
 * other id is an error of the pack, and a pack that adds one of the quiet ids is asked to play it.
 */
static void check_missing_cues(void)
{
    static const uint32_t absent[] = {0,    1,    350,  351,  352,  353,  354,  355,  356,
                                      357,  358,  359,  360,  361,  362,  416,  420,  454,
                                      513,  540,  552,  810,  905,  1032, 1120, 1610, 1622,
                                      1930, 2423, 2510, 2524, 2622, 2960, 2995, 3120, 3130, 6805, 6815};
    static const MoTechHost host = {.log = count_error, .pack_read = read_table, .pack_free = keep_table};
    const S_EventSource flat = {.gain = 1.0f, .pitch = 1.0f};
    /* no listener is set: a positioned sound that starts nothing needs none */
    const S_EventSource placed = {.gain = 1.0f, .pitch = 1.0f, .player = S_EVENT_NEAREST, .spatial = true};
    uint32_t voice = 77;
    CHECK(S_EventsAttach(&host, COM_SEAT_MAX) == MOTECH_OK);
    for (size_t i = 0; i < sizeof absent / sizeof absent[0]; i++) {
        voice = 77;
        CHECK(S_EventPlay(absent[i], &flat, &voice) == MOTECH_OK && voice == 0);
        CHECK(S_EventPlay(absent[i], &placed, nullptr) == MOTECH_OK);
        CHECK(S_EventPlay(absent[i], &flat, nullptr) == MOTECH_OK);
        CHECK(S_EventPlay(absent[i], nullptr, &voice) == MOTECH_ERR_INVALID);
    }
    CHECK(errors == 0);
    voice = 77;
    CHECK(S_EventPlay(1623, &flat, &voice) == MOTECH_ERR_NOT_FOUND);
    CHECK(errors == 1 && voice == 77);
    CHECK(S_EventPlay(1840, &flat, &voice) == MOTECH_ERR_CONTRACT); /* the row is found and the closed mixer refuses it */
    /* a pack number with no pack is an error, and the base table is not asked */
    CHECK(S_EventPlay(S_CUE_PACK_FIRST, &flat, &voice) == MOTECH_ERR_NOT_FOUND && errors == 3);
    S_EventsDetach();
}

/**
 * Serves a cue table that adds 0, 1032, 1120 and 1930.
 *
 * @param host The host.
 * @param path The pack path.
 * @param data Receives the table.
 * @param size Receives its length.
 * @return MOTECH_OK.
 */
static int read_added(const MoTechHost *host, const char *path, void **data, size_t *size)
{
#define ROW(id)                                                                                                       \
    "{\"id\":" #id ",\"path\":\"a\",\"gain\":1,\"loop\":false,\"loop_start\":0,\"loop_end\":0,\"cents\":0,"           \
    "\"swing_base\":0,\"swing_reach\":0,\"falloff\":0,\"release_us\":0,\"priority\":0}"
    static char table[] = "{\"cues\":[" ROW(0) "," ROW(1032) "," ROW(1120) "," ROW(1930) "],\"tracks\":[]}";
#undef ROW
    (void)host;
    (void)path;
    *data = table;
    *size = sizeof table - 1;
    return MOTECH_OK;
}

/**
 * Checks that a row of the pack wins over the quiet list for 0, 1032, 1120 and 1930.
 */
static void check_added_cues(void)
{
    static const uint32_t added[] = {0, 1032, 1120, 1930};
    static const MoTechHost host = {.log = count_error, .pack_read = read_added, .pack_free = keep_table};
    const S_EventSource flat = {.gain = 1.0f, .pitch = 1.0f};
    CHECK(S_EventsAttach(&host, COM_SEAT_MAX) == MOTECH_OK);
    for (size_t i = 0; i < sizeof added / sizeof added[0]; i++) {
        uint32_t voice = 77;
        /* the row is found and the closed mixer refuses it */
        CHECK(S_EventPlay(added[i], &flat, &voice) == MOTECH_ERR_CONTRACT && voice == 77);
    }
    S_EventsDetach();
}

/**
 * Checks that values that are not numbers, out of range handles and bad listeners are refused.
 */
static void check_hostile(void)
{
    static const MoTechHost host = {.log = count_error};
    const float origin[3] = {0, 0, 0};
    const float forward[3] = {0, 0, 1};
    const float not_a_number[3] = {0, NAN, 0};
    const float endless[3] = {0, 0, INFINITY};
    const S_EventSource flat = {.gain = 1.0f, .pitch = 1.0f};

    CHECK(S_EventsAttach(&host, COM_SEAT_MAX) == MOTECH_OK);
    errors = 0;
    S_ListenerSet(INT32_MIN, origin, forward);
    S_ListenerSet(INT32_MAX, origin, forward);
    S_ListenerSet(0, nullptr, forward);
    S_ListenerSet(0, origin, nullptr);
    S_ListenerSet(0, not_a_number, forward);
    S_ListenerSet(0, origin, endless);
    CHECK(errors == 6);

    static const float wrong[] = {NAN, INFINITY, -INFINITY, -1.0f};
    for (size_t i = 0; i < sizeof wrong / sizeof wrong[0]; i++) {
        const S_EventSource gain = {.gain = wrong[i], .pitch = 1.0f};
        const S_EventSource pitch = {.gain = 1.0f, .pitch = wrong[i]};
        CHECK(S_EventPlay(1, &gain, nullptr) == MOTECH_ERR_INVALID);
        CHECK(S_EventPlay(1, &pitch, nullptr) == MOTECH_ERR_INVALID);
        CHECK(S_EventSet(5, &gain) == MOTECH_ERR_INVALID);
        CHECK(S_MusicTrack(1, wrong[i], false) == MOTECH_ERR_INVALID);
    }
    for (int axis = 0; axis < 3; axis++) {
        S_EventSource lost = {.gain = 1.0f, .pitch = 1.0f, .player = S_EVENT_NEAREST, .spatial = true};
        lost.position[axis] = NAN;
        CHECK(S_EventPlay(1, &lost, nullptr) == MOTECH_ERR_INVALID);
        lost.position[axis] = INFINITY;
        CHECK(S_EventPlay(1, &lost, nullptr) == MOTECH_ERR_INVALID);
    }

    CHECK(S_EventStop(UINT32_MAX) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_EventState(UINT32_MAX) == 0);
    CHECK(S_EventSet(UINT32_MAX, &flat) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_EventSet(0, &flat) == MOTECH_ERR_NOT_FOUND);

    errors = 0;
    const float overhead[3] = {0, 1, 0};
    S_ListenerSet(0, origin, overhead);
    S_ListenerSet(0, origin, origin);
    CHECK(errors == 2);
    S_EventsDetach();
}

/** The layer has as many listeners as it is asked for, and refuses the seat after the last one. */
static void check_seat_counts(void)
{
    static const int counts[] = {1, 16, 32, 33, 64, 100};
    static const MoTechHost host = {.log = count_error};
    const float forward[3] = {0, 0, 1};
    const float origin[3] = {0, 0, 0};
    CHECK(S_EventsAttach(&host, 0) == MOTECH_ERR_INVALID && S_EventsAttach(&host, -1) == MOTECH_ERR_INVALID);
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; ++i) {
        CHECK(S_EventsAttach(&host, counts[i]) == MOTECH_OK);
        errors = 0;
        for (int seat = 0; seat < counts[i]; ++seat) {
            const float place[3] = {(float)seat, 0, 0};
            S_ListenerSet(seat, place, forward);
            S_ListenerBody(seat, seat + 1);
        }
        CHECK(errors == 0);
        S_ListenerSet(counts[i], origin, forward);
        S_ListenerBody(counts[i], 1);
        CHECK(errors == 2);
        S_ListenersClear();
    }
    S_EventsDetach();
    errors = 0;
}

/** With one to sixteen listeners, a sound beside one of them is heard by that one, as loud as a lone listener hears it. */
static void check_every_listener(void)
{
    enum { LISTENERS = 16 };
    MoTechSpatialListener ears[LISTENERS];
    for (int i = 0; i < LISTENERS; ++i) {
        ears[i] = EARS;
        ears[i].position.x = (float)i * S_EVENT_RANGE * 4.0f;
    }
    float alone_pan = 9.0f;
    const float alone = placed(-100.0f, 0.0f, 1.0f, S_FALLOFF_STEEP, &alone_pan);
    CHECK(alone > 0.0f);
    for (size_t count = 1; count <= LISTENERS; ++count) {
        for (size_t i = 0; i < LISTENERS; ++i) {
            const float beside[3] = {ears[i].position.x - 100.0f, 0.0f, 0.0f};
            float gain = -1.0f, pan = 9.0f;
            CHECK(S_EventPlace(ears, count, beside, 1.0f, S_FALLOFF_STEEP, &gain, &pan) == MOTECH_OK);
            CHECK(i < count ? near(gain, alone) && near(pan, alone_pan) : gain == 0.0f);
        }
    }
}

/**
 * Runs the event checks.
 *
 * @return 0 when every check passes.
 */
int main(void)
{
    const float origin[3] = {0, 0, 0};
    const float forward[3] = {0, 0, 1};

    check_placing();
    check_every_listener();

    /* the pitch of a cue: its cents, a swing that stays inside its reach, and the cartridge's limits */
    MoTechRng rng;
    motech_rng_seed(&rng, 1, 2);
    S_Cue cue = {.cents = -700};
    CHECK(S_EventCents(&cue, &rng) == -700.0f);
    cue.swing_base = -50;
    cue.swing_reach = 50;
    float low = 0.0f, high = -5000.0f;
    for (int i = 0; i < 2000; i++) {
        const float cents = S_EventCents(&cue, &rng);
        low = cents < low ? cents : low;
        high = cents > high ? cents : high;
    }
    CHECK(low >= -800.0f && low < -790.0f && high <= -700.0f && high > -710.0f);
    cue = (S_Cue){.cents = 5000};
    CHECK(S_EventCents(&cue, &rng) == 1200.0f);
    cue.cents = -9000;
    CHECK(S_EventCents(&cue, &rng) == -6000.0f);

    /* the plugin is closed: every call is refused and nothing is silent */
    const S_EventSource flat = {.gain = 1.0f, .pitch = 1.0f};
    uint32_t voice = 77;
    CHECK(S_EventPlay(1, nullptr, &voice) == MOTECH_ERR_INVALID);
    const S_EventSource bad_gain = {.gain = -1.0f, .pitch = 1.0f};
    CHECK(S_EventPlay(1, &bad_gain, &voice) == MOTECH_ERR_INVALID);
    const S_EventSource bad_pitch = {.gain = 1.0f, .pitch = 0.0f};
    CHECK(S_EventPlay(1, &bad_pitch, &voice) == MOTECH_ERR_INVALID);
    const S_EventSource bad_player = {.gain = 1.0f, .pitch = 1.0f, .player = COM_SEAT_MAX, .spatial = true};
    CHECK(S_EventPlay(1, &bad_player, &voice) == MOTECH_ERR_INVALID);
    const S_EventSource unheard = {.gain = 1.0f, .pitch = 1.0f, .player = 0, .spatial = true};
    CHECK(S_EventPlay(1, &unheard, &voice) == MOTECH_ERR_INVALID); /* a closed layer has no seat */
    /* a world sound names no seat, which was once refused and left every positioned sound silent */
    const S_EventSource anyone = {.gain = 1.0f, .pitch = 1.0f, .player = S_EVENT_NEAREST, .spatial = true};
    CHECK(S_EventPlay(1, &anyone, &voice) == MOTECH_ERR_CONTRACT);
    const S_EventSource no_one = {.gain = 1.0f, .pitch = 1.0f, .player = S_EVENT_NEAREST - 1, .spatial = true};
    CHECK(S_EventPlay(1, &no_one, &voice) == MOTECH_ERR_INVALID);
    CHECK(S_EventPlay(1, &flat, &voice) == MOTECH_ERR_CONTRACT);
    CHECK(voice == 77);
    CHECK(S_EventStop(0) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_EventStop(5) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_EventState(0) == 0);
    CHECK(S_EventState(5) == 0);
    CHECK(S_EventSet(5, &flat) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_EventSet(5, nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_MusicTrack(1, 2.0f, false) == MOTECH_ERR_INVALID);
    CHECK(S_MusicTrack(1, 1.0f, false) == MOTECH_ERR_CONTRACT);
    CHECK(S_MusicFade(0.5f, 100) == MOTECH_ERR_CONTRACT);
    CHECK(S_MusicEnd() == MOTECH_OK); /* no track is in force, so there is nothing to end */
    CHECK(S_EffectMix(0.5f) == MOTECH_ERR_CONTRACT);

    /* a listener of a bad index is refused and the call returns */
    S_ListenerSet(-1, origin, forward);
    S_ListenerSet(COM_SEAT_MAX, origin, forward);
    S_ListenerSet(0, origin, forward);
    check_seat_counts();
    check_missing_cues();
    check_added_cues();
    check_hostile();
    return 0;
}
