#include "DATA/OVL1_E/g_PlayerStateSpecialCallbacks05PointerWords1_Ovl1E.H"
#include "DATA/OVL1_E/g_PlayerStateSpecialCallbacks06PointerWords1_Ovl1E.H"
#include "DATA/OVL1_E/g_PlayerStateSpecialCallbacks07PointerWords1_Ovl1E.H"
#include "DATA/OVL1_E/g_PlayerStateSpecialCallbacks08PointerWords1_Ovl1E.H"

/* 800CE8DC.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC */
/* g_weaponActionRecords (WeaponActionRecord[], 0x18 bytes, 94 records) is split by the decomp into the units that own
 * each record's words. The record's first word holds the action halfword and its pad as two cartridge halfwords, so each
 * unit that starts a record writes them as halfwords: read as an s16 at offset 0 they are the action on any host (the
 * word 0x00020000 read natively gave 0, and the port requested state 0 where the oracle stayed in state 2). */
unsigned short g_weaponActionRecords_StorageWords[2] = {
    0x0002, 0x0000,
};
#endif

/* 800CE8DC_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_callbacks_01_us_rev1.c */
extern char g_Player_UpdateFlyModeAddress[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_playerStateNormalCallbacks01Words, 4, 8)
".long 0x00000000,g_Player_UpdateFlyModeAddress\n"
N64C_ASM_DATA_END);
#else
#line 22
unsigned int g_playerStateNormalCallbacks01Words[2] = {
    0x00000000, (unsigned int)g_Player_UpdateFlyModeAddress,
};
#endif
#line 25
#endif

/* 800CE8E8.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8 */
unsigned int g_PlayerStateNormalCallbacks01TrailWords[1] = {
    0x801044F8,
};
#endif

/* 800CE8E8_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_timing_01_us_rev1.c */
unsigned int g_playerStateNormalTiming01Words[2] = {
    0x00000000, 0x00000001,
};
#endif

/* 800CE8F4.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4 */
unsigned short g_PlayerStateNormalTiming01TrailWords[2] = {
    0x0002, 0x0000,
};
#endif

/* 800CE8F4_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_callbacks_02_us_rev1.c */
extern char g_Player_UpdateStandingStateAddress[];
extern char g_Player_ZeroBodyVelocityCallbackAddressDe[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_playerStateNormalCallbacks02Words, 4, 8)
".long g_Player_ZeroBodyVelocityCallbackAddressDe,g_Player_UpdateStandingStateAddress\n"
N64C_ASM_DATA_END);
#else
#line 56
unsigned int g_playerStateNormalCallbacks02Words[2] = {
    (unsigned int)g_Player_ZeroBodyVelocityCallbackAddressDe, (unsigned int)g_Player_UpdateStandingStateAddress,
};
#endif
#line 59
#endif

/* 800CE900.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500 */
unsigned int g_PlayerStateNormalCallbacks02TrailWords[1] = {
    0x80104458,
};
#endif

/* 800CE900_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_timing_02_us_rev1.c */
unsigned int g_playerStateNormalTiming02Words[2] = {
    0x00000000, 0x00000001,
};
#endif

/* 800CE90C.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C */
unsigned short g_PlayerStateNormalTiming02TrailWords[2] = {
    0x0002, 0x0000,
};
#endif

/* 800CE90C_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_callbacks_03_us_rev1.c */
extern char g_Playerai_UpdateWalkingMovementAddress[];
extern char g_PlayerStateSpecialCallbacks03EmptyCallbackPackedAddress24[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_playerStateNormalCallbacks03Words, 4, 8)
".long g_PlayerStateSpecialCallbacks03EmptyCallbackPackedAddress24,g_Playerai_UpdateWalkingMovementAddress\n"
N64C_ASM_DATA_END);
#else
#line 90
unsigned int g_playerStateNormalCallbacks03Words[2] = {
    (unsigned int)g_PlayerStateSpecialCallbacks03EmptyCallbackPackedAddress24, (unsigned int)g_Playerai_UpdateWalkingMovementAddress,
};
#endif
#line 93
#endif

/* 800CE918.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518 */
unsigned int g_PlayerStateNormalCallbacks03TrailWords[1] = {
    0x80104458,
};
#endif

/* 800CE918_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_timing_03_us_rev1.c */
unsigned int g_playerStateNormalTiming03Words[2] = {
    0x00000000, 0x000007DA,
};
#endif

/* 800CE924.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524 */
unsigned short g_PlayerStateNormalTiming03TrailWords[2] = {
    0x0003, 0x0000,
};
#endif

/* 800CE924_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_callbacks_04_us_rev1.c */
extern char g_PlayerStateSpecialCallbacks04EmptyCallbackPackedAddress24[];
extern char g_Player_UpdateGroundMoveStateAddressVariant2[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_playerStateNormalCallbacks04Words, 4, 8)
".long g_PlayerStateSpecialCallbacks04EmptyCallbackPackedAddress24,g_Player_UpdateGroundMoveStateAddressVariant2\n"
N64C_ASM_DATA_END);
#else
#line 124
unsigned int g_playerStateNormalCallbacks04Words[2] = {
    (unsigned int)g_PlayerStateSpecialCallbacks04EmptyCallbackPackedAddress24, (unsigned int)g_Player_UpdateGroundMoveStateAddressVariant2,
};
#endif
#line 127
#endif

/* 800CE930.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530 */
unsigned int g_PlayerStateNormalCallbacks04TrailWords[1] = {
    0x80104458,
};
#endif

/* 800CE930_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_timing_04_us_rev1.c */
unsigned int g_PlayerStateNormalTiming04Words[2] = {
    0x00000000, 0x00000A64,
};
#endif

/* 800CE93C.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C */
unsigned short g_playerStateNormalTiming04TrailWords[2] = {
    0x0003, 0x0000,
};
#endif

/* 800CE93C_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_callbacks_05_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayerStateNormalCallbacks05Words, 4, 8)
".long g_Player_BeginJumpPackedAddress24,g_Player_UpdateJumpAscentPackedAddress24\n"
N64C_ASM_DATA_END);
#else
#line 156
unsigned int g_PlayerStateNormalCallbacks05Words[2] = {
    (unsigned int)g_Player_BeginJumpPackedAddress24, (unsigned int)g_Player_UpdateJumpAscentPackedAddress24,
};
#endif
#line 159
#endif

/* 800CE948.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548 */
unsigned int g_playerStateNormalCallbacks05TrailWords[1] = {
    0x80104190,
};
#endif

/* 800CE948_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_timing_05_us_rev1.c */
unsigned int g_playerStateNormalTiming05Words[2] = {
    0x00000800, 0x000007EE,
};
#endif

/* 800CE954.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554 */
unsigned short g_PlayerStateNormalTiming05TrailWords[2] = {
    0x0002, 0x0000,
};
#endif

/* 800CE954_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_callbacks_06_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayerStateNormalCallbacks06Words, 4, 8)
".long 0x00000000,g_Player_UpdateJumpAirMotionPackedAddress24\n"
N64C_ASM_DATA_END);
#else
#line 188
unsigned int g_PlayerStateNormalCallbacks06Words[2] = {
    0x00000000, (unsigned int)g_Player_UpdateJumpAirMotionPackedAddress24,
};
#endif
#line 191
#endif

/* 800CE960.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560 */
unsigned int g_playerStateNormalCallbacks06TrailWords[1] = {
    0x80104190,
};
#endif

/* 800CE960_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_timing_06_us_rev1.c */
unsigned int g_PlayerStateNormalTiming06Words[2] = {
    0x00000800, 0x000007EE,
};
#endif

/* 800CE96C.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C */
unsigned short g_playerStateNormalTiming06TrailWords[2] = {
    0x0002, 0x0000,
};
#endif

/* 800CE96C_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_callbacks_07_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayerStateNormalCallbacks07Words, 4, 8)
".long g_Player_BeginLateralLeapPackedAddress24,g_Player_UpdateLateralLeapPackedAddress24\n"
N64C_ASM_DATA_END);
#else
#line 220
unsigned int g_PlayerStateNormalCallbacks07Words[2] = {
    (unsigned int)g_Player_BeginLateralLeapPackedAddress24, (unsigned int)g_Player_UpdateLateralLeapPackedAddress24,
};
#endif
#line 223
#endif

/* 800CE978.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C_unclaimed_CF578 */
unsigned int g_playerStateNormalCallbacks07TrailWords[1] = {
    0x80104458,
};
#endif

/* 800CE978_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_timing_07_us_rev1.c */
unsigned int g_PlayerStateNormalTiming07Words[2] = {
    0x00000000, 0x000007EE,
};
#endif

/* 800CE984.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C_unclaimed_CF578_unclaimed_CF584 */
unsigned short g_playerStateNormalTiming07TrailWords[2] = {
    0x0002, 0x0000,
};
#endif

/* 800CE984_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_callbacks_08_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_playerStateNormalCallbacks08Words, 4, 8)
".long 0x00000000,g_Player_UpdateLeapMotionPackedAddress24\n"
N64C_ASM_DATA_END);
#else
#line 252
unsigned int g_playerStateNormalCallbacks08Words[2] = {
    0x00000000, (unsigned int)g_Player_UpdateLeapMotionPackedAddress24,
};
#endif
#line 255
#endif

/* 800CE990.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C_unclaimed_CF578_unclaimed_CF584_unclaimed_CF590 */
unsigned int g_PlayerStateNormalCallbacks08TrailWords[1] = {
    0x80104458,
};
#endif

/* 800CE990_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_timing_08_us_rev1.c */
unsigned int g_playerStateNormalTiming08Words[2] = {
    0x00000000, 0x000007EE,
};
#endif

/* 800CE99C.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C_unclaimed_CF578_unclaimed_CF584_unclaimed_CF590_unclaimed_CF59C */
unsigned short g_PlayerStateNormalTiming08TrailWords[2] = {
    0x0002, 0x0000,
};
#endif

/* 800CE99C_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_callbacks_09_us_rev1.c */
extern char g_Player_UpdateWadingStateAddress[];
extern char g_Player_ClearGlobalFlagBitPackedAddress24[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_playerStateNormalCallbacks09Words, 4, 8)
".long g_Player_ClearGlobalFlagBitPackedAddress24,g_Player_UpdateWadingStateAddress\n"
N64C_ASM_DATA_END);
#else
#line 286
unsigned int g_playerStateNormalCallbacks09Words[2] = {
    (unsigned int)g_Player_ClearGlobalFlagBitPackedAddress24, (unsigned int)g_Player_UpdateWadingStateAddress,
};
#endif
#line 289
#endif

/* 800CE9A8.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C_unclaimed_CF578_unclaimed_CF584_unclaimed_CF590_unclaimed_CF59C_unclaimed_CF5A8 */
unsigned int g_PlayerStateNormalCallbacks09TrailWords[1] = {
    0x80104418,
};
#endif

/* 800CE9A8_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_timing_09_us_rev1.c */
unsigned int g_playerStateNormalTiming09Words[2] = {
    0x00000080, 0x000008A2,
};
#endif

/* 800CE9B4.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C_unclaimed_CF578_unclaimed_CF584_unclaimed_CF590_unclaimed_CF59C_unclaimed_CF5A8_unclaimed_CF5B4 */
unsigned short g_PlayerStateNormalTiming09TrailWords[2] = {
    0x0002, 0x0000,
};
#endif

/* 800CE9B4_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_callbacks_10_us_rev1.c */
extern char g_Player_UpdateWadingStateAddress[];
extern char g_Player_ClearGlobalFlagBitPackedAddress24[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_playerStateNormalCallbacks10Words, 4, 8)
".long g_Player_ClearGlobalFlagBitPackedAddress24,g_Player_UpdateWadingStateAddress\n"
N64C_ASM_DATA_END);
#else
#line 320
unsigned int g_playerStateNormalCallbacks10Words[2] = {
    (unsigned int)g_Player_ClearGlobalFlagBitPackedAddress24, (unsigned int)g_Player_UpdateWadingStateAddress,
};
#endif
#line 323
#endif

/* 800CE9C0.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C_unclaimed_CF578_unclaimed_CF584_unclaimed_CF590_unclaimed_CF59C_unclaimed_CF5A8_unclaimed_CF5B4_unclaimed_CF5C0 */
unsigned int g_PlayerStateNormalCallbacks10TrailWords[1] = {
    0x80104418,
};
#endif

/* 800CE9C0_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_timing_10_us_rev1.c */
unsigned int g_playerStateNormalTiming10Words[2] = {
    0x00000080, 0x000008A2,
};
#endif

/* 800CE9CC.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C_unclaimed_CF578_unclaimed_CF584_unclaimed_CF590_unclaimed_CF59C_unclaimed_CF5A8_unclaimed_CF5B4_unclaimed_CF5C0_unclaimed_CF5CC */
unsigned short g_PlayerStateNormalTiming10TrailWords[2] = {
    0x0003, 0x0000,
};
#endif

/* 800CE9CC_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_callbacks_11_us_rev1.c */
extern char g_Player_UpdateFloatingStateAddress[];
extern char g_Player_AbsorbImpactPackedAddress24[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_playerStateNormalCallbacks11Words, 4, 8)
".long g_Player_AbsorbImpactPackedAddress24,g_Player_UpdateFloatingStateAddress\n"
N64C_ASM_DATA_END);
#else
#line 354
unsigned int g_playerStateNormalCallbacks11Words[2] = {
    (unsigned int)g_Player_AbsorbImpactPackedAddress24, (unsigned int)g_Player_UpdateFloatingStateAddress,
};
#endif
#line 357
#endif

/* 800CE9D8.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C_unclaimed_CF578_unclaimed_CF584_unclaimed_CF590_unclaimed_CF59C_unclaimed_CF5A8_unclaimed_CF5B4_unclaimed_CF5C0_unclaimed_CF5CC_unclaimed_CF5D8 */
unsigned int g_PlayerStateNormalCallbacks11TrailWords[1] = {
    0x80103FB0,
};
#endif

/* 800CE9D8_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_timing_11_us_rev1.c */
unsigned int g_PlayerStateNormalTiming11Words[2] = {
    0x00000040, 0x000008A2,
};
#endif

/* 800CE9E4.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C_unclaimed_CF578_unclaimed_CF584_unclaimed_CF590_unclaimed_CF59C_unclaimed_CF5A8_unclaimed_CF5B4_unclaimed_CF5C0_unclaimed_CF5CC_unclaimed_CF5D8_unclaimed_CF5E4 */
unsigned short g_playerStateNormalTiming11TrailWords[2] = {
    0x0002, 0x0000,
};
#endif

/* 800CE9E4_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_callbacks_12_us_rev1.c */
extern char g_Player_UpdateFloatingStateAddress[];
extern char g_Player_AbsorbImpactPackedAddress24[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_playerStateNormalCallbacks12Words, 4, 8)
".long g_Player_AbsorbImpactPackedAddress24,g_Player_UpdateFloatingStateAddress\n"
N64C_ASM_DATA_END);
#else
#line 388
unsigned int g_playerStateNormalCallbacks12Words[2] = {
    (unsigned int)g_Player_AbsorbImpactPackedAddress24, (unsigned int)g_Player_UpdateFloatingStateAddress,
};
#endif
#line 391
#endif

/* 800CE9F0.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C_unclaimed_CF578_unclaimed_CF584_unclaimed_CF590_unclaimed_CF59C_unclaimed_CF5A8_unclaimed_CF5B4_unclaimed_CF5C0_unclaimed_CF5CC_unclaimed_CF5D8_unclaimed_CF5E4_unclaimed_CF5F0 */
unsigned int g_PlayerStateNormalCallbacks12TrailWords[1] = {
    0x80103FB0,
};
#endif

/* 800CE9F0_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_timing_12_us_rev1.c */
unsigned int g_PlayerStateNormalTiming12Words[2] = {
    0x00000040, 0x000008A2,
};
#endif

/* 800CE9FC.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C_unclaimed_CF578_unclaimed_CF584_unclaimed_CF590_unclaimed_CF59C_unclaimed_CF5A8_unclaimed_CF5B4_unclaimed_CF5C0_unclaimed_CF5CC_unclaimed_CF5D8_unclaimed_CF5E4_unclaimed_CF5F0_unclaimed_CF5FC */
unsigned short g_playerStateNormalTiming12TrailWords[2] = {
    0x0003, 0x0000,
};
#endif

/* 800CE9FC_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_callbacks_13_us_rev1.c */
extern char g_Player_DampMotionPackedAddress24[];
extern char addrLow_Player_AbsorbImpact_eu[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_playerStateNormalCallbacks13Words, 4, 8)
".long g_Player_DampMotionPackedAddress24,addrLow_Player_AbsorbImpact_eu\n"
N64C_ASM_DATA_END);
#else
#line 422
unsigned int g_playerStateNormalCallbacks13Words[2] = {
    (unsigned int)g_Player_DampMotionPackedAddress24, (unsigned int)addrLow_Player_AbsorbImpact_eu,
};
#endif
#line 425
#endif

/* 800CEA08.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C_unclaimed_CF578_unclaimed_CF584_unclaimed_CF590_unclaimed_CF59C_unclaimed_CF5A8_unclaimed_CF5B4_unclaimed_CF5C0_unclaimed_CF5CC_unclaimed_CF5D8_unclaimed_CF5E4_unclaimed_CF5F0_unclaimed_CF5FC_unclaimed_CF608 */
unsigned int g_PlayerStateNormalCallbacks13TrailWords[1] = {
    0x801041B0,
};
#endif

/* 800CEA08_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_timing_13_us_rev1.c */
unsigned int g_playerStateNormalTiming13Words[2] = {
    0x00000000, 0x000007DA,
};
#endif

/* 800CEA14.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C_unclaimed_CF578_unclaimed_CF584_unclaimed_CF590_unclaimed_CF59C_unclaimed_CF5A8_unclaimed_CF5B4_unclaimed_CF5C0_unclaimed_CF5CC_unclaimed_CF5D8_unclaimed_CF5E4_unclaimed_CF5F0_unclaimed_CF5FC_unclaimed_CF608_unclaimed_CF614 */
unsigned short g_PlayerStateNormalTiming13TrailWords[2] = {
    0x0002, 0x0000,
};
#endif

/* 800CEA14_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_callbacks_14_us_rev1.c */
extern char g_Player_DampMotionPackedAddress24[];
extern char addrLow_Player_AbsorbImpact_eu[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_playerStateNormalCallbacks14Words, 4, 8)
".long g_Player_DampMotionPackedAddress24,addrLow_Player_AbsorbImpact_eu\n"
N64C_ASM_DATA_END);
#else
#line 456
unsigned int g_playerStateNormalCallbacks14Words[2] = {
    (unsigned int)g_Player_DampMotionPackedAddress24, (unsigned int)addrLow_Player_AbsorbImpact_eu,
};
#endif
#line 459
#endif

/* 800CEA20.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C_unclaimed_CF578_unclaimed_CF584_unclaimed_CF590_unclaimed_CF59C_unclaimed_CF5A8_unclaimed_CF5B4_unclaimed_CF5C0_unclaimed_CF5CC_unclaimed_CF5D8_unclaimed_CF5E4_unclaimed_CF5F0_unclaimed_CF5FC_unclaimed_CF608_unclaimed_CF614_unclaimed_CF620 */
unsigned int g_PlayerStateNormalCallbacks14TrailWords[1] = {
    0x801041B0,
};
#endif

/* 800CEA20_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_timing_14_us_rev1.c */
unsigned int g_PlayerStateNormalTiming14Words[2] = {
    0x00000000, 0x000007DA,
};
#endif

/* 800CEA2C.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C_unclaimed_CF578_unclaimed_CF584_unclaimed_CF590_unclaimed_CF59C_unclaimed_CF5A8_unclaimed_CF5B4_unclaimed_CF5C0_unclaimed_CF5CC_unclaimed_CF5D8_unclaimed_CF5E4_unclaimed_CF5F0_unclaimed_CF5FC_unclaimed_CF608_unclaimed_CF614_unclaimed_CF620_unclaimed_CF62C */
unsigned short g_playerStateNormalTiming14TrailWords[2] = {
    0x0002, 0x0000,
};
#endif

/* 800CEA2C_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_callbacks_15_us_rev1.c */
extern char g_Player_UpdateSwimmingStateAddress[];
extern char g_Player_ResetMovementInputPackedAddress24[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_playerStateNormalCallbacks15Words, 4, 8)
".long g_Player_ResetMovementInputPackedAddress24,g_Player_UpdateSwimmingStateAddress\n"
N64C_ASM_DATA_END);
#else
#line 490
unsigned int g_playerStateNormalCallbacks15Words[2] = {
    (unsigned int)g_Player_ResetMovementInputPackedAddress24, (unsigned int)g_Player_UpdateSwimmingStateAddress,
};
#endif
#line 493
#endif

/* 800CEA38.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C_unclaimed_CF578_unclaimed_CF584_unclaimed_CF590_unclaimed_CF59C_unclaimed_CF5A8_unclaimed_CF5B4_unclaimed_CF5C0_unclaimed_CF5CC_unclaimed_CF5D8_unclaimed_CF5E4_unclaimed_CF5F0_unclaimed_CF5FC_unclaimed_CF608_unclaimed_CF614_unclaimed_CF620_unclaimed_CF62C_unclaimed_CF638 */
unsigned int g_PlayerStateNormalCallbacks15TrailWords[1] = {
    0x80104358,
};
#endif

/* 800CEA38_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_timing_15_us_rev1.c */
unsigned int g_PlayerStateNormalTiming15Words[2] = {
    0x00000100, 0x00000A3C,
};
#endif

/* 800CEA44.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C_unclaimed_CF578_unclaimed_CF584_unclaimed_CF590_unclaimed_CF59C_unclaimed_CF5A8_unclaimed_CF5B4_unclaimed_CF5C0_unclaimed_CF5CC_unclaimed_CF5D8_unclaimed_CF5E4_unclaimed_CF5F0_unclaimed_CF5FC_unclaimed_CF608_unclaimed_CF614_unclaimed_CF620_unclaimed_CF62C_unclaimed_CF638_unclaimed_CF644 */
unsigned short g_playerStateNormalTiming15TrailWords[2] = {
    0x0002, 0x0000,
};
#endif

/* 800CEA44_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_callbacks_16_us_rev1.c */
extern char g_Player_ResetObjectVelocityPackedAddress24[];
extern char g_Player_ResetObjectVelocityAddressVariant2[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_playerStateNormalCallbacks16Words, 4, 8)
".long g_Player_ResetObjectVelocityPackedAddress24,g_Player_ResetObjectVelocityAddressVariant2\n"
N64C_ASM_DATA_END);
#else
#line 524
unsigned int g_playerStateNormalCallbacks16Words[2] = {
    (unsigned int)g_Player_ResetObjectVelocityPackedAddress24, (unsigned int)g_Player_ResetObjectVelocityAddressVariant2,
};
#endif
#line 527
#endif

/* 800CEA50.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC_unclaimed_CF4E8_unclaimed_CF4F4_unclaimed_CF500_unclaimed_CF50C_unclaimed_CF518_unclaimed_CF524_unclaimed_CF530_unclaimed_CF53C_unclaimed_CF548_unclaimed_CF554_unclaimed_CF560_unclaimed_CF56C_unclaimed_CF578_unclaimed_CF584_unclaimed_CF590_unclaimed_CF59C_unclaimed_CF5A8_unclaimed_CF5B4_unclaimed_CF5C0_unclaimed_CF5CC_unclaimed_CF5D8_unclaimed_CF5E4_unclaimed_CF5F0_unclaimed_CF5FC_unclaimed_CF608_unclaimed_CF614_unclaimed_CF620_unclaimed_CF62C_unclaimed_CF638_unclaimed_CF644_unclaimed_CF650 */
unsigned int g_PlayerStateNormalCallbacks16TrailWords[1] = {
    0x80104458,
};
#endif

/* 800CEA50_2.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_timing_16_us_rev1.c */
unsigned int g_PlayerStateNormalTiming16Words[2] = {
    0x00080000, 0x00000001,
};
#endif
