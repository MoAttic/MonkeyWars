#if defined(VERSION_US_REV1)
extern char Turret_Code_FIRE_Address[];
/* ROM-grounded data: src/rw_actor_state_entry_CE040_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_actorState63EntryWords, 4, 12)
".long 0x0000003F,0x00000000,Turret_Code_FIRE_Address\n"
N64C_ASM_DATA_END);
#else
#line 4
unsigned int g_actorState63EntryWords[3] = {
    0x0000003F, 0x00000000, (unsigned int)Turret_Code_FIRE_Address,
};
#endif
#line 7
#endif
