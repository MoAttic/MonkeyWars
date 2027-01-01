/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the live placing of voices: a turned head and a moved source pan a sound that already plays, a
 * still one posts nothing, a sound on top of its listener narrows to the middle, and a player's own shot stays centered
 * and unfaded for its seat alone. The mixer is a stand in that keeps what it was told and counts the commands.
 */
#include <math.h>
#include <string.h>

#include "audio/s_events.h"
#include "audio/s_plugin.h"
#include "check.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"

enum { VOICES = 8 };

typedef struct Told {
    bool live;
    float gain, pan, pitch;
} Told;

static Told told[VOICES + 1]; /* by voice id, from 1 */
static int started;
static int commands; /* gain, pan and pitch commands posted */
static bool ring_full;
static S_VoiceStart asked; /* the start of the last voice */
static uint32_t asked_class; /* and its class */

static const float ORIGIN[3] = {0.0f, 0.0f, 0.0f};
static const float NORTH[3] = {0.0f, 0.0f, 1.0f};
static const float SOUTH[3] = {0.0f, 0.0f, -1.0f};
static const float EAST[3] = {1.0f, 0.0f, 0.0f};

/** Starts a voice of the stand in. */
static int start(float gain, float pan)
{
    CHECK(started < VOICES);
    told[++started] = (Told){.live = true, .gain = gain, .pan = pan, .pitch = 1.0f};
    return started;
}

int S_PlayCue(const char *wav_path, uint32_t audio_class, float gain, float pan, bool loop, const S_VoiceStart *how)
{
    (void)wav_path;
    (void)loop;
    const int voice = start(gain, pan);
    told[voice].pitch = how->pitch;
    asked = *how;
    asked_class = audio_class;
    return voice;
}

int S_CacheLoad(const char *wav_path)
{
    (void)wav_path;
    return MOTECH_OK;
}

int S_MusicLoad(const char *pack)
{
    (void)pack;
    return MOTECH_OK;
}

/** Takes one command, or refuses it while the ring is full. */
static int take(int voice, float *slot, float value)
{
    CHECK(voice > 0 && voice <= VOICES && told[voice].live);
    if (ring_full)
        return MOTECH_ERR_FULL;
    *slot = value;
    commands++;
    return MOTECH_OK;
}

int S_VoiceGain(int voice, float gain)
{
    return take(voice, &told[voice].gain, gain);
}

int S_VoicePan(int voice, float pan)
{
    return take(voice, &told[voice].pan, pan);
}

int S_VoicePitch(int voice, float pitch)
{
    return take(voice, &told[voice].pitch, pitch);
}

int S_VoiceStop(int voice, uint32_t release_us)
{
    (void)release_us;
    if (ring_full)
        return MOTECH_ERR_FULL;
    told[voice].live = false;
    return MOTECH_OK;
}

bool S_VoiceActive(int voice)
{
    return voice > 0 && voice <= VOICES && told[voice].live;
}

int S_MusicPlay(const char *midi_path, float gain, bool loop, uint32_t fade_ms)
{
    (void)midi_path;
    (void)gain;
    (void)loop;
    (void)fade_ms;
    return MOTECH_ERR_CONTRACT;
}

int S_PackMusicPlay(const char *pack, const char *midi_path, float gain, bool loop, uint32_t fade_ms)
{
    (void)pack;
    return S_MusicPlay(midi_path, gain, loop, fade_ms);
}

bool S_MusicLives(void)
{
    return true;
}

int S_MusicStop(void)
{
    return MOTECH_OK;
}

int S_MusicFade(float gain, uint32_t milliseconds)
{
    (void)gain;
    (void)milliseconds;
    return MOTECH_ERR_CONTRACT;
}

/** Serves a table with one looping cue, 7, that fades in the plain way. */
static int read_table(const MoTechHost *host, const char *path, void **data, size_t *size)
{
    static char table[] = "{\"cues\":[{\"id\":7,\"path\":\"a\",\"gain\":1,\"loop\":true,\"loop_start\":0,\"loop_end\":64,"
                          "\"cents\":0,\"swing_base\":0,\"swing_reach\":0,\"falloff\":2,\"release_us\":0,\"priority\":9}],\"tracks\":[]}";
    (void)host;
    (void)path;
    *data = table;
    *size = sizeof table - 1;
    return MOTECH_OK;
}

/** Takes the static table back. */
static void keep_table(const MoTechHost *host, void *data)
{
    (void)host;
    (void)data;
}

static const MoTechHost HOST = {.pack_read = read_table, .pack_free = keep_table};

/** Opens a fresh event layer over a fresh mixer, with a head at the origin that looks along +Z. */
static void open_layer(void)
{
    memset(told, 0, sizeof told);
    started = 0;
    commands = 0;
    ring_full = false;
    CHECK(S_EventsAttach(&HOST, COM_SEAT_MAX) == MOTECH_OK);
    S_ListenerSet(0, ORIGIN, NORTH);
}

/** Starts the cue at a place. */
static uint32_t play_at(float x, float y, float z)
{
    const S_EventSource source = {
        .position = {x, y, z}, .gain = 1.0f, .pitch = 1.0f, .player = S_EVENT_NEAREST, .spatial = true};
    uint32_t voice = 0;
    CHECK(S_EventPlay(7, &source, &voice) == MOTECH_OK && voice != 0);
    commands = 0; /* the start posts the first pitch */
    return voice;
}

/** A start carries the priority of its cue, who makes the sound and where. */
static void check_start_traits(void)
{
    open_layer();
    const S_EventSource source = {.position = {1.0f, 2.0f, 500.0f}, .gain = 1.0f, .pitch = 1.0f,
                                  .player = S_EVENT_NEAREST, .spatial = true, .emitter = 42};
    uint32_t voice = 0;
    CHECK(S_EventPlay(7, &source, &voice) == MOTECH_OK && voice != 0);
    CHECK(asked.priority == 9 && asked.emitter.owner == 42 && asked.emitter.placed);
    CHECK(asked.emitter.position[0] == 1.0f && asked.emitter.position[1] == 2.0f && asked.emitter.position[2] == 500.0f);
    S_EventsDetach();
}

/** A loop in the world starts in a class that a pause holds, and only a menu cue plays through the pause. */
static void check_pause_class(void)
{
    open_layer();
    (void)play_at(500.0f, 0.0f, 0.0f);
    CHECK(asked_class == MOTECH_AUDIO_SFX);
    const S_EventSource menu = {.gain = 1.0f, .pitch = 1.0f, .ui = true};
    uint32_t voice = 0;
    CHECK(S_EventPlay(7, &menu, &voice) == MOTECH_OK && asked_class == MOTECH_AUDIO_UI);
    S_EventsDetach();
}

/** A camera that turns moves a sound that stands still from ahead to one side, behind and back. */
static void check_camera_turn(void)
{
    open_layer();
    const uint32_t voice = play_at(0.0f, 0.0f, 500.0f);
    CHECK(told[voice].pan == 0.0f);

    S_ListenerSet(0, ORIGIN, EAST);
    S_EventsUpdate();
    const float side = told[voice].pan;
    CHECK(side < -0.99f); /* drawn mirrored in X, what lies ahead of a head that turns to +X goes left */

    const float west[3] = {-1.0f, 0.0f, 0.0f};
    S_ListenerSet(0, ORIGIN, west);
    S_EventsUpdate();
    CHECK(fabsf(told[voice].pan + side) < 1e-4f);

    S_ListenerSet(0, ORIGIN, SOUTH);
    S_EventsUpdate();
    CHECK(fabsf(told[voice].pan) < 1e-3f);
    S_EventsDetach();
}

/** A source that moves is heard where it is now, and stays there on the ticks after. */
static void check_moving_source(void)
{
    open_layer();
    const uint32_t voice = play_at(-500.0f, 0.0f, 0.0f);
    const float start_pan = told[voice].pan;
    const float start_gain = told[voice].gain;
    S_EventSource source = {
        .position = {2000.0f, 0.0f, 0.0f}, .gain = 1.0f, .pitch = 1.0f, .player = S_EVENT_NEAREST, .spatial = true};
    CHECK(S_EventSet(voice, &source) == MOTECH_OK);
    CHECK(fabsf(told[voice].pan + start_pan) < 1e-4f && told[voice].gain < start_gain);

    /* the next tick places the new source and not the one the voice started with */
    const float far_gain = told[voice].gain;
    S_EventsUpdate();
    CHECK(told[voice].gain == far_gain && fabsf(told[voice].pan + start_pan) < 1e-4f);

    /* a head that walks up to it hears it louder */
    const float close[3] = {1900.0f, 0.0f, 0.0f};
    S_ListenerSet(0, close, NORTH);
    S_EventsUpdate();
    CHECK(told[voice].gain > start_gain);

    source.position[0] = NAN;
    CHECK(S_EventSet(voice, &source) == MOTECH_ERR_INVALID);
    commands = 0;
    S_EventsUpdate();
    CHECK(commands == 0);
    S_EventsDetach();
}

/** Only a change that can be heard is posted, many small ones add up, and a refused one is posted later. */
static void check_posts_deltas(void)
{
    open_layer();
    const uint32_t voice = play_at(0.0f, 0.0f, 500.0f);
    const S_EventSource flat = {.gain = 1.0f, .pitch = 1.0f};
    uint32_t menu = 0;
    CHECK(S_EventPlay(7, &flat, &menu) == MOTECH_OK);
    commands = 0;
    for (int tick = 0; tick < 600; tick++) {
        S_ListenerSet(0, ORIGIN, NORTH);
        S_EventsUpdate();
    }
    CHECK(commands == 0);

    /* a pure turn posts the pan and the gain of the louder side, and never the pitch */
    S_ListenerSet(0, ORIGIN, EAST);
    S_EventsUpdate();
    CHECK(commands == 2 && told[voice].pitch == 1.0f);
    S_EventsUpdate();
    CHECK(commands == 2);
    CHECK(told[menu].pan == 0.0f); /* a sound with no place never pans */

    /* a turn too slow to post on every tick still arrives */
    S_EventsDetach();
    open_layer();
    const uint32_t slow = play_at(0.0f, 0.0f, 500.0f);
    constexpr int TICKS = 10000;
    for (int tick = 1; tick <= TICKS; tick++) {
        const float angle = 0.5f * (float)tick / (float)TICKS;
        const float forward[3] = {sinf(angle), 0.0f, cosf(angle)};
        S_ListenerSet(0, ORIGIN, forward);
        S_EventsUpdate();
    }
    float gain;
    float pan;
    /* S_EventPlace takes the world of the picture, which is the game world mirrored in X */
    const MoTechSpatialListener turned = {.forward = {-sinf(0.5f), 0.0f, cosf(0.5f)}, .up = {0.0f, 1.0f, 0.0f}};
    const float ahead[3] = {0.0f, 0.0f, 500.0f};
    CHECK(S_EventPlace(&turned, 1, ahead, 1.0f, S_FALLOFF_PLAIN, &gain, &pan) == MOTECH_OK);
    CHECK(fabsf(told[slow].pan - pan) < 0.002f && fabsf(told[slow].gain - gain) < 0.002f);
    CHECK(commands > 0 && commands < TICKS / 4);

    /* the same pan again after the ring had no room */
    ring_full = true;
    S_ListenerSet(0, ORIGIN, EAST);
    S_EventsUpdate();
    ring_full = false;
    S_EventsUpdate();
    CHECK(fabsf(told[slow].pan) > 0.99f);

    /* a voice that ended is let go */
    told[slow].live = false;
    commands = 0;
    S_ListenerSet(0, ORIGIN, NORTH);
    S_EventsUpdate();
    CHECK(commands == 0 && S_EventSet(slow, &flat) == MOTECH_ERR_NOT_FOUND);
    S_EventsDetach();
}

/** A loop whose stop found no room is stopped once there is some, though its owner let the handle go at once. */
static void check_stop_stays_due(void)
{
    open_layer();
    const uint32_t loop = play_at(0.0f, 0.0f, 500.0f);
    const S_EventSource flat = {.gain = 1.0f, .pitch = 1.0f};
    ring_full = true;
    CHECK(S_EventStop(loop) == MOTECH_ERR_FULL && told[loop].live);
    CHECK(S_EventStop(loop) == MOTECH_ERR_NOT_FOUND && S_EventSet(loop, &flat) == MOTECH_ERR_NOT_FOUND);
    S_EventsUpdate();
    CHECK(told[loop].live);
    ring_full = false;
    commands = 0;
    S_ListenerSet(0, ORIGIN, EAST);
    S_EventsUpdate();
    CHECK(!told[loop].live && commands == 0); /* it is stopped and not placed */
    S_EventsDetach();
}

/** A match that clears its seats leaves none that hears, and a sound for one seat asks for that seat. */
static void check_seats(void)
{
    open_layer();
    S_EventSource source = {.position = {0.0f, 0.0f, 500.0f}, .gain = 1.0f, .pitch = 1.0f, .player = 2, .spatial = true};
    uint32_t voice = 0;
    CHECK(S_EventPlay(7, &source, &voice) == MOTECH_ERR_CONTRACT);
    S_ListenerSet(2, ORIGIN, EAST);
    CHECK(S_EventPlay(7, &source, &voice) == MOTECH_OK && told[voice].pan < -0.99f);
    S_ListenersClear();
    source.player = S_EVENT_NEAREST;
    CHECK(S_EventPlay(7, &source, &voice) == MOTECH_ERR_CONTRACT);
    S_ListenerSet(0, ORIGIN, NORTH);
    CHECK(S_EventPlay(7, &source, &voice) == MOTECH_OK && told[voice].pan == 0.0f);
    S_EventsDetach();
}

/** The feet of the player who listens stay in the middle, and a sound a body away is all to its side. */
static void check_body_radius(void)
{
    const MoTechSpatialListener ears = {.forward = {0.0f, 0.0f, 1.0f}, .up = {0.0f, 1.0f, 0.0f}};
    const float feet[3] = {-1.0f, -60.0f, 0.0f};
    float gain;
    float pan;
    CHECK(S_EventPlace(&ears, 1, feet, 1.0f, S_FALLOFF_NONE, &gain, &pan) == MOTECH_OK);
    CHECK(pan != 0.0f && fabsf(pan) < 0.03f);

    /* the way from the middle to the side is steady */
    float last = 0.0f;
    for (int x = 1; x <= 64; x++) {
        const float at[3] = {-(float)x, -60.0f, 0.0f};
        CHECK(S_EventPlace(&ears, 1, at, 1.0f, S_FALLOFF_NONE, &gain, &pan) == MOTECH_OK);
        CHECK(fabsf(pan) > last && fabsf(pan) - last < 0.05f);
        last = fabsf(pan);
    }
    CHECK(last == 1.0f);

    open_layer();
    const uint32_t voice = play_at(-1.0f, -60.0f, 0.0f);
    CHECK(fabsf(told[voice].pan) < 0.03f);
    S_ListenerSet(0, ORIGIN, SOUTH);
    S_EventsUpdate();
    CHECK(fabsf(told[voice].pan) < 0.03f);
    S_EventsDetach();
}

/** Starts the cue at a place as the shot of a body, for every seat or for one. */
static uint32_t shoot_at(float x, float y, float z, intptr_t body, int seat)
{
    const S_EventSource source = {
        .position = {x, y, z}, .gain = 1.0f, .pitch = 1.0f, .player = seat, .spatial = true, .body = body};
    uint32_t voice = 0;
    CHECK(S_EventPlay(7, &source, &voice) == MOTECH_OK && voice != 0);
    return voice;
}

/** A listener's own shot is dead ahead at full gain, wherever it is and however it moves and turns. */
static void check_own_shot(void)
{
    enum { SHOOTER = 100, OTHER = 200 };
    open_layer();
    S_ListenerBody(-1, SHOOTER);
    S_ListenerBody(COM_SEAT_MAX, SHOOTER);
    S_ListenerBody(0, SHOOTER);

    const S_EventSource flat = {.gain = 1.0f, .pitch = 1.0f};
    uint32_t menu = 0;
    CHECK(S_EventPlay(7, &flat, &menu) == MOTECH_OK);
    const float full = told[menu].gain;

    const uint32_t own = shoot_at(500.0f, 0.0f, 100.0f, SHOOTER, S_EVENT_NEAREST);
    CHECK(told[own].pan == 0.0f && told[own].gain == full);

    /* the body walks and turns, the shot stays where it was: nothing moves in the ears and nothing is posted */
    const float walked[3] = {-900.0f, 0.0f, -700.0f};
    S_ListenerSet(0, walked, EAST);
    commands = 0;
    S_EventsUpdate();
    CHECK(commands == 0 && told[own].pan == 0.0f && told[own].gain == full);

    /* the same place as a sound of the world, or of a body no seat listens from, is panned */
    S_ListenerSet(0, ORIGIN, NORTH);
    const uint32_t world = shoot_at(500.0f, 0.0f, 100.0f, 0, S_EVENT_NEAREST);
    const uint32_t remote = shoot_at(500.0f, 0.0f, 100.0f, OTHER, S_EVENT_NEAREST);
    CHECK(fabsf(told[remote].pan) > 0.9f);
    CHECK(told[remote].pan == told[world].pan && told[remote].gain == told[world].gain);

    /* far ahead, a sound of another body fades with its distance and the listener's own shot does not */
    const uint32_t far_own = shoot_at(0.0f, 0.0f, 2000.0f, SHOOTER, S_EVENT_NEAREST);
    const uint32_t far_remote = shoot_at(0.0f, 0.0f, 2000.0f, OTHER, S_EVENT_NEAREST);
    CHECK(told[far_own].gain == full && told[far_remote].pan == 0.0f && told[far_remote].gain < full);
    S_EventsDetach();
}

/** Each seat has its own body: only the seat that fires hears its shot centered. A clear forgets the bodies. */
static void check_own_shot_per_seat(void)
{
    enum { FIRST = 100, SECOND = 200 };
    const float second_place[3] = {500.0f, 0.0f, 0.0f};
    open_layer();
    S_ListenerBody(0, FIRST);
    S_ListenerSet(1, second_place, NORTH);
    S_ListenerBody(1, SECOND);

    /* heard by the first seat alone, the shot of the second is placed in the world */
    const uint32_t remote = shoot_at(500.0f, 0.0f, 0.0f, SECOND, 0);
    CHECK(fabsf(told[remote].pan) > 0.9f);
    /* by its own seat it is centered, and also in the one mix all seats of a split screen share */
    const uint32_t own = shoot_at(500.0f, 0.0f, 0.0f, SECOND, 1);
    const uint32_t shared = shoot_at(500.0f, 0.0f, 100.0f, SECOND, S_EVENT_NEAREST);
    CHECK(told[own].pan == 0.0f && told[shared].pan == 0.0f && told[own].gain == told[shared].gain);

    S_ListenersClear();
    S_ListenerSet(0, ORIGIN, NORTH);
    const uint32_t after = shoot_at(500.0f, 0.0f, 0.0f, FIRST, S_EVENT_NEAREST);
    CHECK(fabsf(told[after].pan) > 0.9f);
    S_EventsDetach();
}

int main(void)
{
    check_start_traits();
    check_pause_class();
    check_camera_turn();
    check_moving_source();
    check_posts_deltas();
    check_stop_stays_due();
    check_seats();
    check_body_radius();
    check_own_shot();
    check_own_shot_per_seat();
    return 0;
}
