#include "DATA/PLAYER_CALLBACKS/OVERLAY_FIVE_LINK_RECORD_ROM_LINK_TARGETS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_36_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayFiveLinkRecordLinkWordsBlock2, 4, 8)
".long addrLow_Playerai_ClearPlayerWeaponLock,addrLow_Playerai_EnterMovingSequenceState\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_overlayFiveLinkRecordLinkWordsBlock2[2] = {
    (unsigned int)addrLow_Playerai_ClearPlayerWeaponLock, (unsigned int)addrLow_Playerai_EnterMovingSequenceState,
};
#endif
#line 8
#endif
