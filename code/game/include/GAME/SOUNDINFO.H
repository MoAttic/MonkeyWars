#include "PORT/PTR_OPS.H"
#line 1
#ifndef GAME_SOUNDINFO_H
#define GAME_SOUNDINFO_H
#include "COMMON/STREAM.H"
#include "TYPES.H"
#include <stddef.h>

extern int SoundInfo_GetHalfwordC_de(void *soundDescriptor);

struct ScalarSampleOutput {
    f32 value;
    s32 pad04;
    s32 pad08;
    s32 pad0C;
};
struct PackedCurveSegment {
    s32 valueBitWidth;
    f32 baseValue;
    f32 valueRange;
    uintptr_t bitStreamAddress;
    f32 constantCoefficient;
    f32 linearCoefficient;
    f32 quadraticCoefficient;
    f32 cubicCoefficient;
    u32 segmentSampleCount;
    s32 segmentStartSample;
    s32 segmentIndex;
    s32 segmentCount;
};
struct ScalarSampleDecodeState {
    s32 bits;
    f32 base;
    f32 range;
    s32 unused;
    uintptr_t stream;
    s32 first_bits;
    s32 second_bits;
};
struct Poly {
    float a;
    float b;
    float c;
    float d;
    u32 duration;
};
struct Curve {
    s32 valueBitWidth;
    f32 baseValue;
    f32 valueRange;
    uintptr_t bitStreamAddress;
    f32 constantCoefficient;
    f32 linearCoefficient;
    f32 quadraticCoefficient;
    f32 cubicCoefficient;
    u32 segmentSampleCount;
    s32 segmentStartSample;
    s32 segmentIndex;
    s32 segmentCount;
};
typedef struct AnimTrack {
    /* 0x00 */ char pad0[0x18];
    /* 0x18 */ f32 length;
    /* 0x1C */ f32 rate;
} AnimTrack;
/* sizeof = 0x18 pad + 4 length + 4 rate = 0x20. Reader Polytrak2_SampleRotationTrack reads length at 0x18 and rate at 0x1C. */
_Static_assert(sizeof(AnimTrack) == 0x20, "animation track record");
_Static_assert(offsetof(AnimTrack, length) == 0x18 && offsetof(AnimTrack, rate) == 0x1C, "animation track record");
typedef struct AnimRef {
    /* 0x00 */ char pad0[4];
    /* 0x04 */ u16 id;
    /* 0x06 */ u16 frame;
    /* 0x08 */ u16 count;
    /* 0x0A */ u8 flags[2];
    /* 0x0C */ u32 span;
    void *data;
#line 66
} AnimRef;
typedef struct AnimKeyEntry {
    s16 position, rotation;
} AnimKeyEntry;
typedef struct AnimKeyTable {
    s32 reserved0, reserved4;
    AnimKeyEntry entries[1];
} AnimKeyTable;
/* Entry = 2 * s16 = 4, the stride the readers use (index * 4). Header = 2 * s32 = 8, so sizeof = 8 + 4 = 12. */
_Static_assert(sizeof(AnimKeyEntry) == 4, "animation key table record");
_Static_assert(offsetof(AnimKeyTable, entries) == 8, "animation key table record");
_Static_assert(sizeof(AnimKeyTable) == 12, "animation key table record");

typedef struct KeyIndex {
    /* 0x00 */ char pad0[8];
    /* 0x08 */ s16 position;
    /* 0x0A */ s16 rotation;
} KeyIndex;
_Static_assert(sizeof(KeyIndex) == 12, "pack record");
typedef struct PoseTable {
    s32 stride;
    char pad4[4];
    s16 pad8[2];
    s16 value[4];
} PoseTable;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
