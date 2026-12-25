/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The loaded image lookup of code/game/src/ENGINE/DEFS/DEFS_IMAGE.c: code, static data, and neither. */
#include <stdint.h>
#include <stdlib.h>

#include "test_check.h"

extern int Defs_IsAddressInStaticRanges(uintptr_t address);
extern int Defs_IsAddressInCodeRanges(uintptr_t address);

static const int read_only_word = 7;
static int writable_word = 7;

int main(void)
{
    const uintptr_t code = (uintptr_t)&Defs_IsAddressInCodeRanges;
    CHECK(Defs_IsAddressInCodeRanges(code));
    CHECK(!Defs_IsAddressInStaticRanges(code));

    CHECK(Defs_IsAddressInStaticRanges((uintptr_t)&read_only_word));
    CHECK(!Defs_IsAddressInCodeRanges((uintptr_t)&read_only_word));
    CHECK(Defs_IsAddressInStaticRanges((uintptr_t)&writable_word));

    int stack_word = 0;
    int *heap_word = malloc(sizeof *heap_word);
    CHECK(heap_word != nullptr);
    CHECK(!Defs_IsAddressInCodeRanges((uintptr_t)&stack_word));
    CHECK(!Defs_IsAddressInStaticRanges((uintptr_t)&stack_word));
    CHECK(!Defs_IsAddressInCodeRanges((uintptr_t)heap_word));
    CHECK(!Defs_IsAddressInStaticRanges((uintptr_t)heap_word));
    free(heap_word);
    return 0;
}
