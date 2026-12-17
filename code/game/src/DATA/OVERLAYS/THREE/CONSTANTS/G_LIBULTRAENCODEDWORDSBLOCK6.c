extern char Turret_Anim_ACTIVATE_Address[];

#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CD3C0_unclaimed_CDFEC */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_LibultraEncodedWordsBlock6, 4, 8)
".long 0x801044B8,Turret_Anim_ACTIVATE_Address\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_LibultraEncodedWordsBlock6[2] = {
    0x801044B8, (unsigned int)Turret_Anim_ACTIVATE_Address,
};
#endif
#line 8
#endif
