#include "PORT/PTR_OPS.H"
#line 1
/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_TIMER_RECORD_H
#define COMMON_TIMER_RECORD_H
#include "TYPES.H"
typedef struct OSTimer_s {
    void *next;
    void *prev;
#line 7
    u64 interval, value;
    void *mq;
#line 9
    void *msg;
#line 10
} OSTimer_s;
typedef OSTimer_s OSTimer;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
