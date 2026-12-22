#include "PORT/STORAGE_VIEW.H"
#include "FRONTEND/JOIN_RANDOMIZEJOINREQUESTENTRIES.H"
#include "COMMON/MENULISTSCREEN.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "TYPES.H"
#include "motech/status.h"
#include "ui/screens/select_state.h"

/** Join requests a match setup seats. */
static constexpr int JOIN_REQUEST_COUNT = 3;

/** Menu choice the scenario setup reads after the join screen closes. */
static constexpr s32 JOIN_CHOICE_DONE = 21;

extern unsigned char g_playerSettings[];
#define g_playerSettings STORAGE_VIEW(g_playerSettings, PlayerFrontendCountOpenPlayerSlots [])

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
    s32 count;
    s32 i;
    s32 result;
    PlayerFrontendCountOpenPlayerSlots *player;

    count = 0;
    player = g_playerSettings;
    for (i = 0; i < 4; i++) {
        if (player[i].active == 1) {
            count++;
        }
    }
    result = 0;
    switch (count) {
    case 1:
        result = 3;
        break;
    case 2:
        result = 2;
        break;
    case 3:
        result = 1;
        break;
    }
    return result;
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
    s32 previous = column - 1;

    if (column <= 0) {
        return 0;
    }
    return g_rewardScoreBudgets[row * 5 + previous];
}

s32 Join_ScoreJoinRequestEntries(void) {
    s32 score;
    s32 points;
    s32 i;

    score = 0;
    points = 0;
    for (i = 0; i < 3; i++) {
        if (g_joinRequestEntries[i].id >= 0) {
            switch (g_joinRequestEntries[i].variant) {
            case 0:
                points = 5;
                break;
            case 1:
                points = 10;
                break;
            case 2:
                points = 20;
                break;
            }
            score += points;
        }
    }
    return score;
}

s32 Join_FindJoinModelIndex(s32 row, s32 id) {
    s32 i;

    for (i = 0; i < 17; i++) {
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
    const int row = UI_SelectStateGet()->player;

    (void)unused0;
    (void)unused1;
    (void)eventData;
    (void)eventValue;
    if (row < 0 || row >= JOIN_REQUEST_COUNT) {
        return MOTECH_ERR_INVALID;
    }
    g_joinRequestEntries[row].word8 = (g_joinRequestEntries[row].word8 + 1) % 5;
    return 0;
}
