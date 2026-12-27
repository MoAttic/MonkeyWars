/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verifies the gameplay sound table lookup: entry 0 resolves to its native 64-bit slot pointer, entry 1 (null) and every
 * negative or past-the-end index is refused with no read outside the table, and the aborting accessors die on a refusal. */
#include "COMMON/GAMEPLAY_SOUND_TABLE.H"
#include "../test_check.h"
#include "../test_stops.h"
#include <stdint.h>

static const char *g_slot = "text";
/* Mirrors the table in the native dispatch data, sized by the same header constant. */
GameplaySoundEntry g_gameplaySoundTable[GAMEPLAY_SOUND_TABLE_COUNT] = {{(void *)&g_slot, 7}, {NULL, 0}};
f32 k_gameplaySoundWeight_de, k_triggerSoundWeight_de;

static void value_past_end(void) { (void)gameplaySoundValue(GAMEPLAY_SOUND_TABLE_COUNT); }
static void value_negative(void) { (void)gameplaySoundValue(-1); }
static void value_null_entry(void) { (void)gameplaySoundValue(1); }
static void value_far(void) { (void)gameplaySoundValue(100000); }
static void hook_past_end(void) { (void)gameplaySoundHook(GAMEPLAY_SOUND_TABLE_COUNT); }
static void value_ok(void) { (void)gameplaySoundValue(0); }

int main(void)
{
    const GameplaySoundEntry *entry;
    Test_Check(GAMEPLAY_SOUND_TABLE_COUNT == 2, "table holds two entries");
    Test_Check(sizeof(g_gameplaySoundTable) / sizeof(g_gameplaySoundTable[0]) == GAMEPLAY_SOUND_TABLE_COUNT, "array matches count");
    Test_Check(sizeof(void *) == sizeof(uintptr_t), "entries carry native pointers");

    entry = gameplaySoundEntryChecked(g_gameplaySoundTable, GAMEPLAY_SOUND_TABLE_COUNT, 0);
    Test_Check(entry == &g_gameplaySoundTable[0], "index 0 is in range");
    entry = gameplaySoundEntryChecked(g_gameplaySoundTable, GAMEPLAY_SOUND_TABLE_COUNT, 1);
    Test_Check(entry == &g_gameplaySoundTable[1], "index 1 is in range");
    Test_Check(gameplaySoundEntryChecked(g_gameplaySoundTable, GAMEPLAY_SOUND_TABLE_COUNT, 2) == NULL, "index 2 refused");
    Test_Check(gameplaySoundEntryChecked(g_gameplaySoundTable, GAMEPLAY_SOUND_TABLE_COUNT, -1) == NULL, "negative refused");
    Test_Check(gameplaySoundEntryChecked(g_gameplaySoundTable, GAMEPLAY_SOUND_TABLE_COUNT, 0x7fffffff) == NULL, "huge refused");
    Test_Check(gameplaySoundEntryChecked(NULL, GAMEPLAY_SOUND_TABLE_COUNT, 0) == NULL, "null table refused");
    Test_Check(gameplaySoundEntryChecked(g_gameplaySoundTable, 0, 0) == NULL, "empty table refused");

    entry = gameplaySoundEntryLive(g_gameplaySoundTable, GAMEPLAY_SOUND_TABLE_COUNT, 0);
    Test_Check(entry != NULL && entry->hook == 7, "live entry 0 carries its hook");
    Test_Check(gameplaySoundEntryLive(g_gameplaySoundTable, GAMEPLAY_SOUND_TABLE_COUNT, 1) == NULL, "null entry refused");
    Test_Check(gameplaySoundEntryLive(g_gameplaySoundTable, GAMEPLAY_SOUND_TABLE_COUNT, 2) == NULL, "live past end refused");

    Test_Check(gameplaySoundValue(0) == (void *)g_slot, "value 0 reads through the slot");
    Test_Check(gameplaySoundHook(0) == 7, "hook 0");
    Test_Check(!Test_Stops(value_ok), "valid value does not abort");
    Test_Check(Test_Stops(value_past_end), "value past end aborts");
    Test_Check(Test_Stops(value_negative), "negative value aborts");
    Test_Check(Test_Stops(value_null_entry), "null entry value aborts");
    Test_Check(Test_Stops(value_far), "far value aborts");
    Test_Check(Test_Stops(hook_past_end), "hook past end aborts");
    puts("gameplay_sound_table ok");
    return 0;
}
