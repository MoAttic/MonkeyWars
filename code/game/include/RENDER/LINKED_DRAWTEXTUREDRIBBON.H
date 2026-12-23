#include "PORT/PTR_OPS.H"
#line 1
#ifndef RENDER_LINKED_DRAWTEXTUREDRIBBON_H
#define RENDER_LINKED_DRAWTEXTUREDRIBBON_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
struct TexturedRibbonOwnerView {
    char pad0[0x8];
    void *track;
#line 9
    char pad8[0x28 - 0x8 - sizeof(void *)];
#line 10
    f32 phase;
    char pad28[0x3C - 0x28 - sizeof(f32)];
    s32 flags;
    void *firstSegment;
#line 15
    char pad40[0x4C - 0x40 - sizeof(void *)];
#line 16
    f32 length;
    s32 clearedWord;
};
struct TexturedRibbonSegmentView {
    char pad0[0x10];
    CVector3 position;
    char pad10[0xAC - 0x10 - sizeof(CVector3)];
    f32 segmentLength;
};
struct TexturedRibbonStateView {
    char pad0[0x4];
    void *next;
#line 29
#line 30
    f32 value;
    char pad8[0x10 - 0x8 - sizeof(f32)];
    func_8020E674_S1_U8 position;
    char pad10[0x1C - 0x10 - sizeof(func_8020E674_S1_U8)];
    f32 scale;
    char pad1C[0x28 - 0x1C - sizeof(f32)];
    f32 fixedMatrixFirst;
    char pad28[0x68 - 0x28 - sizeof(f32)];
    f32 fixedMatrixSecond;
    char pad68[0xA8 - 0x68 - sizeof(f32)];
    f32 phase;
    char padA8[0xAC - 0xA8 - sizeof(f32)];
    func_8022E280_S1_U744 segmentLength;
    char padAC[0xB0 - 0xAC - sizeof(func_8022E280_S1_U744)];
    s32 clearedWord;
};
struct TexturedRibbonResourceView {
    unsigned char padding_0[8];
    f32 total;
    unsigned char padding_C[16];
    u8 kind;
};
/* The textured ribbon resource of an effect pack (swoosh pack section): 8 + 4 + 16 + 1 padded to 32 bytes. */
_Static_assert(sizeof(struct TexturedRibbonResourceView) == 32, "textured ribbon resource record");
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
