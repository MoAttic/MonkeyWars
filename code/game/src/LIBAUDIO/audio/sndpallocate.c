#define LIBAUDIO_HIDE_Seqplayer_ProcessSequenceEvents_Address
#include "LIBAUDIO/libaudio.h"

/* sndpallocate.c */
ALSndId alSndpAllocate(ALSndPlayer *pool, ALSound *owner) {
    s32 count = ((SoundPlayerSlotPool *)pool)->count;
#if __SIZEOF_POINTER__ > 4
    SoundPlayerSlot *slots = GUEST_GET(((SoundPlayerSlotPool *)pool)->slots, SoundPlayerSlot *);
#else
#line 7
    SoundPlayerSlot *slots = ((SoundPlayerSlotPool *)pool)->slots;
#endif
#line 8

    if (count > 0) {
        s16 i = 0;
        s16 state = 5;
        f32 value = g_soundPlayerSlotInitialValue;
        u8 flags = 0x40;
        do {
        s16 index = i;
#if __SIZEOF_POINTER__ > 4
        SoundPlayerSlot *slot = (SoundPlayerSlot *)(index * sizeof(*slots) + GUEST_WORD(u32, slots));
#else
#line 16
        SoundPlayerSlot *slot = (SoundPlayerSlot *)(index * sizeof(*slots) + (u32)slots);
#endif
#line 17
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(slot->owner)== 0) {
#else
#line 17
        if (slot->owner == 0) {
#endif
#line 18
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(slot->owner, owner);
#else
#line 18
            slot->owner = owner;
#endif
#line 19
            slot->state = state;
            slot->timer = 0;
            slot->value = value;
            slot->flags = flags;
            slot->extra = 0;
            slot->amount = ((((ALSound *)(owner))->sampleVolume * 0x7FFF) / 127);
            return index;
        }
        i++;
        } while ((s16)i < ((SoundPlayerSlotPool *)pool)->count);
    }
    return -1;
}

/* ROM-grounded data: src/g_alSndpAllocateConstantWords_Sndplayer.c */
const float g_alSndpAllocateConstantWords[1] = {
    1.0f,
};

#if defined(VERSION_EU_X)
unsigned int k_sndpAllocatePackedHalfwords[3] = {
    0xFFFF0000, 0x06A503E8, 0x06A601F4,
};
#endif

#if defined(VERSION_EU)
extern char g_Playerai_ApplyLinkedProjectileStatusAddressEu[];
void *k_sndpAllocateProjectileStatusCaseAddresses[3] = {
    (void *)(g_Playerai_ApplyLinkedProjectileStatusAddressEu + 2276), (void *)(g_Playerai_ApplyLinkedProjectileStatusAddressEu + 2344), (void *)(g_Playerai_ApplyLinkedProjectileStatusAddressEu + 2276),
};
#endif

#if defined(VERSION_DE)
extern char Seqplayer_ProcessSequenceEvents_Address[];
void *k_sndpAllocateSequenceEventCaseAddresses[3] = {
    (void *)(Seqplayer_ProcessSequenceEvents_Address + 9140), (void *)(Seqplayer_ProcessSequenceEvents_Address + 9252), (void *)(Seqplayer_ProcessSequenceEvents_Address + 9484),
};
#endif

/* SNDPLAYER.CPP */
#if defined(VERSION_US)
char s_SndplayerCCameraPoolText[12] =
    "\015CCameraPool";
#endif
