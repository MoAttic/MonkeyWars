/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cast of cast_fake.h, for the tests of game units that link FIGHTER_SEAT.c. */
#include "cast_fake.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_cast.h"
/* By its place under code/, since screen tests link this fake without the game include path. */
#include "game/include/PORT/GAME_FAIL.H"

static Pack_Character s_cast[CAST_FAKE_MOST] = {
    [CAST_FAKE_SCOUT] = {.pack = "fixture", .id = "scout", .title = "Scout Of The Yard"},
    [CAST_FAKE_BRUTE] = {.pack = "fixture", .id = "brute", .title = "Brute Of The Yard"},
    [CAST_FAKE_ROOK] = {.pack = "other", .id = "rook", .title = "Rook Of Another Pack"}};
static const char *const k_names[CAST_FAKE_MOST] = {"fixture:scout", "fixture:brute", "other:rook"};
static size_t s_count = 1;
static bool s_locked[CAST_FAKE_MOST];

void CastFake_Grow(size_t count) {
    s_count = count;
}

void CastFake_Lock(size_t index, bool locked) {
    s_locked[index] = locked;
}

/** Finds the place of a number in the cast, or its end for a number that nobody has. */
static size_t place_of(int number) {
    const bool cast = number >= PACK_CHARACTER_FIRST && (size_t)(number - PACK_CHARACTER_FIRST) < s_count;
    return cast ? (size_t)(number - PACK_CHARACTER_FIRST) : s_count;
}

size_t Pack_CastCount(void) {
    return s_count;
}

const Pack_Character *Pack_CastAt(size_t index) {
    return index < s_count ? &s_cast[index] : nullptr;
}

bool Pack_CastOpen(size_t index) {
    return index < s_count && !s_cast[index].hidden && !s_locked[index];
}

/* Weak, so a test with a cast of its own answers for it. */
__attribute__((weak)) const Pack_Character *Pack_CastByNumber(int number) {
    return Pack_CastAt(place_of(number));
}

int Pack_CastFind(const char *name) {
    for (size_t i = 0; i < s_count; i++) {
        if (strcmp(name, k_names[i]) == 0) {
            return PACK_CHARACTER_FIRST + (int)i;
        }
    }
    return -1;
}

const char *Pack_CastName(int number) {
    return place_of(number) < s_count ? k_names[place_of(number)] : nullptr;
}

void Pack_CastHide(int number, const char *why) {
    (void)why;
    if (place_of(number) < s_count) {
        s_cast[place_of(number)].hidden = true;
    }
}

/* Weak, so a test with its own fatal exit keeps it. */
__attribute__((weak)) void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "fatal: %s\n", format);
    abort();
}
