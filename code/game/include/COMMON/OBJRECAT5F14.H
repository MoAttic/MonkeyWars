#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_OBJRECAT5F14_H
#define COMMON_OBJRECAT5F14_H
struct CAnimPool;
#ifndef COMMON_OBJRECAT5F14_BODY_H
#define COMMON_OBJRECAT5F14_BODY_H
#include <stddef.h>
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"






extern void *Animpool_AcquireSceneEffect(struct CAnimPool *effectPool, s32 *referenceCount);


struct ResourceEntry;
typedef struct ResourceEntry ResourceEntry;

struct Six;
struct Six {
    int a;
    int b;
    int c;
    int d;
    int e;
    int f;
};
/* Animation section 6 is six 4 byte words. */
_Static_assert(sizeof(struct Six) == 24, "animation section 6 record");



extern void Gastate_ReleaseAnimationResource(void *animationState);




struct BitReader;
typedef struct BitReader BitReader;

extern float g_animationFrameAngleScale;




struct BitReader;
struct BitReader {
    void *data;
#line 122
    s32 bitPos;
};

/* The 0x25C-byte region-grid state (Visdata_DecodeRegionGrid fills it): the bit reader on the stream, the grid's origin,
 * the last cell lookup, and one signed code (or stream offset) per cell of the 17x17 grid. */
struct ResourceBitGrid;
typedef struct ResourceBitGrid ResourceBitGrid;
struct ResourceBitGrid {
    BitReader reader;
    s32 originX;
    s32 originY;
    s32 cellState;
    s32 cellValue;
    s16 cells[17 * 17];
};


struct ResourceEntry;
struct ResourceEntry {
    u16 reservedHalf;
    u16 span;
    u16 reservedHalf2;
    u16 count;
};
/* Four 2 byte halves = 8 bytes (animation section 0 header, read through GetPackSection). */
_Static_assert(sizeof(struct ResourceEntry) == 8, "animation section 0 record");
_Static_assert(offsetof(struct ResourceEntry, span) == 2, "animation section 0 record");
_Static_assert(offsetof(struct ResourceEntry, count) == 6, "animation section 0 record");

struct Six;
typedef struct Six Six;

/* The list Animpool_ReleaseSceneEffect appends its record to. */


/* Shared object layout established by effect-pool consumers. */
#include "COMMON/RESULTS.H"

/* Eight-byte easing parameters returned for a motion animation segment. */
typedef struct AnimationBlendEntry {
    u16 frames;
    u8 reserved2[3];
    u8 start;
    u8 reserved6;
    u8 end;
} AnimationBlendEntry;
_Static_assert(sizeof(AnimationBlendEntry) == 8, "pack record");

#endif
#if defined(__has_include)
#endif
#endif
