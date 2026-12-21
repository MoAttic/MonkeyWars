#include "PORT/PTR_OPS.H"
#line 1
#ifndef SYSTEM_VIDEO_CONTEXT_VIEWS_H
#define SYSTEM_VIDEO_CONTEXT_VIEWS_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
struct VideoContextEventView {
    char pad0[2];
    s16 f2;
    char pad4[0xC];
    s32 f10;
    s32 f14;
};
struct __OSViContext {
    u16 state;
    u16 retraceCount;
    void *framep;
#line 16
    void *modep;
#line 17
    u32 control;
    void *msgq;
#line 19
    void *msg;
#line 20
};
#endif
