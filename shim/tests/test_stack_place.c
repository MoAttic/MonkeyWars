/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The placement of the guest thread stacks (os/stack_place.h) against a model of an address space: 0x60000000 when it is free,
 * the nearest free range of the band when one or many candidates are held, a range hidden from the query skipped by its take,
 * and 0 only when the band holds no free range of the size. The model counts the calls, so a scan that never ends fails. */
#include "../os/stack_place.h"
#include <stdio.h>
#include <stdlib.h>

static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "FAIL stack_place:%d: %s\n", __LINE__, #x); exit(1); } } while (0)

enum { MAX_RANGES = 4096, STACKS = 0x4400000 /* 64 slots of 1 MiB and a 64 KiB guard */ };
typedef struct { uintptr_t lo, hi; int hidden; } Range; /* hidden: the query does not report it (no VirtualQuery, a race) */
typedef struct { Range ranges[MAX_RANGES]; unsigned count, takes, queries; int no_query; } Space;

static void hold(Space *space, uintptr_t lo, uintptr_t bytes, int hidden)
{
    CHECK(space->count < MAX_RANGES);
    space->ranges[space->count++] = (Range){lo, lo + bytes, hidden};
}
static int overlaps(const Range *r, uintptr_t at, size_t bytes) { return r->lo < at + bytes && r->hi > at; }
static int take(void *context, uintptr_t at, size_t bytes)
{
    Space *space = context;
    space->takes++;
    CHECK(at % N64C_STACK_GRANULE == 0 && bytes % N64C_STACK_GRANULE == 0);
    CHECK(at >= N64C_STACK_FLOOR && at + bytes <= N64C_STACK_CEILING);
    for (unsigned i = 0; i < space->count; i++)
        if (overlaps(&space->ranges[i], at, bytes)) return 0;
    hold(space, at, bytes, 0);
    return 1;
}
static int busy(void *context, uintptr_t at, size_t bytes, uintptr_t *lo, uintptr_t *hi)
{
    Space *space = context;
    space->queries++;
    const Range *lowest = NULL;
    for (unsigned i = 0; i < space->count; i++) {
        const Range *r = &space->ranges[i];
        if (!r->hidden && overlaps(r, at, bytes) && (!lowest || r->lo < lowest->lo)) lowest = r;
    }
    if (!lowest) return 0;
    *lo = lowest->lo;
    *hi = lowest->hi;
    return 1;
}
static uintptr_t place(Space *space, size_t bytes)
{
    const N64cStackPlaceOps ops = {space, take, space->no_query ? NULL : busy};
    const uintptr_t at = n64c_stack_place(&ops, bytes);
    CHECK(space->takes + space->queries < 200000); /* the scan ends */
    return at;
}
/* The placed range is free of every range held before the call. */
static void check_clear(const Space *space, uintptr_t at, size_t bytes)
{
    for (unsigned i = 0; i + 1 < space->count; i++) CHECK(!overlaps(&space->ranges[i], at, bytes));
    CHECK(space->ranges[space->count - 1].lo == at);
}

int main(void)
{
    static Space space;
    /* Nothing holds 0x60000000: the stacks go there with one take. */
    space = (Space){0};
    CHECK(place(&space, STACKS) == N64C_STACK_PREFERRED && space.takes == 1);

    /* A driver holds one page at 0x60000000 (the crash report): the next granule above it. */
    space = (Space){0};
    hold(&space, N64C_STACK_PREFERRED, 0x1000, 0);
    uintptr_t at = place(&space, STACKS);
    CHECK(at == N64C_STACK_PREFERRED + N64C_STACK_GRANULE);
    check_clear(&space, at, STACKS);

    /* A large allocation over 0x60000000 and its end: the first granule after the allocation, found with a single take. */
    space = (Space){0};
    hold(&space, 0x5F000000u, 0x2345000u, 0);
    at = place(&space, STACKS);
    CHECK(at == 0x61350000u && space.takes == 1);
    check_clear(&space, at, STACKS);

    /* Every candidate from 0x60000000 to the ceiling is cut every 32 MiB, and two pages 16 and 48 MiB below it too: the hole
     * between those two is too small, so the first hole below the lower one. */
    space = (Space){0};
    for (uintptr_t a = N64C_STACK_PREFERRED; a < N64C_STACK_CEILING; a += 0x2000000u) hold(&space, a, 0x1000, 0);
    hold(&space, N64C_STACK_PREFERRED - 0x1000000u, 0x1000, 0);
    hold(&space, N64C_STACK_PREFERRED - 0x3000000u, 0x1000, 0);
    at = place(&space, STACKS);
    CHECK(at == N64C_STACK_PREFERRED - 0x3000000u - STACKS);
    check_clear(&space, at, STACKS);

    /* The same holes with no query (only takes): still the nearest free range, one granule at a time. */
    space = (Space){.no_query = 1};
    for (uintptr_t a = N64C_STACK_PREFERRED; a < N64C_STACK_CEILING; a += 0x2000000u) hold(&space, a, 0x1000, 0);
    hold(&space, N64C_STACK_PREFERRED - 0x1000000u, 0x1000, 0);
    at = place(&space, STACKS);
    CHECK(at == N64C_STACK_PREFERRED - 0x1000000u - STACKS);
    check_clear(&space, at, STACKS);

    /* An owner the query does not see (it arrived between the query and the take): the take refuses and the scan goes on. */
    space = (Space){0};
    hold(&space, N64C_STACK_PREFERRED, 0x1000, 1);
    hold(&space, N64C_STACK_PREFERRED + 0x100000u, 0x1000, 1);
    at = place(&space, STACKS);
    CHECK(at == N64C_STACK_PREFERRED + 0x110000u);
    check_clear(&space, at, STACKS);

    /* The band is full but for one hole of exactly the size at its floor. */
    space = (Space){0};
    hold(&space, N64C_STACK_FLOOR + STACKS, N64C_STACK_CEILING - N64C_STACK_FLOOR - STACKS, 0);
    at = place(&space, STACKS);
    CHECK(at == N64C_STACK_FLOOR);
    check_clear(&space, at, STACKS);

    /* The same hole at the ceiling: the upward scan ends exactly there. */
    space = (Space){0};
    hold(&space, N64C_STACK_FLOOR, N64C_STACK_CEILING - N64C_STACK_FLOOR - STACKS, 0);
    at = place(&space, STACKS);
    CHECK(at == N64C_STACK_CEILING - STACKS);
    check_clear(&space, at, STACKS);

    /* Holes one granule too small, every one of them: no place, and the band is left as it was. */
    space = (Space){0};
    for (uintptr_t a = N64C_STACK_FLOOR; a < N64C_STACK_CEILING; a += STACKS) hold(&space, a, N64C_STACK_GRANULE, 0);
    const unsigned held = space.count;
    CHECK(place(&space, STACKS) == 0 && space.count == held);

    /* The same with no query: the takes alone end at the floor. */
    space = (Space){.no_query = 1};
    for (uintptr_t a = N64C_STACK_FLOOR; a < N64C_STACK_CEILING; a += STACKS) hold(&space, a, N64C_STACK_GRANULE, 0);
    CHECK(place(&space, STACKS) == 0);

    /* A size that is not a granule multiple is rounded up; sizes beyond the band and zero place nothing. */
    space = (Space){0};
    CHECK(place(&space, STACKS - 100) == N64C_STACK_PREFERRED && space.ranges[0].hi - space.ranges[0].lo == STACKS);
    space = (Space){0};
    CHECK(place(&space, 0) == 0 && place(&space, N64C_STACK_CEILING - N64C_STACK_FLOOR + 1) == 0 && space.takes == 0);

    /* A size larger than the room above 0x60000000 starts its scan where it still fits below the ceiling. */
    space = (Space){0};
    CHECK(place(&space, 0x30000000u) == N64C_STACK_CEILING - 0x30000000u);

    printf("stack_place: %u checks\n", checks);
    return 0;
}
