#ifndef COMMON_LIGHTDATA_H
#define COMMON_LIGHTDATA_H
#include "TYPES.H"
#include "qcommon/com_seat.h"

extern float g_cosineEaseAngleScale;

struct LightData;
struct LightData {
    u16 falloff;
    u16 near;
    u8 color[4];
};

struct LightData;
typedef struct LightData LightData;

struct UnitLight;
typedef struct UnitLight UnitLight;

extern int Defs_GetBitArrayByteCount(int bitCount);


struct UnitLight;
struct UnitLight {
    s16 dir[3];
    u8 color[4];
    s16 falloff;
    u16 near;
    u16 range;
};

/* A view takes the lights of at most eight nodes. The slot counts size g_pointLightBuffer of the guest data, which no
 * view writes, so the number of views has no bound here. */
enum {
    POINT_LIGHTS_EACH_VIEW = 8,
    POINT_LIGHTS_EACH_FRAME = POINT_LIGHTS_EACH_VIEW * COM_SEAT_MAX,
    POINT_LIGHT_SLOTS = 2 * POINT_LIGHTS_EACH_FRAME
};

extern void Defs_ToggleBit(u8 *bits, s32 bitIndex);

extern float g_cosineEaseUpperBound;

extern float g_cosineEaseOutputConstants[2];

extern f32 Defs_CosineEase(f32 fraction);

#if defined(__has_include)
#endif
#endif
