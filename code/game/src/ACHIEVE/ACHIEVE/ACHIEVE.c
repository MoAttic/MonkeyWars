#include <string.h>
#include "COMMON/HOST_LIBC.H"
#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/MENULISTSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/STATERECAT91.H"
#include "ACHIEVE/PRESET_AND_WEAPON_UNLOCK_VIEWS.H"
#include "PORT/GAME_OPTIONS.H"
#include "stddef.h"
#include "ACHIEVE/ACHIEVE.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/VECTOR4F.H"

extern s32 Defs_TestBit(void *bitArray, s32 index);
extern void Defs_SetBitValue(u8 *, s32, s32);
extern s32 Player_HasProfileUnlockFlag(u8 *, s32);
extern s32 Player_TestAchievementFlag7(Profile *, s32);
extern void Player_SetAchievementFlag7(Profile *, s32);
extern PresetTable *Scene_GetBlLevelData(void *table, s32 key);

enum {
    ACHIEVE_PROFILES = sizeof g_localPlayerProfiles / sizeof g_localPlayerProfiles[0],
    ACHIEVE_FLAGS = 50,
    ACHIEVE_PRESET_ROWS = 4,
    ACHIEVE_PRESET_COLUMNS = sizeof((PresetRow *)0)->presets / sizeof((PresetRow *)0)->presets[0],
    ACHIEVE_PLAY_MODES = sizeof((Profile *)0)->levelFlags / sizeof((Profile *)0)->levelFlags[0],
    ACHIEVE_LEVEL_BITS = 8 * sizeof((Profile *)0)->levelFlags[0],
    ACHIEVE_PLAYER_WEAPONS = sizeof((SharedPlayer *)0)->slots / sizeof((SharedPlayer *)0)->slots[0]
};

/** Whether an index names one of the profiles held in memory. */
static inline int is_profile(s32 index) {
    return index >= 0 && index < ACHIEVE_PROFILES;
}

/** The number of the fifty achievement flags a profile has set. */
static inline s32 count_achievements(s32 index) {
    s32 count = 0;

    for (s32 i = 0; i < ACHIEVE_FLAGS; i++) {
        if (Defs_TestBit(g_localPlayerProfiles[index].achievementFlags, i) == 1) {
            count++;
        }
    }
    return count;
}

/** The achievement a character's finished ladder sets, or -1 for a character with none. */
static s32 character_flag(s32 character) {
    switch (character) {
    case 0:
        return 17;
    case 1:
        return 6;
    case 2:
        return 3;
    case 3:
        return 4;
    case 4:
        return 14;
    case 5:
        return 1;
    case 6:
        return 18;
    case 7:
        return 8;
    case 8:
        return 9;
    case 9:
        return 10;
    case 17:
        return 2;
    default:
        return -1;
    }
}

/** Three character flags and the group achievement they open. */
typedef struct FlagGroup {
    u8 members[3];
    u8 award;
} FlagGroup;

/* True when all three members of a group are set and its award is not. */
static bool group_earned(Profile *record, const FlagGroup *group) {
    for (size_t i = 0; i < sizeof group->members / sizeof group->members[0]; i++) {
        if (Player_TestAchievementFlag7(record, group->members[i]) != 1) {
            return false;
        }
    }
    return Player_TestAchievementFlag7(record, group->award) == 0;
}

/** Sets each group achievement once all three of its members are set. */
static void award_groups(Profile *record) {
    static const FlagGroup groups[] = {{{17, 1, 8}, 11}, {{2, 6, 9}, 12}, {{3, 18, 10}, 13}};

    for (size_t i = 0; i < sizeof groups / sizeof groups[0]; i++) {
        if (group_earned(record, &groups[i])) {
            Player_SetAchievementFlag7(record, groups[i].award);
        }
    }
}

s32 Achieve_AwardCharacterCompletionUnlock(s32 p) {
    s32 given = -1;

    if (!is_profile(p)) {
        return given;
    }
    Profile *record = &g_localPlayerProfiles[p];
    if (g_gameSettings.controllerMode != 1 || g_gameSettings.counters.humanWon != 1 || g_selectedLevelId < 35) {
        return given;
    }
    /* A negative character reads as one with no flag. */
    const u8 character = (u8)g_gameSettings.playerSettings[p].character;
    const s32 flag = character_flag(character);
    if (flag >= 0 && Player_TestAchievementFlag7(record, flag) == 0) {
        Player_SetAchievementFlag7(record, flag);
        /* Character 4 sets its flag without reporting an award. */
        if (character != 4) {
            given = flag;
        }
    }
    award_groups(record);
    return given;
}

/* Upgrades the thirteen weapon levels of a profile from the number of its 50 achievement flags: every two achievements
   from 2 raise one more weapon to level 2 and, from 28, one more of twelve to level 3, in a fixed weapon order. */
void Achieve_UpdateUnlockTiers(s32 index) {
    static const u8 order[] = {13, 18, 14, 22, 15, 16, 23, 19, 30, 20, 17, 21, 31,
                               13, 18, 14, 22, 15, 16, 23, 30, 20, 17, 21, 31};
    enum { SECOND_LEVEL_STEPS = 13 };

    if (!is_profile(index)) {
        return;
    }
    /* The levels lie past the achievement bits, so they are reached from the start of the profile. */
    u8 *levels = (u8 *)&g_localPlayerProfiles[index] + offsetof(Profile, achievementFlags);
    const s32 count = count_achievements(index);

    for (s32 step = 0; step < (s32)sizeof order && count >= (step + 1) * 2; step++) {
        levels[order[step]] = step < SECOND_LEVEL_STEPS ? 2 : 3;
    }
}

Preset *Achieve_CopyPreset(s32 key, s32 row, s32 column) {
    const bool inRows = row >= 0 && row < ACHIEVE_PRESET_ROWS;
    const bool inColumns = column >= 0 && column < ACHIEVE_PRESET_COLUMNS;
    if (!inRows || !inColumns) {
        return nullptr;
    }
    const PresetTable *table = Scene_GetBlLevelData(&g_world, key);
    if (table == nullptr) {
        return nullptr;
    }
    /* The record holds one row per play mode. The declared array names only the first. */
    const u8 *rows = (const u8 *)table + offsetof(PresetTable, rows);
    const PresetRow *selected = (const PresetRow *)rows + row;
    memcpy(&g_achievementPresetCopy, &selected->presets[column], sizeof(Preset));
    return &g_achievementPresetCopy;
}

void Achieve_MarkLevelPlayed(s32 slot) {
    const s32 mode = g_gameSettings.controllerMode;

    const bool played = mode >= 1 && mode <= ACHIEVE_PLAY_MODES;
    const bool listed = g_selectedLevelId >= 0 && g_selectedLevelId < ACHIEVE_LEVEL_BITS;
    if (!is_profile(slot) || !played || !listed) {
        return;
    }
    Defs_SetBitValue(g_localPlayerProfiles[slot].levelFlags[mode - 1], g_selectedLevelId, 1);
}

/* The boss trials on stages 4, 9, 22 and 35 are tracks 0 to 3. The first win of a track reports award 5052. */
s32 Achieve_AwardMilestoneCompletion(s32 profileIndex) {
    s32 track;

    switch (g_selectedLevelId) {
    case 4:
        track = 0;
        break;
    case 9:
        track = 1;
        break;
    case 22:
        track = 2;
        break;
    case 35:
        track = 3;
        break;
    default:
        return -1;
    }
    if (!is_profile(profileIndex)) {
        return -1;
    }
    u8 *flags = &g_localPlayerProfiles[profileIndex].trackFlags;
    if (Defs_TestBit(flags, track) != 0) {
        return -1;
    }
    Defs_SetBitValue(flags, track, 1);
    return 5052;
}

/* Awards achievement 49 to an enabled human seat whose profile has all four boss tracks. */
void Achieve_AwardAllMilestoneAchievement(s32 player, s32 *award) {
    if (!is_profile(player) || award == nullptr) {
        return;
    }
    const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[player];
    Profile *profile = &g_localPlayerProfiles[player];
    if (record->enabled != 1 || record->locked != 0 || Defs_TestBit(profile->achievementFlags, 49) != 0) {
        return;
    }
    for (s32 i = 0; i < 4; i++) {
        if (Defs_TestBit(&profile->trackFlags, i) == 0) {
            return;
        }
    }
    Defs_SetBitValue(profile->achievementFlags, 49, 1);
    *award = 49;
}

s32 Achieve_CountEarnedAchievements(s32 index) {
    return is_profile(index) ? count_achievements(index) : 0;
}

/** Resource id of weapon 0. A model names its weapons by resource id. */
enum { ACHIEVE_WEAPON_BASE = 1219 };

/**
 * Gives a one player trial's human the weapons of the character that the player's profile unlocked, each in its slot.
 * Unlock All Weapons gives every one.
 * @param player Player with a definition and a settings record. A bot and an empty seat are left as they are.
 */
void Achieve_ApplyProfileWeaponUnlocks(SharedPlayer *player) {
    if (player == nullptr || player->record == nullptr) {
        return;
    }
    const Shared_PlayerSettingsRecord *settings = player->record;
    const Model *model = player->actor.definition;

    const bool sits = settings->locked != 1 && settings->enabled != 0;
    if (!sits || model == nullptr || !is_profile(settings->slot)) {
        return;
    }
    u8 *profile = (u8 *)&g_localPlayerProfiles[settings->slot];
    for (s32 i = 0; i < (s32)(sizeof model->slots / sizeof model->slots[0]); i++) {
        const s32 weapon = model->slots[i] - ACHIEVE_WEAPON_BASE;
        if (weapon < 0 || weapon >= ACHIEVE_PLAYER_WEAPONS) {
            continue;
        }
        if (Player_HasProfileUnlockFlag(profile, weapon) == 1 || G_OptionToggle("g_unlockAllWeapons")) {
            player->slots[weapon].kind = 1;
            player->slots[weapon].category = (s8)i;
        }
    }
}
