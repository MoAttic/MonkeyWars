#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_REQUESTRECAT10_H
#define COMMON_REQUESTRECAT10_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
extern s32 Join_CountOpenPlayerSlots(void);

struct PlayerFrontendCountOpenPlayerSlots;
typedef struct PlayerFrontendCountOpenPlayerSlots PlayerFrontendCountOpenPlayerSlots;


extern s32 Key_FindKeyIndex(s32 key);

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
/* g_joinRequestEntries: the three join requests the request menus edit and Join_SeatJoinRequests seats. */
extern struct PlayerJoinRequestEntry g_joinRequestEntries[3];



extern s32 Join_CountUsedSlots(void);

typedef struct RequestDrawScreen {
    char pad0[8];
    void *roots[3];
#line 37
    s32 selected;
    s32 timer;
    s32 count;
} RequestDrawScreen;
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
extern s32 Menu_GetPreviousScreenOwner(s32);
extern void Join_UpdateJoinRequestDisplay(s32);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
