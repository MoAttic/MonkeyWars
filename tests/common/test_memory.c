/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_public.h"
#include "../test_check.h"
#include <stdalign.h>
#include <stdint.h>
#include <string.h>

int main(void) {
    alignas(max_align_t) unsigned char storage[4096];
    Com_Arena arena;
    Com_ArenaInit(&arena, storage + 1, 127);
    void *a = Com_ArenaAlloc(&arena, 16, 16);
    Test_Check(a && (uintptr_t)a % 16 == 0, "unaligned arena base becomes aligned");
    size_t used = arena.used;
    Test_Check(!Com_ArenaAlloc(&arena, SIZE_MAX, 16) && arena.used == used,
               "overflow does not consume arena");
    Test_Check(!Com_ArenaAlloc(&arena, 1, 3), "reject non-power-of-two alignment");
    Test_Check(!Com_ArenaAlloc(&arena, 1, 0) && !Com_ArenaAlloc(&arena, 0, 1),
               "reject zero requests");
    Com_ArenaReset(&arena);
    Test_Check(arena.used == 0 && Com_ArenaAlloc(&arena, 127, 1), "exact arena capacity");
    Test_Check(!Com_ArenaAlloc(&arena, 1, 1), "arena exhaustion");
    Com_ArenaInit(&arena, NULL, 100);
    Test_Check(!Com_ArenaAlloc(&arena, 1, 1), "null storage");
    Com_Zone zone;
    Test_Check(!Com_ZoneInit(&zone, storage, 1), "undersized zone");
    Test_Check(Com_ZoneInit(&zone, storage + 1, sizeof(storage) - 1), "unaligned zone storage");
    a = Com_ZoneAlloc(&zone, 123);
    void *b = Com_ZoneAlloc(&zone, 256);
    void *c = Com_ZoneAlloc(&zone, 512);
    Test_Check(a && b && c && (uintptr_t)a % alignof(max_align_t) == 0,
               "zone allocation alignment");
    memset(a, 0x11, 123);
    memset(b, 0x22, 256);
    memset(c, 0x33, 512);
    Test_Check(!Com_ZoneFree(&zone, storage) && !Com_ZoneFree(&zone, NULL),
               "foreign frees rejected");
    Test_Check(Com_ZoneFree(&zone, b) && !Com_ZoneFree(&zone, b), "double free rejected");
    Test_Check(Com_ZoneFree(&zone, a) && Com_ZoneFree(&zone, c), "free adjacent blocks");
    Test_Check(Com_ZoneAlloc(&zone, 3500), "coalescing restores a large contiguous allocation");
    Test_Check(!Com_ZoneAlloc(&zone, SIZE_MAX) && !Com_ZoneAlloc(&zone, 0), "zone size validation");
    return 0;
}
