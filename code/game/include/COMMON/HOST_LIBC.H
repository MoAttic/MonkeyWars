/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_HOST_LIBC_H
#define COMMON_HOST_LIBC_H
#include <stddef.h>
void *Libc_CopyBytes(void *destination, const void *source, size_t count);
char *Libc_FindStringByte(const char *text, int byte);
size_t Libc_StringLength(const char *text);
int Libc_FormatString(char *destination, const char *format, ...);
#endif
