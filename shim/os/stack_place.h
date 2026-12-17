/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Where the guest thread stacks go (os/n64c_host.h). The game stores pointers to its stack locals in 32-bit guest words, so the
 * stacks must lie below the guest windows at 0x80000000. They go to 0x60000000 when that range is free, and otherwise to the
 * nearest free range of the band [0x20000000, 0x80000000): first upward from 0x60000000, then downward. A graphics driver, an
 * overlay or a DLL that holds 0x60000000 (Windows error 487) moves the stacks; it never stops the boot. The OS calls are the
 * ops table (os_win32_proc.c and os_posix_proc.c supply the real ones, the unit test a model), so the scan is checked without
 * an OS. Free of OS headers. */
#ifndef N64C_STACK_PLACE_H
#define N64C_STACK_PLACE_H
#include <stddef.h>
#include <stdint.h>

#define N64C_STACK_GRANULE ((uintptr_t)0x10000u)     /* the Windows allocation granularity; a multiple of every page size */
#define N64C_STACK_PREFERRED ((uintptr_t)0x60000000u) /* the place on every run where nothing else holds it */
#define N64C_STACK_FLOOR ((uintptr_t)0x20000000u)     /* above the images (0x08048000 i386 Linux, 0x10000000 Windows) */
#define N64C_STACK_CEILING ((uintptr_t)0x80000000u)   /* the guest windows start here */

typedef struct {
    void *context;
    /* Reserve exactly [at, at+bytes) with no access. 1 when it is held there now; 0 when the range is taken in part. */
    int (*take)(void *context, uintptr_t at, size_t bytes);
    /* The lowest range [*lo, *hi) another owner holds that overlaps [at, at+bytes): 1 found, 0 none known (or no query). */
    int (*busy)(void *context, uintptr_t at, size_t bytes, uintptr_t *lo, uintptr_t *hi);
} N64cStackPlaceOps;

/* Reserve bytes (rounded up to the granule) at the preferred base or in the nearest free range of the band, through ops.
 * Returns the base held, or 0 when no range of the band is free. */
uintptr_t n64c_stack_place(const N64cStackPlaceOps *ops, size_t bytes);

#endif
