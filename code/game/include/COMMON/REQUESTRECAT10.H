#include "PORT/GUEST_LAYOUT.H"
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr roots[3];
#else
#line 36
    void *roots[3];
#endif
#line 37
    s32 selected;
    s32 timer;
    s32 count;
} RequestDrawScreen;
typedef struct RequestDrawPair { s32 first, second; } RequestDrawPair;
extern s32 Join_FindJoinModelIndex(s32, s32);
extern RequestDrawPair g_joinRequestDrawPairs[];

struct CourseOptionsScreen {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr handle;
#else
#line 46
    void *handle;        /* +0x00 the course-tree handle this screen was built for */
#endif
#line 47
    s32 mode;            /* +0x04 what SmpOverlay_CreateOverlayNode_Slot reports for that handle */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr rows[3];
#else
#line 48
    void *rows[3];       /* +0x08 the three option rows, addressed as block + (row << 2) + 8 */
#endif
#line 49
    s32 selection;       /* +0x14 the row a join request edits */
    s32 timer;           /* +0x18 */
    s32 step;            /* +0x1C */
};
extern s32 Menu_GetPreviousScreenOwner(s32);
extern void Join_UpdateJoinRequestDisplay(s32);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_REQUESTRECAT10_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_REQUESTRECAT10_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
