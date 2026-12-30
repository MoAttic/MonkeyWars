#ifndef MENU_TRACK_TABLES_H
#define MENU_TRACK_TABLES_H
#include "COMMON/KEYRECAT1C.H"
typedef struct Shared_TrackClip {
    s32 stride, count;
    TrackTransformKey keys[];
} Shared_TrackClip;
typedef struct Shared_TrackCues {
    s32 stride, count;
    PositionKey cues[];
} Shared_TrackCues;
typedef struct Shared_TrackTable {
    s32 stride, count;
    TrackResourceEntry entries[];
} Shared_TrackTable;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
