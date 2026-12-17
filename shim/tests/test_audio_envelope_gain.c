/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../mixer/audio_players.h"

#undef NDEBUG
#include <assert.h>

int main(void)
{
    int16_t pcm[] = {16384, 16384, 16384, 16384};
    MixerWave wave = {.pcm = pcm, .count = 4};
    MixerSynth *synth = mixer_synth_create(1, 1, 1);
    assert(synth);
    MixerHandles *handles = mixer_handles_create(synth, 1, 0, 0);
    assert(handles);
    AudioPlayerClock clock = {.synth = synth, .handles = handles, .rate = 1000};
    AudioPatch patch = {.wave = &wave, .gain = 0.5f, .pitch = 1,
                        .attack_gain = 1, .decay = 0, .decay_gain = 0.5f};
    AudioVoice voice = {0};
    float stereo[2];
    assert(audio_voice_start(&clock, &voice, patch, 0.5f, 1, 0, 0, 1));
    mixer_synth_render(synth, stereo, 1);
    assert(stereo[0] == 0.03125f && stereo[1] == 0);

    clock.now++;
    audio_voice_service(&clock, &voice);
    mixer_synth_render(synth, stereo, 1);
    assert(stereo[0] == 0.0078125f && stereo[1] == 0);

    clock.now++;
    voice.gain = 1;
    audio_voice_update(&clock, &voice);
    mixer_synth_render(synth, stereo, 1);
    assert(stereo[0] == 0.03125f && stereo[1] == 0);
    audio_voice_clear(&clock, &voice);
    assert(mixer_synth_set_reverb(synth, 0, (MixerReverbTap){1, 0, 0, 1, 1}));
    assert(audio_voice_start(&clock, &voice, patch, 0.5f, 1, 0, 127, 1));
    mixer_synth_render(synth, stereo, 1);
    assert(stereo[0] == 0 && stereo[1] == 0);
    mixer_synth_render(synth, stereo, 1);
    assert(stereo[0] == 0.03125f && stereo[1] == 0.03125f);

    audio_voice_clear(&clock, &voice);
    mixer_handles_destroy(handles);
    mixer_synth_destroy(synth);
}
