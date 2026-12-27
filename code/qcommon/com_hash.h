/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file com_hash.h
 * @brief FNV-1a, 32 and 64 bit, for fingerprints and lookups. A caller starts from the offset and passes each result on to
 * the next call, so several pieces make one hash.
 */
#ifndef COM_HASH_H
#define COM_HASH_H
#include <stddef.h>
#include <stdint.h>

#define COM_FNV32_OFFSET UINT32_C(2166136261)
#define COM_FNV32_PRIME UINT32_C(16777619)
#define COM_FNV64_OFFSET UINT64_C(14695981039346656037)
#define COM_FNV64_PRIME UINT64_C(1099511628211)

/**
 * Takes one value into a 32 bit hash.
 * @param hash Hash so far.
 * @param value A byte, or a whole word that counts as one step.
 * @return The new hash.
 */
static inline uint32_t Com_Fnv32(uint32_t hash, uint32_t value) { return (hash ^ value) * COM_FNV32_PRIME; }

/**
 * Takes one value into a 64 bit hash.
 * @param hash Hash so far.
 * @param value A byte, or a whole word that counts as one step.
 * @return The new hash.
 */
static inline uint64_t Com_Fnv64(uint64_t hash, uint64_t value) { return (hash ^ value) * COM_FNV64_PRIME; }

/**
 * Takes bytes into a 32 bit hash, one step a byte.
 * @param hash Hash so far.
 * @param bytes The bytes. May be null when size is 0.
 * @param size Their number.
 * @return The new hash.
 */
static inline uint32_t Com_Fnv32Bytes(uint32_t hash, const void *bytes, size_t size) {
    const unsigned char *at = (const unsigned char *)bytes;
    for (size_t i = 0; i < size; ++i)
        hash = Com_Fnv32(hash, at[i]);
    return hash;
}

/**
 * Takes bytes into a 64 bit hash, one step a byte.
 * @param hash Hash so far.
 * @param bytes The bytes. May be null when size is 0.
 * @param size Their number.
 * @return The new hash.
 */
static inline uint64_t Com_Fnv64Bytes(uint64_t hash, const void *bytes, size_t size) {
    const unsigned char *at = (const unsigned char *)bytes;
    for (size_t i = 0; i < size; ++i)
        hash = Com_Fnv64(hash, at[i]);
    return hash;
}

#endif
