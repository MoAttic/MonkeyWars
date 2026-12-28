#include "FRONTEND/JOIN_RANDOMIZEJOINREQUESTENTRIES.H"
#include "COMMON/MENULISTSCREEN.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "TYPES.H"
#include "motech/status.h"
#include "input/in_actions.h"
#include "ui/screens/select_state.h"
#include "COMMON/RUNTIME_GLOBALS.H"

/** Join requests a match setup seats. */
static constexpr int JOIN_REQUEST_COUNT = 3;

/** Menu choice the scenario setup reads after the join screen closes. */
static constexpr s32 JOIN_CHOICE_DONE = 21;


/** Clears the three join requests: id -1 and zero everywhere else. */
void Join_ResetJoinRequestEntries(void) {
    s32 i;

    for (i = 0; i < 3; i++) {
        g_joinRequestEntries[i].id = -1;
        g_joinRequestEntries[i].variant = 0;
        g_joinRequestEntries[i].word8 = 0;
        g_joinRequestEntries[i].variantC = 0;
    }
}

s32 Join_CountOpenPlayerSlots(void) {
    s32 count = 0;

    for (s32 i = 0; i < IN_PLAYERS; i++) {
        if (g_gameSettings.playerSettings[i].enabled == 1) {
            count++;
        }
    }
    /* Seated local players leave the other pads' places open to join requests. */
    return count >= 1 && count < IN_PLAYERS ? IN_PLAYERS - count : 0;
}

s32 Join_CountUsedSlots(void) {
    s32 count = 0;
    s32 i;

    for (i = 0; i < 3; i++) {
        if (g_joinRequestEntries[i].id >= 0) {
            count++;
        }
    }
    return count;
}

s32 Join_GetJoinRankThreshold(s32 column, s32 row) {
    if (column <= 0 || column > 5 || row < 0 || row >= 5) {
        return 0;
    }
    return g_rewardScoreBudgets[row][column - 1];
}

s32 Join_ScoreJoinRequestEntries(void) {
    s32 score = 0;
    s32 points = 0;

    for (s32 i = 0; i < JOIN_REQUEST_COUNT; i++) {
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

/**
 * Steps the rank of the join request the open join screen edits.
 * @return 0 on success, MOTECH_ERR_INVALID when the select state names no request.
 */
s32 Join_CycleJoinRequestRank(s32 unused0, s32 unused1, u32 eventData, s32 eventValue) {
    const int row = UI_SelectStateGet()->bot;

    (void)unused0;
    (void)unused1;
    (void)eventData;
    (void)eventValue;
    if (row < 0 || row >= JOIN_REQUEST_COUNT) {
        return MOTECH_ERR_INVALID;
    }
    g_joinRequestEntries[row].word8 = (s32)(((u32)g_joinRequestEntries[row].word8 + 1u) % 5u);
    return 0;
}
