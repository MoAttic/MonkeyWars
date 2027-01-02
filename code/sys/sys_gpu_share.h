/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The places of the arrays of a picture in one GPU buffer, where an array that several passes name has one place. The
 * views of a split screen draw the same bodies from the same arrays, so a picture copies them once for any number of views. It
 * names no device.
 */
#ifndef SYS_GPU_SHARE_H
#define SYS_GPU_SHARE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/** An array that has its place. */
typedef struct Sys_GpuShare {
    const void *array;
    uint64_t size, place;
    uint32_t turn; /* the turn of Sys_GpuShares it was placed in. An older one is a free slot */
} Sys_GpuShare;

/** The arrays placed in this turn. Zeroed before the first use, and it lives across pictures. */
typedef struct Sys_GpuShares {
    Sys_GpuShare *slots;
    size_t capacity; /* a power of two, or 0 */
    uint32_t turn;
} Sys_GpuShares;

/**
 * Forgets every place and makes room for a number of arrays.
 * @param shares The places.
 * @param count The most arrays that will be placed.
 * @return False without memory.
 */
static inline bool Sys_GpuSharesBegin(Sys_GpuShares *shares, size_t count) {
    if (count > SIZE_MAX / (4u * sizeof(Sys_GpuShare)))
        return false;
    size_t wanted = shares->capacity ? shares->capacity : 64u;
    while (wanted < count * 2u)
        wanted *= 2u;
    if (wanted != shares->capacity) {
        Sys_GpuShare *grown = (Sys_GpuShare *)realloc(shares->slots, wanted * sizeof *grown);
        if (!grown)
            return false;
        shares->slots = grown;
        shares->capacity = wanted;
        shares->turn = UINT32_MAX; /* the new slots hold anything */
    }
    if (++shares->turn == 0) {
        memset(shares->slots, 0, shares->capacity * sizeof *shares->slots);
        shares->turn = 1;
    }
    return true;
}

/**
 * Gives an array its place: the one it has, or the end of the buffer. So the arrays that were new lie back to back in the order
 * they came, and the place of one that was not new is below the end.
 * @param shares The places.
 * @param array The array.
 * @param size Its size, above zero. The same array with another size has a place of its own.
 * @param end The end of the buffer. Moves past an array that is new.
 * @return The place.
 */
static inline uint64_t Sys_GpuSharePlace(Sys_GpuShares *shares, const void *array, uint64_t size, uint64_t *end) {
    const uint64_t mixed = ((uint64_t)(uintptr_t)array ^ size) * UINT64_C(0x9E3779B97F4A7C15);
    size_t at = (size_t)(mixed >> 32u) & (shares->capacity - 1u);
    for (;;) {
        Sys_GpuShare *slot = &shares->slots[at];
        if (slot->turn != shares->turn) {
            *slot = (Sys_GpuShare){.array = array, .size = size, .place = *end, .turn = shares->turn};
            *end += size;
            return slot->place;
        }
        if (slot->array == array && slot->size == size)
            return slot->place;
        at = (at + 1u) & (shares->capacity - 1u);
    }
}

/**
 * Releases the memory of the places.
 * @param shares The places. They can be used again.
 */
static inline void Sys_GpuSharesFree(Sys_GpuShares *shares) {
    free(shares->slots);
    *shares = (Sys_GpuShares){0};
}

#endif
