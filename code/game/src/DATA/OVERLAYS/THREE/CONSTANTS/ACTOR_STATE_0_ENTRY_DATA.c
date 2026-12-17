extern char Action_ClearBreakableState_Address[];

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_actor_state_entry_CE0E4_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_actorState0EntryWords, 4, 12)
".long 0x00000000,Action_ClearBreakableState_Address,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_actorState0EntryWords[3] = {
    0x00000000, (unsigned int)Action_ClearBreakableState_Address, 0x00000000,
};
#endif
#line 8
#endif
