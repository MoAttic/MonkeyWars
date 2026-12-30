#include "FRONTEND/JOIN_RANDOMIZEJOINREQUESTENTRIES.H"
#include "COMMON/MENULISTSCREEN.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "TYPES.H"
#include "input/in_players.h"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "FRONTEND/JOIN/JOIN_CYCLEJOINREQUESTRANK.H"

/** Menu choice the scenario setup reads after the join screen closes. */
static constexpr s32 JOIN_CHOICE_DONE = 21;


/** Clears the join requests: id -1 and zero everywhere else. */
void Join_ResetJoinRequestEntries(void) {
    s32 i;

    for (i = 0; i < JOIN_REQUESTS; i++) {
        g_joinRequestEntries[i].id = -1;
        g_joinRequestEntries[i].variant = 0;
        g_joinRequestEntries[i].word8 = 0;
        g_joinRequestEntries[i].variantC = 0;
    }
}

s32 Join_CountOpenPlayerSlots(void) {
    s32 open = JOIN_REQUESTS;

    /* A bot of the match before is no person. */
    for (s32 i = 0; i < IN_PLAYERS; i++) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        open -= seat->enabled == 1 && !seat->locked;
    }
    return open;
}

s32 Join_CountUsedSlots(void) {
    s32 count = 0;
    s32 i;

    for (i = 0; i < JOIN_REQUESTS; i++) {
        if (g_joinRequestEntries[i].id >= 0) {
            count++;
        }
    }
    return count;
}

s32 Join_GetJoinRankThreshold(s32 column, s32 row) {
    return Join_Budget(row, column);
}

s32 Join_ScoreJoinRequestEntries(void) {
    s32 score = 0;
    s32 points = 0;

    for (s32 i = 0; i < JOIN_REQUESTS; i++) {
        if (g_joinRequestEntries[i].id >= 0) {
            const s32 variant = g_joinRequestEntries[i].variant;
            /* A tier with no award of its own repeats the previous one. */
            if (variant >= 0 && variant <= 2) {
                points = (s32)(5u << (u32)variant);
            }
            score += points;
        }
    }
    return score;
}

s32 Join_FindJoinModelIndex(s32 row, s32 id) {
    if (row < 0 || row >= 3) {
        return 0;
    }
    for (s32 i = 0; i < 17; i++) {
        if (g_rewardItemTiers[row * 17 + i].id == id) {
            return i;
        }
    }
    return 0;
}

/**
 * Reports the choice the join screen leaves for the scenario setup.
 * @return 0.
 */
s32 Join_RequestJoinOptionsExit(void) {
    Random_SetMenuChoiceResult(JOIN_CHOICE_DONE);
    return 0;
}

/**
 * Reports the choice a back out of the join screen leaves for the scenario setup.
 * @return 0.
 */
s32 Join_RequestJoinOptionsExitAlternate(void) {
    Random_SetMenuChoiceResult(JOIN_CHOICE_DONE);
    return 0;
}
