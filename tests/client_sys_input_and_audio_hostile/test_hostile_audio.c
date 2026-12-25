/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module Mixer, reverb, MIDI, cue table and event math against hostile arguments, damaged files
 * and rapid lifecycles. */
#include <float.h>
#include <limits.h>
#include <math.h>

#include "audio/tests/test_mixer.h"
#include "audio/s_cues.h"
#include "audio/s_events.h"
#include "audio/s_midi.h"
#include "audio/s_mixer.h"
#include "audio/s_reverb.h"
#include "motech/cvar.h"
#include "motech/status.h"

#include "hostile.h"
#include "test_bank.h"

static const uint32_t BAD_RATES[] = {0, 1, 37, 984, 7999, 192001, UINT32_MAX};
static const uint32_t GOOD_RATES[] = {8000, 11025, 22050, 44100, 48000, 96000, 192000};

/* Format 0, division 96, one held note with a tempo and an end of track. */
static const uint8_t SONG[] = {
    'M',  'T',  'h',  'd', 0,   0,    0,    6,    0,    0,    0,    1,    0,    96,
    'M',  'T',  'r',  'k', 0,   0,    0,    20,   0x00, 0xff, 0x51, 0x03, 0x07, 0xa1,
    0x20, 0x00, 0x90, 60,  100, 0x81, 0x40, 0x80, 60,   0,    0x00, 0xff, 0x2f, 0x00,
};

static void rates_outside_the_range_make_nothing(MoTechCvar const *volume) {
    for (size_t i = 0; i < sizeof BAD_RATES / sizeof *BAD_RATES; ++i) {
        CHECK(test_mixer(BAD_RATES[i], volume, volume) == nullptr);
        CHECK(S_ReverbCreate(BAD_RATES[i]) == nullptr);
        CHECK(S_MidiPlayerCreate(BAD_RATES[i]) == nullptr);
        CHECK(S_MidiPitchStep(22050, BAD_RATES[i], 0) == 0);
    }
    CHECK(test_mixer(48000, nullptr, volume) == nullptr);
    CHECK(test_mixer(48000, volume, nullptr) == nullptr);
    S_MixerDestroy(nullptr);
    S_ReverbDestroy(nullptr);
    S_MidiPlayerDestroy(nullptr);
    S_MidiBankFree(nullptr);
    S_MidiFree(nullptr);
}

static void create_and_destroy_over_and_over(MoTechCvar const *volume) {
    for (int cycle = 0; cycle < 20; ++cycle) {
        for (size_t i = 0; i < sizeof GOOD_RATES / sizeof *GOOD_RATES; ++i) {
            S_Reverb *reverb = S_ReverbCreate(GOOD_RATES[i]);
            CHECK(reverb != nullptr);
            CHECK(isfinite(S_ReverbSample(reverb, 1000.0f)));
            S_ReverbDestroy(reverb);
        }
        S_Mixer *mixer = test_mixer(GOOD_RATES[cycle % 7], volume, volume);
        CHECK(mixer != nullptr);
        /* A song still queued when the mixer goes is the mixer's to free. */
        S_MidiBank *bank = bank_make();
        S_MidiSong *song = nullptr;
        CHECK(S_MidiParse(SONG, sizeof SONG, &song) == MOTECH_OK);
        S_MidiSongSetBank(song, bank);
        CHECK(S_MixerMusicPlay(mixer, song, 1.0f, true, UINT32_MAX) == MOTECH_OK);
        S_MixerDestroy(mixer);
        S_MidiBankFree(bank);
    }
}

static void voices_refuse_bad_descriptions(MoTechCvar const *volume) {
    static int16_t samples[8] = {100, -100, 32767, -32768, 1, -1, 0, 5};
    const MoTechPcm mono = {samples, 8, 1, 22050};
    S_Mixer *mixer = test_mixer(48000, volume, volume);
    CHECK(mixer != nullptr);
    const MoTechPlayDesc good = {&mono, MOTECH_AUDIO_SFX, 1.0f, 0.0f, false};
    CHECK(S_MixerPlay(nullptr, &good) == MOTECH_ERR_INVALID);
    CHECK(S_MixerPlay(mixer, nullptr) == MOTECH_ERR_INVALID);
    MoTechPlayDesc bad = good;
    bad.pcm = nullptr;
    CHECK(S_MixerPlay(mixer, &bad) == MOTECH_ERR_INVALID);
    const float hostile[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < 3; ++i) {
        bad = good;
        bad.gain = hostile[i];
        CHECK(S_MixerPlay(mixer, &bad) == MOTECH_ERR_INVALID);
        bad = good;
        bad.pan = hostile[i];
        CHECK(S_MixerPlay(mixer, &bad) == MOTECH_ERR_INVALID);
    }
    const MoTechPcm broken[] = {{nullptr, 8, 1, 22050},       {samples, 0, 1, 22050},
                                {samples, 8, 0, 22050},       {samples, 8, 3, 22050},
                                {samples, 8, 1, 0},           {samples, 8, 1, UINT32_MAX},
                                {samples, SIZE_MAX, 1, 22050}};
    for (size_t i = 0; i < sizeof broken / sizeof *broken; ++i) {
        bad = good;
        bad.pcm = &broken[i];
        CHECK(S_MixerPlay(mixer, &bad) == MOTECH_ERR_INVALID);
    }
    bad = good;
    bad.loop = true;
    CHECK(S_MixerPlayLoop(mixer, &bad, 4, 4) == MOTECH_ERR_INVALID);
    CHECK(S_MixerPlayLoop(mixer, &bad, 5, 4) == MOTECH_ERR_INVALID);
    CHECK(S_MixerPlayLoop(mixer, &bad, 0, 9) == MOTECH_ERR_INVALID);
    CHECK(S_MixerActiveVoices(mixer) == 0);
    CHECK(S_MixerActiveVoices(nullptr) == 0);
    S_MixerDestroy(mixer);
}

static void voices_take_the_extremes(MoTechCvar const *volume) {
    static int16_t samples[2] = {32767, -32768};
    const MoTechPcm one = {samples, 1, 1, 768000};
    const MoTechPcm stereo = {samples, 1, 2, 1};
    S_Mixer *mixer = test_mixer(8000, volume, volume);
    CHECK(mixer != nullptr);
    const MoTechPlayDesc loop = {&one, MOTECH_AUDIO_SFX, FLT_MAX, -FLT_MAX, true};
    const MoTechPlayDesc slow = {&stereo, MOTECH_AUDIO_MUSIC, FLT_TRUE_MIN, FLT_TRUE_MIN, false};
    const int first = S_MixerPlayLoop(mixer, &loop, 0, 1);
    const int second = S_MixerPlay(mixer, &slow);
    CHECK(first > 0 && second > first);
    const float bad[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < 3; ++i) {
        CHECK(S_MixerSetGain(mixer, first, bad[i]) == MOTECH_ERR_INVALID);
        CHECK(S_MixerSetPan(mixer, first, bad[i]) == MOTECH_ERR_INVALID);
        CHECK(S_MixerSetPitch(mixer, first, bad[i]) == MOTECH_ERR_INVALID);
        CHECK(S_MixerSetEffect(mixer, bad[i]) == MOTECH_ERR_INVALID);
        CHECK(S_MixerMusicFade(mixer, bad[i], 1) == MOTECH_ERR_INVALID);
    }
    CHECK(S_MixerSetPitch(mixer, first, 0.0f) == MOTECH_ERR_INVALID);
    CHECK(S_MixerSetPitch(mixer, first, -1.0f) == MOTECH_ERR_INVALID);
    CHECK(S_MixerSetEffect(mixer, 1.0001f) == MOTECH_ERR_INVALID);
    CHECK(S_MixerSetEffect(mixer, 1.0f) == MOTECH_OK);
    CHECK(S_MixerSetPitch(mixer, first, FLT_MAX) == MOTECH_OK);
    CHECK(S_MixerSetPitch(mixer, second, FLT_TRUE_MIN) == MOTECH_OK);
    CHECK(S_MixerSetGain(mixer, second, -FLT_MAX) == MOTECH_OK);
    const int stale[] = {0, -1, INT_MIN, INT_MAX};
    for (size_t i = 0; i < 4; ++i) {
        CHECK(S_MixerStop(mixer, stale[i]) == MOTECH_ERR_NOT_FOUND);
        CHECK(S_MixerRelease(mixer, stale[i]) == MOTECH_ERR_NOT_FOUND);
        CHECK(!S_MixerVoiceActive(mixer, stale[i]));
    }
    int16_t out[2 * 301];
    CHECK(S_MixerMix(mixer, nullptr, 0) == 0);
    CHECK(S_MixerMix(mixer, nullptr, 1) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMix(mixer, out, SIZE_MAX) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMix(nullptr, out, 1) == MOTECH_ERR_INVALID);
    const size_t blocks[] = {1, 37, 127, 128, 129, 301};
    for (size_t i = 0; i < sizeof blocks / sizeof *blocks; ++i)
        CHECK(S_MixerMix(mixer, out, blocks[i]) == (int)blocks[i]);
    CHECK(S_MixerRelease(mixer, first) == MOTECH_OK);
    CHECK(S_MixerMix(mixer, out, 301) == 301);
    CHECK(!S_MixerVoiceActive(mixer, first));
    S_MixerDestroy(mixer);
}

static void voice_slots_and_the_command_ring_fill_and_recover(MoTechCvar const *volume) {
    static int16_t samples[64];
    const MoTechPcm pcm = {samples, 64, 1, 22050};
    const MoTechPlayDesc desc = {&pcm, MOTECH_AUDIO_SFX, 1.0f, 0.0f, true};
    S_Mixer *mixer = test_mixer(22050, volume, volume);
    CHECK(mixer != nullptr);
    int16_t out[64];
    for (int round = 0; round < 3; ++round) {
        int ids[MOTECH_AUDIO_MAX_VOICES];
        size_t started = 0;
        int rc = 0;
        while (started < MOTECH_AUDIO_MAX_VOICES && (rc = S_MixerPlay(mixer, &desc)) > 0)
            ids[started++] = rc;
        CHECK(started > 0);
        if (started == MOTECH_AUDIO_MAX_VOICES)
            CHECK(S_MixerPlay(mixer, &desc) == MOTECH_ERR_FULL);
        CHECK(S_MixerActiveVoices(mixer) == started);
        CHECK(S_MixerMix(mixer, out, 32) == 32);
        for (size_t i = 0; i < started; ++i) {
            CHECK(S_MixerStop(mixer, ids[i]) == MOTECH_OK);
            CHECK(S_MixerMix(mixer, out, 1) == 1);
        }
        CHECK(S_MixerActiveVoices(mixer) == 0);
    }
    /* Nobody mixes: the ring must refuse, never overrun. */
    int full = 0;
    for (int i = 0; i < 100000 && !full; ++i)
        full = S_MixerMusicStop(mixer) == MOTECH_ERR_FULL;
    CHECK(full);
    CHECK(S_MixerPlay(mixer, &desc) == MOTECH_ERR_FULL);
    CHECK(S_MixerActiveVoices(mixer) == 0);
    CHECK(S_MixerMix(mixer, out, 32) == 32);
    CHECK(S_MixerPlay(mixer, &desc) > 0);
    S_MixerDestroy(mixer);
}

static void reverb_split_stays_on_the_quarter_circle(void) {
    const unsigned effects[] = {0, 1, 64, 126, 127, 128, UINT_MAX};
    for (size_t i = 0; i < sizeof effects / sizeof *effects; ++i) {
        float dry = -1.0f;
        float wet = -1.0f;
        S_ReverbSplit(effects[i], &dry, &wet);
        CHECK(dry >= 0.0f && dry <= 1.0f && wet >= 0.0f && wet <= 1.0f);
        CHECK(fabsf(dry * dry + wet * wet - 1.0f) < 1e-4f);
    }
    S_Reverb *reverb = S_ReverbCreate(8000);
    CHECK(reverb != nullptr);
    CHECK(isfinite(S_ReverbSample(reverb, FLT_TRUE_MIN)));
    for (int i = 0; i < 8000; ++i)
        CHECK(isfinite(S_ReverbSample(reverb, (i % 2) != 0 ? 32767.0f : -32768.0f)));
    for (int i = 0; i < 8000 * 20; ++i)
        CHECK(isfinite(S_ReverbSample(reverb, 0.0f)));
    CHECK(S_ReverbSample(reverb, 0.0f) == 0.0f);
    S_ReverbDestroy(reverb);
}

static void wav_files_survive_every_cut(void) {
    static const uint8_t wav[] = {'R', 'I', 'F',  'F',  44, 0, 0, 0, 'W', 'A', 'V', 'E',  'f',
                                  'm', 't', ' ',  16,   0,  0, 0, 1, 0,   1,   0,   0x22, 0x56,
                                  0,   0,   0x44, 0xac, 0,  0, 2, 0, 16,  0,   'd', 'a',  't',
                                  'a', 8,   0,    0,    0,  1, 0, 2, 0,   3,   0,   4,    0};
    int16_t *pcm = nullptr;
    size_t frames = 0;
    uint32_t rate = 0;
    CHECK(S_MidiWavDecode(nullptr, sizeof wav, &pcm, &frames, &rate) == MOTECH_ERR_INVALID);
    CHECK(S_MidiWavDecode(wav, sizeof wav, nullptr, &frames, &rate) == MOTECH_ERR_INVALID);
    CHECK(S_MidiWavDecode(wav, sizeof wav, &pcm, nullptr, &rate) == MOTECH_ERR_INVALID);
    CHECK(S_MidiWavDecode(wav, sizeof wav, &pcm, &frames, nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_MidiWavDecode(wav, sizeof wav, &pcm, &frames, &rate) == MOTECH_OK && frames == 4 &&
          rate == 22050);
    free(pcm);
    for (size_t cut = 0; cut < sizeof wav; ++cut) {
        uint8_t *copy = hostile_exact(wav, cut);
        CHECK(S_MidiWavDecode(copy, cut, &pcm, &frames, &rate) != MOTECH_OK && pcm == nullptr &&
              frames == 0);
        free(copy);
    }
    uint32_t state = 0x1234567u;
    for (int round = 0; round < 4000; ++round) {
        uint8_t *copy = hostile_exact(wav, sizeof wav);
        for (int k = 0; k < 1 + round % 4; ++k)
            copy[hostile_next(&state) % sizeof wav] = (uint8_t)hostile_next(&state);
        if (S_MidiWavDecode(copy, sizeof wav, &pcm, &frames, &rate) == MOTECH_OK) {
            CHECK(pcm != nullptr && frames > 0 && frames <= sizeof wav / 2 && rate >= 4000 &&
                  rate <= 96000);
            free(pcm);
        }
        free(copy);
    }
}

static void songs_survive_cuts_and_noise(void) {
    S_MidiSong *song = nullptr;
    CHECK(S_MidiParse(nullptr, 1, &song) == MOTECH_ERR_INVALID);
    CHECK(S_MidiParse(SONG, sizeof SONG, nullptr) == MOTECH_ERR_INVALID);
    for (size_t cut = 0; cut < sizeof SONG; ++cut) {
        uint8_t *copy = hostile_exact(SONG, cut);
        CHECK(S_MidiParse(copy, cut, &song) == MOTECH_ERR_FORMAT && song == nullptr);
        free(copy);
    }
    S_MidiBank *bank = bank_make();
    S_MidiPlayer *player = S_MidiPlayerCreate(8000);
    CHECK(player != nullptr);
    uint32_t state = 0x7654321u;
    for (int round = 0; round < 6000; ++round) {
        uint8_t *copy = hostile_exact(SONG, sizeof SONG);
        for (int k = 0; k < 1 + round % 3; ++k)
            copy[hostile_next(&state) % sizeof SONG] = (uint8_t)hostile_next(&state);
        if (S_MidiParse(copy, sizeof SONG, &song) == MOTECH_OK) {
            S_MidiSongSetBank(song, bank);
            CHECK(S_MidiPlayerStart(player, song, (round % 2) != 0) == MOTECH_OK);
            float mix[64] = {0};
            float send[32] = {0};
            S_MidiRender(player, mix, send, 32, 1.0f);
            for (size_t i = 0; i < 64; ++i)
                CHECK(isfinite(mix[i]));
            S_MidiPlayerStop(player);
            S_MidiFree(song);
        }
        free(copy);
    }
    CHECK(S_MidiEventCount(nullptr) == 0 && S_MidiLengthTicks(nullptr) == 0);
    CHECK(!S_MidiSongHasBank(nullptr));
    S_MidiSongSetBank(nullptr, bank);
    CHECK(S_MidiParse(SONG, sizeof SONG, &song) == MOTECH_OK);
    CHECK(S_MidiPlayerStart(player, song, false) == MOTECH_ERR_CONTRACT);
    CHECK(S_MidiPlayerStart(player, nullptr, false) == MOTECH_ERR_INVALID);
    S_MidiFree(song);
    S_MidiPlayerDestroy(player);
    S_MidiBankFree(bank);
}

static void banks_refuse_damage(void) {
    uint8_t file[TEST_BANK_FILE_BYTES];
    bank_file(file);
    S_MidiBank *bank = nullptr;
    CHECK(S_MidiBankLoad(nullptr, sizeof file, bank_load, nullptr, &bank) == MOTECH_ERR_INVALID);
    CHECK(S_MidiBankLoad(file, sizeof file, nullptr, nullptr, &bank) == MOTECH_ERR_INVALID);
    CHECK(S_MidiBankLoad(file, sizeof file, bank_load, nullptr, nullptr) == MOTECH_ERR_INVALID);
    for (size_t cut = 0; cut < sizeof file; cut += 1) {
        uint8_t *copy = hostile_exact(file, cut);
        CHECK(S_MidiBankLoad(copy, cut, bank_load, nullptr, &bank) == MOTECH_ERR_FORMAT &&
              bank == nullptr);
        free(copy);
    }
    uint32_t state = 99;
    for (int round = 0; round < 1500; ++round) {
        uint8_t *copy = hostile_exact(file, sizeof file);
        for (int k = 0; k < 1 + round % 4; ++k)
            copy[hostile_next(&state) % sizeof file] = (uint8_t)hostile_next(&state);
        if (S_MidiBankLoad(copy, sizeof file, bank_load, nullptr, &bank) == MOTECH_OK)
            S_MidiBankFree(bank);
        else
            CHECK(bank == nullptr);
        free(copy);
    }
}

static void pitch_steps_clamp_at_the_ends_of_the_range(void) {
    CHECK(S_MidiPitchStep(3999, 48000, 0) == 0 && S_MidiPitchStep(96001, 48000, 0) == 0);
    CHECK(S_MidiPitchStep(48000, 48000, 0) == (1ull << 32u));
    const int32_t cents[] = {INT32_MIN, -1000000, -1201, -1, 0, 1, 1199, 1000000, INT32_MAX};
    uint64_t last = 0;
    for (size_t i = 0; i < sizeof cents / sizeof *cents; ++i) {
        const uint64_t step = S_MidiPitchStep(96000, 8000, cents[i]);
        CHECK(step >= last);
        last = step;
    }
}

static void cue_tables_survive_cuts_and_bad_rows(void) {
    static const char table[] =
        "{\"cues\":[{\"id\":4294967295,\"path\":\"a\",\"gain\":1,\"loop\":true,\"loop_start\":0,"
        "\"loop_end\":1,"
        "\"cents\":-32768,\"swing_base\":32767,\"swing_reach\":-32768,\"falloff\":4}],"
        "\"tracks\":[{\"id\":0,\"path\":\"b\",\"gain\":0,\"loop\":false,\"fade_ms\":4294967295}]}";
    S_CueTable parsed;
    char why[64];
    CHECK(S_CuesParse(table, sizeof table - 1, &parsed, why, sizeof why) == MOTECH_OK);
    CHECK(S_CuesCue(&parsed, UINT32_MAX) != nullptr && S_CuesCue(&parsed, 0) == nullptr);
    CHECK(S_CuesTrack(&parsed, 0) != nullptr && S_CuesTrack(&parsed, UINT32_MAX) == nullptr);
    MoTechRng rng;
    motech_rng_seed(&rng, 1, 2);
    for (int i = 0; i < 1000; ++i) {
        const float drawn = S_EventCents(S_CuesCue(&parsed, UINT32_MAX), &rng);
        CHECK(drawn >= -6000.0f && drawn <= 1200.0f);
    }
    S_CuesFree(&parsed);
    S_CuesFree(&parsed);
    S_CuesFree(nullptr);
    CHECK(S_CuesCue(nullptr, 1) == nullptr && S_CuesTrack(nullptr, 1) == nullptr);
    for (size_t cut = 0; cut < sizeof table - 1; ++cut) {
        char *copy = hostile_exact(table, cut);
        char one[1];
        CHECK(S_CuesParse(copy, cut, &parsed, one, sizeof one) != MOTECH_OK);
        CHECK(parsed.cues == nullptr && parsed.tracks == nullptr);
        free(copy);
    }
    uint32_t state = 5;
    for (int round = 0; round < 6000; ++round) {
        char *copy = hostile_exact(table, sizeof table - 1);
        for (int k = 0; k < 1 + round % 3; ++k)
            copy[hostile_next(&state) % (sizeof table - 1)] = (char)hostile_next(&state);
        if (S_CuesParse(copy, sizeof table - 1, &parsed, nullptr, 0) == MOTECH_OK)
            S_CuesFree(&parsed);
        free(copy);
    }
    CHECK(S_CuesParse(nullptr, 1, &parsed, why, sizeof why) == MOTECH_ERR_INVALID);
    CHECK(S_CuesParse(table, sizeof table - 1, nullptr, why, sizeof why) == MOTECH_ERR_INVALID);
    static const char nul_path[] =
        "{\"cues\":[{\"id\":1,\"path\":\"a\\u0000b\",\"gain\":1,\"loop\":false,\"loop_start\":0,"
        "\"loop_end\":0,"
        "\"cents\":0,\"swing_base\":0,\"swing_reach\":0,\"falloff\":0}],\"tracks\":[]}";
    CHECK(S_CuesParse(nul_path, sizeof nul_path - 1, &parsed, why, sizeof why) ==
          MOTECH_ERR_FORMAT);
}

static void event_math_stays_bounded(void) {
    const float distances[] = {-INFINITY, -1.0f, 0.0f, FLT_TRUE_MIN, 3072.0f, FLT_MAX, INFINITY};
    for (int kind = 0; kind < S_FALLOFF_COUNT; ++kind)
        for (size_t i = 0; i < sizeof distances / sizeof *distances; ++i) {
            const float factor = S_EventFalloff(distances[i], (S_CueFalloff)kind);
            CHECK(factor >= 0.0f && factor <= 1.0f);
        }
    const float pans[] = {-INFINITY,    -2.0f, -1.0f, -FLT_TRUE_MIN, 0.0f,
                          FLT_TRUE_MIN, 1.0f,  2.0f,  INFINITY,      NAN};
    for (size_t i = 0; i < sizeof pans / sizeof *pans; ++i) {
        float gain = -1.0f;
        float balance = -2.0f;
        S_EventBalance(pans[i], &gain, &balance);
        CHECK(gain >= 0.0f && gain <= 1.0f && balance >= -1.0f && balance <= 1.0f);
    }
    const float origin[3] = {0.0f, 0.0f, 0.0f};
    const float ahead[3] = {0.0f, 0.0f, 1.0f};
    const float up[3] = {0.0f, 1.0f, 0.0f};
    const float tiny[3] = {FLT_TRUE_MIN, 0.0f, FLT_TRUE_MIN};
    const float side[3] = {100.0f, 0.0f, 0.0f};
    CHECK(S_EventPan(origin, ahead, origin) == 0.0f);
    CHECK(S_EventPan(origin, up, side) == 0.0f);
    CHECK(S_EventPan(origin, tiny, side) == 0.0f);
    CHECK(S_EventPan(origin, ahead, side) == -1.0f);
}

static void events_without_a_host_refuse(void) {
    const S_EventSource flat = {.gain = 1.0f, .pitch = 1.0f};
    S_EventSource bad = flat;
    S_EventsDetach();
    CHECK(S_EventPlay(1, nullptr, nullptr) == MOTECH_ERR_INVALID);
    bad.gain = -FLT_TRUE_MIN;
    CHECK(S_EventPlay(1, &bad, nullptr) == MOTECH_ERR_INVALID);
    bad = flat;
    bad.pitch = 0.0f;
    CHECK(S_EventPlay(1, &bad, nullptr) == MOTECH_ERR_INVALID);
    bad = flat;
    bad.spatial = true;
    bad.player = S_EVENT_PLAYERS;
    CHECK(S_EventPlay(1, &bad, nullptr) == MOTECH_ERR_INVALID);
    bad.player = S_EVENT_NEAREST - 1;
    CHECK(S_EventPlay(1, &bad, nullptr) == MOTECH_ERR_INVALID);
    bad.player = 0;
    bad.position[1] = NAN;
    CHECK(S_EventPlay(1, &bad, nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_EventAnim(1, NAN, &flat, nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_EventAnim(1, 1.0f, nullptr, nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_EventPlay(1, &flat, nullptr) == MOTECH_ERR_CONTRACT);
    CHECK(S_EventStop(0) == MOTECH_ERR_NOT_FOUND &&
          S_EventStop(UINT32_MAX) == MOTECH_ERR_NOT_FOUND);
    CHECK(!S_EventState(0) && !S_EventState(UINT32_MAX));
    CHECK(S_EventSet(0, &flat) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_MusicTrack(1, NAN, false) == MOTECH_ERR_INVALID);
    CHECK(S_MusicTrack(1, 1.5f, false) == MOTECH_ERR_INVALID);
    CHECK(S_MusicTrack(1, 1.0f, false) == MOTECH_ERR_CONTRACT);
    CHECK(S_MusicEnd() == MOTECH_OK);
    S_ListenerSet(-1, nullptr, nullptr);
    S_ListenerSet(S_EVENT_PLAYERS, nullptr, nullptr);
    S_EventsReload();
    S_EventsDetach();
}

int main(void) {
    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    CHECK(registry != nullptr);
    const MoTechCvar *volume = motech_cvar_register(registry, "s_volume", "1", 0);
    CHECK(volume != nullptr);
    rates_outside_the_range_make_nothing(volume);
    create_and_destroy_over_and_over(volume);
    voices_refuse_bad_descriptions(volume);
    voices_take_the_extremes(volume);
    voice_slots_and_the_command_ring_fill_and_recover(volume);
    reverb_split_stays_on_the_quarter_circle();
    wav_files_survive_every_cut();
    songs_survive_cuts_and_noise();
    banks_refuse_damage();
    pitch_steps_clamp_at_the_ends_of_the_range();
    cue_tables_survive_cuts_and_bad_rows();
    event_math_stays_bounded();
    events_without_a_host_refuse();
    motech_cvar_registry_destroy(registry);
    puts("hostile audio passed: 13 groups");
    return 0;
}
