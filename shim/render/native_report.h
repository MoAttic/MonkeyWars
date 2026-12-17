/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A refused or dropped native draw says so. One cause is one counter and one error line: the first occurrence prints, a
 * repeat only counts (never one line per frame), and the count is what a test and a frame-time line read. */
#ifndef N64C_NATIVE_REPORT_H
#define N64C_NATIVE_REPORT_H
#include <stdio.h>

typedef struct N64cReportCause {
    unsigned long count;
} N64cReportCause;

/* Count one occurrence of the cause. The text names what was refused and what the caller passed. */
static inline void n64c_report_cause(N64cReportCause *cause, const char *text) {
    if (__atomic_fetch_add(&cause->count, 1ul, __ATOMIC_RELAXED) == 0)
        fprintf(stderr, "native: %s\n", text);
}

static inline unsigned long n64c_report_count(const N64cReportCause *cause) {
    return __atomic_load_n(&cause->count, __ATOMIC_RELAXED);
}

#endif
