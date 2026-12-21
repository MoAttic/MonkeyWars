/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../../code/audio/s_players.h"

#undef NDEBUG
#include <assert.h>

int main(void)
{
    int16_t pcm[] = {16384, 16384, 16384, 16384};
    MixerWave wave = {.pcm = pcm, .count = 4};
    MixerSynth *synth = S_SynthCreate(1, 1, 1);
    assert(synth);
    MixerHandles *handles = S_HandleCreate(synth, 1, 0, 0);
    assert(handles);
    AudioPlayerClock clock = {.synth = synth, .handles = handles, .rate = 1000};
    AudioPatch patch = {.wave = &wave, .gain = 0.5f, .pitch = 1,
                        .attack_gain = 1, .decay = 0, .decay_gain = 0.5f};
    AudioVoice voice = {0};
    float stereo[2];
    assert(S_NoteVoiceStart(&clock, &voice, patch, 0.5f, 1, 0, 0, 1));
    S_SynthRender(synth, stereo, 1);
    assert(stereo[0] == 0.03125f && stereo[1] == 0);

    clock.now++;
    S_NoteVoiceService(&clock, &voice);
    S_SynthRender(synth, stereo, 1);
    assert(stereo[0] == 0.0078125f && stereo[1] == 0);

    clock.now++;
    voice.gain = 1;
    S_NoteVoiceUpdate(&clock, &voice);
    S_SynthRender(synth, stereo, 1);
    assert(stereo[0] == 0.03125f && stereo[1] == 0);
    S_NoteVoiceClear(&clock, &voice);
    assert(S_SynthSetReverb(synth, 0, (MixerReverbTap){1, 0, 0, 1, 1}));
    assert(S_NoteVoiceStart(&clock, &voice, patch, 0.5f, 1, 0, 127, 1));
    S_SynthRender(synth, stereo, 1);
    assert(stereo[0] == 0 && stereo[1] == 0);
    S_SynthRender(synth, stereo, 1);
    assert(stereo[0] == 0.03125f && stereo[1] == 0.03125f);

    S_NoteVoiceClear(&clock, &voice);
    S_HandleDestroy(handles);
    S_SynthDestroy(synth);
}
