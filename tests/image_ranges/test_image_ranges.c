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
    Test_Check(Defs_IsAddressInCodeRanges(code), "a function is code");
    Test_Check(!Defs_IsAddressInStaticRanges(code), "a function is not static data");

    Test_Check(Defs_IsAddressInStaticRanges((uintptr_t)&read_only_word), "a constant is static data");
    Test_Check(!Defs_IsAddressInCodeRanges((uintptr_t)&read_only_word), "a constant is not code");
    Test_Check(Defs_IsAddressInStaticRanges((uintptr_t)&writable_word), "a variable is static data");

    int stack_word = 0;
    int *heap_word = malloc(sizeof *heap_word);
    Test_Check(heap_word != nullptr, "the heap word was allocated");
    Test_Check(!Defs_IsAddressInCodeRanges((uintptr_t)&stack_word), "the stack is not code");
    Test_Check(!Defs_IsAddressInStaticRanges((uintptr_t)&stack_word), "the stack is not static data");
    Test_Check(!Defs_IsAddressInCodeRanges((uintptr_t)heap_word), "the heap is not code");
    Test_Check(!Defs_IsAddressInStaticRanges((uintptr_t)heap_word), "the heap is not static data");
    free(heap_word);
    return 0;
}
