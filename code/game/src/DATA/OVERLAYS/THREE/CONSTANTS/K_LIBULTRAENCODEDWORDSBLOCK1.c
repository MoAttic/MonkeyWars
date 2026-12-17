extern char Turret_Construct_Address[];
extern char Turret_Setup_Address[];
extern char Turret_LinkEffect_MakeVisible_Address[];
extern char Turret_LinkEffect_Activate_Address[];

#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(k_LibultraEncodedWordsBlock1, 4, 60)
".long 0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,Turret_Construct_Address\n"
".long Turret_Setup_Address,0x00000000,0x00000000,Turret_LinkEffect_Activate_Address,0x00000000,Turret_LinkEffect_MakeVisible_Address,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 7
unsigned int k_LibultraEncodedWordsBlock1[15] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, (unsigned int)Turret_Construct_Address,
    (unsigned int)Turret_Setup_Address, 0x00000000, 0x00000000, (unsigned int)Turret_LinkEffect_Activate_Address, 0x00000000, (unsigned int)Turret_LinkEffect_MakeVisible_Address, 0x00000000,
};
#endif
#line 11
#endif
