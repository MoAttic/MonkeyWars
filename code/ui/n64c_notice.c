/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "n64c_notice.h"
#include <pthread.h>
#include <stdio.h>
#include <string.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static char notice[160];

void n64c_notice_set(const char *line)
{
    pthread_mutex_lock(&lock);
    snprintf(notice, sizeof notice, "%s", line ? line : "");
    pthread_mutex_unlock(&lock);
}

size_t n64c_notice_get(char *buf, size_t capacity)
{
    if (!buf || !capacity)
        return 0;
    pthread_mutex_lock(&lock);
    const size_t length = strlen(notice) < capacity ? strlen(notice) : capacity - 1;
    memcpy(buf, notice, length);
    buf[length] = 0;
    pthread_mutex_unlock(&lock);
    return length;
}
