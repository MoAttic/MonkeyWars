#include "COMMON/KEYRECAT1C.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "include_asm.h"
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "stddef.h"
#include "TYPES.H"

#include "RENDER/GETPACKSECTION.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "MENU/TRACK_ANGLES/TRACK_ANGLES.H"
extern CVector3 Track_EvaluateCameraSpline(SplineNode *nodes, s32 count, f32 w);
extern void Graphu64_SubtractVectors(CVector3 *out, CVector3 *a, CVector3 *b);
extern f32 Graphu64_GetVerticalAngle(CVector3 *direction);
extern f32 Graphu64_GetHorizontalAngle(CVector3 *direction);

/* First point of the current track's camera path (pack section 0 of section 0 of the resource), or the origin with no track. */
static inline CVector3 TrackStartEye(void) {
    CVector3 point;
    CVector3 origin;
    StridedTable *path;
    if (((Shared_MenuContext *)(g_cinemaSequenceState))->active == 0) {
        origin.x = 0.0f;
        origin.y = 0.0f;
        origin.z = 0.0f;
        return origin;
    }
    path = GetPackSection(GetPackSection(GetPackSection(((void *)(((Shared_MenuContext *)(g_cinemaSequenceState))->resource)), 0), 0), 0);
#line 29
    point = Track_EvaluateCameraSpline((SplineNode *)(void *)path->data, path->count, 0.0f);
    return point;
}

/* First point of the current track's target path (pack section 1), or 10 units along x with no track. */
static inline CVector3 TrackStartTarget(void) {
    CVector3 point;
    CVector3 fallback;
    StridedTable *path;
    if (((Shared_MenuContext *)(g_cinemaSequenceState))->active == 0) {
        fallback.y = 0.0f;
        fallback.z = 0.0f;
        fallback.x = 10.0f;
        return fallback;
    }
    path = GetPackSection(GetPackSection(GetPackSection(((void *)(((Shared_MenuContext *)(g_cinemaSequenceState))->resource)), 0), 0), 1);
#line 45
    point = Track_EvaluateCameraSpline((SplineNode *)(void *)path->data, path->count, 0.0f);
    return point;
}

/* Pitch and heading from the track's start point toward its end point (roll 0); all zero with no active track. */
CVector3 Menu_GetTrackStartAngles(void) {
    CVector3 eye, target, direction, angles;
    if (((Shared_MenuContext *)(g_cinemaSequenceState))->active == 0) {
        angles.x = 0.0f;
        angles.y = 0.0f;
        angles.z = 0.0f;
        return angles;
    } else {
        eye = TrackStartEye();
        target = TrackStartTarget();
        Graphu64_SubtractVectors(&direction, &target, &eye);
        angles.x = -Graphu64_GetVerticalAngle(&direction);
        angles.y = Graphu64_GetHorizontalAngle(&direction);
        angles.z = 0.0f;
        return angles;
    }
}

/* Sets the word at offset 0xB4 of the object g_cinemaSequenceState points to. */




extern int g_cinemaPlaybackFlag;


extern s32 Track_RequestTrackByKey(int);

/* The event index is 0 to 5 at both callers. */
static inline int test_bit(const unsigned char *bits, u32 index) {
    return (bits[index >> 3u] & (1u << (index & 7u))) != 0;
}

static inline void set_bit(unsigned char *bits, u32 index) {
    bits[index >> 3u] |= (unsigned char)(1u << (index & 7u));
}

/* Returns the initial track vector or the configured fallback when no track is active. */


 /* extern */

 /* extern */


/* Sums the duration values from the active resource tracks. */



/* Returns the first word of what GetPackSection gives for the object at offset 4 of the structure
   g_cinemaSequenceState points to, asked with zero. */




/* Walks three lookups through GetPackSection from the object at offset 4 of the structure
   g_cinemaSequenceState points to: first with zero, then with the argument, and returns the third lookup, with 0. */




/* Calls GetPackSection on the object at offset 4 of the structure g_cinemaSequenceState points to, with 1. */




/* Returns the byte size of a block holding a 0x30-byte header and a 36-byte record for every entry
   counted at offset 4 of the two lists GetPackSection returns for an object with zero and with
   two. */




void Track_RequestCameraRefresh(void) {
    ((Shared_MenuContext *)(g_cinemaSequenceState))->sequenceEndRequested = 1;
}

void Menu_TriggerTrackEvent(int event) {
    unsigned char *bits = ((unsigned char *)(g_transientPlayerList));
    int index;
    if (g_cinemaPlaybackFlag != 0) {
        index = event - 601;
        if ((unsigned int)index < 6 && bits != 0) {
            if (test_bit((u8 *)&((SharedPlayer *)(void *)bits)->trackEventBits, (u32)index)) return;
            set_bit((u8 *)&((SharedPlayer *)(void *)bits)->trackEventBits, (u32)index);
        }
        Track_RequestTrackByKey(event);
    }
}

CVector3 Menu_GetTrackStartEye(void) {
    CVector3 splinePoint;
    CVector3 fallback;
    StridedTable *table;
    if (((Shared_MenuContext *)(g_cinemaSequenceState))->active == 0) {
        fallback.x = 0;
        fallback.y = 0;
        fallback.z = 0;
        return fallback;
    }
    table = GetPackSection(GetPackSection(GetPackSection(((void *)(((Shared_MenuContext *)(g_cinemaSequenceState))->resource)), 0), 0), 0);
#line 161
    splinePoint = Track_EvaluateCameraSpline((SplineNode *)(void *)table->data, table->count, 0.0f);
    return splinePoint;
}

CVector3 Menu_GetTrackStartTarget(void) {
    CVector3 splinePoint;
    CVector3 fallback;
    StridedTable *table;
    if (((Shared_MenuContext *)(g_cinemaSequenceState))->active == 0) {
        fallback.y = 0;
        fallback.z = 0;
        fallback.x = g_trackStartTargetFallbackX;
        return fallback;
    }
    table = GetPackSection(GetPackSection(GetPackSection(((void *)(((Shared_MenuContext *)(g_cinemaSequenceState))->resource)), 0), 0), 1);
#line 176
    splinePoint = Track_EvaluateCameraSpline((SplineNode *)(void *)table->data, table->count, 0.0f);
    return splinePoint;
}

f32 Menu_GetTrackDuration(void) {
    f32 clipDuration;
    f32 result;
    s32 *finalKey;
    s32 index;

    result = 0.0f;
    index = 0;
loop_1:
    if (index < *((s32 *)GetPackSection(((void *)(((Shared_MenuContext *)(g_cinemaSequenceState))->resource)), 0))) {
#line 190
        finalKey = GetPackSection(GetPackSection(GetPackSection(((void *)(((Shared_MenuContext *)(g_cinemaSequenceState))->resource)), 0), index), 0);
#line 191
        /* A clip with no keys lasts no time. */
        if (finalKey[1] > 0) {
            finalKey = (s32 *)(void *)((char *)finalKey + (size_t)finalKey[1] * sizeof(TrackTransformKey));
            clipDuration = *(f32 *)finalKey;
            result += clipDuration;
        }
        index += 1;
        goto loop_1;
    }
    return result;
}

s32 Menu_GetTrackClipCount(void) {
    return *((s32 *)GetPackSection(((void *)(((Shared_MenuContext *)(g_cinemaSequenceState))->resource)), 0));
#line 202
}

void *Menu_GetTrackClip(s32 key) {
    return GetPackSection(GetPackSection(GetPackSection(((void *)(((Shared_MenuContext *)(g_cinemaSequenceState))->resource)), 0), key), 0);
#line 206
}

void *Menu_GetTrackCues(void) {
    return GetPackSection(((void *)(((Shared_MenuContext *)(g_cinemaSequenceState))->resource)), 1);
#line 210
}

/** Advance a byte pointer by eight bytes. */
typedef struct TrackResourceRecord {
    u8 header[8];
    u8 payload[];
} TrackResourceRecord;

void *CTrackResource_GetRecordPayload(void *value) {
    TrackResourceRecord *record = value;
    return record->payload;
}

/** Return the selected bit from a packed byte array. */
u32 Menu_TestBit(u8 *bits, s32 index)
{
    if (index < 0) {
        return 0;
    }
    return (u32)bits[(u32)index >> 3u] & (1u << ((u32)index & 7u));
}

/* Sets or clears bit n of a bitmap according to the third argument. */
void Menu_AssignBit(u8 *bits, s32 n, s32 set) {
    if (n < 0) {
        return;
    }
    const u32 index = (u32)n >> 3u;
    const u8 mask = (u8)(1u << ((u32)n & 7u));

    if (set) {
        bits[index] |= mask;
    } else {
        bits[index] &= (u8)~(u32)mask;
    }
}

s32 Menu_GetTrackSplineStorageSize(void *object) {
    struct IntPair *first = GetPackSection(object, 0);
    struct IntPair *second = GetPackSection(object, 2);
    s32 size = first->second * 36;

    return size + second->second * 36 + 48;
}
