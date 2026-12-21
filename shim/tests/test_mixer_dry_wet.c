/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../../code/audio/s_synth.h"
#include "test_check.h"

int main(void)
{
    MixerSynth *synth = S_SynthCreate(1, 1, 1);
    Test_Check(synth != NULL, "synth");
    MixerVoice *voice = S_SynthVoiceAlloc(synth);
    int16_t pcm[] = {16384};
    MixerWave wave = {.pcm = pcm, .count = 1};
    float out[4];
    Test_Check(S_SynthSetReverb(synth, 0, (MixerReverbTap){1, 0, 0, 1, 1}), "one frame return");
    Test_Check(S_SynthVoiceStart(voice, &wave, 1, 1, 0, 0, 0), "full wet start");
    S_SynthVoiceSetMix(voice, 0, 1);
    S_SynthRender(synth, out, 2);
    Test_Check(out[0] == 0 && out[1] == 0, "full wet mutes dry");
    Test_Check(out[2] == 0.5f && out[3] == 0.5f, "wet return survives");
    Test_Check(S_SynthVoiceStart(voice, &wave, 1, 1, 0, 0, 0), "partial dry start");
    S_SynthVoiceSetMix(voice, 0.25f, 0);
    S_SynthRender(synth, out, 2);
    Test_Check(out[0] == 0.125f && out[1] == 0 && out[2] == 0 && out[3] == 0, "independent dry gain");
    S_SynthDestroy(synth);
    puts("mixer_dry_wet ok");
}
