/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/snd_emitters.h"
/* Original802596B4: +4 active empty, +D8 contains32 nodes in index order.
 * asm/us-rev1/func_802596B4_de.s:21-58, not the stand-in list names. */
void S_ConstructEmitters(S_Emitters *emitters) {
    *emitters = (S_Emitters){0};
    for (int i = 0; i < S_GAME_EMITTERS; ++i)
        Com_ListAppend(&emitters->available, &emitters->records[i].link);
}
static void recycle(S_Emitters *emitters, Com_Link *link) {
    if (link->previous)
        link->previous->next = link->next;
    else
        emitters->active.head = link->next;
    if (link->next)
        link->next->previous = link->previous;
    else
        emitters->active.tail = link->previous;
    --emitters->active.count;
    Com_ListAppend(&emitters->available, link);
}
/* Original80259918 traverses +4, appends selected nodes at+D8 tail.
 * asm/us-rev1/func_80259918_de.s:14-41; key at node+B0. */
size_t S_StopEmittersExcept(S_Emitters *emitters, int key) {
    size_t moved = 0;
    for (Com_Link *link = emitters->active.head; link;) {
        Com_Link *next = link->next;
        S_Emitter *record = (S_Emitter *)link;
        if (key == -1 || record->key != key) {
            recycle(emitters, link);
            ++moved;
        }
        link = next;
    }
    return moved;
}

/* AUDIO/80259280_5.CPP:202-229: mask at node+AC, independent of key+B0. */
size_t S_StopEmittersMasked(S_Emitters *emitters, uint32_t mask) {
    size_t moved = 0;
    for (Com_Link *link = emitters->active.head; link;) {
        Com_Link *next = link->next;
        S_Emitter *record = (S_Emitter *)link;
        if (record->mask & mask) {
            recycle(emitters, link);
            ++moved;
        }
        link = next;
    }
    return moved;
}
