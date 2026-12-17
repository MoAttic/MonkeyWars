#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_OSTHREAD_S_H
#define COMMON_OSTHREAD_S_H
#include "TYPES.H"
struct OSThread_s;
typedef struct OSThread_s OSThread_s;

/* The guest embeds this context at byte 28 even when the host aligns u64 to eight bytes. */
#pragma pack(push, 4)
typedef struct OSThreadContext OSThreadContext;


struct OSThreadContext;
struct OSThreadContext {
    u64 at;
    u64 v0;
    u64 v1;
    u64 a0;
    u64 a1;
    u64 a2;
    u64 a3;
    u64 t0;
    u64 t1;
    u64 t2;
    u64 t3;
    u64 t4;
    u64 t5;
    u64 t6;
    u64 t7;
    u64 s0;
    u64 s1;
    u64 s2;
    u64 s3;
    u64 s4;
    u64 s5;
    u64 s6;
    u64 s7;
    u64 t8;
    u64 t9;
    u64 gp;
    u64 sp;
    u64 s8;
    u64 ra;
    u64 lo;
    u64 hi;
    u32 sr;
    u32 pc;
    u32 cause;
    u32 badvaddr;
    u32 rcp;
    u32 fpcsr;
#line 51
};
#pragma pack(pop)
#line 52

struct OSThread_s;
struct OSThread_s {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 55
    struct OSThread_s *next;
#endif
#line 56
    s32 priority;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr queue;
#else
#line 57
    struct OSThread_s **queue;
#endif
#line 58
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr tlnext;
#else
#line 58
    struct OSThread_s *tlnext;
#endif
#line 59
    u16 state;
    u16 flags;
    s32 id;
    int fp;
    OSThreadContext context;
};

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_OSTHREAD_S_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_OSTHREAD_S_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
