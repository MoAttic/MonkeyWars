#include "PORT/GUEST_LAYOUT.H"
#line 1
/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_TIMER_RECORD_H
#define COMMON_TIMER_RECORD_H
#include "TYPES.H"
typedef struct OSTimer_s {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
    N64cGuestPtr prev;
#else
#line 6
    struct OSTimer_s *next, *prev;
#endif
#line 7
    u64 interval, value;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr mq;
#else
#line 8
    OSMesgQueue *mq;
#endif
#line 9
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr msg;
#else
#line 9
    void *msg;
#endif
#line 10
} OSTimer_s;
typedef OSTimer_s OSTimer;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_TIMER_RECORD_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_TIMER_RECORD_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
