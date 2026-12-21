#include "PORT/PTR_OPS.H"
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
    void *mq;
#line 17
    void *msg;
#line 18
};

extern void __osTimerServicesInit(void);



struct ThreadNode;
struct ThreadNode {
    void *next;
#line 27
    s32 priority;
    void *queue;
#line 29
    s32 tlnext;
    u16 state;
};

struct ThreadNode;
typedef struct ThreadNode ThreadNode;

struct TimerInterruptNode;
typedef struct TimerInterruptNode TimerInterruptNode;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
