#include "DATA/WEAPON_CALLBACKS/ADDRLOW_WEAPONAI_INITIALIZESWITCHFORSINGLEROUND.H"
#include "DATA/WEAPON_CALLBACKS/G_WEAPON_RESETCONTROLLERANDSPINENCODEDCALLBACK.H"
#include "DATA/WEAPON_CALLBACKS/ADDRLOW_WEAPON_RELEASEHANDLESANDEXITSTATE39.H"
#include "DATA/WEAPON_CALLBACKS/PLAYER_HEALTH_CALLBACK_LABELS.H"
#include "DATA/OVL1_F/WEAPON_CHARGE_CALLBACK_ADDRESS.H"
#include "DATA/WEAPON_CALLBACKS/OVERLAY_SIX_FIRST_CALLBACK_ROM_ENTRY.H"
#include "DATA/WEAPON_CALLBACKS/WEAPON_UPDATE_TRIGGER_RELEASE_STATE_ADDRESS.H"
#include "DATA/OVL1_D/WEAPON_CHARGE_FIVE_CALLBACK_ADDRESS.H"
#include "DATA/OVL1_F/WEAPON_UPDATE_HELD_FIRE_CALLBACK_ADDRESS.H"
#include "DATA/WEAPON_CALLBACKS/WEAPON_STATE_CALLBACK_ADDRESS.H"
#include "DATA/WEAPON_CALLBACKS/WEAPON_STARTUP_CUE_ADDRESS.H"
#include "DATA/WEAPON_CALLBACKS/ADDRLOW_WEAPON_ADVANCESPINANDTRIGGERMODE.H"
#include "DATA/WEAPON_CALLBACKS/WEAPONAI_SELECTRELEASEDFIRESTATE_ADDRESS.H"

/* 800CF230.CPP */
#if defined(VERSION_US_REV1)
/* 800CF230-800CF2B7 holds seven objects, each defined at its pinned address with the type its cartridge readers use. */
/* 800CF230: Playerai_UpdateTargetFacing loads it (lw $a2) as the f32 rate argument of Graphu64_EaseValueToward. */
float g_playerTargetFacingEaseRate = 0.35f;

/* 800CF234: Playerai_UpdateReactionReserve loads it (lw $a2) as the f32 rate argument of Graphu64_ApproachValue. */
float g_playerReactionReserveApproachRate = 0.00625f;

/* 800CF238: animation choice lists. The weapon state entries point at +0x0C and +0x20, and
 * Gobjinst_ChooseAvailableAnimationKind reads each list as signed halfword pairs (kind, weight) up to the -1
 * sentinel. Halfword fields keep that order on the native little-endian build. */
struct PlayerWeightedAnimationData {
    signed short emptyChoices[4];
    float scale;
    signed short choices[3][5][2];
};
struct PlayerWeightedAnimationData g_playerWeightedAnimationChoices = {
    {-1, -1, -1, 0},
    1.0f,
    {
        {{20210, 10}, {20220, 10}, {20230, 10}, {20240, 10}, {-1, 0}},
        {{20550, 10}, {20551, 10}, {20552, 10}, {20553, 10}, {-1, 0}},
        {{20510, 10}, {20520, 10}, {20530, 10}, {20540, 10}, {-1, 0}},
    },
};

/* 800CF280-800CF288: Player_BuildWeaponHandTransform loads each word (lw) and tests it against zero. */
int g_weaponHandMirrorX = 0;
int g_weaponHandMirrorY = 0;
int g_weaponHandMirrorZ = 0;

/* 800CF28C: no cartridge instruction or data word addresses these three words. */
float g_PlayeraiInitializeplayerhealthUnreadFloats[3] = {0.0f, 0.0f, -3.0f};

/* 800CF298: Weapon_InitializeFireStateCallbacks and the weapon state entries take only its address. */
char g_weaponFireStateCallbackTable[32] = {0};
#endif

/* 800CF230_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_entry_CFEB8_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_WeaponStateEntryCFEB8UsRev1, 4, 8)
".long 0x00000000,addrLow_Weaponai_InitializeSwitchForSingleRound\n"
N64C_ASM_DATA_END);
#else
#line 57
unsigned int g_WeaponStateEntryCFEB8UsRev1[2] = {
    0x00000000, (unsigned int)addrLow_Weaponai_InitializeSwitchForSingleRound,
};
#endif
#line 60
#endif

/* 800CF2C0.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF230_unclaimed_CFEC0 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayeraiInitializeplayerhealthEncodedWordsBlock2, 4, 8)
".long g_Weapon_ResetControllerAndSpinEncodedCallback,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 65
unsigned int g_PlayeraiInitializeplayerhealthEncodedWordsBlock2[2] = {
    (unsigned int)g_Weapon_ResetControllerAndSpinEncodedCallback, 0x00000000,
};
#endif
#line 68

unsigned int g_PlayeraiInitializeplayerhealthEncodedWordsBlock13[4] = {
    0x00004E20, 0x3F800000, 0x00000000, 0x00000000,
};
#endif

/* 800CF2D8.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_entry_CFED8_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_WeaponStateEntryCFED8UsRev1, 4, 8)
".long 0x00000001,addrLow_Weapon_ReleaseHandlesAndExitState39\n"
N64C_ASM_DATA_END);
#else
#line 77
unsigned int g_WeaponStateEntryCFED8UsRev1[2] = {
    0x00000001, (unsigned int)addrLow_Weapon_ReleaseHandlesAndExitState39,
};
#endif
#line 80
#endif

/* 800CF2E0.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF230_unclaimed_CFEC0_unclaimed_CFED8_unclaimed_CFEE0 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayeraiInitializeplayerhealthEncodedWordsBlock6, 4, 8)
".long addrLow_Weapon_UpdateIdleWeaponSelection,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 85
unsigned int g_PlayeraiInitializeplayerhealthEncodedWordsBlock6[2] = {
    (unsigned int)addrLow_Weapon_UpdateIdleWeaponSelection, 0x00000000,
};
#endif
#line 88

unsigned int g_PlayeraiInitializeplayerhealthEncodedWordsBlock15[4] = {
    0x00004E2A, 0x3F800000, 0x00000002, 0x00000000,
};
#endif

/* 800CF2F8.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_entry_CFEF8_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_WeaponStateEntryCFEF8UsRev1, 4, 8)
".long 0x00000002,addrLow_Weapon_ReleaseLinkedActorHandlesEntryVariant2\n"
N64C_ASM_DATA_END);
#else
#line 97
unsigned int g_WeaponStateEntryCFEF8UsRev1[2] = {
    0x00000002, (unsigned int)addrLow_Weapon_ReleaseLinkedActorHandlesEntryVariant2,
};
#endif
#line 100
#endif

/* 800CF300.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF230_unclaimed_CFEC0_unclaimed_CFED8_unclaimed_CFEE0_unclaimed_CFEF8_unclaimed_CFF00 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayeraiInitializeplayerhealthEncodedWords, 4, 8)
".long addrLow_Weaponai_UpdateAlternateFire,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 105
unsigned int g_PlayeraiInitializeplayerhealthEncodedWords[2] = {
    (unsigned int)addrLow_Weaponai_UpdateAlternateFire, 0x00000000,
};
#endif
#line 108

unsigned int g_PlayeraiInitializeplayerhealthEncodedWordsBlock16[4] = {
    0x00004E84, 0x3F800000, 0x00000000, 0x00000000,
};
#endif

/* 800CF318.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_entry_CFF18_us_rev1.c */
unsigned int g_WeaponStateEntryCFF18UsRev1[2] = {
    0x00000003, 0x00000000,
};
#endif

/* 800CF320.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF230_unclaimed_CFEC0_unclaimed_CFED8_unclaimed_CFEE0_unclaimed_CFEF8_unclaimed_CFF00_unclaimed_CFF18_unclaimed_CFF20 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayeraiInitializeplayerhealthEncodedWordsBlock5, 4, 8)
".long addrLow_Weaponai_UpdateAlternateFire,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 125
unsigned int g_PlayeraiInitializeplayerhealthEncodedWordsBlock5[2] = {
    (unsigned int)addrLow_Weaponai_UpdateAlternateFire, 0x00000000,
};
#endif
#line 128
#endif

/* 800CF320_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_resource_animation_CFF28_us_rev1.c */
unsigned int g_WeaponStateResourceAnimationCFF28UsRev1[4] = {
    0x00004E8E, 0x3F800000, 0x00000000, 0x00000000,
};
#endif

/* 800CF338.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_entry_CFF38_us_rev1.c */
extern char addrLow_Weapon_ReleaseLinkedActorHandles[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_WeaponStateEntryCFF38UsRev1, 4, 8)
".long 0x00000004,addrLow_Weapon_ReleaseLinkedActorHandles\n"
N64C_ASM_DATA_END);
#else
#line 142
unsigned int g_WeaponStateEntryCFF38UsRev1[2] = {
    0x00000004, (unsigned int)addrLow_Weapon_ReleaseLinkedActorHandles,
};
#endif
#line 145
#endif

/* 800CF340.CPP */
#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_WeaponStateEntryCFF38UsRev12, 4, 12)
".long addrLow_Weapon_UpdateTriggerReleaseState,0x00000000,0x800CF244\n"
N64C_ASM_DATA_END);
#else
#line 149
unsigned int g_WeaponStateEntryCFF38UsRev12[3] = {
    (unsigned int)addrLow_Weapon_UpdateTriggerReleaseState, 0x00000000, 0x800CF244,
};
#endif
#line 152
#endif

/* 800CF340_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_animation_CFF4C_us_rev1.c */
unsigned int g_WeaponStateAnimationCFF4CUsRev1[3] = {
    0x3F800000, 0x00000003, 0x00000000,
};
#endif

/* 800CF358.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_entry_CFF58_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_WeaponStateEntryCFF58UsRev1, 4, 8)
".long 0x00000008,addrLow_Weapon_InitializeChargeForWeaponFive\n"
N64C_ASM_DATA_END);
#else
#line 165
unsigned int g_WeaponStateEntryCFF58UsRev1[2] = {
    0x00000008, (unsigned int)addrLow_Weapon_InitializeChargeForWeaponFive,
};
#endif
#line 168
#endif

/* 800CF360.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF230_unclaimed_CFEC0_unclaimed_CFED8_unclaimed_CFEE0_unclaimed_CFEF8_unclaimed_CFF00_unclaimed_CFF18_unclaimed_CFF20_unclaimed_CFF38_unclaimed_CFF40_unclaimed_CFF58_unclaimed_CFF60 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayeraiInitializeplayerhealthEncodedWordsBlock8, 4, 12)
".long addrLow_Weaponai_UpdateHeldFire,0x00000000,0x800CF258\n"
N64C_ASM_DATA_END);
#else
#line 173
unsigned int g_PlayeraiInitializeplayerhealthEncodedWordsBlock8[3] = {
    (unsigned int)addrLow_Weaponai_UpdateHeldFire, 0x00000000, 0x800CF258,
};
#endif
#line 176

/* ROM-grounded data: src/rw_weapon_state_animation_CFF6C_us_rev1.c */
unsigned int g_WeaponStateAnimationCFF6CUsRev1[3] = {
    0x3F800000, 0x00000003, 0x00000000,
};
#endif

/* 800CF378.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_entry_CFF78_us_rev1.c */
unsigned int g_WeaponStateEntryCFF78UsRev1[2] = {
    0x00000007, 0x00000000,
};
#endif

/* 800CF380.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF230_unclaimed_CFEC0_unclaimed_CFED8_unclaimed_CFEE0_unclaimed_CFEF8_unclaimed_CFF00_unclaimed_CFF18_unclaimed_CFF20_unclaimed_CFF38_unclaimed_CFF40_unclaimed_CFF58_unclaimed_CFF60_unclaimed_CFF78_unclaimed_CFF80 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayeraiInitializeplayerhealthEncodedWordsBlock10, 4, 8)
".long addrLow_Weapon_UpdateIdleWeaponSelection,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 194
unsigned int g_PlayeraiInitializeplayerhealthEncodedWordsBlock10[2] = {
    (unsigned int)addrLow_Weapon_UpdateIdleWeaponSelection, 0x00000000,
};
#endif
#line 197

unsigned int g_PlayeraiInitializeplayerhealthEncodedWordsBlock14[4] = {
    0x00004F19, 0x3F800000, 0x00000003, 0x00000000,
};
#endif

/* 800CF398.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_end_CFF98_us_rev1.c */
unsigned int g_WeaponStateEndCFF98UsRev1[1] = {
    0xFFFFFFFF,
};
#endif

/* 800CF39C.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF230_unclaimed_CFEC0_unclaimed_CFED8_unclaimed_CFEE0_unclaimed_CFEF8_unclaimed_CFF00_unclaimed_CFF18_unclaimed_CFF20_unclaimed_CFF38_unclaimed_CFF40_unclaimed_CFF58_unclaimed_CFF60_unclaimed_CFF78_unclaimed_CFF80_unclaimed_CFF98_unclaimed_CFF9C */
extern char g_weaponFireStateCallbackTable[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_PlayeraiInitializeplayerhealthEncodedWordsBlock7[15] = {
    { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0x800CF298u },
    { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u },
};
#else
#line 371
void *g_PlayeraiInitializeplayerhealthEncodedWordsBlock7[15] = {
    0, 0, 0, 0,
    0, 0, 0, g_weaponFireStateCallbackTable,
    0, 0, 0, 0,
    0, 0, 0,
};
#endif

/* ROM-grounded data: src/rw_weapon_state_entry_CFFD8_us_rev1.c */
unsigned int g_WeaponStateEntryCFFD8UsRev1[2] = {
    0x00000002, 0x00000000,
};
#endif

/* 800CF3E0.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF230_unclaimed_CFEC0_unclaimed_CFED8_unclaimed_CFEE0_unclaimed_CFEF8_unclaimed_CFF00_unclaimed_CFF18_unclaimed_CFF20_unclaimed_CFF38_unclaimed_CFF40_unclaimed_CFF58_unclaimed_CFF60_unclaimed_CFF78_unclaimed_CFF80_unclaimed_CFF98_unclaimed_CFF9C_unclaimed_CFFE0 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayeraiInitializeplayerhealthEncodedWordsBlock11, 4, 8)
".long addrLow_Weaponai_UpdateSpinAndAlternateFire,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 231
unsigned int g_PlayeraiInitializeplayerhealthEncodedWordsBlock11[2] = {
    (unsigned int)addrLow_Weaponai_UpdateSpinAndAlternateFire, 0x00000000,
};
#endif
#line 234
#endif

/* 800CF3E0_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_resource_animation_CFFE8_us_rev1.c */
unsigned int g_WeaponStateResourceAnimationCFFE8UsRev1[4] = {
    0x00004E84, 0x3F800000, 0x00000000, 0x00000000,
};
#endif

/* 800CF3F8.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_entry_CFFF8_us_rev1.c */
unsigned int g_WeaponStateEntryCFFF8UsRev1[2] = {
    0x00000003, 0x00000000,
};
#endif

/* 800CF400.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF230_unclaimed_CFEC0_unclaimed_CFED8_unclaimed_CFEE0_unclaimed_CFEF8_unclaimed_CFF00_unclaimed_CFF18_unclaimed_CFF20_unclaimed_CFF38_unclaimed_CFF40_unclaimed_CFF58_unclaimed_CFF60_unclaimed_CFF78_unclaimed_CFF80_unclaimed_CFF98_unclaimed_CFF9C_unclaimed_CFFE0_unclaimed_CFFF8_unclaimed_D0000 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayeraiInitializeplayerhealthEncodedWordsBlock3, 4, 8)
".long addrLow_Weaponai_UpdateSpinAndAlternateFire,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 255
unsigned int g_PlayeraiInitializeplayerhealthEncodedWordsBlock3[2] = {
    (unsigned int)addrLow_Weaponai_UpdateSpinAndAlternateFire, 0x00000000,
};
#endif
#line 258

unsigned int g_PlayeraiInitializeplayerhealthEncodedWordsBlock12[4] = {
    0x00004E8E, 0x3F800000, 0x00000000, 0x00000000,
};
#endif

/* 800CF418.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_entry_D0018_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_WeaponStateEntryD0018UsRev1, 4, 8)
".long 0x00000005,addrLow_Weapon_PlayStartupCue9E2\n"
N64C_ASM_DATA_END);
#else
#line 267
unsigned int g_WeaponStateEntryD0018UsRev1[2] = {
    0x00000005, (unsigned int)addrLow_Weapon_PlayStartupCue9E2,
};
#endif
#line 270
#endif

/* 800CF420.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CF230_unclaimed_CFEC0_unclaimed_CFED8_unclaimed_CFEE0_unclaimed_CFEF8_unclaimed_CFF00_unclaimed_CFF18_unclaimed_CFF20_unclaimed_CFF38_unclaimed_CFF40_unclaimed_CFF58_unclaimed_CFF60_unclaimed_CFF78_unclaimed_CFF80_unclaimed_CFF98_unclaimed_CFF9C_unclaimed_CFFE0_unclaimed_CFFF8_unclaimed_D0000_unclaimed_D0018_unclaimed_D0020 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayeraiInitializeplayerhealthEncodedWordsBlock4, 4, 8)
".long addrLow_Weapon_AdvanceSpinAndTriggerMode,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 275
unsigned int g_PlayeraiInitializeplayerhealthEncodedWordsBlock4[2] = {
    (unsigned int)addrLow_Weapon_AdvanceSpinAndTriggerMode, 0x00000000,
};
#endif
#line 278

unsigned int g_PlayeraiInitializeplayerhealthEncodedWordsBlock17[4] = {
    0x00004EE8, 0x3F800000, 0x00000003, 0x00000000,
};
#endif

/* 800CF438.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_weapon_state_end_D0038_us_rev1.c */
unsigned int g_WeaponStateEndD0038UsRev1[1] = {
    0xFFFFFFFF,
};

/* ROM-grounded data: rodata/unresolved/800CF230_unclaimed_CFEC0_unclaimed_CFED8_unclaimed_CFEE0_unclaimed_CFEF8_unclaimed_CFF00_unclaimed_CFF18_unclaimed_CFF20_unclaimed_CFF38_unclaimed_CFF40_unclaimed_CFF58_unclaimed_CFF60_unclaimed_CFF78_unclaimed_CFF80_unclaimed_CFF98_unclaimed_CFF9C_unclaimed_CFFE0_unclaimed_CFFF8_unclaimed_D0000_unclaimed_D0018_unclaimed_D0020_unclaimed_D0038_unclaimed_D003C */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayeraiInitializeplayerhealthEncodedWordsBlock9, 4, 220)
".long 0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x800CF298\n"
".long 0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000004\n"
".long 0x00000000,addrLow_Weaponai_SelectReleasedFireState,0x00000000,0x00004EE8,0x3F800000,0x00000003,0x00000000,0x00000008\n"
".long 0x00000000,addrLow_Weaponai_SelectReleasedFireState,0x00000000,0x00004EE8,0x3F800000,0x00000003,0x00000020,0x00000005\n"
".long 0x00000000,addrLow_Weapon_UpdateTriggerReleaseState,0x00000000,0x00004EF2,0x3F800000,0x00000003,0x00000020,0x00000009\n"
".long 0x00000000,addrLow_Weapon_UpdateTriggerReleaseState,0x00000000,0x00005046,0x3F800000,0x00000003,0x00000020,0xFFFFFFFF\n"
".long 0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 292
unsigned int g_PlayeraiInitializeplayerhealthEncodedWordsBlock9[55] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x800CF298,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000004,
    0x00000000, (unsigned int)addrLow_Weaponai_SelectReleasedFireState, 0x00000000, 0x00004EE8, 0x3F800000, 0x00000003, 0x00000000, 0x00000008,
    0x00000000, (unsigned int)addrLow_Weaponai_SelectReleasedFireState, 0x00000000, 0x00004EE8, 0x3F800000, 0x00000003, 0x00000020, 0x00000005,
    0x00000000, (unsigned int)addrLow_Weapon_UpdateTriggerReleaseState, 0x00000000, 0x00004EF2, 0x3F800000, 0x00000003, 0x00000020, 0x00000009,
    0x00000000, (unsigned int)addrLow_Weapon_UpdateTriggerReleaseState, 0x00000000, 0x00005046, 0x3F800000, 0x00000003, 0x00000020, 0xFFFFFFFF,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
};
#endif
#line 301
#endif
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../include/PORT/GUEST_CHECKS/SRC_AI_PLAYERAI_OPTIONENABLED_PLAYERAI_INITIALIZEPLAYERHEALTH_DATA_C.H")
#include "../../../../include/PORT/GUEST_CHECKS/SRC_AI_PLAYERAI_OPTIONENABLED_PLAYERAI_INITIALIZEPLAYERHEALTH_DATA_C.H"
#endif
#endif
/* end of guest layout checks */
