/* SPDX-License-Identifier: GPL-3.0-or-later */
/* FNV-1a digests and the poisoned repeat runs that must give the same one. */
#ifndef SYS_DETERMINISM_DIGEST_H
#define SYS_DETERMINISM_DIGEST_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "test_check.h"

typedef struct Digest {
    uint64_t value;
} Digest;

static inline Digest digest_start(void) {
    return (Digest){UINT64_C(14695981039346656037)};
}

static inline void digest_bytes(Digest *digest, const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; ++i)
        digest->value = (digest->value ^ bytes[i]) * UINT64_C(1099511628211);
}

static inline void digest_number(Digest *digest, uint64_t number) {
    digest_bytes(digest, &number, sizeof number);
}

static inline void digest_text(Digest *digest, const char *text) {
    digest_bytes(digest, text, strlen(text) + 1u);
}

/* Runs a scenario over three poison bytes: every run must end on the digest of the first. */
static inline void digest_repeats(uint64_t (*scenario)(unsigned char poison), const char *what) {
    const uint64_t first = scenario(0x00);
    Test_Check(scenario(0xA5) == first, what);
    Test_Check(scenario(0xFF) == first, what);
}

#endif
