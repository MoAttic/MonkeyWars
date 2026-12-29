/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Mixer determinism: 1, 8 and 32 voices with pan, gain glides, pitch, saturation, mute and
 * resume, and the order in which voice slots fill up and come free.
 */
#include <string.h>

#include "audio/tests/test_mixer.h"
#include "det.h"
#include "motech/status.h"

typedef struct Mix {
    size_t voices;
    size_t block;
    float pan_shift;
    float gain;
    float pitch;
} Mix;

/** Plays the voices and changes them at fixed frames, so the pull size cannot move a change. */
static uint64_t mix_voices(const void *arg) {
    const Mix *mix = arg;
    static DetSound sounds[32];
    const MoTechCvar volume = det_cvar(0.8f), music = det_cvar(0.5f);
    S_Mixer *m = test_mixer(DET_RATE, &volume, &music);
    CHECK(m);
    int ids[32] = {0};
    for (size_t i = 0; i < mix->voices; i++) {
        det_sound(&sounds[i], (uint32_t)i + 1u, 1u + (uint32_t)(i & 1u),
                  i % 3 == 0 ? DET_RATE : 32000u);
        const MoTechPlayDesc desc = {.pcm = &sounds[i].pcm,
                                     .audio_class =
                                         i % 5 == 4 ? MOTECH_AUDIO_MUSIC : MOTECH_AUDIO_SFX,
                                     .gain = mix->gain,
                                     .pan = (float)(i % 5) / 4.0f - 0.5f + mix->pan_shift,
                                     .loop = i % 4 != 3};
        ids[i] = i % 4 == 2 ? S_MixerStart(m, &desc, &(S_VoiceStart){.loop_start = 100, .loop_end = 600, .pitch = 1.0f}) : S_MixerPlay(m, &desc);
        CHECK(ids[i] == (int)i + 1);
        CHECK(S_MixerSetPitch(m, ids[i], mix->pitch * (0.5f + 0.25f * (float)(i % 7))) ==
              MOTECH_OK);
    }
    uint64_t hash = DET_SEED;
    CHECK(det_render(m, &hash, 517, mix->block) > 0);
    CHECK(S_MixerSetGain(m, ids[0], 0.25f) == MOTECH_OK);
    CHECK(S_MixerSetPan(m, ids[0], 0.75f) == MOTECH_OK);
    CHECK(S_MixerSetEffect(m, 0.5f) == MOTECH_OK);
    (void)det_render(m, &hash, 301, mix->block);
    CHECK(S_MixerRelease(m, ids[0], 0) == MOTECH_OK);
    if (mix->voices > 1) {
        CHECK(S_MixerStop(m, ids[1]) == MOTECH_OK);
        CHECK(S_MixerStop(m, ids[1]) == MOTECH_ERR_NOT_FOUND);
    }
    (void)det_render(m, &hash, 700, mix->block);
    CHECK(!S_MixerVoiceActive(m, ids[0]));
    S_MixerDestroy(m);
    return hash;
}

static void check_matrix_of_voices(void) {
    static const size_t counts[] = {1, 8, 32};
    static const size_t blocks[] = {1, 127, 1024};
    uint64_t seen[3];
    for (size_t c = 0; c < 3; c++) {
        const Mix base = {.voices = counts[c], .block = 256, .gain = 0.9f, .pitch = 1.0f};
        seen[c] = det_poisoned(mix_voices, &base);
        for (size_t b = 0; b < 3; b++) {
            Mix cut = base;
            cut.block = blocks[b];
            CHECK(det_poisoned(mix_voices, &cut) == seen[c]);
        }
        Mix other = base;
        other.pan_shift = 0.25f;
        CHECK(det_poisoned(mix_voices, &other) != seen[c]);
        other = base;
        other.gain = 0.7f;
        CHECK(det_poisoned(mix_voices, &other) != seen[c]);
        other = base;
        other.pitch = 1.01f;
        CHECK(det_poisoned(mix_voices, &other) != seen[c]);
    }
    CHECK(seen[0] != seen[1] && seen[1] != seen[2] && seen[0] != seen[2]);
}

/** Pulls one steady frame pair after the voices have started. */
static void steady(S_Mixer *m, int16_t frame[2]) {
    int16_t out[256 * 2];
    CHECK(S_MixerMix(m, out, 256) == 256);
    frame[0] = out[510];
    frame[1] = out[511];
}

static void check_pan_and_saturation(void) {
    static int16_t level[32][64];
    static MoTechPcm pcm[32];
    const MoTechCvar volume = det_cvar(1.0f), music = det_cvar(1.0f);
    for (int sign = -1; sign <= 1; sign += 2) {
        S_Mixer *m = test_mixer(DET_RATE, &volume, &music);
        CHECK(m);
        int previous = 0;
        for (size_t i = 0; i < 32; i++) {
            for (size_t k = 0; k < 64; k++)
                level[i][k] = (int16_t)(sign * 12000);
            pcm[i] = (MoTechPcm){
                .samples = level[i], .frames = 64, .channels = 1, .sample_rate = DET_RATE};
            const MoTechPlayDesc desc = {.pcm = &pcm[i], .gain = 1.0f, .pan = -1.0f, .loop = true};
            CHECK(S_MixerPlay(m, &desc) > 0);
            int16_t frame[2];
            steady(m, frame);
            const int left = sign * frame[0];
            /* under the knee a voice passes unchanged, above it every new voice still adds without
             * ever clipping */
            CHECK(frame[1] == 0);
            CHECK(i > 0 || left == 12000);
            CHECK(left >= previous && left < 32767);
            previous = left;
        }
        CHECK(previous > 31000);
        S_MixerDestroy(m);
    }
}

static void check_slot_order(void) {
    static DetSound sounds[33];
    const MoTechCvar volume = det_cvar(1.0f), music = det_cvar(1.0f);
    S_Mixer *m = test_mixer(DET_RATE, &volume, &music);
    CHECK(m);
    MoTechPlayDesc desc = {.gain = 0.5f, .loop = true};
    for (size_t i = 0; i < 33; i++)
        det_sound(&sounds[i], (uint32_t)i, 1, DET_RATE);
    for (size_t i = 0; i < 32; i++) {
        desc.pcm = &sounds[i].pcm;
        CHECK(S_MixerPlay(m, &desc) == (int)i + 1);
    }
    /* a newcomer quieter than every voice of its priority is refused and takes no id */
    desc.pcm = &sounds[32].pcm;
    desc.gain = 0.25f;
    CHECK(S_MixerPlay(m, &desc) == MOTECH_ERR_FULL);
    desc.gain = 0.5f;
    CHECK(S_MixerActiveVoices(m) == 32);
    CHECK(S_MixerStop(m, 7) == MOTECH_OK);
    CHECK(S_MixerPlay(m, &desc) == 33);
    CHECK(!S_MixerVoiceActive(m, 7) && S_MixerVoiceActive(m, 33));
    CHECK(S_MixerSetGain(m, 7, 1.0f) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_MixerSetPan(m, 7, 1.0f) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_MixerSetPitch(m, 7, 1.0f) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_MixerRelease(m, 7, 0) == MOTECH_ERR_NOT_FOUND);
    S_MixerDestroy(m);
}

/** A voice muted and brought back is, once its glide is over, the voice that was never muted: there
 * is no pause. */
static void check_mute_and_resume(void) {
    static DetSound sound;
    det_sound(&sound, 3, 2, 32000);
    const MoTechCvar volume = det_cvar(0.8f), music = det_cvar(0.5f);
    uint64_t tail[2] = {DET_SEED, DET_SEED};
    for (size_t muted = 0; muted < 2; muted++) {
        S_Mixer *m = test_mixer(DET_RATE, &volume, &music);
        CHECK(m);
        const MoTechPlayDesc desc = {.pcm = &sound.pcm, .gain = 0.9f, .loop = true};
        const int id = S_MixerPlay(m, &desc);
        uint64_t head = DET_SEED;
        (void)det_render(m, &head, 300, 100);
        if (muted)
            CHECK(S_MixerSetGain(m, id, 0.0f) == MOTECH_OK);
        const int peak = det_render(m, &head, 1000, 100);
        CHECK(muted ? peak == 0 : peak > 0);
        CHECK(S_MixerSetGain(m, id, 0.9f) == MOTECH_OK);
        (void)det_render(m, &head, 64, 64);
        (void)det_render(m, &tail[muted], 1000, 100);
        S_MixerDestroy(m);
    }
    CHECK(tail[0] == tail[1]);
}

int det_test_mixer(void) {
    check_matrix_of_voices();
    check_pan_and_saturation();
    check_slot_order();
    check_mute_and_resume();
    return 0;
}
