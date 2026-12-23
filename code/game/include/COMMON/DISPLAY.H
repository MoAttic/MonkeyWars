#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_DISPLAY_H
#define COMMON_DISPLAY_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SCHEDULER_TASK.H"
/**
 * One frame of the display ring. It keeps the cache slot until the frame is captured. The byte span between the
 * direction and the surface is reserved so the session layout around the ring stays fixed.
 */
typedef struct Frame Frame;
struct Frame {
    char pad0[0x8];
    f32 thirdScalar; /* 0x008 */
    f32 fourthScalar; /* 0x00C */
    f32 secondScalar; /* 0x010 */
    CVector3 direction; /* 0x014: SetFrameDirection */
    OSScTask_s reservedTask; /* 0x020 */
    char pad088[0x68];
    OSScMsg reservedDone; /* 0x0F0 */
    void * colorImage; /* 0x110 */
    u32 resourceSlot; /* 0x114 */
    char pad118[0xC];
    u32 ticks; /* 0x124: retrace count when the frame was built */
    char pad128[4];
    Frame * previous; /* 0x12C */
    Frame * next; /* 0x130 */
    char pad134[0xC];
};
/* The frame ring at the start of the game session g_gameSession. */
typedef struct Display Display;
struct Display {
    Frame frames[3];
    Frame *current;
};
extern Frame *g_currentTaskFrame;
#endif
