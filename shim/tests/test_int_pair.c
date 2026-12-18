/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The interrupt save and restore pair the game wraps around its count updates. A pair with no call between the two ends
 * changes nothing: no event is delivered or lost and the enable bit comes back as it was. An event that arrives inside a
 * pair waits for the outermost restore and is delivered once. The game sites with no call inside depend on this. */
#include "../core/n64c_internal.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "int_pair:%d: %s\n", __LINE__, #x); exit(1); } } while (0)
static OSMesgQueue q;
static OSMesg slots[8];

static int drained(void) { return osRecvMesg(&q, NULL, OS_MESG_NOBLOCK) == -1; }
static void take(u32 value)
{
    OSMesg m;
    CHECK(osRecvMesg(&q, &m, OS_MESG_NOBLOCK) == 0 && m.data32 == value);
}
int main(void)
{
    N64cConfig cfg = {0};
    n64c_init(&cfg);
    osCreateMesgQueue(&q, slots, 8);
    osSetEventMesg(OS_EVENT_PI, &q, (OSMesg){.data32 = 7});
    osSetIntMask(OS_IM_ALL);
    /* a pair with nothing inside: the bit returns set and nothing is delivered */
    u32 outer = n64c_int_disable();
    CHECK(outer == 1);
    n64c_int_restore(outer);
    CHECK(drained());
    /* repeated pairs leave the state the same every time */
    for (int i = 0; i < 1000; i++) {
        u32 m = n64c_int_disable();
        CHECK(m == 1);
        n64c_int_restore(m);
    }
    CHECK(drained());
    /* nested pairs: the inner restore leaves the bit clear and the outer restore sets it */
    outer = n64c_int_disable();
    u32 inner = n64c_int_disable();
    CHECK(outer == 1 && inner == 0);
    n64c_event_post(OS_EVENT_PI);
    n64c_int_restore(inner);
    CHECK(drained());
    n64c_int_restore(outer);
    take(7);
    CHECK(drained());
    /* the libultra names are the same pair */
    outer = __osDisableInt();
    n64c_event_post(OS_EVENT_PI);
    CHECK(drained());
    __osRestoreInt(outer);
    take(7);
    CHECK(drained());
    /* an event posted with the bit set is delivered at once, once */
    n64c_event_post(OS_EVENT_PI);
    take(7);
    CHECK(drained());
    n64c_shutdown();
    printf("int_pair: ok\n");
    return 0;
}
