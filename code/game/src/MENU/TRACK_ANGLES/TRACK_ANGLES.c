#include "PORT/STORAGE_VIEW.H"
#include "COMMON/KEYRECAT1C.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "include_asm.h"
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "stddef.h"
#include "TYPES.H"

#include "RENDER/SETN64_GETPACKSECTION.H"
extern CVector3 Track_EvaluateCameraSpline(SplineNode *nodes, s32 count, f32 w);
extern void Graphu64_SubtractVectors(CVector3 *out, CVector3 *a, CVector3 *b);
extern f32 Graphu64_GetVerticalAngle(CVector3 *direction);
extern f32 Graphu64_GetHorizontalAngle(CVector3 *direction);

/* First point of the current track's camera path (pack section 0 of section 0 of the resource), or the origin with no track. */
static inline CVector3 TrackStartEye(void) {
    CVector3 point;
    CVector3 origin;
    StridedTable *path;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->active == 0) {
#else
#line 22
    if (g_cinemaSequenceState->active == 0) {
#endif
        origin.x = 0.0f;
        origin.y = 0.0f;
        origin.z = 0.0f;
        return origin;
    }
#if __SIZEOF_POINTER__ > 4
    path = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(GUEST_GET(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->resource, void *), 0), 0), 0);
#else
#line 28
    path = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(g_cinemaSequenceState->resource, 0), 0), 0);
#endif
#line 29
    point = Track_EvaluateCameraSpline((SplineNode *)path->data, path->count, 0.0f);
    return point;
}

/* First point of the current track's target path (pack section 1), or 10 units along x with no track. */
static inline CVector3 TrackStartTarget(void) {
    CVector3 point;
    CVector3 fallback;
    StridedTable *path;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->active == 0) {
#else
#line 38
    if (g_cinemaSequenceState->active == 0) {
#endif
        fallback.y = 0.0f;
        fallback.z = 0.0f;
        fallback.x = 10.0f;
        return fallback;
    }
#if __SIZEOF_POINTER__ > 4
    path = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(GUEST_GET(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->resource, void *), 0), 0), 1);
#else
#line 44
    path = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(g_cinemaSequenceState->resource, 0), 0), 1);
#endif
#line 45
    point = Track_EvaluateCameraSpline((SplineNode *)path->data, path->count, 0.0f);
    return point;
}

/* Pitch and heading from the track's start point toward its end point (roll 0); all zero with no active track. */
CVector3 Menu_GetTrackStartAngles(void) {
    CVector3 eye, target, direction, angles;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->active == 0) {
#else
#line 52
    if (g_cinemaSequenceState->active == 0) {
#endif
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

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_transientPlayerList;
#else
#line 87
extern GUEST_PTR_FIELD(void *) g_transientPlayerList;
#define g_transientPlayerList STORAGE_VIEW(g_transientPlayerList, unsigned char *)
#endif

extern s32 Track_RequestTrackByKey(int);

static inline int test_bit(unsigned char *bits, int index) {
    int offset = index >> 3;
    int mask;
    index &= 7;
    mask = 1;
    bits += offset;
    return *bits & (mask << index);
}

static inline void set_bit(unsigned char *bits, int index) {
    int offset = index >> 3;
    int mask;
    index &= 7;
    mask = 1;
    bits += offset;
    *bits |= mask << index;
}

/* Returns the initial track vector or the configured fallback when no track is active. */


 /* extern */

 /* extern */


/* Sums the duration values from the active resource tracks. */



/* Returns the first word of what SetN64_GetPackSection gives for the object at offset 4 of the structure
   g_cinemaSequenceState points to, asked with zero. */




/* Walks three lookups through SetN64_GetPackSection from the object at offset 4 of the structure
   g_cinemaSequenceState points to: first with zero, then with the argument, and returns the third lookup, with 0. */




/* Calls SetN64_GetPackSection on the object at offset 4 of the structure g_cinemaSequenceState points to, with 1. */




/* Returns the byte size of a block holding a 0x30-byte header and a 36-byte record for every entry
   counted at offset 4 of the two lists SetN64_GetPackSection returns for an object with zero and with
   two. */




void Track_RequestCameraRefresh(void) {
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->sequenceEndRequested = 1;
#else
#line 146
    g_cinemaSequenceState->sequenceEndRequested = 1;
#endif
}

void Menu_TriggerTrackEvent(int event) {
#if __SIZEOF_POINTER__ > 4
    unsigned char *bits = GUEST_GET(g_transientPlayerList, unsigned char *);
#else
#line 150
    unsigned char *bits = g_transientPlayerList;
#endif
    int index;
    if (g_cinemaPlaybackFlag != 0) {
        index = event - 601;
        if ((unsigned int)index < 6 && bits != 0) {
            if (test_bit((u8 *)&((Shared_ActorView *)bits)->trackEventBits, index)) return;
            set_bit((u8 *)&((Shared_ActorView *)bits)->trackEventBits, index);
        }
        Track_RequestTrackByKey(event);
    }
}

CVector3 Menu_GetTrackStartEye(void) {
    CVector3 splinePoint;
    CVector3 fallback;
    StridedTable *table;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->active == 0) {
#else
#line 166
    if (g_cinemaSequenceState->active == 0) {
#endif
        fallback.x = 0;
        fallback.y = 0;
        fallback.z = 0;
        return fallback;
    }
#if __SIZEOF_POINTER__ > 4
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(GUEST_GET(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->resource, void *), 0), 0), 0);
#else
#line 160
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(g_cinemaSequenceState->resource, 0), 0), 0);
#endif
#line 161
    splinePoint = Track_EvaluateCameraSpline((SplineNode *)table->data, table->count, 0.0f);
    return splinePoint;
}

CVector3 Menu_GetTrackStartTarget(void) {
    CVector3 splinePoint;
    CVector3 fallback;
    StridedTable *table;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->active == 0) {
#else
#line 169
    if (g_cinemaSequenceState->active == 0) {
#endif
        fallback.y = 0;
        fallback.z = 0;
        fallback.x = g_trackStartTargetFallbackX;
        return fallback;
    }
#if __SIZEOF_POINTER__ > 4
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(GUEST_GET(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->resource, void *), 0), 0), 1);
#else
#line 175
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(g_cinemaSequenceState->resource, 0), 0), 1);
#endif
#line 176
    splinePoint = Track_EvaluateCameraSpline((SplineNode *)table->data, table->count, 0.0f);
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
#if __SIZEOF_POINTER__ > 4
    if (index < *((s32 *)SetN64_GetPackSection(GUEST_GET(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->resource, void *), 0))) {
#else
#line 189
    if (index < *((s32 *)SetN64_GetPackSection(g_cinemaSequenceState->resource, 0))) {
#endif
#line 190
#if __SIZEOF_POINTER__ > 4
        finalKey = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(GUEST_GET(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->resource, void *), 0), index), 0);
#else
#line 190
        finalKey = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(g_cinemaSequenceState->resource, 0), index), 0);
#endif
#line 191
        finalKey = (s32 *)((char *)finalKey + finalKey[1] * sizeof(TrackTransformKey));
        clipDuration = *(f32 *)finalKey;
        index += 1;
        result += clipDuration;
        goto loop_1;
    }
    return result;
}

s32 Menu_GetTrackClipCount(void) {
#if __SIZEOF_POINTER__ > 4
    return *((s32 *)SetN64_GetPackSection(GUEST_GET(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->resource, void *), 0));
#else
#line 201
    return *((s32 *)SetN64_GetPackSection(g_cinemaSequenceState->resource, 0));
#endif
#line 202
}

void *Menu_GetTrackClip(s32 key) {
#if __SIZEOF_POINTER__ > 4
    return SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(GUEST_GET(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->resource, void *), 0), key), 0);
#else
#line 205
    return SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(g_cinemaSequenceState->resource, 0), key), 0);
#endif
#line 206
}

void *Menu_GetTrackCues(void) {
#if __SIZEOF_POINTER__ > 4
    return SetN64_GetPackSection(GUEST_GET(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->resource, void *), 1);
#else
#line 209
    return SetN64_GetPackSection(g_cinemaSequenceState->resource, 1);
#endif
#line 210
}

/** Advance a byte pointer by eight bytes. */
void *CTrackResource_GetRecordPayload(void *value) {
    TrackAngleKindView *record = value;
    return &record->kind;
}

/** Return the selected bit from a packed byte array. */
u32 Menu_TestBit(u8 *bits, s32 index)
{
    s32 byte = index >> 3;
    u32 mask;

    index &= 7;
    mask = 1;
    bits += byte;
    return *bits & (mask << index);
}

/* Sets or clears bit n of a bitmap according to the third argument. */
void Menu_AssignBit(u8 *bits, s32 n, s32 set) {
    s32 index = n >> 3;
    s32 mask = 1 << (n & 7);

    if (set) {
        bits[index] |= mask;
    } else {
        bits[index] &= ~mask;
    }
}

s32 Menu_GetTrackSplineStorageSize(void *object) {
    struct IntPair *first = SetN64_GetPackSection(object, 0);
    struct IntPair *second = SetN64_GetPackSection(object, 2);
    s32 size = first->second * 36;

    return size + second->second * 36 + 48;
}
