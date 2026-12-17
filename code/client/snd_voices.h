/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SND_VOICES_H
#define SND_VOICES_H
#include <stdbool.h>
#include <stdint.h>
enum { S_GAME_VOICES = 16, S_GAME_VOICE_RECORDS = 17 };
typedef struct {
    int16_t protected_slot, samples[S_GAME_VOICE_RECORDS];
    int32_t shared_key;
} S_VoiceOwner;
typedef struct {
    int32_t index, state, used, key, tag, stop_requested, flag;
    uint32_t mask;
    S_VoiceOwner *owner;
} S_Voice;
typedef struct {
    S_VoiceOwner *owner;
    S_Voice slots[S_GAME_VOICE_RECORDS];
} S_Voices;
typedef struct {
    void *user;
    void (*select)(void *user, S_VoiceOwner *owner, int16_t sample);
    bool (*playing)(void *user, S_VoiceOwner *owner);
    void (*stop)(void *user, S_VoiceOwner *owner);
} S_VoiceHooks;
typedef enum { S_VOICES_OK, S_VOICES_INVALID_OWNER, S_VOICES_MISSING_DRIVER } S_VoiceResult;
void S_ConstructVoices(S_Voices *voices, S_VoiceOwner *owner);
/* Original8025E468 -> 80258EF4 -> 8025BB3C includes all17 records. */
void S_ResetVoiceFlags(S_Voices *voices);
S_VoiceResult S_StopVoicesMasked(S_Voices *voices, uint32_t mask, const S_VoiceHooks *hooks);
S_VoiceResult S_StopVoicesExcept(S_Voices *voices, int key, const S_VoiceHooks *hooks);
#endif
