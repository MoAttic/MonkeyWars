/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Input of cmake/test_pointer_truncation.cmake: the check of cmake/pointer_truncation.clang-tidy reports each line marked
 * TRUNCATES and no other line. No target compiles this file. */
#include <stdint.h>

typedef signed int s32;
typedef unsigned int u32;
typedef signed long long s64;
#define NARROW(p) ((s32)((uintptr_t)(p)))

void use(s64 value);

void truncating(void *p, const char *text, void (*call)(void)) {
    use((s32)(uintptr_t)p); /* TRUNCATES */
    use((u32) (uintptr_t) p); /* TRUNCATES */
    use(((s32)((uintptr_t)(p)))); /* TRUNCATES */
    use((int)((intptr_t)text)); /* TRUNCATES */
    use((uint32_t)(uintptr_t)call); /* TRUNCATES */
    use((short)(uintptr_t)p); /* TRUNCATES */
    use(NARROW(p)); /* TRUNCATES */
    s32 implicit = (uintptr_t)p; /* TRUNCATES */
    use(implicit);
    use((unsigned long)p); /* TRUNCATES */
    use((long)text + 5); /* TRUNCATES */
}

void clean(void *p, const char *text, uint64_t size) {
    use((s64)(uintptr_t)p);
    use((s64)((uintptr_t)(text)));
    use((s32)(size));
    use((s32)(text - (const char *)p));
    use((u32)((uintptr_t)p >> 3)); /* A hash of the address, never widened back. */
    use((s32)*(const char *)p);
}
