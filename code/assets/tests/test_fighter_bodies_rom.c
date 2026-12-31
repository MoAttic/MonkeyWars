/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The body and the weapon slots of every fighter on the real actor definitions of every cartridge edition (a slice test: it reads the ROMs).
 *   test_fighter_bodies_rom <dir holding baserom.<id>.z64>
 * With an empty directory the test skips (exit 77). A match finds the body of a seat by the number of its character and stops the game on
 * a number with none, so each number the roster offers has one here. The fighters that share one model pick their part of it by the
 * body number, so no two of them have the same: a Mantid Drone never stands there as Turok. The slots are those the tests of the loadout
 * page give their fighters. */
#include "packaging/native/inst_cart_convert.h"
#include "tests/character_kits/cartridge_slots.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
static const char *edition;
#define CHECK(x)                                                                                          \
    do {                                                                                                  \
        if (!(x)) {                                                                                       \
            (void)fprintf(stderr, "fighter_bodies_rom:%d: %s (%s) %s\n", __LINE__, #x, edition,           \
                          inst_cart_error());                                                             \
            failures++;                                                                                   \
        }                                                                                                 \
    } while (0)

typedef struct {
    const char *id;
    long begin;
    size_t size;
} Edition;
/* The world slice of each cartridge: the root directory of 24 groups, group 1 being the actor definitions. */
static const Edition editions[] = {
    {"us", 0x50f768, 2691968}, {"us-rev1", 0x50f768, 2691968}, {"eu", 0x50f768, 2691992},
    {"eu-x", 0x5148a8, 2691976}, {"de", 0x510024, 2681176},
};

/* A definition: its class, the number of its character and its part of the model. */
enum { GROUP_DEFINITIONS = 1, AT_CLASS = 0, AT_CHARACTER = 12, AT_BODY = 14, AT_SLOTS = 76 };
enum { CLASS_FIGHTER = 11, CLASS_PREVIEW = 9, PREVIEW_FIRST = 911 };
/* The numbers of the roster. Those below SHARED share one model. */
enum { SHARED = 15, NO_BODY = -1000 };
static const int roster[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 17, 18};
enum { ROSTER = sizeof roster / sizeof roster[0] };
_Static_assert(ROSTER == CARTRIDGE_ROSTER, "every number of the roster has its slots");

static int32_t le32(const uint8_t *b)
{
    int32_t v;
    memcpy(&v, b, sizeof v);
    return v;
}

/* The first definition of a class for a character, or NULL. */
static const uint8_t *definition_of(const uint8_t *definitions, int class, int character)
{
    for (int32_t i = 0; i < le32(definitions); i++) {
        const uint8_t *d = definitions + le32(definitions + 4 + 4 * (size_t)i);
        int16_t number;
        memcpy(&number, d + AT_CHARACTER, sizeof number);
        if (le32(d + AT_CLASS) == class && number == character) return d;
    }
    return NULL;
}

/* The body of the first definition of a class for a character, or NO_BODY. */
static int body_of(const uint8_t *definitions, int class, int character)
{
    const uint8_t *d = definition_of(definitions, class, character);
    return d ? (int8_t)d[AT_BODY] : NO_BODY;
}

/* Whether the weapon slots of a fighter are the ones written down for its row of the roster. */
static int has_slots(const uint8_t *definitions, int row)
{
    const uint8_t *d = definition_of(definitions, CLASS_FIGHTER, roster[row]);
    int same = d != NULL;
    for (int slot = 0; d && slot < CARTRIDGE_SLOT_COUNT; slot++) {
        const int32_t id = le32(d + AT_SLOTS + 4 * (size_t)slot);
        if (id != CARTRIDGE_SLOTS[row][slot]) {
            (void)fprintf(stderr, "%s character %d slot %d holds %d\n", edition, roster[row], slot, id);
            same = 0;
        }
    }
    return same;
}

static void check(const uint8_t *definitions)
{
    int body[ROSTER];
    for (int i = 0; i < ROSTER; i++) {
        body[i] = body_of(definitions, CLASS_FIGHTER, roster[i]);
        (void)printf("%s character %d body %d\n", edition, roster[i], body[i]);
        CHECK(body[i] != NO_BODY && body[i] >= 0);
        CHECK(body_of(definitions, CLASS_PREVIEW, PREVIEW_FIRST + roster[i]) != NO_BODY);
        CHECK(has_slots(definitions, i));
        for (int other = 0; other < i && roster[i] < SHARED; other++) CHECK(body[other] != body[i]);
    }
}

static int run(const char *dir, const Edition *ed)
{
    char path[1024];
    const int length = snprintf(path, sizeof path, "%s/baserom.%s.z64", dir, ed->id);
    if (length < 0 || (size_t)length >= sizeof path) {
        (void)fprintf(stderr, "fighter_bodies_rom: the path of edition %s does not fit\n", ed->id);
        failures++;
        return 0;
    }
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    uint8_t *world = malloc(ed->size);
    int ok = world && fseek(f, ed->begin, SEEK_SET) == 0 && fread(world, 1, ed->size, f) == ed->size;
    ok = fclose(f) == 0 && ok;
    if (!ok) {
        free(world);
        return 0;
    }
    edition = ed->id;
    InstCartWorld converted;
    CHECK(inst_cart_world_convert(world, ed->size, &converted) == 0);
    CHECK(converted.group[GROUP_DEFINITIONS].bytes != NULL);
    if (converted.group[GROUP_DEFINITIONS].bytes) check(converted.group[GROUP_DEFINITIONS].bytes);
    inst_cart_world_free(&converted);
    free(world);
    return 1;
}

int main(int argc, char **argv)
{
    if (argc < 2 || !argv[1][0]) {
        (void)puts("fighter_bodies_rom: no ROM directory, skipped");
        return 77;
    }
    unsigned read = 0;
    for (size_t i = 0; i < sizeof editions / sizeof editions[0]; i++) read += (unsigned)run(argv[1], &editions[i]);
    if (read == 0) {
        (void)puts("fighter_bodies_rom: no ROM found, skipped");
        return 77;
    }
    if (read != sizeof editions / sizeof editions[0]) {
        (void)fprintf(stderr, "fighter_bodies_rom: only %u of %zu editions readable\n", read, sizeof editions / sizeof editions[0]);
        return 1;
    }
    return failures ? 1 : 0;
}
