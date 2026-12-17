/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COM_LIST_H
#define COM_LIST_H
#include <stddef.h>
typedef struct Com_Link {
    struct Com_Link *previous, *next;
} Com_Link;
typedef struct {
    Com_Link *head, *tail;
    size_t count;
} Com_List;
void Com_ListReset(Com_List *list);
/* Append an unowned link. A record uses separate links for separate lists. */
void Com_ListAppend(Com_List *list, Com_Link *link);
#endif
