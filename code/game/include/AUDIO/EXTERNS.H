#ifndef AUDIO_EXTERNS_H
#define AUDIO_EXTERNS_H
#include "TYPES.H"
#include "COMMON/OBJRECAT4V6.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "AUDIO/ALSNDP.H"
/* Finds and releases the first occupied nonlocal sound slot with matching value, identifier and flag 0x40, returning its index or -1. */









extern s32 rw_audio_snd_state(void *sound);

static __inline__ void release(SlotCC *slot) {
    AudioSoundPlayerOwnerView *owner = ((AudioSoundPlayerOwnerView *)(slot->owner));
    void *sound;

    slot->active = 1;
    slot->flag = 0;
    if (slot->key != owner->key) {
        sound = owner->sound;
        rw_audio_snd_select(sound, owner->samples[slot->index]);
        if (rw_audio_snd_state(sound) != 0) {
            rw_audio_snd_stop(sound);
        }
        slot->state = -1;
    }
#line 33
}
#endif
