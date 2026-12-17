#include "DATA/PLAYER_CALLBACKS/PLAYER_EMPTY_ACTION_HOOK_ADDRESSES.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_45_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayFiveLinkRecordLinkWordsBlock11, 4, 8)
".long addrLow_Playerai_NoopShortSequenceWaitFirst_de,addrLow_Playerai_NoopShortSequenceWaitSecond_de\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_overlayFiveLinkRecordLinkWordsBlock11[2] = {
    (unsigned int)addrLow_Playerai_NoopShortSequenceWaitFirst_de, (unsigned int)addrLow_Playerai_NoopShortSequenceWaitSecond_de,
};
#endif
#line 8
#endif
