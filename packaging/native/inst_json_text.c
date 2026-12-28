/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The growing text of inst_json_text.h. */
#include "packaging/native/inst_json_text.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int inst_json_put(InstJsonText *t, const char *format, ...)
{
    char piece[512];
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(piece, sizeof piece, format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= sizeof piece) {
        errno = EOVERFLOW;
        return -1;
    }
    if (t->size + (size_t)n + 1 > t->capacity) {
        const size_t capacity = t->capacity ? 2 * t->capacity : (size_t)1 << 14;
        char *grown = realloc(t->bytes, capacity);
        if (!grown) return -1;
        t->bytes = grown;
        t->capacity = capacity;
    }
    memcpy(t->bytes + t->size, piece, (size_t)n + 1);
    t->size += (size_t)n;
    return 0;
}
