#include <stdint.h>


/* g_rewardScoreBudgets_GRewarditemtiers.CPP */
#if defined(VERSION_US_REV1)
unsigned int g_rewardItemTierPairsUsRev1[10] = {
    0x00000063, 0x0000002E, 0x00000062, 0x0000002F, 0x00000061, 0x00000029, 0x0000005F, 0x0000002A,
    0x00000060, 0x00000030,
};

int g_rewardScoreBudgets[5][5] = {
    {0x00000005, 0x0000000A, 0x0000000F, 0x00000014, 0x00000019},
    {0x00000005, 0x0000000F, 0x00000014, 0x0000001E, 0x00000023},
    {0x0000000A, 0x00000014, 0x0000001E, 0x00000028, 0x00000032},
    {0x0000000A, 0x0000001E, 0x0000002D, 0x0000003C, 0x0000004B},
    {0x00000014, 0x00000028, 0x0000003C, 0x00000050, 0x00000064},
};
#endif

/* g_rewardItemTiers_GRewarditemtiers.CPP */
#if defined(VERSION_US_REV1)
#include "COMMON/RUNTIME_DECLARATIONS.H"
extern void *g_slotSelectionTextReferenceShared3[];
/* One reward tier row: the character id and the one entry language table holding its name. */
#define TIER_TEXT(table, byteOffset) ((const char *const *)&(table)[(byteOffset) / 4])
RewardTierRow g_rewardItemTiers[51] = {
    {0, TIER_TEXT(g_slotSelectionTextReferenceShared1, 8)}, {1, TIER_TEXT(g_slotSelectionTextReferenceShared1, 80)},
    {2, TIER_TEXT(g_slotSelectionTextReferenceShared1, 32)}, {3, TIER_TEXT(g_slotSelectionTextReferenceShared1, 44)},
    {4, TIER_TEXT(g_slotSelectionTextReferenceShared1, 92)}, {5, TIER_TEXT(g_slotSelectionTextReferenceShared1, 20)},
    {6, TIER_TEXT(g_slotSelectionTextReferenceShared3, 16)}, {7, TIER_TEXT(g_slotSelectionTextReferenceShared3, 28)},
    {8, TIER_TEXT(g_slotSelectionTextReferenceShared3, 4)}, {9, TIER_TEXT(g_slotSelectionTextReferenceShared1, 68)},
    {10, TIER_TEXT(g_slotSelectionTextReferenceShared3, 40)}, {-1, TIER_TEXT(g_slotSelectionTextReferenceShared1, 104)},
    {-1, TIER_TEXT(g_slotSelectionTextReferenceShared1, 112)}, {-1, TIER_TEXT(g_slotSelectionTextReferenceShared3, 0)},
    {-1, TIER_TEXT(g_slotSelectionTextReferenceShared1, 108)}, {17, TIER_TEXT(g_slotSelectionTextReferenceShared3, 52)},
    {18, TIER_TEXT(g_slotSelectionTextReferenceShared1, 56)}, {0, TIER_TEXT(g_slotSelectionTextReferenceShared1, 12)},
    {1, TIER_TEXT(g_slotSelectionTextReferenceShared1, 84)}, {2, TIER_TEXT(g_slotSelectionTextReferenceShared1, 36)},
    {3, TIER_TEXT(g_slotSelectionTextReferenceShared1, 48)}, {4, TIER_TEXT(g_slotSelectionTextReferenceShared1, 96)},
    {5, TIER_TEXT(g_slotSelectionTextReferenceShared1, 24)}, {6, TIER_TEXT(g_slotSelectionTextReferenceShared3, 20)},
    {7, TIER_TEXT(g_slotSelectionTextReferenceShared3, 32)}, {8, TIER_TEXT(g_slotSelectionTextReferenceShared3, 8)},
    {9, TIER_TEXT(g_slotSelectionTextReferenceShared1, 72)}, {10, TIER_TEXT(g_slotSelectionTextReferenceShared3, 44)},
    {-1, TIER_TEXT(g_slotSelectionTextReferenceShared1, 104)}, {-1, TIER_TEXT(g_slotSelectionTextReferenceShared1, 112)},
    {-1, TIER_TEXT(g_slotSelectionTextReferenceShared3, 0)}, {-1, TIER_TEXT(g_slotSelectionTextReferenceShared1, 108)},
    {17, TIER_TEXT(g_slotSelectionTextReferenceShared3, 56)}, {18, TIER_TEXT(g_slotSelectionTextReferenceShared1, 60)},
    {0, TIER_TEXT(g_slotSelectionTextReferenceShared1, 16)}, {1, TIER_TEXT(g_slotSelectionTextReferenceShared1, 88)},
    {2, TIER_TEXT(g_slotSelectionTextReferenceShared1, 40)}, {3, TIER_TEXT(g_slotSelectionTextReferenceShared1, 52)},
    {4, TIER_TEXT(g_slotSelectionTextReferenceShared1, 100)}, {5, TIER_TEXT(g_slotSelectionTextReferenceShared1, 28)},
    {6, TIER_TEXT(g_slotSelectionTextReferenceShared3, 24)}, {7, TIER_TEXT(g_slotSelectionTextReferenceShared3, 36)},
    {8, TIER_TEXT(g_slotSelectionTextReferenceShared3, 12)}, {9, TIER_TEXT(g_slotSelectionTextReferenceShared1, 76)},
    {10, TIER_TEXT(g_slotSelectionTextReferenceShared3, 48)}, {11, TIER_TEXT(g_slotSelectionTextReferenceShared1, 104)},
    {12, TIER_TEXT(g_slotSelectionTextReferenceShared1, 112)}, {13, TIER_TEXT(g_slotSelectionTextReferenceShared3, 0)},
    {14, TIER_TEXT(g_slotSelectionTextReferenceShared1, 108)}, {17, TIER_TEXT(g_slotSelectionTextReferenceShared3, 60)},
    {18, TIER_TEXT(g_slotSelectionTextReferenceShared1, 64)},
};
#endif
