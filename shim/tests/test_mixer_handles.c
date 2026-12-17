/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../mixer/mixer_handles.h"
#include "test_check.h"

int main(void)
{
    int a, b, c, d;
    MixerSynth *synth = mixer_synth_create(2, 0, 0);
    Test_Check(synth != NULL, "synth");
    Test_Check(mixer_handles_create(synth, 3, 4, 2) == NULL, "failed reservation releases its slots");
    MixerHandles *handles = mixer_handles_create(synth, 2, 4, 2);
    Test_Check(handles != NULL, "handles");
    MixerVoiceKey ka = mixer_handles_alloc(handles, &a, 3, NULL);
    MixerVoiceKey kb = mixer_handles_alloc(handles, &b, 3, NULL);
    Test_Check(ka.generation && kb.generation, "initial allocation");
    Test_Check(!mixer_handles_alloc(handles, &c, 2, NULL).generation, "cannot steal higher priority");
    Test_Check(!mixer_handles_alloc(handles, &a, 5, NULL).generation, "duplicate live handle");
    int16_t samples[] = {16384};
    MixerWave loop = {.pcm = samples, .count = 1, .loopEnd = 1, .loopCount = UINT32_MAX};
    Test_Check(mixer_voice_start(mixer_handles_resolve(handles, ka), &loop, 1, 1, 0, 0, 0), "old sound");
    MixerVoiceKey loser;
    MixerVoiceKey kc = mixer_handles_alloc(handles, &c, 3, &loser);
    Test_Check(kc.generation && loser.owner == &a && loser.generation == ka.generation, "oldest equal priority loses");
    Test_Check(!mixer_handles_resolve(handles, ka) && !mixer_handles_lookup(handles, &a).generation,
               "loser sees no physical slot");
    Test_Check(!mixer_handles_free(handles, ka) && !mixer_handles_set_priority(handles, ka, 0), "stale operations refused");
    Test_Check(mixer_voice_start(mixer_handles_resolve(handles, kc), &loop, 1, 0.25f, 0, 0, 0), "schedule replacement");
    Test_Check(mixer_handles_set_priority(handles, kc, 0), "priority update");
    Test_Check(!mixer_handles_alloc(handles, &d, 0, NULL).generation, "pending slot cannot be stolen");
    float out[10];
    mixer_synth_render(synth, out, 5);
    Test_Check(out[0] == 0.5f && out[2] == 0.25f && out[4] == 0 && out[6] == 0 && out[8] == 0.125f,
               "old fade, quiet gap, then replacement");
    MixerVoiceKey next_a = mixer_handles_alloc(handles, &a, 5, &loser);
    Test_Check(next_a.generation != ka.generation && loser.owner == &c, "lowest priority and owner address reuse");
    Test_Check(!mixer_handles_resolve(handles, ka), "old key cannot access recycled address");
    Test_Check(mixer_handles_free(handles, kb), "free current key");
    Test_Check(mixer_handles_alloc(handles, &d, -1, &loser).generation && !loser.generation, "free beats steal");
    mixer_handles_destroy(handles);
    mixer_synth_destroy(synth);

    /* Two music notes of one priority fill both slots. A whoosh of the same priority steals the older note, then a
     * cursor sound of that priority asks for a slot. libultra order: the whoosh kept the stolen note's place and is
     * taken again. Youngest order: the whoosh is the newest sound and the remaining older note is taken. */
    for (int youngest = 0; youngest < 2; ++youngest) {
        int note1, note2, whoosh, cursor;
        synth = mixer_synth_create(2, 0, 0);
        handles = mixer_handles_create(synth, 2, 0, 0);
        Test_Check(synth && handles, "steal order table");
        mixer_handles_age_stolen_slots(handles, youngest);
        MixerVoiceKey k1 = mixer_handles_alloc(handles, &note1, 3, NULL);
        MixerVoiceKey k2 = mixer_handles_alloc(handles, &note2, 3, NULL);
        MixerVoiceKey kw = mixer_handles_alloc(handles, &whoosh, 3, &loser);
        Test_Check(k1.generation && k2.generation && kw.generation && loser.owner == &note1,
                   "the whoosh takes the oldest note's slot");
        MixerVoiceKey kc = mixer_handles_alloc(handles, &cursor, 3, &loser);
        Test_Check(kc.generation != 0, "the cursor sound takes a slot");
        if (youngest) {
            Test_Check(loser.owner == &note2 && mixer_handles_resolve(handles, kw) != NULL,
                       "youngest order: the whoosh outlives the older note");
        } else {
            Test_Check(loser.owner == &whoosh && mixer_handles_resolve(handles, k2) != NULL,
                       "libultra order: the whoosh keeps the stolen note's age and is taken next");
        }
        mixer_handles_destroy(handles);
        mixer_synth_destroy(synth);
    }
    puts("mixer_handles ok");
}
