/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "s_handles.h"
#include <stdlib.h>

typedef struct {
    MixerVoice *voice;
    MixerVoiceKey key;
    int16_t priority;
    uint64_t age;
} Slot;

struct MixerHandles {
    MixerSynth *synth;
    Slot *slots;
    size_t count, delay, fade;
    uint64_t serial;
    bool stolen_is_youngest;
};

MixerHandles *S_HandleCreate(MixerSynth *synth, size_t count, size_t delay, size_t fade)
{
    if (!synth || !count || fade > delay) return NULL;
    MixerHandles *handles = calloc(1, sizeof *handles);
    if (!handles) return NULL;
    handles->slots = calloc(count, sizeof *handles->slots);
    if (!handles->slots) {
        free(handles);
        return NULL;
    }
    handles->synth = synth;
    handles->delay = delay;
    handles->fade = fade;
    while (handles->count < count) {
        MixerVoice *voice = S_SynthVoiceAlloc(synth);
        if (!voice) {
            S_HandleDestroy(handles);
            return NULL;
        }
        handles->slots[handles->count++].voice = voice;
    }
    return handles;
}

void S_HandleDestroy(MixerHandles *handles)
{
    if (!handles) return;
    for (size_t i = 0; i < handles->count; ++i) S_SynthVoiceFree(handles->slots[i].voice);
    free(handles->slots);
    free(handles);
}

static Slot *find(MixerHandles *handles, const void *owner)
{
    if (!owner) return NULL;
    for (size_t i = 0; i < handles->count; ++i)
        if (handles->slots[i].key.owner == owner) return &handles->slots[i];
    return NULL;
}

MixerVoiceKey S_HandleLookup(MixerHandles *handles, const void *owner)
{
    Slot *slot = find(handles, owner);
    return slot ? slot->key : (MixerVoiceKey){0};
}

static Slot *resolve(MixerHandles *handles, MixerVoiceKey key)
{
    Slot *slot = find(handles, key.owner);
    return slot && slot->key.generation == key.generation ? slot : NULL;
}

MixerVoice *S_HandleResolve(MixerHandles *handles, MixerVoiceKey key)
{
    Slot *slot = resolve(handles, key);
    return slot ? slot->voice : NULL;
}

MixerVoiceKey S_HandleAlloc(MixerHandles *handles, const void *owner, int16_t priority,
                                MixerVoiceKey *displaced)
{
    if (displaced) *displaced = (MixerVoiceKey){0};
    if (!owner || find(handles, owner) || handles->serial == UINT64_MAX)
        return (MixerVoiceKey){0};

    Slot *chosen = NULL;
    for (size_t i = 0; i < handles->count; ++i) {
        Slot *slot = &handles->slots[i];
        if (S_SynthVoicePending(slot->voice)) continue;
        if (!slot->key.owner) {
            chosen = slot;
            break;
        }
        if (slot->priority <= priority &&
            (!chosen || slot->priority < chosen->priority ||
             (slot->priority == chosen->priority && slot->age < chosen->age)))
            chosen = slot;
    }
    if (!chosen) return (MixerVoiceKey){0};

    ++handles->serial;
    if (chosen->key.owner) {
        if (displaced) *displaced = chosen->key;
        S_SynthVoiceReplace(handles->synth, chosen->voice, handles->delay, handles->fade);
        if (handles->stolen_is_youngest) chosen->age = handles->serial;
    } else {
        chosen->age = handles->serial;
    }
    chosen->key = (MixerVoiceKey){owner, handles->serial};
    chosen->priority = priority;
    return chosen->key;
}

void S_HandleAgeStolenSlots(MixerHandles *handles, bool youngest)
{
    if (handles) handles->stolen_is_youngest = youngest;
}

bool S_HandleSetPriority(MixerHandles *handles, MixerVoiceKey key, int16_t priority)
{
    Slot *slot = resolve(handles, key);
    if (!slot) return false;
    slot->priority = priority;
    return true;
}

bool S_HandleFree(MixerHandles *handles, MixerVoiceKey key)
{
    Slot *slot = resolve(handles, key);
    if (!slot) return false;
    S_SynthVoiceStop(slot->voice);
    slot->key = (MixerVoiceKey){0};
    return true;
}
