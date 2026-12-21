/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_list.h"
#include <stdlib.h>
#include <string.h>

void R_ListAppend(R_List *list, R_ListItem item) {
    if (list->count == list->capacity) {
        size_t capacity = list->capacity ? list->capacity * 2 : 64;
        if (capacity < list->capacity || capacity > SIZE_MAX / sizeof(item))
            abort();
        R_ListItem *items = realloc(list->items, capacity * sizeof(item));
        if (!items)
            abort();
        list->items = items;
        list->capacity = capacity;
    }
    list->items[list->count++] = item;
}

void R_ListFree(R_List *list) {
    if (!list)
        return;
    free(list->items);
    memset(list, 0, sizeof *list);
}
