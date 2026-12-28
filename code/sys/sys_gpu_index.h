/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Index runs for a GPU that reads 16 bit indices alone, such as VideoCore IV. The passes hold 32 bit indices, and a mesh
 * may have more vertices than 16 bits count. A run is the longest stretch of whole triangles whose corners lie close enough
 * together to be named from one base vertex.
 */
#ifndef SYS_GPU_INDEX_H
#define SYS_GPU_INDEX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** A stretch of the indices of a batch. */
typedef struct Sys_GpuIndexRun {
    size_t count;  /* indices, whole triangles */
    uint32_t base; /* the vertex that index 0 of the run names */
} Sys_GpuIndexRun;

/**
 * Finds the run at the start of a list.
 * @param indices Indices of triangles.
 * @param count How many there are, a multiple of three and not 0.
 * @param run Receives the run.
 * @return False when the corners of the first triangle already lie too far apart for one base.
 */
static inline bool Sys_GpuFirstRun(const uint32_t *indices, size_t count, Sys_GpuIndexRun *run) {
    uint32_t low = UINT32_MAX, high = 0;
    size_t at = 0;
    for (; at + 3 <= count; at += 3) {
        uint32_t next_low = low, next_high = high;
        for (size_t corner = at; corner < at + 3; ++corner) {
            next_low = indices[corner] < next_low ? indices[corner] : next_low;
            next_high = indices[corner] > next_high ? indices[corner] : next_high;
        }
        if (next_high - next_low > UINT16_MAX)
            break;
        low = next_low;
        high = next_high;
    }
    *run = (Sys_GpuIndexRun){at, low};
    return at > 0;
}

#endif
