#include <stdint.h>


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
#line 13
uintptr_t g_slotSelectionMenuEventHandlerRecordsUsRev1[27] = {
    0x00000E08, 0x00000010, (uintptr_t)g_Frontend_AnimateSlotSelectionMenuAddress, 0x00000E07, 0x00000010, (uintptr_t)g_Menu_PositionSelectionMenuModelAddress, 0x0000000A, 0x00000010,
    (uintptr_t)g_Menu_HandleNextProfileEventAddress, 0x00000E0A, 0x00000010, (uintptr_t)g_Menu_DrawMenuBlockModelAddress, 0x00000E06, 0x00000010, (uintptr_t)g_Frontend_CreateSlotSelectionMenuAddress, 0x00000E03,
    0x00000010, (uintptr_t)g_Focus_FreeMenuBlockAddress, 0x00000002, 0x00000010, (uintptr_t)g_Menu_BeginSelectionMenuExitAddress, 0x00000001, 0x00000010, (uintptr_t)g_Menu_ConsumeSelectionMenuEventAddress,
    0x00000000, 0x00000000, 0x00000000,
};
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
#line 40
/* A reward tier row: the character id and the address of its name text. */
typedef struct RewardTierRow {
    int id;
    void *text;
} RewardTierRow;
RewardTierRow g_rewardItemTiers[51] = {
    0, (void *)(g_slotSelectionTextReferenceShared1 + 8), 1, (void *)(g_slotSelectionTextReferenceShared1 + 80),
    2, (void *)(g_slotSelectionTextReferenceShared1 + 32), 3, (void *)(g_slotSelectionTextReferenceShared1 + 44),
    4, (void *)(g_slotSelectionTextReferenceShared1 + 92), 5, (void *)(g_slotSelectionTextReferenceShared1 + 20),
    6, (void *)(g_slotSelectionTextReferenceShared3 + 16), 7, (void *)(g_slotSelectionTextReferenceShared3 + 28),
    8, (void *)(g_slotSelectionTextReferenceShared3 + 4), 9, (void *)(g_slotSelectionTextReferenceShared1 + 68),
    10, (void *)(g_slotSelectionTextReferenceShared3 + 40), -1, (void *)(g_slotSelectionTextReferenceShared1 + 104),
    -1, (void *)(g_slotSelectionTextReferenceShared1 + 112), -1, (void *)g_slotSelectionTextReferenceShared3,
    -1, (void *)(g_slotSelectionTextReferenceShared1 + 108), 17, (void *)(g_slotSelectionTextReferenceShared3 + 52),
    18, (void *)(g_slotSelectionTextReferenceShared1 + 56), 0, (void *)(g_slotSelectionTextReferenceShared1 + 12),
    1, (void *)(g_slotSelectionTextReferenceShared1 + 84), 2, (void *)(g_slotSelectionTextReferenceShared1 + 36),
    3, (void *)(g_slotSelectionTextReferenceShared1 + 48), 4, (void *)(g_slotSelectionTextReferenceShared1 + 96),
    5, (void *)(g_slotSelectionTextReferenceShared1 + 24), 6, (void *)(g_slotSelectionTextReferenceShared3 + 20),
    7, (void *)(g_slotSelectionTextReferenceShared3 + 32), 8, (void *)(g_slotSelectionTextReferenceShared3 + 8),
    9, (void *)(g_slotSelectionTextReferenceShared1 + 72), 10, (void *)(g_slotSelectionTextReferenceShared3 + 44),
    -1, (void *)(g_slotSelectionTextReferenceShared1 + 104), -1, (void *)(g_slotSelectionTextReferenceShared1 + 112),
    -1, (void *)g_slotSelectionTextReferenceShared3, -1, (void *)(g_slotSelectionTextReferenceShared1 + 108),
    17, (void *)(g_slotSelectionTextReferenceShared3 + 56), 18, (void *)(g_slotSelectionTextReferenceShared1 + 60),
    0, (void *)(g_slotSelectionTextReferenceShared1 + 16), 1, (void *)(g_slotSelectionTextReferenceShared1 + 88),
    2, (void *)(g_slotSelectionTextReferenceShared1 + 40), 3, (void *)(g_slotSelectionTextReferenceShared1 + 52),
    4, (void *)(g_slotSelectionTextReferenceShared1 + 100), 5, (void *)(g_slotSelectionTextReferenceShared1 + 28),
    6, (void *)(g_slotSelectionTextReferenceShared3 + 24), 7, (void *)(g_slotSelectionTextReferenceShared3 + 36),
    8, (void *)(g_slotSelectionTextReferenceShared3 + 12), 9, (void *)(g_slotSelectionTextReferenceShared1 + 76),
    10, (void *)(g_slotSelectionTextReferenceShared3 + 48), 11, (void *)(g_slotSelectionTextReferenceShared1 + 104),
    12, (void *)(g_slotSelectionTextReferenceShared1 + 112), 13, (void *)g_slotSelectionTextReferenceShared3,
    14, (void *)(g_slotSelectionTextReferenceShared1 + 108), 17, (void *)(g_slotSelectionTextReferenceShared3 + 60),
    18, (void *)(g_slotSelectionTextReferenceShared1 + 64),
};
#line 68
#endif

/* g_rewardItemLabelPointerTailUsRev1_GRewarditemtiers.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E3594_unclaimed_E4390_unclaimed_E441C_unclaimed_E45B4 */
extern char g_slotSelectionTextReferenceShared4[];
void *g_rewardItemLabelPointerTailUsRev1[3] = {
    { 0x800D7490u }, { 0x800D7494u }, { 0x800D7498u },
};
#endif
