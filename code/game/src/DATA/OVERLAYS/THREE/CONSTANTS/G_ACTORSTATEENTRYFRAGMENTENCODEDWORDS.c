#include <stdint.h>
#include "DATA/ACTION_CALLBACKS/DEVICE_SPAWN_AND_MOTION_ROM_ENTRIES.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CD4C4_unclaimed_CE0F0_unclaimed_CE104_unclaimed_CE10C_unclaimed_CE124_unclaimed_CE130_unclaimed_CE144_unclaimed_CE148_unclaimed_CE1F8_unclaimed_CE210_unclaimed_CE21C_unclaimed_CE230_unclaimed_CE234_unclaimed_CE29C_unclaimed_CE2B0_unclaimed_CE2B4_unclaimed_CE2D0_unclaimed_CE2D4_unclaimed_CE2F0_unclaimed_CE2F4_unclaimed_CE3C8_unclaimed_CE3DC_unclaimed_CE3E0_unclaimed_CE3FC_unclaimed_CE400 */
#line 5
uintptr_t g_ActorStateEntryFragmentEncodedWords[24] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, (uintptr_t)SpawnAI_InitializeActorDispatch,
    (uintptr_t)SpawnAI_InitializeActionDelay, 0x00000000, 0x00000000, (uintptr_t)MovingAI_SetActorStateActive, (uintptr_t)MovingAI_EnableTriggerActor, (uintptr_t)MovingAI_ClearActorStateActive, (uintptr_t)MovingAI_DisableTriggerActor, 0x41D70A3E,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
};
#line 10

/* ROM-grounded data: src/rw_actor_state_entry_CE460_us_rev1.c */
#line 12
uintptr_t g_overlayThreeActorStateEntryFragment6[3] = {
    0x00000000, 0x00000000, (uintptr_t)MovingAI_DeviceHealthNoOp,
};
#line 15
#endif
