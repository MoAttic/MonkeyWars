/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The unlock tiers, played levels, boss tracks, trial rewards, level presets and level weapons of the game library, each
 * with the values of the original game and with indexes past its records, which must change nothing. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/PLAYERPROFILES.H"
#include "ACHIEVE/ACHIEVE.H"
#include "ACHIEVE/achieve_match_setup.H"
#include "ACHIEVE/MATCH_GETRESULTTEXT.H"
#include "input/in_players.h"
#include "test_check.h"

#include <limits.h>
#include <string.h>

extern void Defs_SetBitValue(u8 *bitArray, s32 index, s32 value);
extern s32 Defs_TestBit(void *bitArray, s32 index);
extern s32 Achieve_AwardCharacterCompletionUnlock(s32 player);
extern s32 Achieve_CountEarnedAchievements(s32 index);
extern void Achieve_MarkLevelPlayed(s32 slot);
extern s32 Match_ApplyLevelCompletionReward(s32 index);
extern char *Match_UpdateRankText(s32 index);
extern void Match_UpdateMatchCounters(s32 playerIndex, s32 counterIndex);
extern void Achieve_ApplyPlayerOptionOverrides(SharedPlayer *player);
extern void Achieve_EnableLevelWeapons(SharedPlayer *player);

enum { PROFILES = IN_PLAYERS, PRESET_HEADER = 22, PRESET_BYTES = 42, PRESET_COLUMNS = 20, PRESET_ROWS = 4, WEAPON_BASE = 1219 };

static const void *s_level_data;

/** Stands in for the level data of the pack. */
void *Scene_GetBlLevelData(void *table, s32 key)
{
    (void)table;
    (void)key;
    return (void *)s_level_data;
}

static Profile s_before[PROFILES];

static void reset(void)
{
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_selectedLevelId = 0;
    s_level_data = nullptr;
}

static void remember(void)
{
    memcpy(s_before, g_localPlayerProfiles, sizeof s_before);
}

/** Whether two records hold the same bytes, padding included: a refused call must write none of them. */
static bool same_bytes(const void *first, const void *second, size_t size)
{
    return memcmp(first, second, size) == 0;
}

static void check_untouched(const char *what)
{
    Test_Check(same_bytes(s_before, g_localPlayerProfiles, sizeof s_before), what);
}

static void check_tiers(void)
{
    static const struct { int count, weapon_thirteen, weapon_thirty_one; } tiers[] = {
        {0, 0, 0}, {1, 0, 0}, {2, 2, 0}, {3, 2, 0}, {25, 2, 0}, {26, 2, 2}, {27, 2, 2}, {28, 3, 2}, {49, 3, 2}, {50, 3, 3},
    };
    for (size_t i = 0; i < sizeof tiers / sizeof tiers[0]; i++) {
        reset();
        Profile *profile = &g_localPlayerProfiles[1];
        for (int bit = 0; bit < tiers[i].count; bit++)
            Defs_SetBitValue(profile->achievementFlags, bit, 1);
        const u8 *levels = (const u8 *)profile + offsetof(Profile, achievementFlags);
        Test_Check(Achieve_CountEarnedAchievements(1) == tiers[i].count, "every set achievement is counted");
        Achieve_UpdateUnlockTiers(1);
        Test_Check(levels[13] == tiers[i].weapon_thirteen, "the first weapon has the level of its tier");
        Test_Check(levels[31] == tiers[i].weapon_thirty_one, "the last weapon has the level of its tier");
    }
}

static void check_profile_bounds(void)
{
    static const s32 outside[] = {INT_MIN, -1, PROFILES, INT_MAX};

    reset();
    g_gameSettings.controllerMode = 1;
    g_gameSettings.counters.humanWon = 1;
    g_selectedLevelId = 35;
    memset(g_localPlayerProfiles, 0x5A, sizeof g_localPlayerProfiles);
    remember();
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; i++) {
        s32 award = 7;
        Achieve_UpdateUnlockTiers(outside[i]);
        Achieve_MarkLevelPlayed(outside[i]);
        Achieve_AwardAllMilestoneAchievement(outside[i], &award);
        Test_Check(Achieve_AwardMilestoneCompletion(outside[i]) == -1, "no track for a seat without a profile");
        Test_Check(Achieve_AwardCharacterCompletionUnlock(outside[i]) == -1, "no unlock for a seat without a profile");
        Test_Check(Achieve_CountEarnedAchievements(outside[i]) == 0, "a seat without a profile has no achievements");
        Test_Check(Match_ApplyLevelCompletionReward(outside[i]) == -1, "no reward for a seat without a profile");
        Match_UpdateMatchCounters(outside[i], 0);
        Test_Check(award == 7, "no award is written for a seat without a profile");
    }
    Test_Check(Match_UpdateRankText(-1) != nullptr && Match_UpdateRankText(PROFILES) != nullptr,
               "a seat without a profile has the first rank title");
    check_untouched("an index past the profiles changes none");
}

static void check_played_levels(void)
{
    for (int mode = 1; mode <= 4; mode++) {
        reset();
        g_gameSettings.controllerMode = (u8)mode;
        g_selectedLevelId = 39;
        Achieve_MarkLevelPlayed(3);
        Test_Check(Defs_TestBit(g_localPlayerProfiles[3].levelFlags[mode - 1], 39) != 0, "the last level bit is set");
    }
    remember();
    g_selectedLevelId = 40;
    Achieve_MarkLevelPlayed(0);
    g_selectedLevelId = -1;
    Achieve_MarkLevelPlayed(0);
    g_selectedLevelId = 0;
    g_gameSettings.controllerMode = 0;
    Achieve_MarkLevelPlayed(0);
    g_gameSettings.controllerMode = 5;
    Achieve_MarkLevelPlayed(0);
    check_untouched("a level or mode with no flag changes nothing");
}

static void check_tracks_and_unlocks(void)
{
    static const s32 bosses[] = {4, 9, 22, 35};
    s32 award = -1;

    reset();
    g_gameSettings.playerSettings[2].enabled = 1;
    for (size_t i = 0; i < sizeof bosses / sizeof bosses[0]; i++) {
        Achieve_AwardAllMilestoneAchievement(2, &award);
        Test_Check(award == -1, "the award waits for all four bosses");
        g_selectedLevelId = bosses[i];
        Test_Check(Achieve_AwardMilestoneCompletion(2) == 5052, "a boss is rewarded once");
        Test_Check(Achieve_AwardMilestoneCompletion(2) == -1, "a beaten boss gives nothing");
    }
    g_gameSettings.playerSettings[2].locked = 1;
    Achieve_AwardAllMilestoneAchievement(2, &award);
    Test_Check(award == -1, "a bot seat gets no award");
    g_gameSettings.playerSettings[2].locked = 0;
    Achieve_AwardAllMilestoneAchievement(2, &award);
    Test_Check(award == 49, "all four bosses give the last achievement");

    reset();
    g_gameSettings.controllerMode = 1;
    g_gameSettings.counters.humanWon = 1;
    g_selectedLevelId = 35;
    g_gameSettings.playerSettings[0].character = 4;
    Test_Check(Achieve_AwardCharacterCompletionUnlock(0) == -1, "the fifth character reports no award");
    Test_Check(Defs_TestBit(&g_localPlayerProfiles[0].achievementFlags[7], 14) != 0, "but its flag is set");
    g_gameSettings.playerSettings[0].character = 0;
    Test_Check(Achieve_AwardCharacterCompletionUnlock(0) == 17, "the first character reports its flag");
    Test_Check(Achieve_AwardCharacterCompletionUnlock(0) == -1, "a flag is reported once");
    g_gameSettings.playerSettings[0].character = 5;
    (void)Achieve_AwardCharacterCompletionUnlock(0);
    g_gameSettings.playerSettings[0].character = 7;
    (void)Achieve_AwardCharacterCompletionUnlock(0);
    Test_Check(Defs_TestBit(&g_localPlayerProfiles[0].achievementFlags[7], 11) != 0, "three characters open a group");
}

static s32 reward_for(u8 code, s32 level)
{
    static Preset preset;
    preset.recorded = code;
    g_currentStagePreset = &preset;
    g_selectedLevelId = level;
    return Match_ApplyLevelCompletionReward(0);
}

static void check_rewards(void)
{
    reset();
    Profile *profile = &g_localPlayerProfiles[0];
    Test_Check(reward_for(1, 0) == 5001 && profile->levelProgress[0] == 2, "code 1 counts two steps");
    Test_Check(reward_for(1, 0) == -1 && profile->levelProgress[0] == 2, "a trial rewards once");
    Test_Check(reward_for(2, 1) == 5002, "an odd count reports 5002");
    Test_Check(reward_for(2, 2) == 5001, "an even count reports 5001");
    Test_Check(reward_for(52, 3) == 5052, "code 52 reports without an effect");
    Test_Check(reward_for(53, 4) == 5053 && profile->count == 1, "code 53 counts");
    Test_Check(reward_for(0, 5) == -1 && reward_for(32, 6) == -1 && reward_for(56, 7) == -1, "unused codes give nothing");
    Test_Check(reward_for(58, 8) == -1 && reward_for(UINT8_MAX, 9) == -1, "codes past the table give nothing");

    remember();
    Test_Check(reward_for(1, 40) == -1 && reward_for(1, -1) == -1, "a level past the flags gives nothing");
    g_currentStagePreset = nullptr;
    g_selectedLevelId = 10;
    Test_Check(Match_ApplyLevelCompletionReward(0) == -1, "a missing preset gives nothing");
    check_untouched("a refused reward changes nothing");
    profile->slot = 20;
    remember();
    Test_Check(reward_for(1, 11) == -1, "a save slot past the records gives nothing");
    check_untouched("a bad save slot changes nothing");
}

static void check_presets(void)
{
    static _Alignas(8) u8 table[PRESET_HEADER + (PRESET_ROWS * PRESET_COLUMNS * PRESET_BYTES)];

    reset();
    Test_Check(Achieve_CopyPreset(0, 0, 0) == nullptr, "a level with no table has no preset");
    for (size_t row = 0; row < PRESET_ROWS; row++)
        for (size_t column = 0; column < PRESET_COLUMNS; column++)
            table[PRESET_HEADER + (((row * PRESET_COLUMNS) + column) * PRESET_BYTES)] =
                (u8)((row * PRESET_COLUMNS) + column);
    s_level_data = table;
    const Preset *last = Achieve_CopyPreset(0, PRESET_ROWS - 1, PRESET_COLUMNS - 1);
    Test_Check(last != nullptr && last->recorded == (PRESET_ROWS * PRESET_COLUMNS) - 1, "the last preset is copied");
    Test_Check(Achieve_CopyPreset(0, PRESET_ROWS, 0) == nullptr && Achieve_CopyPreset(0, -1, 0) == nullptr,
               "a row past the modes is refused");
    Test_Check(Achieve_CopyPreset(0, 0, PRESET_COLUMNS) == nullptr && Achieve_CopyPreset(0, 0, -1) == nullptr,
               "a column past the characters is refused");
}

static void check_weapons(void)
{
    static SharedPlayer player;
    static Shared_PlayerSettingsRecord settings;
    static struct Model model;
    static const u16 level[] = {0, 0, 0, WEAPON_BASE + 21, WEAPON_BASE + 22, UINT16_MAX, 0, WEAPON_BASE, 0, 0, 0};

    reset();
    memset(&player, 0, sizeof player);
    memset(&settings, 0, sizeof settings);
    settings.enabled = 1;
    player.record = &settings;
    s_level_data = level;
    Achieve_EnableLevelWeapons(&player);
    Test_Check(player.slots[21].kind == 1 && player.slots[21].category == 0, "the last weapon is enabled");
    Test_Check(player.slots[0].kind == 1 && player.slots[0].category == 4, "a weapon takes the key of its place");

    memset(player.slots, 0, sizeof player.slots);
    memset(&model, 0, sizeof model);
    model.slots[0] = WEAPON_BASE + 2;
    model.slots[1] = WEAPON_BASE + 22;
    model.slots[2] = INT_MAX;
    player.actor.definition = &model;
    memset(g_localPlayerProfiles[0].unlockFlags, 0xFF, sizeof g_localPlayerProfiles[0].unlockFlags);
    Achieve_ApplyProfileWeaponUnlocks(&player);
    Test_Check(player.slots[2].kind == 1, "an unlocked weapon is given");
    for (int i = 0; i < 22; i++)
        Test_Check(i == 2 || player.slots[i].kind == 0, "a weapon past the slots is ignored");

    memset(player.slots, 0, sizeof player.slots);
    settings.slot = PROFILES;
    Achieve_ApplyProfileWeaponUnlocks(&player);
    Test_Check(player.slots[2].kind == 0, "a settings record with no profile gives nothing");
    settings.weapons[21] = 1;
    settings.loadout[21] = 5;
    Achieve_ApplyPlayerOptionOverrides(&player);
    Test_Check(player.slots[21].kind == 1 && player.slots[21].category == 5, "the chosen loadout is applied");

    Achieve_ApplyProfileWeaponUnlocks(nullptr);
    Achieve_ApplyPlayerOptionOverrides(nullptr);
    Achieve_EnableLevelWeapons(nullptr);
    player.record = nullptr;
    Achieve_ApplyProfileWeaponUnlocks(&player);
    Achieve_ApplyPlayerOptionOverrides(&player);
    Achieve_EnableLevelWeapons(&player);
}

/**
 * Runs the achievement checks.
 *
 * @return 0 when every check holds.
 */
int main(void)
{
    check_tiers();
    check_profile_bounds();
    check_played_levels();
    check_tracks_and_unlocks();
    check_rewards();
    check_presets();
    check_weapons();
    puts("achieve rules: ok");
    return 0;
}
