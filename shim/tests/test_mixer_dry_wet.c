/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../mixer/mixer_voice.h"
#include "test_check.h"

int main(void)
{
    MixerSynth *synth = mixer_synth_create(1, 1, 1);
    Test_Check(synth != NULL, "synth");
    MixerVoice *voice = mixer_voice_alloc(synth);
    int16_t pcm[] = {16384};
    MixerWave wave = {.pcm = pcm, .count = 1};
    float out[4];
    Test_Check(mixer_synth_set_reverb(synth, 0, (MixerReverbTap){1, 0, 0, 1, 1}), "one frame return");
    Test_Check(mixer_voice_start(voice, &wave, 1, 1, 0, 0, 0), "full wet start");
    mixer_voice_set_mix(voice, 0, 1);
    mixer_synth_render(synth, out, 2);
    Test_Check(out[0] == 0 && out[1] == 0, "full wet mutes dry");
    Test_Check(out[2] == 0.5f && out[3] == 0.5f, "wet return survives");
    Test_Check(mixer_voice_start(voice, &wave, 1, 1, 0, 0, 0), "partial dry start");
    mixer_voice_set_mix(voice, 0.25f, 0);
    mixer_synth_render(synth, out, 2);
    Test_Check(out[0] == 0.125f && out[1] == 0 && out[2] == 0 && out[3] == 0, "independent dry gain");
    mixer_synth_destroy(synth);
    puts("mixer_dry_wet ok");
}
