/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A refused or dropped native draw says so. One cause is one counter and one error line: the first occurrence prints, a
 * repeat only counts (never one line per frame), and the count is what a test and a frame-time line read. */
#ifndef R_REPORT_H
#define R_REPORT_H
#include <stdio.h>

typedef struct R_ReportCause {
    unsigned long count;
} R_ReportCause;

/* Count one occurrence of the cause. The text names what was refused and what the caller passed. */
static inline void R_ReportAdd(R_ReportCause *cause, const char *text) {
    if (__atomic_fetch_add(&cause->count, 1ul, __ATOMIC_RELAXED) == 0)
        (void)fprintf(stderr, "native: %s\n", text);
}

static inline unsigned long R_ReportCount(const R_ReportCause *cause) {
    return __atomic_load_n(&cause->count, __ATOMIC_RELAXED);
}

#endif
