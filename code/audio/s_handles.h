/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef S_HANDLES_H
#define S_HANDLES_H

#include "s_synth.h"

typedef struct MixerHandles MixerHandles;

typedef struct {
    const void *owner;
    uint64_t generation;
} MixerVoiceKey;

/* Reserve physical slots from synth. The table and synth share one owner thread.
 * Pass scaled durations for the original 512-sample handoff and 448-sample fade. */
MixerHandles *S_HandleCreate(MixerSynth *synth, size_t count, size_t delay, size_t fade);
void S_HandleDestroy(MixerHandles *handles);

/* Zero signals allocation failure. A stolen key resolves to NULL immediately.
 * displaced is optional and receives the previous key (or a zero key). */
MixerVoiceKey S_HandleAlloc(MixerHandles *handles, const void *owner, int16_t priority,
                                MixerVoiceKey *displaced);
/* The age a stolen slot carries into the next steal among equal priorities. libultra leaves a stolen physical voice
 * where it stood in its allocation list (synallocvoice.c), so by default the new sound inherits the victim's age and is
 * the next one taken. youngest stamps the new sound as the newest, so a sound just started outlives every older sound
 * of its priority. */
void S_HandleAgeStolenSlots(MixerHandles *handles, bool youngest);
MixerVoice *S_HandleResolve(MixerHandles *handles, MixerVoiceKey key);
MixerVoiceKey S_HandleLookup(MixerHandles *handles, const void *owner);
bool S_HandleSetPriority(MixerHandles *handles, MixerVoiceKey key, int16_t priority);
bool S_HandleFree(MixerHandles *handles, MixerVoiceKey key);
#endif
