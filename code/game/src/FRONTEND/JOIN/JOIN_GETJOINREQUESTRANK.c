#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "FRONTEND/JOIN_GETJOINREQUESTRANK.H"

/* Scores the entries (5, 10 or 20 points by kind for each active one, repeating the previous award for other kinds) and returns the first of five ranks whose threshold for the active-entry count reaches the score, 4 when none does, or zero with no active entry. */

static inline s32 entryScore(void) {
    s32 score;
    s32 points;
    s32 i;

    score = 0;
    points = 0;
    for (i = 0; i < JOIN_REQUESTS; i++) {
        if (g_joinRequestEntries[i].id >= 0) {
            const s32 variant = g_joinRequestEntries[i].variant;
            if (variant >= 0 && variant <= 2) {
                points = (s32)(5u << (u32)variant);
            }
            score += points;
        }
    }
    return score;
}


static inline s32 activeCount(void) {
    s32 count;
    s32 i;

    count = 0;
    for (i = 0; i < JOIN_REQUESTS; i++) {
        if (g_joinRequestEntries[i].id >= 0) {
            count++;
        }
    }
    return count;
}

s32 Join_GetJoinRequestRank(void) {
    s32 score;
    s32 i;
    s32 count;
    s32 rank;

    score = entryScore();
    count = activeCount();
    rank = 4;
    if (count <= 0) {
        return 0;
    }
    for (i = 0; i < 5; i++) {
        if (Join_Budget(i, count) >= score) {
            rank = i;
            break;
        }
    }
    return rank;
}
