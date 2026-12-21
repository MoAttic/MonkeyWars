/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../../code/audio/s_handles.h"
#include "test_check.h"

int main(void)
{
    int a, b, c, d;
    MixerSynth *synth = S_SynthCreate(2, 0, 0);
    Test_Check(synth != NULL, "synth");
    Test_Check(S_HandleCreate(synth, 3, 4, 2) == NULL, "failed reservation releases its slots");
    MixerHandles *handles = S_HandleCreate(synth, 2, 4, 2);
    Test_Check(handles != NULL, "handles");
    MixerVoiceKey ka = S_HandleAlloc(handles, &a, 3, NULL);
    MixerVoiceKey kb = S_HandleAlloc(handles, &b, 3, NULL);
    Test_Check(ka.generation && kb.generation, "initial allocation");
    Test_Check(!S_HandleAlloc(handles, &c, 2, NULL).generation, "cannot steal higher priority");
    Test_Check(!S_HandleAlloc(handles, &a, 5, NULL).generation, "duplicate live handle");
    int16_t samples[] = {16384};
    MixerWave loop = {.pcm = samples, .count = 1, .loopEnd = 1, .loopCount = UINT32_MAX};
    Test_Check(S_SynthVoiceStart(S_HandleResolve(handles, ka), &loop, 1, 1, 0, 0, 0), "old sound");
    MixerVoiceKey loser;
    MixerVoiceKey kc = S_HandleAlloc(handles, &c, 3, &loser);
    Test_Check(kc.generation && loser.owner == &a && loser.generation == ka.generation, "oldest equal priority loses");
    Test_Check(!S_HandleResolve(handles, ka) && !S_HandleLookup(handles, &a).generation,
               "loser sees no physical slot");
    Test_Check(!S_HandleFree(handles, ka) && !S_HandleSetPriority(handles, ka, 0), "stale operations refused");
    Test_Check(S_SynthVoiceStart(S_HandleResolve(handles, kc), &loop, 1, 0.25f, 0, 0, 0), "schedule replacement");
    Test_Check(S_HandleSetPriority(handles, kc, 0), "priority update");
    Test_Check(!S_HandleAlloc(handles, &d, 0, NULL).generation, "pending slot cannot be stolen");
    float out[10];
    S_SynthRender(synth, out, 5);
    Test_Check(out[0] == 0.5f && out[2] == 0.25f && out[4] == 0 && out[6] == 0 && out[8] == 0.125f,
               "old fade, quiet gap, then replacement");
    MixerVoiceKey next_a = S_HandleAlloc(handles, &a, 5, &loser);
    Test_Check(next_a.generation != ka.generation && loser.owner == &c, "lowest priority and owner address reuse");
    Test_Check(!S_HandleResolve(handles, ka), "old key cannot access recycled address");
    Test_Check(S_HandleFree(handles, kb), "free current key");
    Test_Check(S_HandleAlloc(handles, &d, -1, &loser).generation && !loser.generation, "free beats steal");
    S_HandleDestroy(handles);
    S_SynthDestroy(synth);

    /* Two music notes of one priority fill both slots. A whoosh of the same priority steals the older note, then a
     * cursor sound of that priority asks for a slot. libultra order: the whoosh kept the stolen note's place and is
     * taken again. Youngest order: the whoosh is the newest sound and the remaining older note is taken. */
    for (int youngest = 0; youngest < 2; ++youngest) {
        int note1, note2, whoosh, cursor;
        synth = S_SynthCreate(2, 0, 0);
        handles = S_HandleCreate(synth, 2, 0, 0);
        Test_Check(synth && handles, "steal order table");
        S_HandleAgeStolenSlots(handles, youngest);
        MixerVoiceKey k1 = S_HandleAlloc(handles, &note1, 3, NULL);
        MixerVoiceKey k2 = S_HandleAlloc(handles, &note2, 3, NULL);
        MixerVoiceKey kw = S_HandleAlloc(handles, &whoosh, 3, &loser);
        Test_Check(k1.generation && k2.generation && kw.generation && loser.owner == &note1,
                   "the whoosh takes the oldest note's slot");
        MixerVoiceKey kc = S_HandleAlloc(handles, &cursor, 3, &loser);
        Test_Check(kc.generation != 0, "the cursor sound takes a slot");
        if (youngest) {
            Test_Check(loser.owner == &note2 && S_HandleResolve(handles, kw) != NULL,
                       "youngest order: the whoosh outlives the older note");
        } else {
            Test_Check(loser.owner == &whoosh && S_HandleResolve(handles, k2) != NULL,
                       "libultra order: the whoosh keeps the stolen note's age and is taken next");
        }
        S_HandleDestroy(handles);
        S_SynthDestroy(synth);
    }
    puts("mixer_handles ok");
}
