/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/snd_voices.h"
#include "../test_check.h"
#include <string.h>
typedef struct {
    char calls[8];
    size_t count;
    int16_t sample;
} Trace;
static void select_sample(void *u, S_VoiceOwner *o, int16_t sample) {
    (void)o;
    Trace *t = u;
    Test_Check(sample == t->sample, "indexed sample");
    t->calls[t->count++] = 'S';
}
static bool playing(void *u, S_VoiceOwner *o) {
    (void)o;
    Trace *t = u;
    t->calls[t->count++] = 'Q';
    return true;
}
static void stop(void *u, S_VoiceOwner *o) {
    (void)o;
    Trace *t = u;
    t->calls[t->count++] = 'X';
}
int main(void) {
    S_Voices v;
    S_VoiceOwner o;
    S_ConstructVoices(&v, &o);
    Test_Check(S_StopVoicesMasked(&v, 0x1000, NULL) == S_VOICES_OK,
               "cold unused voices require no driver");
    o.protected_slot = 1;
    o.shared_key = 11;
    o.samples[4] = 23;
    for (int i = 0; i < S_GAME_VOICE_RECORDS; ++i)
        v.slots[i] = (S_Voice){.index = i,
                               .used = (i == 0 || (i >= 5 && i < 16)) ? -1 : 1,
                               .state = 7,
                               .key = i == 4 ? 12 : 11,
                               .mask = i == 2 ? 2 : 0x1000,
                               .flag = 9,
                               .owner = &o};
    Trace t = {.sample = 23};
    S_VoiceHooks h = {&t, select_sample, playing, stop};
    Test_Check(S_StopVoicesMasked(&v, 0x1000, &h) == S_VOICES_OK && t.count == 3 &&
                   memcmp(t.calls, "SQX", 3) == 0,
               "only selected nonshared voice needs the driver");
    for (int i = 0; i < S_GAME_VOICE_RECORDS; ++i) {
        bool selected = i == 3 || i == 4 || i == 16;
        Test_Check(v.slots[i].stop_requested == (selected ? 1 : 0) &&
                       v.slots[i].flag == (selected ? 0 : 9) &&
                       v.slots[i].state == (i == 4 ? -1 : 7),
                   "original selection includes17th slot, skips unused/protected/unmasked");
    }
    v.slots[16].key = 12;
    o.samples[16] = 29;
    t.count = 0;
    t.sample = 29;
    v.slots[4].used = -1;
    Test_Check(S_StopVoicesMasked(&v, 0x1000, &h) == S_VOICES_OK && t.count == 3 &&
                   v.slots[16].state == -1,
               "17th record indexes its own sample without narrowing to16");
    v.slots[16].state = 7;
    t.count = 0;
    Test_Check(S_StopVoicesMasked(&v, 0, NULL) == S_VOICES_OK && v.slots[16].state == 7,
               "zero mask stops no records");
    Test_Check(S_StopVoicesMasked(&v, 0x1000, NULL) == S_VOICES_MISSING_DRIVER &&
                   v.slots[16].state == 7,
               "unimplemented live driver remains explicit after mark fields");
    return 0;
}
