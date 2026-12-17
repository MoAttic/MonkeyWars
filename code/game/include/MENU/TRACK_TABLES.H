#ifndef MENU_TRACK_TABLES_H
#define MENU_TRACK_TABLES_H
#include "COMMON/KEYRECAT1C.H"
typedef struct Shared_TrackClip {
    s32 stride, count;
    TrackTransformKey keys[1];
} Shared_TrackClip;
typedef struct Shared_TrackCues {
    s32 stride, count;
    PositionKey cues[1];
} Shared_TrackCues;
typedef struct Shared_TrackTable {
    s32 stride, count;
    TrackResourceEntry entries[1];
} Shared_TrackTable;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_TRACK_TABLES_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_TRACK_TABLES_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
