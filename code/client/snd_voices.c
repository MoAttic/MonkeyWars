/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/snd_voices.h"
/* Cold fields consumed by stop: func_80257360_de.s:147-171 and
 * func_8025B758_de.s:50-78. Constructor makes17 records; stop scans16.
 * Unwritten consumed words retain their original zero BSS values. */
void S_ConstructVoices(S_Voices *voices, S_VoiceOwner *owner) {
    *owner = (S_VoiceOwner){.protected_slot = -1};
    for (int i = 0; i < S_GAME_VOICES; ++i)
        owner->samples[i] = -1;
    *voices = (S_Voices){.owner = owner};
    for (int i = 0; i < S_GAME_VOICE_RECORDS; ++i)
        voices->slots[i] = (S_Voice){.index = i, .used = -1, .owner = owner};
}
static S_VoiceResult stop_slot(S_Voice *slot, const S_VoiceHooks *hooks) {
    slot->stop_requested = 1;
    slot->flag = 0;
    S_VoiceOwner *owner = slot->owner;
    if (!owner)
        return S_VOICES_INVALID_OWNER;
    if (slot->key == owner->shared_key)
        return S_VOICES_OK;
    if (slot->index < 0 || slot->index >= S_GAME_VOICE_RECORDS)
        return S_VOICES_INVALID_OWNER;
    if (!hooks || !hooks->select || !hooks->playing || !hooks->stop)
        return S_VOICES_MISSING_DRIVER;
    hooks->select(hooks->user, owner, owner->samples[slot->index]);
    if (hooks->playing(hooks->user, owner))
        hooks->stop(hooks->user, owner);
    slot->state = -1;
    return S_VOICES_OK;
}
/* Original8025B5F0 scans16; protected slot and exact tag exclude a record. */
S_VoiceResult S_StopVoicesExcept(S_Voices *voices, int key, const S_VoiceHooks *hooks) {
    for (int i = 0; i < S_GAME_VOICES; ++i) {
        S_Voice *slot = &voices->slots[i];
        if (slot->used == -1)
            continue;
        if (!voices->owner)
            return S_VOICES_INVALID_OWNER;
        if (voices->owner->protected_slot == i || (key != -1 && slot->tag == key))
            continue;
        S_VoiceResult result = stop_slot(slot, hooks);
        if (result != S_VOICES_OK)
            return result;
    }
    return S_VOICES_OK;
}
/* Original8025C008 scans17 and selects a bit intersection at record+A4.
 * asm/us-rev1/func_8025C008_de.s:30-75; driver/shared-owner order is common. */
S_VoiceResult S_StopVoicesMasked(S_Voices *voices, uint32_t mask, const S_VoiceHooks *hooks) {
    for (int i = 0; i < S_GAME_VOICE_RECORDS; ++i) {
        S_Voice *slot = &voices->slots[i];
        if (slot->used == -1)
            continue;
        if (!voices->owner)
            return S_VOICES_INVALID_OWNER;
        if (voices->owner->protected_slot == i || !(slot->mask & mask))
            continue;
        S_VoiceResult result = stop_slot(slot, hooks);
        if (result != S_VOICES_OK)
            return result;
    }
    return S_VOICES_OK;
}

void S_ResetVoiceFlags(S_Voices *voices) {
    for (int i = 0; i < S_GAME_VOICE_RECORDS; ++i)
        voices->slots[i].flag = 0;
}
