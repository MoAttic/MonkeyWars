/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/snd_voices.h"
#include "../test_check.h"
#include <string.h>
typedef struct {
    char calls[8];
    unsigned n;
    bool playing;
    int16_t sample;
} Trace;
static void select_sample(void *u, S_VoiceOwner *o, int16_t sample) {
    Trace *t = u;
    (void)o;
    Test_Check(sample == t->sample, "original indexed sample handle");
    t->calls[t->n++] = 'S';
}
static bool playing(void *u, S_VoiceOwner *o) {
    Trace *t = u;
    (void)o;
    t->calls[t->n++] = 'Q';
    return t->playing;
}
static void stop(void *u, S_VoiceOwner *o) {
    Trace *t = u;
    (void)o;
    t->calls[t->n++] = 'X';
}
int main(void) {
    S_Voices v;
    S_VoiceOwner o;
    S_ConstructVoices(&v, &o);
    for (int i = 0; i < 17; ++i)
        Test_Check(v.slots[i].index == i && v.slots[i].used == -1 && v.slots[i].owner == &o,
                   "17 original initialized records");
    Test_Check(o.protected_slot == -1 && o.shared_key == 0 && o.samples[15] == -1,
               "original owner cold values");
    Test_Check(S_StopVoicesExcept(&v, -1, 0) == S_VOICES_OK,
               "unused cold slots need no sound driver");
    for (int i = 0; i < 5; ++i)
        v.slots[i] = (S_Voice){
            .index = i, .used = 1, .state = 7, .key = 11, .tag = 42, .flag = 9, .owner = &o};
    v.slots[0].used = -1;
    o.protected_slot = 1;
    v.slots[3].tag = 7;
    v.slots[3].key = 0; // same owner key: mark only
    v.slots[4].tag = 7;
    v.slots[16] = (S_Voice){.used = 1}; // reserved record must never be scanned
    Trace t = {.playing = true, .sample = 23};
    o.samples[4] = 23;
    S_VoiceHooks h = {&t, select_sample, playing, stop};
    Test_Check(S_StopVoicesExcept(&v, 42, &h) == S_VOICES_OK && t.n == 3 &&
                   memcmp(t.calls, "SQX", 3) == 0,
               "selected live voice uses select/query/stop");
    for (int i = 0; i < 3; ++i)
        Test_Check(v.slots[i].flag == 9 && !v.slots[i].stop_requested,
                   "unused/protected/matching-tag survive");
    Test_Check(v.slots[3].stop_requested == 1 && v.slots[3].flag == 0 && v.slots[3].state == 7,
               "shared key retains voice state after flags");
    Test_Check(v.slots[4].state == -1 && v.slots[4].used == 1 && v.slots[16].state == 0,
               "stop changes state only; reserved slot untouched");
    t.n = 0;
    t.playing = false;
    v.slots[4].state = 7;
    Test_Check(S_StopVoicesExcept(&v, 42, &h) == S_VOICES_OK && t.n == 2 &&
                   memcmp(t.calls, "SQ", 2) == 0 && v.slots[4].state == -1,
               "idle selected sound skips stop but resets state");
    Test_Check(S_StopVoicesExcept(&v, -1, 0) == S_VOICES_MISSING_DRIVER &&
                   v.slots[2].stop_requested == 1,
               "wildcard targets formerly preserved tag and fails at unported driver");
    S_Voices before = v;
    for (int i = 0; i < S_GAME_VOICE_RECORDS; ++i)
        v.slots[i].flag = 100 + i;
    S_ResetVoiceFlags(&v);
    for (int i = 0; i < S_GAME_VOICE_RECORDS; ++i) {
        Test_Check(v.slots[i].flag == 0, "reset includes every voice and reserved slot");
        before.slots[i].flag = 0;
        Test_Check(memcmp(&v.slots[i], &before.slots[i], sizeof(S_Voice)) == 0,
                   "flag reset retains all other voice fields and ownership");
    }
    Test_Check(v.owner == before.owner, "voice reset retains header owner");
    return 0;
}
