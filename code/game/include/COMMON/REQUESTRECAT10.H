#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_REQUESTRECAT10_H
#define COMMON_REQUESTRECAT10_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "PORT/FIGHTER_ROSTER.H"
#include "qcommon/com_seat.h"
/* The bots a match setup seats at most: every seat of a match of bots alone. */
#define JOIN_REQUESTS COM_SEAT_MAX

/* The seats of a match no person holds, from 0 to JOIN_REQUESTS. */
extern s32 Join_CountOpenPlayerSlots(void);

/* The least bots of a match with that many open seats: two fighters make a match. */
static inline s32 Join_LeastBots(s32 open) {
    return open > JOIN_REQUESTS - 2 ? open - (JOIN_REQUESTS - 2) : 0;
}

/* The points a difficulty level, 0 to 4, spends on a number of bots, 1 to JOIN_REQUESTS. 0 for any other. */
extern s32 Join_Budget(s32 level, s32 count);

extern void Join_SeatJoinRequests(void);


extern s32 Join_ScoreJoinRequestEntries(void);

struct PlayerJoinRequestEntry;
struct PlayerJoinRequestEntry {
    s32 id;
    s32 variant;
    s32 word8;
    s32 variantC;
    char name[28 - 0x10];
};
/* g_joinRequestEntries: the join requests the request menus edit and Join_SeatJoinRequests seats. */
extern struct PlayerJoinRequestEntry g_joinRequestEntries[JOIN_REQUESTS];


extern s32 Join_CountUsedSlots(void);

/**
 * Tells whether a character plays as a bot of a tier. The table has some characters of the cartridge on the hardest tier alone.
 * A pack character plays on every one.
 * @param id Character number.
 * @param tier 0 to 2, the easiest first.
 * @return True for a character the table or the cast has there.
 */
extern bool Join_PlaysTier(s32 id, s32 tier);

/**
 * Gives a bot of the next match its character, its tier and its skin. It keeps its team.
 * @param row Join request, 0 to JOIN_REQUESTS - 1.
 * @param id Character number.
 * @param tier 0 to 2.
 * @param skin 0 to 2.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a row or a skin out of range or a character that does not play on the tier.
 */
extern int Join_SeatBot(s32 row, s32 id, s32 tier, s32 skin);

typedef struct RequestDrawPair { s32 first, second; } RequestDrawPair;
extern s32 Join_FindJoinModelIndex(s32, s32);
extern RequestDrawPair g_joinRequestDrawPairs[];

struct CourseOptionsScreen {
    void *handle;
#line 47
    void *mode;          /* what SmpOverlay_CreateOverlayNode_Slot reports for that handle */
    void *rows[3];
#line 49
    s32 selection;       /* +0x14 the row a join request edits */
    s32 timer;           /* +0x18 */
    s32 step;            /* +0x1C */
};
#if defined(__has_include)
#endif
#endif
