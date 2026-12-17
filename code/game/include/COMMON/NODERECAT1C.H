#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_NODERECAT1C_H
#define COMMON_NODERECAT1C_H
#include "TYPES.H"
#include "COMMON/OS_TIMER_INTERRUPT_INTERNALS.H"
struct OsTimerNode;
typedef struct OsTimerNode OsTimerNode;

struct TimerInterruptNode;

struct OsTimerNode;
struct OsTimerNode {
    s32 next;
    s32 prev;
    u64 interval;
    u64 value;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr mq;
#else
#line 16
    void *mq;
#endif
#line 17
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr msg;
#else
#line 17
    void *msg;
#endif
#line 18
};

extern void __osTimerServicesInit(void);



struct ThreadNode;
struct ThreadNode {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 26
    struct ThreadNode *next;
#endif
#line 27
    s32 priority;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr queue;
#else
#line 28
    struct ThreadNode **queue;
#endif
#line 29
    s32 tlnext;
    u16 state;
};

struct ThreadNode;
typedef struct ThreadNode ThreadNode;

struct TimerInterruptNode;
typedef struct TimerInterruptNode TimerInterruptNode;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_NODERECAT1C_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_NODERECAT1C_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
