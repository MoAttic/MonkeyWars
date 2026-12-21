/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_HOST_LIBC_H
#define COMMON_HOST_LIBC_H
#include <stddef.h>
void *native_copy_bytes(void *destination, const void *source, size_t count);
char *native_string_find(const char *text, int byte);
size_t native_string_length(const char *text);
int native_sprintf(char *destination, const char *format, ...);
#endif
