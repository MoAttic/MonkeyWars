#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "FRONTEND/FRONTEND_ACCUMULATEPLAYERSTATISTICS.H"
#include "PORT/HONORS_ROSTER.H"
#include "PORT/PLAYER_STORE.H"

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotIndices ((s8 (*)[400])ProfilePlayerBytes())

#include <string.h>

#include "motech/status.h"
#include "input/in_players.h"
#include "qcommon/com_format.h"
#include "ui/screens/trials_screens.h"

extern char *Match_RankTitleOf(const Profile *profile);

/** Bytes of one player's profile record, and where its icon count, win count and achievement bits sit in it. */
constexpr int PROFILE_RECORD_BYTES = 400;
constexpr int PROFILE_ICONS_OFFSET = 0x17;
constexpr int PROFILE_WINS_OFFSET = 0x70;
constexpr int PROFILE_MEDAL_BITS_OFFSET = 0x4A;
/** Bytes of the name at the start of the record, with no end mark when all are used. */
constexpr int PROFILE_NAME_BYTES = 8;

/**
 * Tells whether a profile holds a medal.
 * @param record The profile record.
 * @param medal The medal.
 * @return True for an earned medal.
 */
static bool holds_medal(const unsigned char *record, int medal) {
    const unsigned bits = record[PROFILE_MEDAL_BITS_OFFSET + medal / 8];
    return (bits >> ((unsigned)medal % 8u) & 1u) != 0u;
}

/**
 * Reads one accumulated count of one local player for the Badges screen.
 * @param player Local player slot, 0 to BADGES_PLAYERS minus one.
 * @param stat A BADGES_STAT value.
 * @param value Receives the count.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a slot, statistic or destination out of range.
 */
int G_BadgesStat(int player, int stat, int *value) {
    if (!value || player < 0 || player >= BADGES_PLAYERS) {
        return MOTECH_ERR_INVALID;
    }
    const unsigned char *record = ProfileStorage() + (size_t)PROFILE_RECORD_BYTES * (size_t)player;
    switch (stat) {
    case BADGES_STAT_KILLS:
        *value = g_playerStatisticsAccumulatedKills[player][0];
        return MOTECH_OK;
    case BADGES_STAT_DEATHS:
        *value = g_playerStatisticsAccumulatedDeaths[player][0];
        return MOTECH_OK;
    case BADGES_STAT_WINS:
        *value = *(const s32 *)(const void *)(record + PROFILE_WINS_OFFSET);
        return MOTECH_OK;
    case BADGES_STAT_MEDALS: {
        int medals = 0;
        for (int bit = 0; bit < BADGES_MEDAL_TOTAL; bit++) {
            medals += holds_medal(record, bit);
        }
        *value = medals;
        return MOTECH_OK;
    }
    case BADGES_STAT_ICONS:
        *value = record[PROFILE_ICONS_OFFSET];
        return MOTECH_OK;
    default:
        return MOTECH_ERR_INVALID;
    }
}

/**
 * Reads the pak, the name, the rank and the medals of a saved player on show. With no saved player the first place reads as
 * one with no name and no medal.
 * @param player The place in the list of PORT/HONORS_ROSTER.H.
 * @param out Receives them.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a place or destination out of range.
 */
int G_BadgesPlayer(int player, BadgesPlayer *out) {
    const int count = HonorsRoster_Count();
    if (!out || player < 0 || player >= (count > 0 ? count : 1)) {
        return MOTECH_ERR_INVALID;
    }
    static const Profile nobody;
    const Profile *profile = count > 0 ? G_HonorsRecord(player) : &nobody;
    const unsigned char *record = (const unsigned char *)profile;
    static_assert(sizeof out->name > PROFILE_NAME_BYTES, "a whole name and its end mark fit");
    Com_Text(out->pak, sizeof out->pak, "%s", HonorsRoster_PakName(player));
    memcpy(out->name, record, PROFILE_NAME_BYTES);
    out->name[PROFILE_NAME_BYTES] = '\0';
    out->rank = Match_RankTitleOf(profile);
    for (int medal = 0; medal < BADGES_MEDAL_TOTAL; medal++) {
        out->medal[medal] = holds_medal(record, medal);
    }
    return MOTECH_OK;
}

/**
 * Reads what a medal is given for.
 * @param medal The medal, 0 to BADGES_MEDAL_TOTAL minus one.
 * @return The words, or nullptr for a number that is no medal.
 */
const char *G_BadgesMedalName(int medal) {
    if (medal < 0 || medal >= BADGES_MEDAL_TOTAL) {
        return nullptr;
    }
    return *(const char *const *)g_focusUnlockEntries[medal].text;
}

/* Adds the current record's deltas to both running totals of each player whose record the match counts for, capping each at
   99999. */
void Frontend_AccumulatePlayerStatistics(void) {
    s32 playerIndex;
    s32 accumulatedCount;
    Shared_PlayerSettingsRecord *playerOptions;

    for (playerIndex = 0; playerIndex < IN_PLAYERS; playerIndex++) {
        playerOptions = &g_gameSettings.playerSettings[playerIndex];
        /* A bot may sit in the slot of a profile loaded for a match before. */
        const bool person = playerOptions->locked == 0 && g_profileSlotIndices[playerIndex][0] >= 0;
        if (person && PlayerStore_KeepsRecord(playerIndex)) {
            accumulatedCount = g_playerStatisticsAccumulatedKills[playerIndex][0] + playerOptions->score;
            if (accumulatedCount > 99999) {
                g_playerStatisticsAccumulatedKills[playerIndex][0] = 99999;
            } else {
                g_playerStatisticsAccumulatedKills[playerIndex][0] = accumulatedCount;
            }
            accumulatedCount = g_playerStatisticsAccumulatedDeaths[playerIndex][0] + playerOptions->unknown02;
            if (accumulatedCount > 99999) {
                g_playerStatisticsAccumulatedDeaths[playerIndex][0] = 99999;
            } else {
                g_playerStatisticsAccumulatedDeaths[playerIndex][0] = accumulatedCount;
            }
        }
    }
}
