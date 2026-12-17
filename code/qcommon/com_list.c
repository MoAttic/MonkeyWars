/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_list.h"
void Com_ListReset(Com_List *list) {
    *list = (Com_List){0};
}
void Com_ListAppend(Com_List *list, Com_Link *link) {
    link->previous = list->tail;
    link->next = NULL;
    if (list->tail)
        list->tail->next = link;
    else
        list->head = link;
    list->tail = link;
    ++list->count;
}
