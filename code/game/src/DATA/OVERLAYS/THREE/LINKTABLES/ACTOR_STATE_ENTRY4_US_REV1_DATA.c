#include "DATA/OVLTBL/ACTOR_STATE_ENTRY4_US_REV1_DATA.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_actor_state_entry_CE590_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_actorStateEntry4_us_rev1, 4, 12)
".long 0x00000004,0x00000000,g_actorStateEntry5_us_rev1\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_actorStateEntry4_us_rev1[3] = {
    0x00000004, 0x00000000, (unsigned int)g_actorStateEntry5_us_rev1,
};
#endif
#line 8
#endif
