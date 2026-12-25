/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A digest of exact output bits, and the fresh runs over differently poisoned memory that must all
 * agree on it. */
#ifndef DETERMINISM_DIGEST_H
#define DETERMINISM_DIGEST_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "test_check.h"

static uint64_t digest_value;
static size_t digest_words;

static inline void digest_u32(uint32_t value) {
    for (unsigned shift = 0; shift < 32u; shift += 8u) {
        digest_value = (digest_value ^ ((value >> shift) & 0xFFu)) * UINT64_C(1099511628211);
    }
    ++digest_words;
}

static inline void digest_f32(float value) {
    uint32_t bits = 0;

    memcpy(&bits, &value, sizeof bits);
    digest_u32(bits);
}

/* Leaves the poison byte in the stack the next calls will use. */
[[gnu::noinline]] static void poison_stack(unsigned char poison) {
    volatile unsigned char scratch[16384];

    for (size_t i = 0; i < sizeof scratch; ++i) {
        scratch[i] = poison;
    }
}

/* Runs the scenario once per poison byte and checks that every run wrote the same bits. */
static inline void digest_runs(const char *name, void (*scenario)(unsigned char poison)) {
    static const unsigned char poisons[] = {0x00, 0xA5, 0xFF, 0x5A, 0xA5};
    uint64_t first = 0;
    size_t words = 0;

    for (size_t run = 0; run < sizeof poisons; ++run) {
        digest_value = UINT64_C(14695981039346656037);
        digest_words = 0;
        poison_stack(poisons[run]);
        scenario(poisons[run]);
        if (run == 0) {
            first = digest_value;
            words = digest_words;
        }
        Test_Check(digest_words == words, "every fresh run writes the same number of outputs");
        Test_Check(digest_value == first, "every fresh run writes bit identical outputs");
    }
    Test_Check(words > 1000, "the scenario observed its outputs");
    (void)printf("%s: %zu outputs, digest %016llx\n", name, words, (unsigned long long)first);
}

#endif
