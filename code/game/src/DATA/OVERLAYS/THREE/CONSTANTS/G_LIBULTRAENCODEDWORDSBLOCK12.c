#if defined(VERSION_US_REV1)
unsigned int g_LibultraEncodedWordsBlock12[3] = {
    0x00000000, 0x00000005, 0x00000000,
};

extern char Turret_Code_ACTIVATE_Address[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_LibultraEncodedWordsBlock11, 4, 12)
".long 0x00000001,0x00000000,Turret_Code_ACTIVATE_Address\n"
N64C_ASM_DATA_END);
#else
#line 7
unsigned int g_LibultraEncodedWordsBlock11[3] = {
    0x00000001, 0x00000000, (unsigned int)Turret_Code_ACTIVATE_Address,
};
#endif
#line 10
#endif
