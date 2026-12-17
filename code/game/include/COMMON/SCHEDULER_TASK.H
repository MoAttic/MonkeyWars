#include "PORT/GUEST_LAYOUT.H"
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
    GUEST_FIELD(struct OSScTask_s *) next;
    u32 state, flags;
    GUEST_FIELD(void *) framebuffer;
    OSTask_t list;
    GUEST_FIELD(OSMesgQueue *) msgQ;
    GUEST_FIELD(void *) msg;
    u32 startTime[2], totalTime[2];
} OSScTask_s;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_SCHEDULER_TASK_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_SCHEDULER_TASK_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
