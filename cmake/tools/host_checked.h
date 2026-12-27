/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A host tool stops at the first result it cannot go on from: a text cut short, or output that did
 * not reach its file. */
#ifndef HOST_CHECKED_H
#define HOST_CHECKED_H
#include "qcommon/com_format.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

/**
 * Stops the tool unless done.
 *
 * @param done What the call reported.
 * @param what What should have happened.
 */
static inline void Host_Require(bool done, const char *what) {
    if (!done) {
        (void)fprintf(stderr, "host tool: not done: %s\n", what);
        exit(EXIT_FAILURE);
    }
}
#endif
