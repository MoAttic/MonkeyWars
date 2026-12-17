/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef MIXER_HANDLES_H
#define MIXER_HANDLES_H

#include "mixer_voice.h"

typedef struct MixerHandles MixerHandles;

typedef struct {
    const void *owner;
    uint64_t generation;
} MixerVoiceKey;

/* Reserve physical slots from synth. The table and synth share one owner thread.
 * Pass scaled durations for the original 512-sample handoff and 448-sample fade. */
MixerHandles *mixer_handles_create(MixerSynth *synth, size_t count, size_t delay, size_t fade);
void mixer_handles_destroy(MixerHandles *handles);

/* Zero signals allocation failure. A stolen key resolves to NULL immediately.
 * displaced is optional and receives the previous key (or a zero key). */
MixerVoiceKey mixer_handles_alloc(MixerHandles *handles, const void *owner, int16_t priority,
                                MixerVoiceKey *displaced);
/* The age a stolen slot carries into the next steal among equal priorities. libultra leaves a stolen physical voice
 * where it stood in its allocation list (synallocvoice.c), so by default the new sound inherits the victim's age and is
 * the next one taken. youngest stamps the new sound as the newest, so a sound just started outlives every older sound
 * of its priority. */
void mixer_handles_age_stolen_slots(MixerHandles *handles, bool youngest);
MixerVoice *mixer_handles_resolve(MixerHandles *handles, MixerVoiceKey key);
MixerVoiceKey mixer_handles_lookup(MixerHandles *handles, const void *owner);
bool mixer_handles_set_priority(MixerHandles *handles, MixerVoiceKey key, int16_t priority);
bool mixer_handles_free(MixerHandles *handles, MixerVoiceKey key);
#endif
