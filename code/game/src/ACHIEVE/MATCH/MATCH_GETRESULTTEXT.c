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

/**
 * Gives a profile the reward of the current trial, once for each trial and save slot.
 * @param index Profile of the player.
 * @return 5000 plus the reward code (5001 when the single progress step leaves an even count), or -1 when nothing was
 *         given.
 */
s32 Match_ApplyLevelCompletionReward(s32 index) {
    if (index < 0 || index >= REWARD_PROFILES || g_currentStagePreset == nullptr || g_selectedLevelId < 0 ||
        g_selectedLevelId >= REWARD_LEVEL_BITS) {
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
    const Reward reward = k_rewards[code];
    s32 result = (s32)code + 5000;
    switch ((RewardKind)reward.kind) {
    case REWARD_PROGRESS_TWICE:
        Player_IncrementLevelProgress(player, player->slot);
        Player_IncrementLevelProgress(player, player->slot);
        break;
    case REWARD_PROGRESS_ONCE:
        Player_IncrementLevelProgress(player, player->slot);
        if ((u32)Player_GetLevelProgress(player, player->slot) % 2U == 0) {
            result = 5001;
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
        result = -1;
        break;
    }
    return result;
}

/* Returns the message text for a result of Match_ApplyLevelCompletionReward. Result 5002 picks between two texts by the
   parity of the first player's level progress. Any other result has no text. */
char *Match_GetResultText(s32 result) {
    Profile *player = g_localPlayerProfiles;
    char *text = 0;

    if (result < 0) {
        return text;
    }
    switch (result) {
    case 5001:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5001TextDe)), g_matchResult5001TextEu, g_matchResult5001TextEu, g_languageIndex);
        break;
    case 5002:
        if ((u32)Player_GetLevelProgress(player, player->slot) % 2U == 0) {
            text =RW_LOCALIZED_TEXT(((char *)(g_matchResult5002UnplayedTextDe)), g_matchResult5002UnplayedTextEu, g_matchResult5002UnplayedTextEu, g_languageIndex);
        } else {
            text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5002PlayedTextDe)), g_matchResult5002PlayedTextEu, g_matchResult5002PlayedTextEu, g_languageIndex);
        }
        break;
    case 5004:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5004TextDe)), g_matchResult5004TextEu, g_matchResult5004TextEu, g_languageIndex);
        break;
    case 5005:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5005TextDe)), g_matchResult5005TextEu, g_matchResult5005TextEuX, g_languageIndex);
        break;
    case 5006:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5006TextDe)), g_matchResult5006TextEu, g_matchResult5006TextEu, g_languageIndex);
        break;
    case 5007:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5007TextDe)), g_matchResult5007TextEu, g_matchResult5007TextEu, g_languageIndex);
        break;
    case 5008:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5008TextDe)), g_matchResult5008TextEu, g_matchResult5008TextEu, g_languageIndex);
        break;
    case 5009:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5009TextDe)), g_matchResult5009TextEu, g_matchResult5009TextEu, g_languageIndex);
        break;
    case 5010:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5010TextDe)), g_matchResult5010TextEu, g_matchResult5010TextEuX, g_languageIndex);
        break;
    case 5011:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5011TextDe)), g_matchResult5011TextEu, g_matchResult5011TextEuX, g_languageIndex);
        break;
    case 5012:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5012TextDe)), g_matchResult5012TextEu, g_matchResult5012TextEu, g_languageIndex);
        break;
    case 5013:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5013TextDe)), g_matchResult5013TextEu, g_matchResult5013TextEu, g_languageIndex);
        break;
    case 5014:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5014TextDe)), g_matchResult5014TextEu, g_matchResult5014TextEu, g_languageIndex);
        break;
    case 5015:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5015TextDe)), g_matchResult5015TextEu, g_matchResult5015TextEu, g_languageIndex);
        break;
    case 5016:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5016TextDe)), g_matchResult5016TextEu, g_matchResult5016TextEu, g_languageIndex);
        break;
    case 5017:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5017TextDe)), g_matchResult5017TextEu, g_matchResult5017TextEu, g_languageIndex);
        break;
    case 5018:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5018TextDe)), g_matchResult5018TextEu, g_matchResult5018TextEu, g_languageIndex);
        break;
    case 5019:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5019TextDe)), g_matchResult5019TextEu, g_matchResult5019TextEu, g_languageIndex);
        break;
    case 5020:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5020TextDe)), g_matchResult5020TextEu, g_matchResult5020TextEu, g_languageIndex);
        break;
    case 5021:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5021TextDe)), g_matchResult5021TextEu, g_matchResult5021TextEu, g_languageIndex);
        break;
    case 5022:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5022TextDe)), g_matchResult5022TextEu, g_matchResult5022TextEu, g_languageIndex);
        break;
    case 5023:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5023TextDe)), g_matchResult5023TextEu, g_matchResult5023TextEu, g_languageIndex);
        break;
    case 5024:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5024TextDe)), g_matchResult5024TextEu, g_matchResult5024TextEu, g_languageIndex);
        break;
    case 5025:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5025TextDe)), g_matchResult5025TextEu, g_matchResult5025TextEuX, g_languageIndex);
        break;
    case 5026:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5026TextDe)), g_matchResult5026TextEu, g_matchResult5026TextEuX, g_languageIndex);
        break;
    case 5027:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5027TextDe)), g_matchResult5027TextEu, g_matchResult5027TextEuX, g_languageIndex);
        break;
    case 5028:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5028TextDe)), g_matchResult5028TextEu, g_matchResult5028TextEu, g_languageIndex);
        break;
    case 5029:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5029TextDe)), g_matchResult5029TextEu, g_matchResult5029TextEu, g_languageIndex);
        break;
    case 5030:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5030TextDe)), g_matchResult5030TextEu, g_matchResult5030TextEu, g_languageIndex);
        break;
    case 5031:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5031TextDe)), g_matchResult5031TextEu, g_matchResult5031TextEu, g_languageIndex);
        break;
    case 5033:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5033TextDe)), g_matchResult5033TextEu, g_matchResult5033TextEu, g_languageIndex);
        break;
    case 5034:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5034TextDe)), g_matchResult5034TextEu, g_matchResult5034TextEuX, g_languageIndex);
        break;
    case 5037:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5037TextDe)), g_matchResult5037TextEu, g_matchResult5037TextEu, g_languageIndex);
        break;
    case 5057:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5057TextDe)), g_matchResult5057TextEu, g_matchResult5057TextEu, g_languageIndex);
        break;
    case 5052:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5052TextDe)), g_matchResult5052TextEu, g_matchResult5052TextEu, g_languageIndex);
        break;
    case 5053:
        text = RW_LOCALIZED_TEXT(((char *)(g_matchResult5053TextDe)), g_matchResult5053TextEu, g_matchResult5053TextEu, g_languageIndex);
        break;
    default:
        break;
    }
    return text;
}
