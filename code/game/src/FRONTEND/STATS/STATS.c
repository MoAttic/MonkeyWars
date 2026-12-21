#include "PORT/STORAGE_VIEW.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "FRONTEND/FRONTEND_ACCUMULATEPLAYERSTATISTICS.H"
#include "motech/status.h"
#include "ui/screens/trials_screens.h"

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotIndices ((s8 (*)[400])ProfilePlayerBytes())
extern unsigned char g_playerSettings[];
#define g_playerSettings STORAGE_VIEW(g_playerSettings, PlayerStatisticsCountView [])

/**
 * Reads one accumulated statistic of one local player for the player stats screen.
 * @param player Local player slot, 0 to 3.
 * @param stat TRIALS_STAT_KILLS or TRIALS_STAT_DEATHS.
 * @param value Receives the accumulated count.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a slot, statistic or destination out of range.
 */
int G_TrialsStat(int player, int stat, int *value) {
    if (!value || player < 0 || player >= 4) {
        return MOTECH_ERR_INVALID;
    }
    if (stat == TRIALS_STAT_KILLS) {
        *value = g_playerStatisticsAccumulatedKills[player][0];
        return MOTECH_OK;
    }
    if (stat == TRIALS_STAT_DEATHS) {
        *value = g_playerStatisticsAccumulatedDeaths[player][0];
        return MOTECH_OK;
    }
    return MOTECH_ERR_INVALID;
}

/* Adds the current record's deltas to both running totals of each player still in play, capping each at 99999. */
void Frontend_AccumulatePlayerStatistics(void) {
    s32 playerIndex;
    s32 accumulatedCount;
    PlayerStatisticsCountView *playerOptions;

    for (playerIndex = 0; playerIndex < 4; playerIndex++) {
        if (g_profileSlotIndices[playerIndex][0] >= 0) {
            playerOptions = &g_playerSettings[playerIndex];
            accumulatedCount = g_playerStatisticsAccumulatedKills[playerIndex][0] + playerOptions->totalKills;
            if (accumulatedCount > 99999) {
                g_playerStatisticsAccumulatedKills[playerIndex][0] = 99999;
            } else {
                g_playerStatisticsAccumulatedKills[playerIndex][0] = accumulatedCount;
            }
            accumulatedCount = g_playerStatisticsAccumulatedDeaths[playerIndex][0] + playerOptions->totalDeaths;
            if (accumulatedCount > 99999) {
                g_playerStatisticsAccumulatedDeaths[playerIndex][0] = 99999;
            } else {
                g_playerStatisticsAccumulatedDeaths[playerIndex][0] = accumulatedCount;
            }
        }
    }
}
