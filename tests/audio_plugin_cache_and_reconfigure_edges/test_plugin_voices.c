/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Voices, music and the console commands through the plugin: stale and invalid handles, values that
 * are not finite or out of range, full voice slots and command ring, and music start, switch, loop,
 * fade and stop. */
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "audio/s_events.h"
#include "audio/s_plugin.h"
#include "check.h"
#include "edge_host.h"
#include "fake_out.h"
#include "motech/music.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"
#include "../test_text.h"

static const MoTechAudioApi *audio_api(void) {
    return S_Plugin().api;
}

constexpr size_t BLOCK = 512;

static int16_t block[BLOCK * 2];

static void mix(size_t frames) {
    CHECK(frames <= BLOCK &&
          audio_api()->mix_frames(audio_api()->self, block, frames) == (int)frames);
}

/** Mixes blocks and tells whether any sample sounded. */
static bool audible(size_t blocks) {
    bool heard = false;
    for (size_t b = 0; b < blocks; b++) {
        mix(BLOCK);
        for (size_t i = 0; i < BLOCK * 2; i++)
            heard = heard || block[i] != 0;
    }
    return heard;
}

static void open_plugin(void) {
    edge_reset();
    edge_put_wav("audio/a.wav", 4000, 10000);
    edge_put_music();
    edge_put_tracks();
    CHECK(S_Open(edge_host()) == MOTECH_OK);
    edge_cvar(MOTECH_CVAR_S_VOLUME)->value = 1.0f;
    S_Frame(); /* hands it to the audio side */
}

static void close_plugin(void) {
    S_Close();
    CHECK(edge.outstanding == 0);
}

static void check_stale(int voice) {
    CHECK(!S_VoiceActive(voice));
    CHECK(S_VoiceStop(voice, 0) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_VoiceGain(voice, 0.5f) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_VoicePan(voice, 0.5f) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_VoicePitch(voice, 0.5f) == MOTECH_ERR_NOT_FOUND);
    CHECK(audio_api()->stop_voice(audio_api()->self, voice) == MOTECH_ERR_NOT_FOUND);
    CHECK(audio_api()->set_gain(audio_api()->self, voice, 0.5f) == MOTECH_ERR_NOT_FOUND);
}

static void check_values(void) {
    open_plugin();
    static const float wild[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < 3; i++) {
        CHECK(S_PlayFile("audio/a.wav", MOTECH_AUDIO_SFX, wild[i], 0.0f, true) == MOTECH_ERR_INVALID);
        CHECK(S_PlayFile("audio/a.wav", MOTECH_AUDIO_SFX, 1.0f, wild[i], true) == MOTECH_ERR_INVALID);
        CHECK(S_EffectMix(wild[i]) == MOTECH_ERR_INVALID);
        CHECK(S_MusicFade(wild[i], 0) == MOTECH_ERR_INVALID);
    }
    CHECK(S_EffectMix(-0.1f) == MOTECH_ERR_INVALID && S_EffectMix(1.1f) == MOTECH_ERR_INVALID);
    CHECK(S_MusicFade(-0.1f, 0) == MOTECH_ERR_INVALID &&
          S_MusicFade(1.1f, 0) == MOTECH_ERR_INVALID);
    CHECK(S_EffectMix(0.0f) == MOTECH_OK);
    CHECK(S_PlayFile(nullptr, MOTECH_AUDIO_SFX, 1.0f, 0.0f, false) == MOTECH_ERR_INVALID);
    CHECK(S_PlayFile("", MOTECH_AUDIO_SFX, 1.0f, 0.0f, false) == MOTECH_ERR_INVALID);
    CHECK(S_PlayCue(nullptr, MOTECH_AUDIO_SFX, 1.0f, 0.0f, true, &(S_VoiceStart){.loop_start = 0, .loop_end = 4, .pitch = 1.0f}) == MOTECH_ERR_INVALID);
    CHECK(S_PlayCue("", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true, &(S_VoiceStart){.loop_start = 0, .loop_end = 4, .pitch = 1.0f}) == MOTECH_ERR_INVALID);
    CHECK(S_PlayCue("audio/none.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true, &(S_VoiceStart){.loop_start = 0, .loop_end = 4, .pitch = 1.0f}) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_PlayCue("audio/a.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true, &(S_VoiceStart){.loop_start = 4, .loop_end = 4, .pitch = 1.0f}) == MOTECH_ERR_INVALID);
    CHECK(S_PlayCue("audio/a.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true, &(S_VoiceStart){.loop_start = 0, .loop_end = 4001, .pitch = 1.0f}) == MOTECH_ERR_INVALID);

    const int voice = S_PlayFile("audio/a.wav", MOTECH_AUDIO_SFX, 2.0f, 0.0f, true);
    CHECK(voice > 0 && S_VoiceActive(voice));
    mix(16);
    CHECK(block[30] == 10000 && block[31] == 10000); /* a gain over 1 is held at 1 */
    for (size_t i = 0; i < 3; i++) {
        CHECK(S_VoiceGain(voice, wild[i]) == MOTECH_ERR_INVALID);
        CHECK(S_VoicePan(voice, wild[i]) == MOTECH_ERR_INVALID);
        CHECK(S_VoicePitch(voice, wild[i]) == MOTECH_ERR_INVALID);
    }
    CHECK(S_VoicePitch(voice, 0.0f) == MOTECH_ERR_INVALID &&
          S_VoicePitch(voice, -1.0f) == MOTECH_ERR_INVALID);
    CHECK(S_VoicePan(voice, -5.0f) == MOTECH_OK);
    mix(128);
    CHECK(block[254] == 10000 && block[255] == 0); /* a pan past the left is the left */
    CHECK(S_VoicePan(voice, 5.0f) == MOTECH_OK);
    mix(128);
    CHECK(block[254] == 0 && block[255] == 10000);
    CHECK(S_VoiceGain(voice, -3.0f) == MOTECH_OK);
    mix(128);
    CHECK(block[254] == 0 && block[255] == 0 &&
          S_VoiceActive(voice)); /* a negative gain is silence */
    CHECK(S_VoicePitch(voice, 1e30f) == MOTECH_OK);
    mix(BLOCK);
    CHECK(S_VoicePitch(voice, 1e-30f) == MOTECH_OK);
    mix(BLOCK);
    CHECK(S_VoiceActive(voice));

    /* a release ends the voice once mixed, and then every handle of it is stale */
    CHECK(S_VoiceStop(voice, 0) == MOTECH_OK && S_VoiceStop(voice, 0) == MOTECH_OK);
    mix(BLOCK);
    check_stale(voice);
    static const int never[] = {0, -1, INT_MIN, INT_MAX, 12345};
    for (size_t i = 0; i < sizeof never / sizeof never[0]; i++)
        check_stale(never[i]);
    close_plugin();
}

static void check_slots_and_ring(void) {
    open_plugin();
    static int voices[COM_SEAT_MAX * S_VOICES_PER_SEAT];
    constexpr size_t VOICES = sizeof voices / sizeof voices[0];
    for (size_t i = 0; i < VOICES; i++) {
        voices[i] = S_PlayCue("audio/a.wav", MOTECH_AUDIO_SFX, 0.1f, 0.0f, true, &(S_VoiceStart){.loop_start = 100, .loop_end = 200, .pitch = 1.0f});
        CHECK(voices[i] > 0 && (i == 0 || voices[i] > voices[i - 1]));
    }
    CHECK(S_PlayFile("audio/a.wav", MOTECH_AUDIO_SFX, 0.05f, 0.0f, true) == MOTECH_ERR_FULL);
    for (int b = 0; b < 16; b++)
        mix(BLOCK); /* past the sound's end, the loop keeps every voice */
    for (size_t i = 0; i < VOICES; i++)
        CHECK(S_VoiceActive(voices[i]));
    for (size_t i = 0; i < VOICES; i++)
        CHECK(audio_api()->stop_voice(audio_api()->self, voices[i]) == MOTECH_OK);
    for (size_t i = 0; i < VOICES; i++)
        check_stale(voices[i]);
    mix(BLOCK); /* each fades for 5 ms */
    CHECK(!audible(2));

    const int voice = S_PlayFile("audio/a.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true);
    CHECK(voice > voices[VOICES - 1]); /* a freed slot gets a new id */
    int rc = MOTECH_OK;
    for (int i = 0; i < 100000 && rc == MOTECH_OK; i++)
        rc = S_VoiceGain(voice, 1.0f);
    CHECK(rc == MOTECH_ERR_FULL);
    CHECK(S_VoiceStop(voice, 0) == MOTECH_ERR_FULL);
    CHECK(audio_api()->stop_voice(audio_api()->self, voice) == MOTECH_ERR_FULL);
    CHECK(S_VoiceActive(voice));
    CHECK(S_PlayFile("audio/a.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true) == MOTECH_ERR_FULL);
    CHECK(S_MusicPlay("music/a.mid", 1.0f, false, 0) ==
          MOTECH_ERR_FULL); /* the song is freed, not kept */
    CHECK(S_MusicStop() == MOTECH_ERR_FULL);
    mix(BLOCK);
    CHECK(S_VoiceStop(voice, 0) == MOTECH_OK);
    close_plugin(); /* with commands still queued */
}

static void check_music(void) {
    open_plugin();
    CHECK(S_MusicPlay(nullptr, 1.0f, false, 0) == MOTECH_ERR_INVALID);
    CHECK(S_MusicPlay("", 1.0f, false, 0) == MOTECH_ERR_INVALID);

    /* a bank or a sample that fails leaves nothing half loaded: the next song loads it again */
    edge_drop("data/music/bank.bin");
    CHECK(S_MusicPlay("music/a.mid", 1.0f, false, 0) == MOTECH_ERR_NOT_FOUND);
    edge_put("data/music/bank.bin", "MWIBjunk", 8);
    CHECK(S_MusicPlay("music/a.mid", 1.0f, false, 0) == MOTECH_ERR_FORMAT);
    edge_put_music();
    edge_drop("audio/sfx/00000009.wav");
    CHECK(S_MusicPlay("music/a.mid", 1.0f, false, 0) == MOTECH_ERR_NOT_FOUND);
    edge_put("audio/sfx/00000009.wav", "RIFF", 4);
    CHECK(S_MusicPlay("music/a.mid", 1.0f, false, 0) == MOTECH_ERR_FORMAT);
    edge_put_music();
    CHECK(edge.outstanding == 0);

    CHECK(S_MusicPlay("music/none.mid", 1.0f, false, 0) == MOTECH_ERR_NOT_FOUND);
    edge_put("music/bad.mid", "MThd", 4);
    CHECK(S_MusicPlay("music/bad.mid", 1.0f, false, 0) == MOTECH_ERR_FORMAT);
    CHECK(S_MusicPlay("music/a.mid", NAN, false, 0) == MOTECH_ERR_INVALID);
    CHECK(S_MusicPlay("music/a.mid", INFINITY, false, 0) == MOTECH_ERR_INVALID);
    CHECK(!audible(1) && edge.outstanding == 0);

    CHECK(S_MusicPlay("music/a.mid", -1.0f, false, 0) == MOTECH_OK);
    CHECK(!audible(4));
    size_t reads = edge.reads;
    CHECK(S_MusicPlay("music/a.mid", 1.0f, false, 0) == MOTECH_OK);
    CHECK(edge.reads == reads + 1); /* the bank and its samples are read once */
    CHECK(audible(4));

    CHECK(S_MusicFade(0.0f, 0) == MOTECH_OK);
    mix(BLOCK);
    CHECK(!audible(2));
    CHECK(S_MusicFade(1.0f, 0) == MOTECH_ERR_NOT_FOUND); /* a fade to 0 ends the song */
    CHECK(!audible(2));
    CHECK(S_MusicPlay("music/a.mid", 1.0f, false, 0) == MOTECH_OK && audible(2));
    CHECK(S_MusicPlay("music/b.mid", 1.0f, true, 30) == MOTECH_OK); /* a switch through a fade */
    CHECK(S_MusicPlay("music/a.mid", 1.0f, true, 30) ==
          MOTECH_OK); /* and a second one over the waiting song */
    CHECK(audible(8));
    for (int b = 0; b < 130; b++) /* three seconds, past the two of the song */
        mix(BLOCK);
    CHECK(audible(4));
    CHECK(S_MusicStop() == MOTECH_OK);
    mix(BLOCK);
    CHECK(!audible(2));
    CHECK(S_MusicStop() == MOTECH_OK);

    CHECK(S_MusicPlay("music/a.mid", 1.0f, false, 0) == MOTECH_OK);
    for (int b = 0; b < 130; b++)
        mix(BLOCK);
    CHECK(!audible(2)); /* without a loop the song ends */
    CHECK(S_MusicPlay("music/a.mid", 1.0f, false, 0) ==
          MOTECH_OK); /* queued, then freed by the close */
    close_plugin();
}

/** A pause holds the sounds of the match, while its menu cues and the music play. */
static void check_hold(void) {
    CHECK(S_GameplayHold(true) == MOTECH_ERR_CONTRACT && S_GameplayHold(false) == MOTECH_ERR_CONTRACT);
    open_plugin();
    const int loop = S_PlayFile("audio/a.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true);
    CHECK(loop > 0 && audible(2));
    CHECK(S_GameplayHold(true) == MOTECH_OK);
    mix(BLOCK);
    CHECK(!audible(100) && S_VoiceActive(loop));
    const int cue = S_PlayFile("audio/a.wav", MOTECH_AUDIO_UI, 1.0f, 0.0f, false);
    CHECK(cue > 0 && audible(2));
    for (int b = 0; b < 8; b++)
        mix(BLOCK);
    CHECK(!S_VoiceActive(cue) && !audible(4));
    CHECK(S_MusicPlay("music/a.mid", 1.0f, true, 0) == MOTECH_OK && audible(4));
    CHECK(S_MusicStop() == MOTECH_OK);
    mix(BLOCK);
    CHECK(!audible(4));
    CHECK(S_GameplayHold(false) == MOTECH_OK);
    CHECK(audible(2) && S_VoiceActive(loop));
    CHECK(S_VoiceStop(loop, 0) == MOTECH_OK);
    mix(BLOCK);
    CHECK(!S_VoiceActive(loop) && !audible(4));
    CHECK(S_PlayFile("audio/a.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true) > 0 && S_GameplayHold(true) == MOTECH_OK);
    close_plugin(); /* a held voice goes with the plugin */
}

/** A track that is over starts again when it is asked for, and one that plays or stays silent does not. */
static void check_track_starts_again(void) {
    open_plugin();
    CHECK(S_MusicTrack(2, 1.0f, false) == MOTECH_OK && audible(4));
    size_t reads = edge.reads;
    CHECK(S_MusicTrack(2, 1.0f, false) == MOTECH_OK && edge.reads == reads && !S_MusicOver());
    for (int b = 0; b < 130; b++) /* three seconds, past the two of the song */
        mix(BLOCK);
    CHECK(!audible(2) && S_MusicOver());
    CHECK(S_MusicTrack(2, 0.0f, false) == MOTECH_OK && edge.reads == reads && !audible(2));
    CHECK(S_MusicTrack(2, 1.0f, false) == MOTECH_OK && edge.reads == reads + 1 && audible(4));

    /* a gain of 0 ends even a looping track */
    CHECK(S_MusicTrack(1, 1.0f, true) == MOTECH_OK && audible(8));
    reads = edge.reads;
    CHECK(S_MusicTrack(1, 0.0f, true) == MOTECH_OK);
    mix(BLOCK);
    CHECK(!audible(4) && edge.reads == reads);
    CHECK(S_MusicTrack(1, 0.5f, true) == MOTECH_OK && edge.reads == reads + 1 && audible(4));

    /* an ended track needs no fade, and a pause of the match leaves the music playing */
    CHECK(S_MusicTrack(2, 1.0f, false) == MOTECH_OK);
    CHECK(S_GameplayHold(true) == MOTECH_OK && audible(8));
    for (int b = 0; b < 130; b++)
        mix(BLOCK);
    CHECK(S_MusicEnd() == MOTECH_OK && !audible(2) && !S_MusicOver()); /* ended music is no song that is over */
    S_Frame();
    CHECK(edge.errors == 0);
    close_plugin();
    CHECK(!S_MusicOver());
    S_Frame(); /* nothing to do while the plugin is closed */
}

static void check_tracks(void) {
    open_plugin();
    CHECK(S_MusicTrack(1, NAN, false) == MOTECH_ERR_INVALID);
    CHECK(S_MusicTrack(1, -0.5f, false) == MOTECH_ERR_INVALID);
    CHECK(S_MusicTrack(1, 2.0f, false) == MOTECH_ERR_INVALID);
    CHECK(S_MusicTrack(9, 1.0f, false) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_MusicTrack(1, 1.0f, false) == MOTECH_OK);
    CHECK(audible(4));
    size_t reads = edge.reads;
    CHECK(S_MusicTrack(1, 0.5f, false) == MOTECH_OK &&
          edge.reads == reads); /* the track in force only fades */
    CHECK(S_MusicTrack(2, 1.0f, false) == MOTECH_OK && edge.reads == reads + 1);
    CHECK(audible(8));
    CHECK(S_MusicPlay("music/a.mid", 1.0f, true, 0) == MOTECH_OK);
    reads = edge.reads;
    CHECK(S_MusicTrack(2, 1.0f, false) == MOTECH_OK &&
          edge.reads == reads + 1); /* a plain song replaced it */
    CHECK(S_MusicStop() == MOTECH_OK);
    reads = edge.reads;
    CHECK(S_MusicTrack(2, 1.0f, false) == MOTECH_OK && edge.reads == reads + 1);
    CHECK(S_MusicEnd() == MOTECH_OK && S_MusicEnd() == MOTECH_OK);
    mix(BLOCK);
    mix(BLOCK);
    CHECK(!audible(2));
    close_plugin();
}

/** Runs a console line and checks what it printed, or that it printed nothing. */
static void run(const char *line, const char *expected) {
    const size_t prints = edge.prints;
    edge.printed[0] = '\0';
    (void)motech_console_exec(edge_console(), line);
    if (expected)
        CHECK(edge.prints == prints + 1 && strcmp(edge.printed, expected) == 0);
    else
        CHECK(edge.prints == prints);
}

static void run_failure(const char *line, const char *name, int status) {
    char expected[96];
    Test_Text(expected, sizeof expected, "%s: %s", name, motech_status_name(status));
    run(line, expected);
}

static void check_commands(void) {
    open_plugin();
    static const char *const music_usage = "usage: music <path.mid> [gain] [loop]";
    static const char *const sound_usage = "usage: playsound <path.wav> [gain] [pan]";
    run("music", music_usage);
    run("music music/a.mid loud", music_usage);
    run("music music/a.mid 1x", music_usage);
    run("music music/a.mid 1 again", music_usage);
    run("music music/a.mid 1 loop more", music_usage);
    run("playsound", sound_usage);
    run("playsound audio/a.wav x", sound_usage);
    run("playsound audio/a.wav 1 x", sound_usage);
    run("playsound audio/a.wav 1 0 0", sound_usage);
    run_failure("playsound audio/none.wav", "playsound", MOTECH_ERR_NOT_FOUND);
    run_failure("playsound audio/a.wav nan", "playsound", MOTECH_ERR_INVALID);
    run_failure("playsound audio/a.wav 1 inf", "playsound", MOTECH_ERR_INVALID);
    run_failure("music music/none.mid", "music", MOTECH_ERR_NOT_FOUND);
    run("playsound audio/a.wav", nullptr);
    CHECK(audible(1));
    run("music music/a.mid", nullptr);
    run("music music/a.mid 0.5", nullptr);
    run("music music/a.mid 0.5 loop", nullptr);
    CHECK(audible(4));
    run("stopmusic", nullptr);
    close_plugin();
    run_failure("playsound audio/a.wav", "playsound", MOTECH_ERR_CONTRACT);
    run_failure("music music/a.mid", "music", MOTECH_ERR_CONTRACT);
    run_failure("stopmusic", "stopmusic", MOTECH_ERR_CONTRACT);
}

/** A menu cue sounds while the gameplay sounds are held, and the same cue of the game does not. */
static void check_menu_cue_over_a_hold(void) {
    static const char table[] =
        "{\"cues\":[{\"id\":7,\"path\":\"audio/a.wav\",\"gain\":1,\"loop\":false,\"loop_start\":0,\"loop_end\":0,"
        "\"cents\":0,\"swing_base\":0,\"swing_reach\":0,\"falloff\":0,\"release_us\":0,\"priority\":0}],\"tracks\":[]}";
    open_plugin();
    edge_put("data/audio/cues.json", table, sizeof table - 1);
    const S_EventSource game = {.gain = 1.0f, .pitch = 1.0f, .player = -1};
    const S_EventSource menu = {.gain = 1.0f, .pitch = 1.0f, .player = -1, .ui = true};
    CHECK(S_GameplayHold(true) == MOTECH_OK);
    CHECK(S_EventPlay(7, &game, nullptr) == MOTECH_OK);
    CHECK(!audible(4));
    CHECK(S_EventPlay(7, &menu, nullptr) == MOTECH_OK);
    CHECK(audible(4));
    CHECK(S_GameplayHold(false) == MOTECH_OK);
    close_plugin();
    CHECK(S_GameplayHold(true) == MOTECH_ERR_CONTRACT);
}

/** Mixes frames of a voice that only falls. Returns the largest step between two frames and moves the last sample on. */
static int falls(size_t frames, int *last) {
    int step = 0;
    while (frames) {
        const size_t n = frames < BLOCK ? frames : BLOCK;
        mix(n);
        for (size_t i = 0; i < n; i++) {
            const int now = block[2 * i];
            CHECK(now >= 0 && now <= *last);
            step = *last - now > step ? *last - now : step;
            *last = now;
        }
        frames -= n;
    }
    return step;
}

/** One tap of the Assault Rifle in rapid fire starts its loop and stops it a moment later. The shot rings out over the
 * release time the cartridge gives the loop, longer by its low pitch, with no cut and no step, and the next tap sounds over it. */
static void check_rapid_fire_tap(void) {
    enum { GUN = 1130 };
    static const char table[] =
        "{\"cues\":[{\"id\":1130,\"path\":\"audio/a.wav\",\"gain\":1,\"loop\":true,\"loop_start\":2316,\"loop_end\":3900,"
        "\"cents\":-386,\"swing_base\":0,\"swing_reach\":0,\"falloff\":0,\"release_us\":400000,\"priority\":0}],\"tracks\":[]}";
    const S_EventSource source = {.gain = 1.0f, .pitch = 1.0f, .player = -1};
    open_plugin();
    edge_put("data/audio/cues.json", table, sizeof table - 1);
    const float rate = (float)fake_out.rate;
    const float release = 0.4f * exp2f(386.0f / 1200.0f) * rate;
    uint32_t tap = 0;
    CHECK(S_EventPlay(GUN, &source, &tap) == MOTECH_OK && tap != 0);
    mix(BLOCK);
    const int full = block[2 * BLOCK - 2];
    CHECK(full > 5000);
    CHECK(S_EventStop(tap) == MOTECH_OK && S_EventStop(tap) == MOTECH_ERR_NOT_FOUND);

    /* a tenth of the release takes a tenth of the 90 decibels, so the shot is well heard after the trigger is up */
    int last = full;
    const size_t tenth = (size_t)(release / 10.0f);
    CHECK(falls(tenth, &last) <= full / 100);
    CHECK(fabsf((float)last / (float)full - powf(32767.0f, -0.1f)) < 0.01f);
    CHECK(falls(tenth * 8, &last) <= full / 100 && S_VoiceActive((int)tap));
    CHECK(falls(tenth * 2, &last) <= full / 100 && last == 0 && !S_VoiceActive((int)tap));

    /* taps in a row ring over each other, also one let go before a frame of it was mixed */
    uint32_t second = 0;
    CHECK(S_EventPlay(GUN, &source, &tap) == MOTECH_OK && S_EventStop(tap) == MOTECH_OK);
    mix(BLOCK);
    const int alone = block[2 * BLOCK - 2];
    CHECK(alone > full / 2);
    CHECK(S_EventPlay(GUN, &source, &second) == MOTECH_OK && second != tap && S_EventStop(second) == MOTECH_OK);
    mix(BLOCK);
    CHECK(block[2 * BLOCK - 2] > alone && S_VoiceActive((int)tap) && S_VoiceActive((int)second));
    close_plugin();
}

/** A full ring keeps the stop of a loop and the latest music change due until the mixer has room again. */
static void check_full_ring_loses_nothing(void) {
    static const char loop[] =
        "{\"cues\":[{\"id\":7,\"path\":\"audio/a.wav\",\"gain\":1,\"loop\":true,\"loop_start\":0,\"loop_end\":4000,"
        "\"cents\":0,\"swing_base\":0,\"swing_reach\":0,\"falloff\":0,\"release_us\":0,\"priority\":0}],\"tracks\":["
        "{\"id\":1,\"path\":\"music/a.mid\",\"gain\":1,\"loop\":true,\"fade_ms\":10},"
        "{\"id\":2,\"path\":\"music/b.mid\",\"gain\":1,\"loop\":true,\"fade_ms\":10}]}";
    open_plugin();
    edge_put("data/audio/cues.json", loop, sizeof loop - 1);
    const S_EventSource flat = {.gain = 1.0f, .pitch = 1.0f, .player = -1};
    uint32_t voice = 0;
    CHECK(S_EventPlay(7, &flat, &voice) == MOTECH_OK && voice != 0 && audible(1));
    CHECK(S_MusicTrack(1, 1.0f, true) == MOTECH_OK && S_MusicEnd() == MOTECH_OK);
    mix(BLOCK);
    mix(BLOCK);
    while (S_VoiceGain((int)voice, 1.0f) == MOTECH_OK) {
    }
    size_t reads = edge.reads;
    CHECK(S_EventStop(voice) == MOTECH_ERR_FULL && S_EventStop(voice) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_MusicTrack(1, 1.0f, true) == MOTECH_ERR_FULL && S_MusicTrack(2, 1.0f, true) == MOTECH_ERR_FULL);
    S_EventsUpdate();
    S_Frame();
    CHECK(S_VoiceActive((int)voice) && edge.reads == reads); /* no song is read while there is no room */
    mix(BLOCK);
    S_EventsUpdate();
    CHECK(edge.reads == reads + 1); /* the latest track alone */
    mix(BLOCK);
    CHECK(!S_VoiceActive((int)voice) && audible(4));
    S_EventsUpdate();
    CHECK(edge.reads == reads + 1 && S_MusicTrack(2, 1.0f, true) == MOTECH_OK && edge.reads == reads + 1);

    /* the end of the music waits too, and a track asked for meanwhile wins over it */
    const int held = S_PlayFile("audio/a.wav", MOTECH_AUDIO_SFX, 0.0f, 0.0f, true);
    for (int turn = 0; turn < 2; turn++) {
        while (S_VoiceGain(held, 0.0f) == MOTECH_OK) {
        }
        CHECK(S_MusicEnd() == MOTECH_ERR_FULL);
        mix(BLOCK);
        if (turn == 0)
            CHECK(S_MusicTrack(2, 1.0f, true) == MOTECH_OK);
        S_EventsUpdate();
        mix(BLOCK);
        CHECK(audible(4) == (turn == 0));
    }

    /* so does a cut, also when silence is asked for right after it */
    CHECK(S_MusicTrack(2, 1.0f, true) == MOTECH_OK && audible(4));
    while (S_VoiceGain(held, 0.0f) == MOTECH_OK) {
    }
    CHECK(S_MusicStop() == MOTECH_ERR_FULL && S_MusicEnd() == MOTECH_OK);
    mix(BLOCK);
    S_EventsUpdate();
    mix(BLOCK);
    CHECK(!audible(4));

    /* a ninth song in a row finds no room while nothing mixes, and it is the one that plays */
    for (uint32_t i = 0; i < MOTECH_MUSIC_DRAIN_SONGS; i++)
        CHECK(S_MusicTrack(1 + i % 2, 1.0f, true) == MOTECH_OK);
    reads = edge.reads;
    CHECK(S_MusicTrack(1, 1.0f, true) == MOTECH_ERR_FULL && edge.reads == reads);
    CHECK(S_MusicPlay("music/a.mid", NAN, true, 0) == MOTECH_ERR_INVALID); /* room would not mend it */
    mix(BLOCK);
    S_EventsUpdate();
    CHECK(edge.reads == reads + 1 && audible(4) && edge.errors == 0);

    /* a change that fails once there is room is logged and given up */
    while (S_VoiceGain(held, 0.0f) == MOTECH_OK) {
    }
    CHECK(S_MusicTrack(2, 1.0f, true) == MOTECH_ERR_FULL);
    edge_drop("music/b.mid");
    mix(BLOCK);
    S_EventsUpdate();
    CHECK(edge.errors == 1);
    S_EventsUpdate();
    CHECK(edge.errors == 1);
    close_plugin();
}

/** A device that fails is logged once and not at each callback, and again after it played for a while. */
static void check_output_watch(void) {
    open_plugin();
    for (int i = 0; i < 100; i++) {
        fake_out.status = MOTECH_ERR_IO;
        S_Frame();
    }
    CHECK(edge.errors == 1);
    for (int i = 0; i < 59; i++)
        S_Frame();
    fake_out.status = MOTECH_ERR_IO;
    S_Frame();
    CHECK(edge.errors == 1); /* the same failure goes on */
    for (int i = 0; i < 60; i++)
        S_Frame();
    fake_out.status = MOTECH_ERR_IO;
    S_Frame();
    CHECK(edge.errors == 2);
    fake_out.status = MOTECH_ERR_CONTRACT;
    S_Frame();
    CHECK(edge.errors == 2 && strstr(edge.last_error, "output failed") != nullptr);
    close_plugin();
}

int main(void) {
    check_full_ring_loses_nothing();
    check_output_watch();
    check_rapid_fire_tap();
    check_menu_cue_over_a_hold();
    check_values();
    check_slots_and_ring();
    check_music();
    check_hold();
    check_tracks();
    check_track_starts_again();
    check_commands();
    edge_free();
    return 0;
}
