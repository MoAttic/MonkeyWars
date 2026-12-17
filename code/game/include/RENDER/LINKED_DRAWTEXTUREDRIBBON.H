#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef RENDER_LINKED_DRAWTEXTUREDRIBBON_H
#define RENDER_LINKED_DRAWTEXTUREDRIBBON_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
struct TexturedRibbonOwnerView {
    char pad0[0x8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr track;
#else
#line 8
    char * track;
#endif
#line 9
#if __SIZEOF_POINTER__ > 4
    char pad8[0x28 - 0x8 - sizeof(N64cGuestPtr)];
#else
#line 9
    char pad8[0x28 - 0x8 - sizeof(char*)];
#endif
#line 10
    f32 phase;
    char pad28[0x3C - 0x28 - sizeof(f32)];
    s32 flags;
    char pad3C[0x40 - 0x3C - sizeof(s32)];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr firstSegment;
#else
#line 14
    char * firstSegment;
#endif
#line 15
#if __SIZEOF_POINTER__ > 4
    char pad40[0x4C - 0x40 - sizeof(N64cGuestPtr)];
#else
#line 15
    char pad40[0x4C - 0x40 - sizeof(char*)];
#endif
#line 16
    f32 length;
    char pad4C[0x50 - 0x4C - sizeof(f32)];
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 28
    char * next;
#endif
#line 29
#if __SIZEOF_POINTER__ > 4
    char pad4[GUEST_PAD(0x8 - 0x4 - sizeof(N64cGuestPtr))];
#else
#line 29
    char pad4[GUEST_PAD(0x8 - 0x4 - sizeof(char*))];
#endif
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
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_RENDER_LINKED_DRAWTEXTUREDRIBBON_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_RENDER_LINKED_DRAWTEXTUREDRIBBON_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
