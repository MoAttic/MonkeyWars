/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Minimal check macro shared by the audio unit tests.
 */
#ifndef AUDIO_TEST_CHECK_H
#define AUDIO_TEST_CHECK_H

#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond)                                                                        \
    do {                                                                                   \
        if (!(cond)) {                                                                     \
            (void)fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                                       \
        }                                                                                  \
    } while (0)

#endif
