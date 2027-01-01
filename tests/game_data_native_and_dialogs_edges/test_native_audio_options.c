/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edges of the native audio calls and the option reads. The real units run over a faked voice
 * mixer, cvar store and clock: full voice tables, dead handles, hostile gains and option values,
 * and the frame counter at odd tick rates. */
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_LOOP.H"
#include "PORT/GAME_OPTIONS.H"
#include "audio/s_events.h"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <setjmp.h>
#include <stdarg.h>
#include <string.h>

enum { VOICES = 128, HANDLES = 1024, CLOCK_RATE = 1000000000 };

static bool alive[HANDLES];
static uint32_t next_voice = 1;
static int play_status = MOTECH_OK;
static bool play_gives_no_voice;
static int event_plays;
static int stops;
static S_EventSource last_source;
static int music_status = MOTECH_OK;
static uint32_t music_track;
static int music_ends;
static int music_stops;
static float effect_mix;
static jmp_buf fatal_jump;
static bool fatal_expected;

static int weapon_models;
static int show_fps;
static uint64_t clock_ticks;

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;

    if (fatal_expected) {
        longjmp(fatal_jump, 1);
    }
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    exit(EXIT_FAILURE);
}

int S_EventsPreload(void) {
    return MOTECH_OK;
}

int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)cue;
    ++event_plays;
    last_source = *source;
    *voice = 0;
    if (play_status != MOTECH_OK || play_gives_no_voice) {
        return play_status;
    }
    Test_Check(next_voice < HANDLES, "the fake has a free handle");
    *voice = next_voice++;
    alive[*voice] = true;
    return MOTECH_OK;
}

int S_EventStop(uint32_t voice) {
    ++stops;
    if (voice >= HANDLES || !alive[voice]) {
        return MOTECH_ERR_NOT_FOUND;
    }
    alive[voice] = false;
    return MOTECH_OK;
}

int S_EventState(uint32_t voice) {
    return voice < HANDLES && alive[voice];
}

int S_MusicTrack(uint32_t track, float gain, bool loop) {
    (void)gain;
    (void)loop;
    music_track = track;
    return music_status;
}

int S_MusicStop(void) {
    ++music_stops;
    return MOTECH_OK;
}

bool S_MusicOver(void) {
    return false;
}

int S_MusicEnd(void) {
    ++music_ends;
    return MOTECH_OK;
}

int S_EffectMix(float mix) {
    effect_mix = mix;
    return MOTECH_OK;
}

MoTechEngine *Sys_Engine(void) {
    return nullptr;
}

MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine) {
    (void)engine;
    return nullptr;
}

int Sys_CvarInt(const MoTechCvarRegistry *cvars, const char *name, int *value) {
    (void)cvars;
    if (strcmp(name, "g_weaponModels") == 0) {
        *value = weapon_models;
    } else if (strcmp(name, "r_showFps") == 0) {
        *value = show_fps;
    } else {
        return MOTECH_ERR_NOT_FOUND;
    }
    return MOTECH_OK;
}

uint64_t Game_ClockTicks(void) {
    return clock_ticks;
}

static int live_voices(void) {
    int count = 0;

    for (int i = 0; i < HANDLES; ++i) {
        count += alive[i];
    }
    return count;
}

static void check_refused_and_dead_voices(void) {
    const CVector3 nowhere = {0.0f, 0.0f, 0.0f};

    play_status = MOTECH_ERR_NOT_FOUND;
    Test_Check(G_SoundFlat(7) == 0, "a refused cue gives no handle");
    play_status = MOTECH_OK;
    event_plays = 0;
    Test_Check(G_SoundFlat(UINT32_MAX) == 0 && G_SoundAt(UINT32_MAX, nowhere, -1) == 0 &&
                   G_SoundAtGain((uint32_t)-1, nowhere, -1, 0.5f) == 0 && event_plays == 0,
               "the empty sound field of the game data never reaches the event player");
    play_gives_no_voice = true;
    Test_Check(G_SoundAt(0, nowhere, INTPTR_MIN) == 0, "a cue that starts nothing gives no handle");
    play_gives_no_voice = false;
    Test_Check(!G_SoundPlaying(0) && !G_SoundPlaying(UINT32_MAX), "a refused cue plays nowhere");

    stops = 0;
    G_SoundStop(0);
    Test_Check(stops == 0, "handle zero is never stopped");
    G_SoundStop(UINT32_MAX);
    Test_Check(stops == 1, "an unknown handle reaches the mixer once and harms nothing");
    Test_Check(!G_SoundVoicePlays(0, 0) && !G_SoundVoicePlays(UINT32_MAX, 0),
               "no unknown handle plays");
    G_SoundStopAll();
    G_SoundStopOwner(0);
}

static void check_sources(void) {
    const CVector3 far_off = {FLT_MAX, -FLT_MAX, 0.0f};
    const uint32_t flat = G_SoundFlat(7);

    Test_Check(flat != 0 && !last_source.spatial && last_source.player == -1,
               "a flat cue has no position");
    const uint32_t placed = G_SoundAtGain(8, far_off, INTPTR_MAX, -3.0f);
    Test_Check(placed != 0 && last_source.spatial && last_source.gain == -3.0f &&
                   last_source.pitch == 1.0f,
               "a placed cue passes its gain through");
    Test_Check(last_source.position[0] == FLT_MAX && last_source.position[1] == -FLT_MAX,
               "and its position");
    Test_Check(G_SoundVoicePlays(flat, 7) && !G_SoundVoicePlays(flat, 8),
               "a voice plays only its own cue");
    alive[flat] = false;
    Test_Check(!G_SoundVoicePlays(flat, 7) && !G_SoundPlaying(7), "an ended voice no longer plays");
    G_SoundStopAll();
    Test_Check(live_voices() == 0, "stop all leaves nothing");
}

/* A full table gives its slots back once voices end, and the owner filters touch only their own
 * voices. */
static void check_full_table(void) {
    const CVector3 at = {1.0f, 2.0f, 3.0f};
    uint32_t voices[VOICES];

    for (int i = 0; i < VOICES; ++i) {
        voices[i] = G_SoundAt(100, at, i % 2);
        Test_Check(voices[i] != 0, "every voice of a full table starts");
    }
    G_SoundStopOwner(12345);
    Test_Check(live_voices() == VOICES, "an owner with no voice stops nothing");
    G_SoundStopExcept(1);
    Test_Check(live_voices() == VOICES / 2, "stop except keeps the voices of one owner");
    for (int i = 1; i < VOICES; i += 2) {
        Test_Check(G_SoundVoicePlays(voices[i], 100), "the kept voices still play");
        alive[voices[i]] = false;
    }
    for (int round = 0; round < 3; ++round) {
        for (int i = 0; i < VOICES; ++i) {
            voices[i] = G_SoundAt(200, at, 5);
        }
        Test_Check(G_SoundVoicePlays(voices[VOICES - 1], 200),
                   "slots of ended voices are used again");
        G_SoundStopOwner(5);
        Test_Check(live_voices() == 0 && !G_SoundPlaying(200), "an owner stop reaches every slot");
    }
}

static void check_music(void) {
    music_ends = 0;
    G_MusicPlay(0);
    Test_Check(music_ends == 1, "track zero ends the music");
    G_MusicPlay(UINT32_MAX);
    Test_Check(music_track == UINT32_MAX, "every track id reaches the mixer");
    music_status = MOTECH_ERR_CONTRACT;
    G_MusicPlay(3);
    music_status = MOTECH_ERR_FULL;
    G_MusicPlay(5);
    Test_Check(music_track == 5, "no audio device and no room in the mixer do not end the game");
    Test_Check(G_MusicArena(6) == MOTECH_OK, "nor do they refuse the music of an arena, which counts as started");
    music_status = MOTECH_ERR_NOT_FOUND;
    Test_Check(G_MusicArena(7) == MOTECH_ERR_NOT_FOUND, "a missing arena track is told to the match");
    music_status = MOTECH_OK;
    G_MusicOptions(true);
    G_MusicOptions(false);
    Test_Check(music_track == 6, "and leaves the music in force");
    music_status = MOTECH_ERR_NOT_FOUND;
    fatal_expected = true;
    if (setjmp(fatal_jump) == 0) {
        G_MusicPlay(4);
        Test_Check(false, "a missing track stops the game");
    }
    fatal_expected = false;
    music_status = MOTECH_OK;
    music_stops = 0;
    music_track = 0;
    G_MusicCut();
    G_MusicOptions(true);
    G_MusicOptions(false);
    Test_Check(music_stops == 3 && music_ends == 2, "a cut stops the music at once and leaves nothing to come back");
}

static void check_effect_mix(void) {
    const float full = 40.0f / 127.0f;

    G_EffectMix(-INFINITY);
    Test_Check(effect_mix == 0.0f, "a level below zero is silent");
    G_EffectMix(INFINITY);
    Test_Check(effect_mix == full, "a level above one is full");
    G_EffectMix(FLT_MAX);
    Test_Check(effect_mix == full, "a huge level is full");
    G_EffectMix(1.0f);
    Test_Check(effect_mix == full, "one is full");
    G_EffectMix(0.5f);
    Test_Check(effect_mix == 0.5f * full, "half is half");
}

static void check_weapon_models(void) {
    static const int hostile[] = {INT_MIN, -1, 3, 4, INT_MAX, 1};

    weapon_models = 0;
    Test_Check(use_hd_weapon_models(INT_MIN) == 1 && use_hd_actor_weapon_models(1, 0) == 1,
               "high draws high");
    weapon_models = 2;
    Test_Check(use_hd_weapon_models(1) == 0 && use_hd_actor_weapon_models(0, 1) == 0,
               "low draws low");
    for (size_t i = 0; i < sizeof hostile / sizeof hostile[0]; ++i) {
        weapon_models = hostile[i];
        Test_Check(use_hd_weapon_models(1) == 1 && use_hd_weapon_models(0) == 0 &&
                       use_hd_weapon_models(-1) == 0,
                   "any other value follows the weapon class mode");
        Test_Check(use_hd_actor_weapon_models(-1, 1) == 0 && use_hd_actor_weapon_models(0, 1) == 1,
                   "a computer player draws high only for the high option");
    }
}

/* The counter at a steady tick rate over several windows. A window counts the frame that opens it
 * and the frame that closes it, so the reading may be one above the rate. */
static void check_frame_rate(uint64_t hz) {
    show_fps = 0;
    G_PictureShown();
    Test_Check(G_HudFrameRate() == -1, "the counter is off");
    show_fps = 1;
    const uint64_t start = UINT64_C(1) << 40U;
    int readings = 0;

    for (uint64_t frame = 0; frame <= hz * 5; ++frame) {
        clock_ticks = start + frame * CLOCK_RATE / hz;
        G_PictureShown();
        const int rate = G_HudFrameRate();
        if (frame < hz) {
            Test_Check(rate == -1, "no reading before the first second");
        } else {
            Test_Check(rate >= (int)hz && rate <= (int)hz + 1, "the reading follows the tick rate");
            ++readings;
        }
    }
    Test_Check(readings > 0, "the counter read the rate");
    (void)printf("frame counter at %llu Hz reads %d\n", (unsigned long long)hz, G_HudFrameRate());
}

static void check_frame_stall(void) {
    show_fps = 0;
    G_PictureShown();
    show_fps = -7;
    clock_ticks = 0;
    G_PictureShown();
    Test_Check(G_HudFrameRate() == -1, "the first frame has no rate");
    G_PictureShown();
    Test_Check(G_HudFrameRate() == -1, "a clock that stands still gives no rate");
    clock_ticks = (uint64_t)CLOCK_RATE * 3600;
    G_PictureShown();
    Test_Check(G_HudFrameRate() == 0, "an hour long stall rounds to no frames a second");
}

int main(void) {
    check_refused_and_dead_voices();
    check_sources();
    check_full_table();
    check_music();
    check_effect_mix();
    check_weapon_models();
    check_frame_rate(1);
    check_frame_rate(37);
    check_frame_rate(984);
    check_frame_stall();
    return 0;
}
