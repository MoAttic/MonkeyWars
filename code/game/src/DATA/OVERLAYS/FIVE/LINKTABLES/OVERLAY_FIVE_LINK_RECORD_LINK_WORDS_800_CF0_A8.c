#include "DATA/PLAYER_CALLBACKS/PLAYER_SEQUENCE_CALLBACK_ADDRESSES.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_37_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayFiveLinkRecordLinkWordsBlock3, 4, 8)
".long g_overlayFiveLinkRecordRomLinkTarget_ResetPlayerWeaponLock,g_overlayFiveLinkRecordRomLinkTarget_EnterStoppedSequenceState\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_overlayFiveLinkRecordLinkWordsBlock3[2] = {
    (unsigned int)g_overlayFiveLinkRecordRomLinkTarget_ResetPlayerWeaponLock, (unsigned int)g_overlayFiveLinkRecordRomLinkTarget_EnterStoppedSequenceState,
};
#endif
#line 8
#endif
