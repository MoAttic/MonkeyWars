/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Awards the medals a player earned at the end of a match and lists the first two new ones.
 */
#include "ACHIEVE/achieve_match_setup.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "TYPES.H"
#include "FRONTEND/ACHIEVEMENT/ACHIEVEMENT.H"

extern s32 Defs_TestBit(void *bitArray, s32 index);
extern void Defs_SetBitValue(u8 *, s32, s32);

#define g_matchAchievementQualificationFlagA (*((u8 *)(SettingsStorage() + 0x24)))

/** The people a match beside the player needs for the medal over all of them, the medals of the play counts and the new medals a
 * match lists. */
enum { AWARD_OTHERS = 3, AWARD_PLAY_MEDALS = 36, AWARD_LISTED = 2 };

/** A time limit past this is no real one, and converting it to an integer would be undefined. */
static constexpr f32 AWARD_TIME_LIMIT_MAX = 1.0e9f;

/** The new medals of one match. */
typedef struct AwardList {
    u8 *bits;
    s32 *awarded;
    s32 count;
} AwardList;

/**
 * Tells whether the profile lacks a medal.
 * @param list The list of the player.
 * @param medal The medal.
 * @return True when the medal is not earned yet.
 */
static bool award_open(const AwardList *list, s32 medal) {
    return Defs_TestBit(list->bits, medal) == 0;
}

/**
 * Gives the player a medal and lists it while there is room.
 * @param list The list of the player.
 * @param medal The medal.
 */
static void award_give(AwardList *list, s32 medal) {
    Defs_SetBitValue(list->bits, medal, 1);
    if (list->count < AWARD_LISTED) {
        list->awarded[list->count++] = medal;
    }
}

/**
 * Tells whether a score was reached quickly enough: in a short match type, or with few minutes played.
 * @param score The score of the player.
 * @param target The score the medal asks for.
 * @param flag_limit The match types below this number count without a clock.
 * @param minutes The minutes the medal allows.
 * @return True when the medal is earned.
 */
static bool award_quick(s32 score, s32 target, u32 flag_limit, f32 minutes) {
    if (score < target) {
        return false;
    }
    if (g_matchAchievementQualificationFlagA - 1U < flag_limit) {
        return true;
    }
    const f32 limit = g_gameSettings.counters.timeLimit;
    if (!(limit >= 0.0f && limit < AWARD_TIME_LIMIT_MAX)) {
        return false;
    }
    const f32 elapsed = (f32)(s32)(limit * (1.0f / 15.0f) * (1.0f / 60.0f));
    return (f32)g_gameSettings.laps - elapsed <= minutes;
}

/**
 * Tells whether the match was long and hard enough for the medals of a whole match.
 * @return True for at least ten minutes and a frag limit of at least twenty.
 */
static bool award_long_match(void) {
    return g_gameSettings.laps >= 10 && g_gameSettings.players >= 20;
}

/**
 * Tells whether at least three other people play and each of them finished at least ten ahead of this one.
 * @param player The player.
 * @return True when so.
 */
static bool award_all_others_ahead(s32 player) {
    const s32 score = g_gameSettings.playerSettings[player].score;
    s32 others = 0;
    for (s32 i = 0; i < IN_PLAYERS; i++) {
        const Shared_PlayerSettingsRecord *other = &g_gameSettings.playerSettings[i];
        const bool person = i != player && other->enabled == 1 && other->locked == 0;
        if (person && other->score - score < 10) {
            return false;
        }
        others += person;
    }
    return others >= AWARD_OTHERS;
}

/**
 * Gives the player a medal that the match earned and the profile lacks.
 * @param list The list of the player.
 * @param medal The medal.
 * @param earned True when the match earned it.
 */
static void award_if(AwardList *list, s32 medal, bool earned) {
    if (earned && award_open(list, medal)) {
        award_give(list, medal);
    }
}

/**
 * Finds the seat of a human who finished a match that counts for medals.
 * @param player Player slot.
 * @return The settings of the seat, or nullptr.
 */
static const Shared_PlayerSettingsRecord *award_seat(s32 player) {
    if (player < 0 || player >= IN_PLAYERS || Achieve_MatchQualifies() == 0) {
        return nullptr;
    }
    const Shared_PlayerSettingsRecord *status = &g_gameSettings.playerSettings[player];
    if (status->enabled != 1 || status->locked != 0) {
        return nullptr;
    }
    return status;
}

/**
 * Gives the medals for the matches the player has played.
 * @param list The list of the player.
 * @param player Player slot.
 */
static void award_play_medals(AwardList *list, s32 player) {
    for (s32 i = 0; i < AWARD_PLAY_MEDALS; i++) {
        award_if(list, i, g_localPlayerProfiles[player].plays[i] >= 2);
    }
}

/**
 * Gives a human of the finished match the medals it earned.
 * @param player Player slot below IN_PLAYERS.
 * @param awarded Receives the first two new medals, -1 for none. Another slot changes nothing but these.
 */
void Frontend_AwardMatchAchievements(s32 player, s32 *awarded) {
    if (awarded == nullptr) {
        return;
    }
    awarded[0] = -1;
    awarded[1] = -1;
    const Shared_PlayerSettingsRecord *status = award_seat(player);
    if (status == nullptr) {
        return;
    }
    AwardList list = {g_localPlayerProfiles[player].achievementFlags, awarded, 0};
    award_play_medals(&list, player);
    award_if(&list, 36, award_quick(status->score, 15, 5, 5.0f));
    award_if(&list, 37, award_quick(status->score, 25, 10, 10.0f));
    award_if(&list, 38, status->score == 0 && award_long_match());
    award_if(&list, 39, status->total >= 5);
    award_if(&list, 40, g_gameSettings.players >= 20 && award_all_others_ahead(player));
    award_if(&list, 41, g_localPlayerProfiles[player].wins > 1000);
    award_if(&list, 42, g_localPlayerProfiles[player].deaths > 1000);
    award_if(&list, 43, status->rewardStatistic >= 10 && award_long_match());
    award_if(&list, 44, status->unknown02 == 0 && award_long_match());
}
