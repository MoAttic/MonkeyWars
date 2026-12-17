#ifndef AUDIO_EXTERNS_H
#define AUDIO_EXTERNS_H
#include "TYPES.H"
#include "COMMON/OBJRECAT4V6.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "AUDIO/ALSNDP.H"
/* Finds and releases the first occupied nonlocal sound slot with matching value, identifier and flag 0x40, returning its index or -1. */









extern s32 alSndpGetState(void *sound);

static __inline__ void release(SlotCC *slot) {
#if __SIZEOF_POINTER__ > 4
    AudioSoundPlayerOwnerView *owner = GUEST_GET(slot->owner, AudioSoundPlayerOwnerView *);
    void *sound;

    slot->active = 1;
    slot->flag = 0;
    if (slot->key != owner->key) {
        sound = owner->sound;
        alSndpSetSound(sound, owner->samples[slot->index]);
        if (alSndpGetState(sound) != 0) {
            alSndpStop(sound);
        }
        slot->state = -1;
    }
#else
#line 20
    AudioSoundPlayerOwnerView *owner = slot->owner;
    void *sound;

    slot->active = 1;
    slot->flag = 0;
    if (slot->key != owner->key) {
        sound = owner->sound;
        alSndpSetSound(sound, owner->samples[slot->index]);
        if (alSndpGetState(sound) != 0) {
            alSndpStop(sound);
        }
        slot->state = -1;
    }
#endif
#line 33
}
#endif
