#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_GAMEPLAY_SOUND_TABLE_H
#define COMMON_GAMEPLAY_SOUND_TABLE_H
#include "TYPES.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/GAMEPLAY_SOUND_ENTRY.H"
#line 6
extern GameplaySoundEntry g_gameplaySoundTable[GAMEPLAY_SOUND_TABLE_COUNT];
extern f32 k_gameplaySoundWeight_de, k_triggerSoundWeight_de;
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
/* Returns the entry for index, or NULL when index is negative or past count. Never reads outside the table. */
static inline const GameplaySoundEntry *gameplaySoundEntryChecked(const GameplaySoundEntry *table, size_t count, s32 index) {
    if (table == NULL || index < 0 || (size_t)index >= count) return NULL;
    return &table[index];
}
/* Returns the entry for index, or NULL when the entry is out of range or holds no sound slot. */
static inline const GameplaySoundEntry *gameplaySoundEntryLive(const GameplaySoundEntry *table, size_t count, s32 index) {
    const GameplaySoundEntry *entry = gameplaySoundEntryChecked(table, count, index);
    if (entry == NULL || entry->sound == NULL) return NULL;
    return entry;
}
static inline const GameplaySoundEntry *gameplaySoundEntryOrAbort(s32 index) {
    const GameplaySoundEntry *entry = gameplaySoundEntryLive(g_gameplaySoundTable, GAMEPLAY_SOUND_TABLE_COUNT, index);
    if (entry == NULL) {
        (void)fprintf(stderr,"gameplay sound table: index %d refused, table holds %d entries and only entry 0 has a sound slot\n", (int)index, GAMEPLAY_SOUND_TABLE_COUNT);
        abort();
    }
    return entry;
}
static inline void *gameplaySoundValue(s32 index) {
    return *((void **)(gameplaySoundEntryOrAbort(index)->sound));
}
#line 18
static inline s32 gameplaySoundHook(s32 index) {
    return gameplaySoundEntryOrAbort(index)->hook;
}
static inline f32 gameplaySoundWeight(void) {
    return k_gameplaySoundWeight_de;
}
static inline f32 triggerSoundWeight(void) {
    return k_triggerSoundWeight_de;
}
#if defined(__has_include)
#endif
#endif
