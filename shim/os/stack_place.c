/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The scan that places the guest thread stacks (stack_place.h). */
#include "stack_place.h"

static uintptr_t granule_up(uintptr_t value) { return (value+N64C_STACK_GRANULE-1)&~(N64C_STACK_GRANULE-1); }
static uintptr_t granule_down(uintptr_t value) { return value&~(N64C_STACK_GRANULE-1); }

uintptr_t n64c_stack_place(const N64cStackPlaceOps *ops,size_t bytes)
{
    if (!ops || !ops->take || !bytes || bytes>N64C_STACK_CEILING-N64C_STACK_FLOOR) return 0;
    const uintptr_t need=granule_up((uintptr_t)bytes);
    const uintptr_t top=N64C_STACK_CEILING-need; /* the highest base whose range still ends at the ceiling */
    uintptr_t lo,hi;
    /* Upward from the preferred base: an owner in the way moves the next try past its end. */
    for (uintptr_t at=N64C_STACK_PREFERRED;at<=top;) {
        if (ops->busy && ops->busy(ops->context,at,need,&lo,&hi) && hi>at) {
            const uintptr_t next=granule_up(hi);
            if (next<=at) break;
            at=next;
            continue;
        }
        if (ops->take(ops->context,at,need)) return at;
        at+=N64C_STACK_GRANULE; /* taken without a known owner (a race, or no query): the next granule */
    }
    /* Downward below it: an owner in the way moves the next try to end below its start. */
    uintptr_t at=N64C_STACK_PREFERRED-N64C_STACK_GRANULE;
    if (at>top) at=granule_down(top);
    while (at>=N64C_STACK_FLOOR) {
        uintptr_t next;
        if (ops->busy && ops->busy(ops->context,at,need,&lo,&hi) && lo<at+need) {
            if (lo<N64C_STACK_FLOOR+need) return 0;
            next=granule_down(lo-need);
            if (next>=at) next=at-N64C_STACK_GRANULE;
        } else {
            if (ops->take(ops->context,at,need)) return at;
            next=at-N64C_STACK_GRANULE;
        }
        if (next>at) break;
        at=next;
    }
    return 0;
}
