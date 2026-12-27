/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Desktop stand-in for the NDK's <android/log.h>: the CTest sys_test_android_game builds the launcher on the host, where the
 * lines it sends to logcat go to stdout. */
#ifndef ANDROID_TEST_HOST_LOG_H
#define ANDROID_TEST_HOST_LOG_H

#include <stdio.h>

#define ANDROID_LOG_INFO 4

/* NOLINTNEXTLINE(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp): the name is the NDK's own */
static inline int __android_log_write(int priority, const char *tag, const char *text) {
    (void)priority;
    const int written = printf("%s: %s\n", tag, text);
    return fflush(stdout) == 0 ? written : -1;
}

#endif
