/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A cast of one pack character, fixture:scout with number 64, for the tests of game units that link FIGHTER_SEAT.c. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_cast.h"
/* By its place under code/, since screen tests link this fake without the game include path. */
#include "game/include/PORT/GAME_FAIL.H"

static const Pack_Character k_scout = {.pack = "fixture", .id = "scout", .title = "Scout Of The Yard"};

size_t Pack_CastCount(void) {
    return 1;
}

const Pack_Character *Pack_CastAt(size_t index) {
    return index == 0 ? &k_scout : nullptr;
}

const Pack_Character *Pack_CastByNumber(int number) {
    return number == PACK_CHARACTER_FIRST ? &k_scout : nullptr;
}

int Pack_CastFind(const char *name) {
    return strcmp(name, "fixture:scout") == 0 ? PACK_CHARACTER_FIRST : -1;
}

const char *Pack_CastName(int number) {
    return number == PACK_CHARACTER_FIRST ? "fixture:scout" : nullptr;
}

/* Weak, so a test with its own fatal exit keeps it. */
__attribute__((weak)) void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "fatal: %s\n", format);
    abort();
}
