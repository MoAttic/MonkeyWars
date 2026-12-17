

/* g_slotSelectionMenuEventHandlerRecordsUsRev1_GRewarditemtiers.CPP */
#if defined(VERSION_US_REV1)
extern char g_Frontend_CreateSlotSelectionMenuAddress[];
extern char g_Frontend_AnimateSlotSelectionMenuAddress[];
extern char g_Focus_FreeMenuBlockAddress[];
extern char g_Menu_PositionSelectionMenuModelAddress[];
extern char g_Menu_DrawMenuBlockModelAddress[];
extern char g_Menu_HandleNextProfileEventAddress[];
extern char g_Menu_BeginSelectionMenuExitAddress[];
extern char g_Menu_ConsumeSelectionMenuEventAddress[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_slotSelectionMenuEventHandlerRecordsUsRev1, 4, 108)
".long 0x00000E08,0x00000010,g_Frontend_AnimateSlotSelectionMenuAddress,0x00000E07,0x00000010,g_Menu_PositionSelectionMenuModelAddress,0x0000000A,0x00000010\n"
".long g_Menu_HandleNextProfileEventAddress,0x00000E0A,0x00000010,g_Menu_DrawMenuBlockModelAddress,0x00000E06,0x00000010,g_Frontend_CreateSlotSelectionMenuAddress,0x00000E03\n"
".long 0x00000010,g_Focus_FreeMenuBlockAddress,0x00000002,0x00000010,g_Menu_BeginSelectionMenuExitAddress,0x00000001,0x00000010,g_Menu_ConsumeSelectionMenuEventAddress\n"
".long 0x00000000,0x00000000,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 13
unsigned int g_slotSelectionMenuEventHandlerRecordsUsRev1[27] = {
    0x00000E08, 0x00000010, (unsigned int)g_Frontend_AnimateSlotSelectionMenuAddress, 0x00000E07, 0x00000010, (unsigned int)g_Menu_PositionSelectionMenuModelAddress, 0x0000000A, 0x00000010,
    (unsigned int)g_Menu_HandleNextProfileEventAddress, 0x00000E0A, 0x00000010, (unsigned int)g_Menu_DrawMenuBlockModelAddress, 0x00000E06, 0x00000010, (unsigned int)g_Frontend_CreateSlotSelectionMenuAddress, 0x00000E03,
    0x00000010, (unsigned int)g_Focus_FreeMenuBlockAddress, 0x00000002, 0x00000010, (unsigned int)g_Menu_BeginSelectionMenuExitAddress, 0x00000001, 0x00000010, (unsigned int)g_Menu_ConsumeSelectionMenuEventAddress,
    0x00000000, 0x00000000, 0x00000000,
};
#endif
#line 19
#endif

/* g_rewardScoreBudgets_GRewarditemtiers.CPP */
#if defined(VERSION_US_REV1)
unsigned int g_rewardItemTierPairsUsRev1[10] = {
    0x00000063, 0x0000002E, 0x00000062, 0x0000002F, 0x00000061, 0x00000029, 0x0000005F, 0x0000002A,
    0x00000060, 0x00000030,
};

unsigned int g_rewardScoreBudgets[25] = {
    0x00000005, 0x0000000A, 0x0000000F, 0x00000014, 0x00000019, 0x00000005, 0x0000000F, 0x00000014,
    0x0000001E, 0x00000023, 0x0000000A, 0x00000014, 0x0000001E, 0x00000028, 0x00000032, 0x0000000A,
    0x0000001E, 0x0000002D, 0x0000003C, 0x0000004B, 0x00000014, 0x00000028, 0x0000003C, 0x00000050,
    0x00000064,
};
#endif

/* g_rewardItemTiers_GRewarditemtiers.CPP */
#if defined(VERSION_US_REV1)
extern char g_slotSelectionTextReferenceShared1[];
extern char g_slotSelectionTextReferenceShared3[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_rewardItemTiers, 4, 408)
".long 0x00000000,g_slotSelectionTextReferenceShared1+8,0x00000001,g_slotSelectionTextReferenceShared1+80,0x00000002,g_slotSelectionTextReferenceShared1+32,0x00000003,g_slotSelectionTextReferenceShared1+44\n"
".long 0x00000004,g_slotSelectionTextReferenceShared1+92,0x00000005,g_slotSelectionTextReferenceShared1+20,0x00000006,g_slotSelectionTextReferenceShared3+16,0x00000007,g_slotSelectionTextReferenceShared3+28\n"
".long 0x00000008,g_slotSelectionTextReferenceShared3+4,0x00000009,g_slotSelectionTextReferenceShared1+68,0x0000000A,g_slotSelectionTextReferenceShared3+40,0xFFFFFFFF,g_slotSelectionTextReferenceShared1+104\n"
".long 0xFFFFFFFF,g_slotSelectionTextReferenceShared1+112,0xFFFFFFFF,g_slotSelectionTextReferenceShared3,0xFFFFFFFF,g_slotSelectionTextReferenceShared1+108,0x00000011,g_slotSelectionTextReferenceShared3+52\n"
".long 0x00000012,g_slotSelectionTextReferenceShared1+56,0x00000000,g_slotSelectionTextReferenceShared1+12,0x00000001,g_slotSelectionTextReferenceShared1+84,0x00000002,g_slotSelectionTextReferenceShared1+36\n"
".long 0x00000003,g_slotSelectionTextReferenceShared1+48,0x00000004,g_slotSelectionTextReferenceShared1+96,0x00000005,g_slotSelectionTextReferenceShared1+24,0x00000006,g_slotSelectionTextReferenceShared3+20\n"
".long 0x00000007,g_slotSelectionTextReferenceShared3+32,0x00000008,g_slotSelectionTextReferenceShared3+8,0x00000009,g_slotSelectionTextReferenceShared1+72,0x0000000A,g_slotSelectionTextReferenceShared3+44\n"
".long 0xFFFFFFFF,g_slotSelectionTextReferenceShared1+104,0xFFFFFFFF,g_slotSelectionTextReferenceShared1+112,0xFFFFFFFF,g_slotSelectionTextReferenceShared3,0xFFFFFFFF,g_slotSelectionTextReferenceShared1+108\n"
".long 0x00000011,g_slotSelectionTextReferenceShared3+56,0x00000012,g_slotSelectionTextReferenceShared1+60,0x00000000,g_slotSelectionTextReferenceShared1+16,0x00000001,g_slotSelectionTextReferenceShared1+88\n"
".long 0x00000002,g_slotSelectionTextReferenceShared1+40,0x00000003,g_slotSelectionTextReferenceShared1+52,0x00000004,g_slotSelectionTextReferenceShared1+100,0x00000005,g_slotSelectionTextReferenceShared1+28\n"
".long 0x00000006,g_slotSelectionTextReferenceShared3+24,0x00000007,g_slotSelectionTextReferenceShared3+36,0x00000008,g_slotSelectionTextReferenceShared3+12,0x00000009,g_slotSelectionTextReferenceShared1+76\n"
".long 0x0000000A,g_slotSelectionTextReferenceShared3+48,0x0000000B,g_slotSelectionTextReferenceShared1+104,0x0000000C,g_slotSelectionTextReferenceShared1+112,0x0000000D,g_slotSelectionTextReferenceShared3\n"
".long 0x0000000E,g_slotSelectionTextReferenceShared1+108,0x00000011,g_slotSelectionTextReferenceShared3+60,0x00000012,g_slotSelectionTextReferenceShared1+64\n"
N64C_ASM_DATA_END);
#else
#line 40
unsigned int g_rewardItemTiers[102] = {
    0, (unsigned int)(g_slotSelectionTextReferenceShared1 + 8), 1, (unsigned int)(g_slotSelectionTextReferenceShared1 + 80),
    2, (unsigned int)(g_slotSelectionTextReferenceShared1 + 32), 3, (unsigned int)(g_slotSelectionTextReferenceShared1 + 44),
    4, (unsigned int)(g_slotSelectionTextReferenceShared1 + 92), 5, (unsigned int)(g_slotSelectionTextReferenceShared1 + 20),
    6, (unsigned int)(g_slotSelectionTextReferenceShared3 + 16), 7, (unsigned int)(g_slotSelectionTextReferenceShared3 + 28),
    8, (unsigned int)(g_slotSelectionTextReferenceShared3 + 4), 9, (unsigned int)(g_slotSelectionTextReferenceShared1 + 68),
    10, (unsigned int)(g_slotSelectionTextReferenceShared3 + 40), -1, (unsigned int)(g_slotSelectionTextReferenceShared1 + 104),
    -1, (unsigned int)(g_slotSelectionTextReferenceShared1 + 112), -1, (unsigned int)g_slotSelectionTextReferenceShared3,
    -1, (unsigned int)(g_slotSelectionTextReferenceShared1 + 108), 17, (unsigned int)(g_slotSelectionTextReferenceShared3 + 52),
    18, (unsigned int)(g_slotSelectionTextReferenceShared1 + 56), 0, (unsigned int)(g_slotSelectionTextReferenceShared1 + 12),
    1, (unsigned int)(g_slotSelectionTextReferenceShared1 + 84), 2, (unsigned int)(g_slotSelectionTextReferenceShared1 + 36),
    3, (unsigned int)(g_slotSelectionTextReferenceShared1 + 48), 4, (unsigned int)(g_slotSelectionTextReferenceShared1 + 96),
    5, (unsigned int)(g_slotSelectionTextReferenceShared1 + 24), 6, (unsigned int)(g_slotSelectionTextReferenceShared3 + 20),
    7, (unsigned int)(g_slotSelectionTextReferenceShared3 + 32), 8, (unsigned int)(g_slotSelectionTextReferenceShared3 + 8),
    9, (unsigned int)(g_slotSelectionTextReferenceShared1 + 72), 10, (unsigned int)(g_slotSelectionTextReferenceShared3 + 44),
    -1, (unsigned int)(g_slotSelectionTextReferenceShared1 + 104), -1, (unsigned int)(g_slotSelectionTextReferenceShared1 + 112),
    -1, (unsigned int)g_slotSelectionTextReferenceShared3, -1, (unsigned int)(g_slotSelectionTextReferenceShared1 + 108),
    17, (unsigned int)(g_slotSelectionTextReferenceShared3 + 56), 18, (unsigned int)(g_slotSelectionTextReferenceShared1 + 60),
    0, (unsigned int)(g_slotSelectionTextReferenceShared1 + 16), 1, (unsigned int)(g_slotSelectionTextReferenceShared1 + 88),
    2, (unsigned int)(g_slotSelectionTextReferenceShared1 + 40), 3, (unsigned int)(g_slotSelectionTextReferenceShared1 + 52),
    4, (unsigned int)(g_slotSelectionTextReferenceShared1 + 100), 5, (unsigned int)(g_slotSelectionTextReferenceShared1 + 28),
    6, (unsigned int)(g_slotSelectionTextReferenceShared3 + 24), 7, (unsigned int)(g_slotSelectionTextReferenceShared3 + 36),
    8, (unsigned int)(g_slotSelectionTextReferenceShared3 + 12), 9, (unsigned int)(g_slotSelectionTextReferenceShared1 + 76),
    10, (unsigned int)(g_slotSelectionTextReferenceShared3 + 48), 11, (unsigned int)(g_slotSelectionTextReferenceShared1 + 104),
    12, (unsigned int)(g_slotSelectionTextReferenceShared1 + 112), 13, (unsigned int)g_slotSelectionTextReferenceShared3,
    14, (unsigned int)(g_slotSelectionTextReferenceShared1 + 108), 17, (unsigned int)(g_slotSelectionTextReferenceShared3 + 60),
    18, (unsigned int)(g_slotSelectionTextReferenceShared1 + 64),
};
#endif
#line 68
#endif

/* g_rewardItemLabelPointerTailUsRev1_GRewarditemtiers.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E3594_unclaimed_E4390_unclaimed_E441C_unclaimed_E45B4 */
extern char g_slotSelectionTextReferenceShared4[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_rewardItemLabelPointerTailUsRev1[3] = {
    { 0x800D7490u }, { 0x800D7494u }, { 0x800D7498u },
};
#else
#line 115
void *g_rewardItemLabelPointerTailUsRev1[3] = {
    (void *)(g_slotSelectionTextReferenceShared4 + 204), (void *)(g_slotSelectionTextReferenceShared4 + 208), (void *)(g_slotSelectionTextReferenceShared4 + 212),
};
#endif
#endif
