#if __SIZEOF_POINTER__ > 4
#include_next <stddef.h>
#else
#line 1
#ifndef STDDEF_H
#define STDDEF_H

typedef unsigned int size_t;
typedef int ptrdiff_t;

#define NULL ((void *)0)
#ifndef offsetof
#define offsetof(type, member) __builtin_offsetof(type, member)
#endif

#endif
#endif
