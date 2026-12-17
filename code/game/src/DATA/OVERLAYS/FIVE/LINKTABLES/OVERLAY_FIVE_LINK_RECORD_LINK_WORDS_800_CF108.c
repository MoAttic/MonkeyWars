#include "DATA/OVLTBL/G_OVERLAYFIVELINKRECORDLINKWORDSBLOCK7.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_41_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayFiveLinkRecordLinkWordsBlock7, 4, 8)
".long g_playerStateCallbacks41FirstTargetUsRev1,g_playerStateCallbacks41SecondTargetUsRev1\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_overlayFiveLinkRecordLinkWordsBlock7[2] = {
    (unsigned int)g_playerStateCallbacks41FirstTargetUsRev1, (unsigned int)g_playerStateCallbacks41SecondTargetUsRev1,
};
#endif
#line 8
#endif
