#include "PORT/PTR_OPS.H"
#line 1
/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_SCHEDULER_TASK_H
#define COMMON_SCHEDULER_TASK_H
#include "TYPES.H"
#include "COMMON/OSTASK_T.H"
/* Records stored by the game's scheduler and display allocator. */
typedef struct OSScMsg {
    s16 type;
    char misc[30];
} OSScMsg;
typedef struct OSScTask_s {
    struct OSScTask_s * next;
    u32 state, flags;
    void * framebuffer;
    OSTask_t list;
    OSMesgQueue * msgQ;
    void * msg;
    u32 startTime[2], totalTime[2];
} OSScTask_s;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
