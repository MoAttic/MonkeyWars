#include "DATA/OVLTBL/ACTOR_MOTION_CALLBACK_ADDRESSES.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_actor_state_entry_CE570_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_actorStateEntry9_us_rev1, 4, 12)
".long 0x00000003,g_actorStateEntry10_us_rev1,g_actorStateEntry11_us_rev1\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_actorStateEntry9_us_rev1[3] = {
    0x00000003, (unsigned int)g_actorStateEntry10_us_rev1, (unsigned int)g_actorStateEntry11_us_rev1,
};
#endif
#line 8
#endif
