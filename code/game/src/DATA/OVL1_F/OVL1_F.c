#include "DATA/OVL1_F/WEAPON_CHARGE_CALLBACK_ADDRESS.H"
#include "DATA/OVL1_F/g_overlayOneFLinkRecordConstantWords_Ovl1F.H"
#include "DATA/OVL1_F/g_overlayOneFLinkRecordLinkWordsBlock3_Ovl1F.H"
#include "DATA/OVL1_F/g_overlayOneFLinkRecordLinkWordsBlock4_Ovl1F.H"
#include "DATA/OVL1_F/g_overlayOneFLinkRecordLinkWordsBlock5_Ovl1F.H"
#include "DATA/OVL1_F/g_overlayOneFLinkRecordLinkWordsBlock7_Ovl1F.H"
#include "DATA/OVL1_F/WEAPON_UPDATE_HELD_FIRE_CALLBACK_ADDRESS.H"
#include "DATA/OVL1_F/g_overlayOneFLinkRecordConstantWordsBlock10_Ovl1F.H"
#include "DATA/OVL1_F/g_overlayOneFLinkRecordLinkWordsBlock11_Ovl1F.H"
#include "DATA/OVL1_F/g_overlayOneFLinkRecordConstantWordsBlock13_Ovl1F.H"
#include "DATA/OVL1_F/g_overlayOneFLinkRecordLinkWordsBlock13_Ovl1F.H"
#include "DATA/OVL1_F/g_overlayOneFLinkRecordConstantWordsBlock19_Ovl1F.H"

/* g_overlayOneFLinkRecordAddressWords_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
extern char g_weaponFireStateCallbackTable[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_overlayOneFLinkRecordAddressWords[8] = {
    { 0x800CF298u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u },
};
#else
#line 17
void * g_overlayOneFLinkRecordAddressWords[8] = {
    (void *)&g_weaponFireStateCallbackTable, 0, 0, 0,
    0, 0, 0, 0,
};
#endif
#endif

/* WEAPON_CHARGE_CALLBACK_ADDRESS.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_entry_D01E0_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayOneFLinkRecordLinkWords, 4, 8)
".long 0x00000002,addrLow_Weapon_ReleaseLinkedActorHandlesEntryVariant2\n"
N64C_ASM_DATA_END);
#else
#line 26
unsigned int g_overlayOneFLinkRecordLinkWords[2] = {
    0x00000002, (unsigned int)addrLow_Weapon_ReleaseLinkedActorHandlesEntryVariant2,
};
#endif
#line 29
#endif

/* g_overlayOneFLinkRecordConstantWords_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF5C0_unclaimed_D01E8 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayOneFLinkRecordLinkWordsBlock1, 4, 8)
".long addrLow_Weaponai_ToggleFiringModeWithAmmoCheck,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 34
unsigned int g_overlayOneFLinkRecordLinkWordsBlock1[2] = {
    (unsigned int)addrLow_Weaponai_ToggleFiringModeWithAmmoCheck, 0x00000000,
};
#endif
#line 37

unsigned int g_overlayOneFLinkRecordConstantWords[4] = {
    0x00004E84, 0x3F800000, 0x00000000, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordConstantWordsBlock1_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_entry_D0200_us_rev1.c */
unsigned int g_overlayOneFLinkRecordConstantWordsBlock1[2] = {
    0x00000003, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordLinkWordsBlock2_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF5C0_unclaimed_D01E8_unclaimed_D0200_unclaimed_D0208 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayOneFLinkRecordLinkWordsBlock2, 4, 8)
".long addrLow_Weaponai_ToggleFiringModeWithAmmoCheck,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 54
unsigned int g_overlayOneFLinkRecordLinkWordsBlock2[2] = {
    (unsigned int)addrLow_Weaponai_ToggleFiringModeWithAmmoCheck, 0x00000000,
};
#endif
#line 57
#endif

/* g_overlayOneFLinkRecordConstantWordsBlock2_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_resource_animation_D0210_us_rev1.c */
unsigned int g_overlayOneFLinkRecordConstantWordsBlock2[4] = {
    0x00004E84, 0x3F800000, 0x00000000, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordLinkWordsBlock3_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_entry_D0220_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayOneFLinkRecordLinkWordsBlock3, 4, 8)
".long 0x00000004,addrLow_Weapon_EnterChargeStateWithCues\n"
N64C_ASM_DATA_END);
#else
#line 70
unsigned int g_overlayOneFLinkRecordLinkWordsBlock3[2] = {
    0x00000004, (unsigned int)addrLow_Weapon_EnterChargeStateWithCues,
};
#endif
#line 73
#endif

/* g_overlayOneFLinkRecordLinkWordsBlock4_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF5C0_unclaimed_D01E8_unclaimed_D0200_unclaimed_D0208_unclaimed_D0220_unclaimed_D0228 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayOneFLinkRecordLinkWordsBlock4, 4, 8)
".long addrLow_Weaponai_UpdateSpinAndRepeatCue,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 78
unsigned int g_overlayOneFLinkRecordLinkWordsBlock4[2] = {
    (unsigned int)addrLow_Weaponai_UpdateSpinAndRepeatCue, 0x00000000,
};
#endif
#line 81
#endif

/* g_overlayOneFLinkRecordConstantWordsBlock3_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_resource_animation_D0230_us_rev1.c */
unsigned int g_overlayOneFLinkRecordConstantWordsBlock3[4] = {
    0x00004EE8, 0x3F800000, 0x00000003, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordSentinelWords_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_end_D0240_us_rev1.c */
unsigned int g_overlayOneFLinkRecordSentinelWords[1] = {
    0xFFFFFFFF,
};
#endif

/* g_overlayOneFLinkRecordAddressWordsBlock1_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
extern char g_weaponFireStateCallbackTable[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_overlayOneFLinkRecordAddressWordsBlock1[15] = {
    { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0x800CF298u },
    { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u },
};
#else
#line 167
void * g_overlayOneFLinkRecordAddressWordsBlock1[15] = {
    0, 0, 0, 0,
    0, 0, 0, (void *)&g_weaponFireStateCallbackTable,
    0, 0, 0, 0,
    0, 0, 0,
};
#endif
#endif

/* g_overlayOneFLinkRecordConstantWordsBlock4_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_entry_D0280_us_rev1.c */
unsigned int g_overlayOneFLinkRecordConstantWordsBlock4[2] = {
    0x00000002, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordLinkWordsBlock5_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF5C0_unclaimed_D01E8_unclaimed_D0200_unclaimed_D0208_unclaimed_D0220_unclaimed_D0228_unclaimed_D0240_unclaimed_D0244_unclaimed_D0288 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayOneFLinkRecordLinkWordsBlock5, 4, 8)
".long addrLow_Weaponai_UpdateAnimatedFiringMode,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 121
unsigned int g_overlayOneFLinkRecordLinkWordsBlock5[2] = {
    (unsigned int)addrLow_Weaponai_UpdateAnimatedFiringMode, 0x00000000,
};
#endif
#line 124
#endif

/* g_overlayOneFLinkRecordConstantWordsBlock5_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_resource_animation_D0290_us_rev1.c */
unsigned int g_overlayOneFLinkRecordConstantWordsBlock5[4] = {
    0x00004E84, 0x3F800000, 0x00000000, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordConstantWordsBlock6_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_entry_D02A0_us_rev1.c */
unsigned int g_overlayOneFLinkRecordConstantWordsBlock6[2] = {
    0x00000003, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordLinkWordsBlock6_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF5C0_unclaimed_D01E8_unclaimed_D0200_unclaimed_D0208_unclaimed_D0220_unclaimed_D0228_unclaimed_D0240_unclaimed_D0244_unclaimed_D0288_unclaimed_D02A0_unclaimed_D02A8 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayOneFLinkRecordLinkWordsBlock6, 4, 8)
".long addrLow_Weaponai_UpdateAnimatedFiringMode,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 145
unsigned int g_overlayOneFLinkRecordLinkWordsBlock6[2] = {
    (unsigned int)addrLow_Weaponai_UpdateAnimatedFiringMode, 0x00000000,
};
#endif
#line 148
#endif

/* g_overlayOneFLinkRecordConstantWordsBlock7_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_resource_animation_D02B0_us_rev1.c */
unsigned int g_overlayOneFLinkRecordConstantWordsBlock7[4] = {
    0x00004E8E, 0x3F800000, 0x00000000, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordSentinelWordsBlock1_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_end_D02C0_us_rev1.c */
unsigned int g_overlayOneFLinkRecordSentinelWordsBlock1[1] = {
    0xFFFFFFFF,
};
#endif

/* g_overlayOneFLinkRecordAddressWordsBlock2_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
extern char g_weaponFireStateCallbackTable[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_overlayOneFLinkRecordAddressWordsBlock2[15] = {
    { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0x800CF298u },
    { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u },
};
#else
#line 260
void * g_overlayOneFLinkRecordAddressWordsBlock2[15] = {
    0, 0, 0, 0,
    0, 0, 0, (void *)&g_weaponFireStateCallbackTable,
    0, 0, 0, 0,
    0, 0, 0,
};
#endif
#endif

/* g_overlayOneFLinkRecordLinkWordsBlock7_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_entry_D0300_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayOneFLinkRecordLinkWordsBlock7, 4, 8)
".long 0x00000008,addrLow_Weapon_SetDelayAndRequestStateEight\n"
N64C_ASM_DATA_END);
#else
#line 180
unsigned int g_overlayOneFLinkRecordLinkWordsBlock7[2] = {
    0x00000008, (unsigned int)addrLow_Weapon_SetDelayAndRequestStateEight,
};
#endif
#line 183
#endif

/* WEAPON_UPDATE_HELD_FIRE_CALLBACK_ADDRESS.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF5C0_unclaimed_D01E8_unclaimed_D0200_unclaimed_D0208_unclaimed_D0220_unclaimed_D0228_unclaimed_D0240_unclaimed_D0244_unclaimed_D0288_unclaimed_D02A0_unclaimed_D02A8_unclaimed_D02C0_unclaimed_D02C4_unclaimed_D0308 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayOneFLinkRecordLinkWordsBlock8, 4, 12)
".long addrLow_Weaponai_UpdateHeldFire,0x00000000,0x800CF258\n"
N64C_ASM_DATA_END);
#else
#line 188
unsigned int g_overlayOneFLinkRecordLinkWordsBlock8[3] = {
    (unsigned int)addrLow_Weaponai_UpdateHeldFire, 0x00000000, 0x800CF258,
};
#endif
#line 191
#endif

/* g_overlayOneFLinkRecordConstantWordsBlock8_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_animation_D0314_us_rev1.c */
unsigned int g_overlayOneFLinkRecordConstantWordsBlock8[3] = {
    0x3F800000, 0x00000003, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordSentinelWordsBlock2_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_end_D0320_us_rev1.c */
unsigned int g_overlayOneFLinkRecordSentinelWordsBlock2[1] = {
    0xFFFFFFFF,
};
#endif

/* g_overlayOneFLinkRecordAddressWordsBlock3_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF5C0_unclaimed_D01E8_unclaimed_D0200_unclaimed_D0208_unclaimed_D0220_unclaimed_D0228_unclaimed_D0240_unclaimed_D0244_unclaimed_D0288_unclaimed_D02A0_unclaimed_D02A8_unclaimed_D02C0_unclaimed_D02C4_unclaimed_D0308_unclaimed_D0320_unclaimed_D0324 */
extern char g_weaponFireStateCallbackTable[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_overlayOneFLinkRecordAddressWordsBlock3[15] = {
    { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0x800CF298u },
    { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u },
};
#else
#line 330
void * g_overlayOneFLinkRecordAddressWordsBlock3[15] = {
    0, 0, 0, 0,
    0, 0, 0, (void *)&g_weaponFireStateCallbackTable,
    0, 0, 0, 0,
    0, 0, 0,
};
#endif

/* ROM-grounded data: src/rw_weapon_state_entry_D0360_us_rev1.c */
unsigned int g_overlayOneFLinkRecordConstantWordsBlock9[2] = {
    0x00000002, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordConstantWordsBlock10_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF5C0_unclaimed_D01E8_unclaimed_D0200_unclaimed_D0208_unclaimed_D0220_unclaimed_D0228_unclaimed_D0240_unclaimed_D0244_unclaimed_D0288_unclaimed_D02A0_unclaimed_D02A8_unclaimed_D02C0_unclaimed_D02C4_unclaimed_D0308_unclaimed_D0320_unclaimed_D0324_unclaimed_D0368 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayOneFLinkRecordLinkWordsBlock9, 4, 8)
".long addrLow_Weaponai_TryEnterAmmoCostState,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 229
unsigned int g_overlayOneFLinkRecordLinkWordsBlock9[2] = {
    (unsigned int)addrLow_Weaponai_TryEnterAmmoCostState, 0x00000000,
};
#endif
#line 232

unsigned int g_overlayOneFLinkRecordConstantWordsBlock10[4] = {
    0x00004E84, 0x3F800000, 0x00000000, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordConstantWordsBlock11_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_entry_D0380_us_rev1.c */
unsigned int g_overlayOneFLinkRecordConstantWordsBlock11[2] = {
    0x00000003, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordConstantWordsBlock12_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF5C0_unclaimed_D01E8_unclaimed_D0200_unclaimed_D0208_unclaimed_D0220_unclaimed_D0228_unclaimed_D0240_unclaimed_D0244_unclaimed_D0288_unclaimed_D02A0_unclaimed_D02A8_unclaimed_D02C0_unclaimed_D02C4_unclaimed_D0308_unclaimed_D0320_unclaimed_D0324_unclaimed_D0368_unclaimed_D0380_unclaimed_D0388 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayOneFLinkRecordLinkWordsBlock10, 4, 8)
".long addrLow_Weaponai_TryEnterAmmoCostState,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 249
unsigned int g_overlayOneFLinkRecordLinkWordsBlock10[2] = {
    (unsigned int)addrLow_Weaponai_TryEnterAmmoCostState, 0x00000000,
};
#endif
#line 252

unsigned int g_overlayOneFLinkRecordConstantWordsBlock12[4] = {
    0x00004E84, 0x3F800000, 0x00000000, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordLinkWordsBlock11_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_entry_D03A0_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayOneFLinkRecordLinkWordsBlock11, 4, 8)
".long 0x0000000B,addrLow_Weapon_EmptyAlternateFireHook\n"
N64C_ASM_DATA_END);
#else
#line 261
unsigned int g_overlayOneFLinkRecordLinkWordsBlock11[2] = {
    0x0000000B, (unsigned int)addrLow_Weapon_EmptyAlternateFireHook,
};
#endif
#line 264
#endif

/* g_overlayOneFLinkRecordConstantWordsBlock13_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF5C0_unclaimed_D01E8_unclaimed_D0200_unclaimed_D0208_unclaimed_D0220_unclaimed_D0228_unclaimed_D0240_unclaimed_D0244_unclaimed_D0288_unclaimed_D02A0_unclaimed_D02A8_unclaimed_D02C0_unclaimed_D02C4_unclaimed_D0308_unclaimed_D0320_unclaimed_D0324_unclaimed_D0368_unclaimed_D0380_unclaimed_D0388_unclaimed_D03A0_unclaimed_D03A8 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayOneFLinkRecordLinkWordsBlock12, 4, 8)
".long addrLow_Weapon_UpdateHeldAlternateFire_Ovl1F,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 269
unsigned int g_overlayOneFLinkRecordLinkWordsBlock12[2] = {
    (unsigned int)addrLow_Weapon_UpdateHeldAlternateFire_Ovl1F, 0x00000000,
};
#endif
#line 272

unsigned int g_overlayOneFLinkRecordConstantWordsBlock13[4] = {
    0x00004EE8, 0x3F800000, 0x00000000, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordSentinelWordsBlock3_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_end_D03C0_us_rev1.c */
unsigned int g_overlayOneFLinkRecordSentinelWordsBlock3[1] = {
    0xFFFFFFFF,
};
#endif

/* g_overlayOneFLinkRecordAddressWordsBlock4_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF5C0_unclaimed_D01E8_unclaimed_D0200_unclaimed_D0208_unclaimed_D0220_unclaimed_D0228_unclaimed_D0240_unclaimed_D0244_unclaimed_D0288_unclaimed_D02A0_unclaimed_D02A8_unclaimed_D02C0_unclaimed_D02C4_unclaimed_D0308_unclaimed_D0320_unclaimed_D0324_unclaimed_D0368_unclaimed_D0380_unclaimed_D0388_unclaimed_D03A0_unclaimed_D03A8_unclaimed_D03C0_unclaimed_D03C4 */
unsigned int g_overlayOneFLinkRecordAddressWordsBlock4[15] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x800CF298,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
};

/* ROM-grounded data: src/rw_weapon_state_entry_D0400_us_rev1.c */
unsigned int g_overlayOneFLinkRecordConstantWordsBlock14[2] = {
    0x00000002, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordLinkWordsBlock13_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF5C0_unclaimed_D01E8_unclaimed_D0200_unclaimed_D0208_unclaimed_D0220_unclaimed_D0228_unclaimed_D0240_unclaimed_D0244_unclaimed_D0288_unclaimed_D02A0_unclaimed_D02A8_unclaimed_D02C0_unclaimed_D02C4_unclaimed_D0308_unclaimed_D0320_unclaimed_D0324_unclaimed_D0368_unclaimed_D0380_unclaimed_D0388_unclaimed_D03A0_unclaimed_D03A8_unclaimed_D03C0_unclaimed_D03C4_unclaimed_D0408 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayOneFLinkRecordLinkWordsBlock13, 4, 8)
".long addrLow_Weaponai_TryEnterAlternateStateEight,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 303
unsigned int g_overlayOneFLinkRecordLinkWordsBlock13[2] = {
    (unsigned int)addrLow_Weaponai_TryEnterAlternateStateEight, 0x00000000,
};
#endif
#line 306
#endif

/* g_overlayOneFLinkRecordConstantWordsBlock15_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_resource_animation_D0410_us_rev1.c */
unsigned int g_overlayOneFLinkRecordConstantWordsBlock15[4] = {
    0x00004E84, 0x3F800000, 0x00000000, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordConstantWordsBlock16_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_entry_D0420_us_rev1.c */
unsigned int g_overlayOneFLinkRecordConstantWordsBlock16[2] = {
    0x00000003, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordConstantWordsBlock17_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF5C0_unclaimed_D01E8_unclaimed_D0200_unclaimed_D0208_unclaimed_D0220_unclaimed_D0228_unclaimed_D0240_unclaimed_D0244_unclaimed_D0288_unclaimed_D02A0_unclaimed_D02A8_unclaimed_D02C0_unclaimed_D02C4_unclaimed_D0308_unclaimed_D0320_unclaimed_D0324_unclaimed_D0368_unclaimed_D0380_unclaimed_D0388_unclaimed_D03A0_unclaimed_D03A8_unclaimed_D03C0_unclaimed_D03C4_unclaimed_D0408_unclaimed_D0420_unclaimed_D0428 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayOneFLinkRecordLinkWordsBlock14, 4, 8)
".long addrLow_Weaponai_TryEnterAlternateStateEight,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 327
unsigned int g_overlayOneFLinkRecordLinkWordsBlock14[2] = {
    (unsigned int)addrLow_Weaponai_TryEnterAlternateStateEight, 0x00000000,
};
#endif
#line 330

unsigned int g_overlayOneFLinkRecordConstantWordsBlock17[4] = {
    0x00004E84, 0x3F800000, 0x00000000, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordSentinelWordsBlock4_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_end_D0440_us_rev1.c */
unsigned int g_overlayOneFLinkRecordSentinelWordsBlock4[1] = {
    0xFFFFFFFF,
};
#endif

/* g_overlayOneFLinkRecordAddressWordsBlock5_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF5C0_unclaimed_D01E8_unclaimed_D0200_unclaimed_D0208_unclaimed_D0220_unclaimed_D0228_unclaimed_D0240_unclaimed_D0244_unclaimed_D0288_unclaimed_D02A0_unclaimed_D02A8_unclaimed_D02C0_unclaimed_D02C4_unclaimed_D0308_unclaimed_D0320_unclaimed_D0324_unclaimed_D0368_unclaimed_D0380_unclaimed_D0388_unclaimed_D03A0_unclaimed_D03A8_unclaimed_D03C0_unclaimed_D03C4_unclaimed_D0408_unclaimed_D0420_unclaimed_D0428_unclaimed_D0440_unclaimed_D0444 */
unsigned int g_overlayOneFLinkRecordAddressWordsBlock5[15] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x800CF298,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
};

/* ROM-grounded data: src/rw_weapon_state_entry_D0480_us_rev1.c */
unsigned int g_overlayOneFLinkRecordConstantWordsBlock18[2] = {
    0x00000002, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordConstantWordsBlock19_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF5C0_unclaimed_D01E8_unclaimed_D0200_unclaimed_D0208_unclaimed_D0220_unclaimed_D0228_unclaimed_D0240_unclaimed_D0244_unclaimed_D0288_unclaimed_D02A0_unclaimed_D02A8_unclaimed_D02C0_unclaimed_D02C4_unclaimed_D0308_unclaimed_D0320_unclaimed_D0324_unclaimed_D0368_unclaimed_D0380_unclaimed_D0388_unclaimed_D03A0_unclaimed_D03A8_unclaimed_D03C0_unclaimed_D03C4_unclaimed_D0408_unclaimed_D0420_unclaimed_D0428_unclaimed_D0440_unclaimed_D0444_unclaimed_D0488 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayOneFLinkRecordLinkWordsBlock15, 4, 8)
".long addrLow_Weapon_UpdateSpecialFireAndAmmo,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 361
unsigned int g_overlayOneFLinkRecordLinkWordsBlock15[2] = {
    (unsigned int)addrLow_Weapon_UpdateSpecialFireAndAmmo, 0x00000000,
};
#endif
#line 364

unsigned int g_overlayOneFLinkRecordConstantWordsBlock19[4] = {
    0x00004E84, 0x3F800000, 0x00000000, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordConstantWordsBlock20_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_entry_D04A0_us_rev1.c */
unsigned int g_overlayOneFLinkRecordConstantWordsBlock20[2] = {
    0x00000003, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordConstantWordsBlock21_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF5C0_unclaimed_D01E8_unclaimed_D0200_unclaimed_D0208_unclaimed_D0220_unclaimed_D0228_unclaimed_D0240_unclaimed_D0244_unclaimed_D0288_unclaimed_D02A0_unclaimed_D02A8_unclaimed_D02C0_unclaimed_D02C4_unclaimed_D0308_unclaimed_D0320_unclaimed_D0324_unclaimed_D0368_unclaimed_D0380_unclaimed_D0388_unclaimed_D03A0_unclaimed_D03A8_unclaimed_D03C0_unclaimed_D03C4_unclaimed_D0408_unclaimed_D0420_unclaimed_D0428_unclaimed_D0440_unclaimed_D0444_unclaimed_D0488_unclaimed_D04A0_unclaimed_D04A8 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayOneFLinkRecordLinkWordsBlock16, 4, 8)
".long addrLow_Weapon_UpdateSpecialFireAndAmmo,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 381
unsigned int g_overlayOneFLinkRecordLinkWordsBlock16[2] = {
    (unsigned int)addrLow_Weapon_UpdateSpecialFireAndAmmo, 0x00000000,
};
#endif
#line 384

unsigned int g_overlayOneFLinkRecordConstantWordsBlock21[4] = {
    0x00004E8E, 0x3F800000, 0x00000000, 0x00000000,
};
#endif

/* g_overlayOneFLinkRecordSentinelWordsBlock5_Ovl1F.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_end_D04C0_us_rev1.c */
unsigned int g_overlayOneFLinkRecordSentinelWordsBlock5[1] = {
    0xFFFFFFFF,
};
#endif
