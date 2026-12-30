/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A program that holds several readers. The first byte of an input names the reader, counted from the digit 0, so a seed names
 * it in plain text and a text stays a text. */
#ifndef FUZZ_READERS_H
#define FUZZ_READERS_H

#include <stddef.h>
#include <stdint.h>

/** Reads bytes as the parser of a MoTechFuzzParser does: null while every promise holds, else the broken one. */
typedef const char *(*FuzzReader)(const uint8_t *bytes, size_t size);

/** Hands the bytes after the first one to the reader that the first one names. */
static inline const char *Fuzz_Read(const FuzzReader *readers, size_t count, const uint8_t *bytes, size_t size) {
    if (size == 0) {
        return nullptr;
    }
    const uint8_t place = (uint8_t)(bytes[0] - (uint8_t)'0');
    return readers[place % count](bytes + 1, size - 1);
}

/** Gives the name of a promise unless it holds. */
static inline const char *Fuzz_Promise(bool holds, const char *promise) {
    if (holds) {
        return nullptr;
    }
    return promise;
}

#endif
