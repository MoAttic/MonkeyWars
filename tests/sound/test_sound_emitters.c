/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/snd_emitters.h"
#include "../test_check.h"
static void valid(const Com_List *list) {
    size_t n = 0;
    const Com_Link *previous = 0;
    for (const Com_Link *p = list->head; p; p = p->next) {
        Test_Check(p->previous == previous && n < 32, "native bidirectional list invariant");
        previous = p;
        ++n;
    }
    Test_Check(n == list->count && previous == list->tail, "list count and tail agree");
}
int main(void) {
    S_Emitters e;
    S_ConstructEmitters(&e);
    Test_Check(e.active.count == 0 && e.available.count == 32 &&
                   e.available.head == &e.records[0].link &&
                   e.available.tail == &e.records[31].link,
               "original +4 empty and +D8 populated in index order");
    Test_Check(S_StopEmittersExcept(&e, -1) == 0 && e.available.count == 32,
               "cold stop leaves pool intact");
    Com_ListReset(&e.available);
    Com_ListReset(&e.active);
    for (int i = 0; i < 32; ++i) {
        e.records[i].key = (i % 2) ? 7 : 42;
        Com_ListAppend(i < 4 ? &e.active : &e.available, &e.records[i].link);
    }
    Test_Check(S_StopEmittersExcept(&e, 42) == 2 && e.active.count == 2 && e.available.count == 30,
               "nonmatching nodes alone move");
    Test_Check(e.active.head == &e.records[0].link && e.active.tail == &e.records[2].link &&
                   e.records[31].link.next == &e.records[1].link &&
                   e.available.tail == &e.records[3].link,
               "active survivors and moved nodes retain source order");
    valid(&e.active);
    valid(&e.available);
    Test_Check(S_StopEmittersExcept(&e, -1) == 2 && !e.active.head && !e.active.tail &&
                   !e.active.count && e.available.count == 32 &&
                   e.available.tail == &e.records[2].link,
               "wildcard moves all remaining nodes to existing tail");
    valid(&e.active);
    valid(&e.available);
    for (int i = 0; i < 4; ++i)
        Test_Check(e.records[i].key == ((i % 2) ? 7 : 42), "stop preserves node key");
    Test_Check(S_StopEmittersExcept(&e, -1) == 0, "repeat empty stop");
    return 0;
}
