/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_public.h"
#include <stdalign.h>
#include <stdint.h>

struct Com_ZoneBlock {
    struct Com_ZoneBlock *next;
    size_t size;
    bool free;
    max_align_t alignment;
};

void Com_ArenaInit(Com_Arena *arena, void *storage, size_t capacity) {
    *arena = (Com_Arena){.base = storage, .capacity = storage ? capacity : 0};
}
void *Com_ArenaAlloc(Com_Arena *arena, size_t size, size_t alignment) {
    if (!arena->base || size == 0 || alignment == 0 || (alignment & (alignment - 1)) != 0)
        return NULL;
    uintptr_t address = (uintptr_t)arena->base;
    if (arena->used > UINTPTR_MAX - address)
        return NULL;
    address += arena->used;
    size_t padding = (alignment - (address & (alignment - 1))) & (alignment - 1);
    if (padding > arena->capacity - arena->used || size > arena->capacity - arena->used - padding)
        return NULL;
    arena->used += padding + size;
    return (void *)(address + padding);
}
void Com_ArenaReset(Com_Arena *arena) {
    arena->used = 0;
}
bool Com_ZoneInit(Com_Zone *zone, void *storage, size_t size) {
    Com_Arena arena;
    Com_ArenaInit(&arena, storage, size);
    zone->head = Com_ArenaAlloc(&arena, sizeof(*zone->head), alignof(struct Com_ZoneBlock));
    if (!zone->head)
        return false;
    *zone->head = (struct Com_ZoneBlock){.size = size - arena.used, .free = true};
    return true;
}
void *Com_ZoneAlloc(Com_Zone *zone, size_t size) {
    const size_t alignment = alignof(max_align_t);
    if (size == 0 || size > SIZE_MAX - (alignment - 1))
        return NULL;
    size = (size + alignment - 1) & ~(alignment - 1);
    for (struct Com_ZoneBlock *block = zone->head; block; block = block->next) {
        if (!block->free || block->size < size)
            continue;
        if (block->size - size >= sizeof(*block) + alignment) {
            struct Com_ZoneBlock *next = (void *)((unsigned char *)(block + 1) + size);
            *next = (struct Com_ZoneBlock){
                .next = block->next, .size = block->size - size - sizeof(*block), .free = true};
            block->size = size;
            block->next = next;
        }
        block->free = false;
        return block + 1;
    }
    return NULL;
}
bool Com_ZoneFree(Com_Zone *zone, void *memory) {
    struct Com_ZoneBlock *found = NULL;
    for (struct Com_ZoneBlock *block = zone->head; block; block = block->next) {
        if ((void *)(block + 1) == memory) {
            found = block;
            break;
        }
    }
    if (!found || found->free)
        return false;
    found->free = true;
    for (struct Com_ZoneBlock *block = zone->head; block && block->next;) {
        if (block->free && block->next->free) {
            block->size += sizeof(*block) + block->next->size;
            block->next = block->next->next;
        } else {
            block = block->next;
        }
    }
    return true;
}
