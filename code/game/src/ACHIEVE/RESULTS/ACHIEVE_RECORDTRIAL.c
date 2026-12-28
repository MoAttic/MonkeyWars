/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Records a won trial in the profiles of its players, as the cartridge does when its trial results open, and writes
 * the players that came from a Controller Pak back to it.
 */
#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"

#include <stdio.h>
#include <string.h>

#include "ACHIEVE/ACHIEVE.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/STATERECAT91.H"
#include "TYPES.H"
#include "motech/status.h"
#include "ui/screens/pak_pages.h"

extern s32 Defs_TestBit(void *bitArray, s32 index);
extern void Defs_SetBitValue(u8 *bitArray, s32 index, s32 value);
extern void Achieve_MarkLevelPlayed(s32 slot);
extern s32 Achieve_AwardCharacterCompletionUnlock(s32 player);
extern s32 Match_ApplyLevelCompletionReward(s32 index);
extern f32 g_resultTimeToSeconds;

/** Play modes that keep finished trials. */
enum { TRIAL_ONE_PLAYER = 1, TRIAL_TWO_PLAYER = 2, TRIAL_TIMED = 3, TRIAL_CAMPAIGN = 4 };
/** Seats that can hold a player with a profile, and the last trial of the ladder. */
enum { TRIAL_SEATS = 4, TRIAL_LAST = 35 };
/** Achievements of the four boss trials, on levels 4, 9, 22 and 35. */
enum { BADGE_NONE = -1, BADGE_BASTILLE = 45, BADGE_MANTID = 46, BADGE_SYMBIONT = 47, BADGE_TAL_SET = 48 };
/** Achievement counts that open the second and third unlock group. */
enum { GROUP_TWO_COUNT = 18, GROUP_THREE_COUNT = 36 };

/** What the last finished trial gave its player. */
static TrialOutcome s_outcome = {.reward = -1, .badge = -1, .unlocked = -1};

/** How the last save since the match ended went. */
static const char *s_save_text = "";

/**
 * Tells whether a seat holds a human of the match.
 * @param seat Seat 0 to TRIAL_SEATS minus one.
 * @return True for an enabled seat that is no bot.
 */
static bool seat_is_human(int seat) {
    const Shared_PlayerSettingsRecord *settings = &g_gameSettings.playerSettings[seat];
    return settings->enabled == 1 && settings->locked == 0;
}

/**
 * Finds the player of a one player trial.
 * @return The first enabled seat, or seat 0 when none is.
 */
static int first_seat(void) {
    for (int seat = 0; seat < TRIAL_SEATS; seat++) {
        if (g_gameSettings.playerSettings[seat].enabled == 1) {
            return seat;
        }
    }
    return 0;
}

/**
 * Finds the achievement of a boss trial.
 * @param level Level id of the trial.
 * @return The achievement, or BADGE_NONE for a trial with no boss.
 */
static int boss_badge(s32 level) {
    switch (level) {
    case 4:
        return BADGE_BASTILLE;
    case 9:
        return BADGE_MANTID;
    case 22:
        return BADGE_SYMBIONT;
    case TRIAL_LAST:
        return BADGE_TAL_SET;
    default:
        return BADGE_NONE;
    }
}

/**
 * Records a won one player trial. The last trial opens the next character and starts the ladder over.
 * @param seat Seat of the player.
 */
static void record_one_player(int seat) {
    Profile *profile = &g_localPlayerProfiles[seat];
    const int badge = boss_badge(g_selectedLevelId);

    Achieve_MarkLevelPlayed(seat);
    /* The reward is given once for each trial and save slot: a trial won before answers with no reward. */
    if (g_currentStagePreset != nullptr && g_currentStagePreset->recorded != 0 && g_selectedLevelId >= 0 &&
        Defs_TestBit(profile->slotLevels[profile->slot], g_selectedLevelId)) {
        s_outcome.repeated = 1;
    } else {
        s_outcome.reward = Match_ApplyLevelCompletionReward(seat);
    }
    if (badge != BADGE_NONE && !Defs_TestBit(profile->achievementFlags, badge)) {
        Defs_SetBitValue(profile->achievementFlags, badge, 1);
        s_outcome.badge = badge;
        Achieve_UpdateUnlockTiers(seat);
    }
    if (profile->count >= GROUP_TWO_COUNT) {
        Defs_SetBitValue(&profile->groupFlags, 1, 1);
    }
    if (profile->count >= GROUP_THREE_COUNT) {
        Defs_SetBitValue(&profile->groupFlags, 2, 1);
    }
    if (g_selectedLevelId >= TRIAL_LAST) {
        const s8 character = g_gameSettings.playerSettings[seat].character;
        if (character >= 0) {
            Defs_SetBitValue(profile->kindFlags, (u8)character, 1);
        }
        memset(profile->levelFlags[0], 0, sizeof profile->levelFlags[0]);
        s_outcome.unlocked = Achieve_AwardCharacterCompletionUnlock(seat);
    }
}

/** Records a won two player trial for each human: the boss milestone, the award for all four and the finished trial. */
static void record_two_players(void) {
    for (int seat = 0; seat < TRIAL_SEATS; seat++) {
        s32 award = BADGE_NONE;
        if (!seat_is_human(seat)) {
            continue;
        }
        (void)Achieve_AwardMilestoneCompletion(seat);
        Achieve_AwardAllMilestoneAchievement(seat, &award);
        Achieve_UpdateUnlockTiers(seat);
        Achieve_MarkLevelPlayed(seat);
    }
}

/**
 * Records a won timed trial and keeps the shortest time the player needed.
 * @param seat Seat of the player.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a trial with no preset.
 */
static int record_timed(int seat) {
    const s32 levels = (s32)(sizeof g_localPlayerProfiles[seat].times / sizeof g_localPlayerProfiles[seat].times[0]);
    if (g_selectedLevelId < 0 || g_selectedLevelId >= levels) {
        return MOTECH_ERR_NOT_FOUND;
    }
    s32 *best = &g_localPlayerProfiles[seat].times[g_selectedLevelId];
    const Preset *preset = Achieve_CopyPreset(g_selectedLevelId, 3, 0);

    if (preset == nullptr) {
        return MOTECH_ERR_NOT_FOUND;
    }
    const s32 used = preset->time - (s32)(g_gameSettings.counters.timeLimit * g_resultTimeToSeconds);
    Achieve_MarkLevelPlayed(seat);
    if (*best == 0 || used < *best) {
        *best = used;
    }
    return MOTECH_OK;
}

/**
 * Tells whether a seat holds a human that came from a Controller Pak. A profile with the fresh flag was made for this visit
 * and belongs to no card.
 * @param seat Seat 0 to TRIAL_SEATS minus one.
 * @return True for a player with a card to go back to.
 */
static bool seat_has_card(int seat) {
    return seat_is_human(seat) && g_localPlayerProfiles[seat].player >= 0 && g_localPlayerProfiles[seat].fresh == 0;
}

bool Achieve_CanSavePlayers(void) {
    for (int seat = 0; seat < TRIAL_SEATS; seat++) {
        if (seat_has_card(seat)) {
            return true;
        }
    }
    return false;
}

int Achieve_SavePlayers(void) {
    int refused = MOTECH_OK;

    for (int seat = 0; seat < TRIAL_SEATS; seat++) {
        const Profile *profile = &g_localPlayerProfiles[seat];
        uint8_t record[IN_PAKFMT_PROFILE_BYTES];
        static_assert(sizeof *profile == sizeof record, "a card holds the profile record of the game");
        if (!seat_has_card(seat)) {
            continue;
        }
        memcpy(record, profile, sizeof record);
        const int saved = Pak_PlayerSave(profile->player, profile->owner, record);
        if (saved != MOTECH_OK) {
            (void)fprintf(stderr, "results: saving player %d to the card in slot %d refused, status %d\n", seat + 1,
                          profile->player + 1, saved);
            refused = refused != MOTECH_OK ? refused : saved;
        }
        s_save_text = refused != MOTECH_OK ? "THE PLAYER COULD NOT BE SAVED" : "PLAYER SAVED";
    }
    return refused;
}

/**
 * Records a trial the humans won and saves every player that came from a card.
 * @return MOTECH_OK, or the first refusal of a card or of a trial with no preset.
 */
int Achieve_RecordTrialResult(void) {
    s_save_text = "";
    s_outcome = (TrialOutcome){.serial = s_outcome.serial + 1, .player = first_seat(), .reward = -1, .badge = -1,
                               .unlocked = -1};
    if (g_gameSettings.counters.humanWon != 1) {
        s_outcome.failed = 1;
        return MOTECH_OK;
    }
    switch (g_gameSettings.controllerMode) {
    case TRIAL_ONE_PLAYER:
        record_one_player(first_seat());
        break;
    case TRIAL_TWO_PLAYER:
        record_two_players();
        break;
    case TRIAL_TIMED: {
        const int recorded = record_timed(first_seat());
        if (recorded != MOTECH_OK) {
            return recorded;
        }
        s_outcome.ladder_done = g_selectedLevelId == TRIAL_LAST;
        break;
    }
    case TRIAL_CAMPAIGN:
        Achieve_MarkLevelPlayed(first_seat());
        s_outcome.campaign_done = g_selectedLevelId == TRIAL_LAST;
        break;
    default:
        return MOTECH_OK;
    }
    return Achieve_SavePlayers();
}

void Achieve_GiveReward(int reward, const char *words) {
    s_outcome.reward = reward;
    s_outcome.words = words;
}

const TrialOutcome *Achieve_TrialOutcome(void) {
    return &s_outcome;
}

const char *Achieve_SaveText(void) {
    return s_save_text;
}
