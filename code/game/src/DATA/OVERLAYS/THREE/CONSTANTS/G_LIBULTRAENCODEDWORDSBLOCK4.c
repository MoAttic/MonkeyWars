#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_actor_state_entry_CE060_us_rev1.c */
extern char Turret_Setup_DEATH_Address[];
extern char Turret_Code_DEATH_Address[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_LibultraEncodedWordsBlock4, 4, 12)
".long 0x00000040,Turret_Setup_DEATH_Address,Turret_Code_DEATH_Address\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_LibultraEncodedWordsBlock4[3] = {
    0x00000040, (unsigned int)Turret_Setup_DEATH_Address, (unsigned int)Turret_Code_DEATH_Address,
};
#endif
#line 8
#endif
