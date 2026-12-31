/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TEST_DESCRIPTORS_H
#define TEST_DESCRIPTORS_H
#include <fcntl.h>
#include <stddef.h>

/* The open descriptors of this process, asked of the kernel one by one, so no test reads the filesystem for them. A new
 * descriptor takes the lowest free number, so a leak shows below the bound. */
static inline size_t Test_OpenDescriptors(void) {
    enum { BOUND = 4096 };
    size_t count = 0;
    for (int fd = 0; fd < BOUND; ++fd)
        count += fcntl(fd, F_GETFD) != -1;
    return count;
}
#endif
