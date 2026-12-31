#include "include_asm.h"
#include "COMMON/LONE/g_currentStagePreset.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/MENULISTSCREEN.H"
#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/STATERECAT91.H"
#include "ACHIEVE/MATCH_GETRESULTTEXT.H"
#include "COMMON/PLAYERPROFILES.H"
extern s32 Player_GetLevelProgress(Profile *, s32);

extern s32 Defs_TestBit(void *bitArray, s32 index);

extern void Defs_SetBitValue(u8 *, s32, s32);

extern void Player_IncrementLevelProgress(Profile *, s32);

extern void Player_SetAchievementFlag2F(Profile *, s32);

extern void Player_SetAchievementFlagByIndex(Profile *, s32);

extern void Player_AddTenToProfileValue14(Profile *);

extern void Player_AddFiftyToProfileValue15(Profile *);

extern void Player_AddFiftyToProfileValue16(Profile *);

extern void Player_AdvanceProfileProgress(Profile *);

/** What a reward code does to the profile. A code with no row is unknown. */
typedef enum RewardKind {
    REWARD_UNKNOWN,
    REWARD_NOTHING,
    REWARD_PROGRESS_TWICE,
    REWARD_PROGRESS_ONCE,
    REWARD_UNLOCK_FLAG,
    REWARD_ACHIEVEMENT_FLAG,
    REWARD_AMMO_TEN,
    REWARD_AMMO_FIFTY_15,
    REWARD_AMMO_FIFTY_16,
    REWARD_COUNT,
    REWARD_ADVANCE
} RewardKind;

typedef struct Reward {
    u8 kind;
    u8 flag;
} Reward;

enum {
    REWARD_CODES = 58,
    REWARD_PROFILES = sizeof g_localPlayerProfiles / sizeof g_localPlayerProfiles[0],
    REWARD_SAVE_SLOTS = sizeof((Profile *)0)->slotLevels / sizeof((Profile *)0)->slotLevels[0],
    REWARD_LEVEL_BITS = 8 * sizeof((Profile *)0)->slotLevels[0]
};

static const Reward k_rewards[REWARD_CODES] = {
    [1] = {REWARD_PROGRESS_TWICE, 0},     [2] = {REWARD_PROGRESS_ONCE, 0},      [3] = {REWARD_UNLOCK_FLAG, 4},
    [4] = {REWARD_ACHIEVEMENT_FLAG, 2},   [5] = {REWARD_UNLOCK_FLAG, 14},       [6] = {REWARD_ACHIEVEMENT_FLAG, 6},
    [7] = {REWARD_UNLOCK_FLAG, 7},        [8] = {REWARD_ACHIEVEMENT_FLAG, 16},  [9] = {REWARD_ACHIEVEMENT_FLAG, 5},
    [10] = {REWARD_ACHIEVEMENT_FLAG, 17}, [11] = {REWARD_UNLOCK_FLAG, 6},       [12] = {REWARD_ACHIEVEMENT_FLAG, 14},
    [13] = {REWARD_ACHIEVEMENT_FLAG, 4},  [14] = {REWARD_UNLOCK_FLAG, 12},      [15] = {REWARD_UNLOCK_FLAG, 10},
    [16] = {REWARD_AMMO_TEN, 0},          [17] = {REWARD_ACHIEVEMENT_FLAG, 8},  [18] = {REWARD_UNLOCK_FLAG, 8},
    [19] = {REWARD_UNLOCK_FLAG, 15},      [20] = {REWARD_ACHIEVEMENT_FLAG, 11}, [21] = {REWARD_ACHIEVEMENT_FLAG, 10},
    [22] = {REWARD_ACHIEVEMENT_FLAG, 3},  [23] = {REWARD_AMMO_FIFTY_16, 0},     [24] = {REWARD_AMMO_FIFTY_15, 0},
    [25] = {REWARD_UNLOCK_FLAG, 13},      [26] = {REWARD_UNLOCK_FLAG, 9},       [27] = {REWARD_ACHIEVEMENT_FLAG, 1},
    [28] = {REWARD_ACHIEVEMENT_FLAG, 9},  [29] = {REWARD_ACHIEVEMENT_FLAG, 7},  [30] = {REWARD_ACHIEVEMENT_FLAG, 13},
    [31] = {REWARD_UNLOCK_FLAG, 5},       [33] = {REWARD_UNLOCK_FLAG, 1},       [34] = {REWARD_ACHIEVEMENT_FLAG, 0},
    [37] = {REWARD_UNLOCK_FLAG, 11},      [52] = {REWARD_NOTHING, 0},           [53] = {REWARD_COUNT, 0},
    [57] = {REWARD_ADVANCE, 0},
};

/* Gives a profile one reward. Returns the result code of the text that names it, or -1 for an unknown kind. */
static s32 grant_reward(Profile *player, Reward reward, s32 result) {
    switch ((RewardKind)reward.kind) {
    case REWARD_PROGRESS_TWICE:
        Player_IncrementLevelProgress(player, player->slot);
        Player_IncrementLevelProgress(player, player->slot);
        break;
    case REWARD_PROGRESS_ONCE:
        Player_IncrementLevelProgress(player, player->slot);
        if ((u32)Player_GetLevelProgress(player, player->slot) % 2U == 0) {
            return 5001;
        }
        break;
    case REWARD_UNLOCK_FLAG:
        Player_SetAchievementFlag2F(player, reward.flag);
        break;
    case REWARD_ACHIEVEMENT_FLAG:
        Player_SetAchievementFlagByIndex(player, reward.flag);
        break;
    case REWARD_AMMO_TEN:
        Player_AddTenToProfileValue14(player);
        break;
    case REWARD_AMMO_FIFTY_15:
        Player_AddFiftyToProfileValue15(player);
        break;
    case REWARD_AMMO_FIFTY_16:
        Player_AddFiftyToProfileValue16(player);
        break;
    case REWARD_COUNT:
        player->count++;
        break;
    case REWARD_ADVANCE:
        Player_AdvanceProfileProgress(player);
        break;
    case REWARD_NOTHING:
        break;
    case REWARD_UNKNOWN:
    default:
        return -1;
    }
    return result;
}

/**
 * Gives a profile the reward of the current trial, once for each trial and save slot.
 * @param index Profile of the player.
 * @return 5000 plus the reward code (5001 when the single progress step leaves an even count), or -1 when nothing was
 *         given.
 */
s32 Match_ApplyLevelCompletionReward(s32 index) {
    const bool known = index >= 0 && index < REWARD_PROFILES;
    const bool staged =
        g_currentStagePreset != nullptr && g_selectedLevelId >= 0 && g_selectedLevelId < REWARD_LEVEL_BITS;
    if (!known || !staged) {
        return -1;
    }
    Profile *player = &g_localPlayerProfiles[index];
    if (player->slot >= REWARD_SAVE_SLOTS || Defs_TestBit(player->slotLevels[player->slot], g_selectedLevelId) != 0) {
        return -1;
    }
    Defs_SetBitValue(player->slotLevels[player->slot], g_selectedLevelId, 1);
    const u32 code = *((const u8 *)(g_currentStagePreset));
    if (code >= REWARD_CODES) {
        return -1;
    }
    return grant_reward(player, k_rewards[code], (s32)code + 5000);
}

/* Returns the message text for a result of Match_ApplyLevelCompletionReward. Result 5002 picks between two texts by the
   parity of the first player's level progress. Any other result has no text. */
char *Match_GetResultText(s32 result) {
    static const struct {
        s32 result;
        void **text;
    } k_texts[] = {
        {5001, &g_matchResult5001TextDe}, {5004, &g_matchResult5004TextDe}, {5005, &g_matchResult5005TextDe},
        {5006, &g_matchResult5006TextDe}, {5007, &g_matchResult5007TextDe}, {5008, &g_matchResult5008TextDe},
        {5009, &g_matchResult5009TextDe}, {5010, &g_matchResult5010TextDe}, {5011, &g_matchResult5011TextDe},
        {5012, &g_matchResult5012TextDe}, {5013, &g_matchResult5013TextDe}, {5014, &g_matchResult5014TextDe},
        {5015, &g_matchResult5015TextDe}, {5016, &g_matchResult5016TextDe}, {5017, &g_matchResult5017TextDe},
        {5018, &g_matchResult5018TextDe}, {5019, &g_matchResult5019TextDe}, {5020, &g_matchResult5020TextDe},
        {5021, &g_matchResult5021TextDe}, {5022, &g_matchResult5022TextDe}, {5023, &g_matchResult5023TextDe},
        {5024, &g_matchResult5024TextDe}, {5025, &g_matchResult5025TextDe}, {5026, &g_matchResult5026TextDe},
        {5027, &g_matchResult5027TextDe}, {5028, &g_matchResult5028TextDe}, {5029, &g_matchResult5029TextDe},
        {5030, &g_matchResult5030TextDe}, {5031, &g_matchResult5031TextDe}, {5033, &g_matchResult5033TextDe},
        {5034, &g_matchResult5034TextDe}, {5037, &g_matchResult5037TextDe}, {5052, &g_matchResult5052TextDe},
        {5053, &g_matchResult5053TextDe}, {5057, &g_matchResult5057TextDe},
    };

    if (result == 5002) {
        Profile *player = g_localPlayerProfiles;
        if ((u32)Player_GetLevelProgress(player, player->slot) % 2U == 0) {
            return (char *)g_matchResult5002UnplayedTextDe;
        }
        return (char *)g_matchResult5002PlayedTextDe;
    }
    for (size_t i = 0; i < sizeof k_texts / sizeof k_texts[0]; i++) {
        if (k_texts[i].result == result) {
            return (char *)*k_texts[i].text;
        }
    }
    return 0;
}
