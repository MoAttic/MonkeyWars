/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The copy checks of Android's libc for a unit built here. Bionic takes the size of a buffer where the call stands, from
 * the declaration the caller sees. glibc takes it inside a wrapper, where Clang no longer knows the declaration. */
#ifndef CALL_SITE_FORTIFY_H
#define CALL_SITE_FORTIFY_H
#include <string.h>

#undef memcpy
#undef memset
#define memcpy(to, from, size) __builtin___memcpy_chk((to), (from), (size), __builtin_object_size((to), 0))
#define memset(to, value, size) __builtin___memset_chk((to), (value), (size), __builtin_object_size((to), 0))
#endif
