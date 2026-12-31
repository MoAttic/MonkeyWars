/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the platforms of the arenas are on every cartridge edition (a slice test: it reads the ROMs).
 *   test_floating_platforms_rom <dir holding baserom.<id>.z64>
 * With an empty directory the test skips (exit 77). An actor that moves is marked as it is drawn, and a still platform is a placed
 * piece of the level that the renderer finds by its shape (renderer/r_level_hang.h). The one in the middle of Basic Training is
 * still, so a shadow for the actors alone leaves the floor under it bare. */
#include "packaging/native/inst_cart_convert.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
static const char *edition;
#define CHECK(x)                                                                                          \
    do {                                                                                                  \
        if (!(x)) {                                                                                       \
            (void)fprintf(stderr, "floating_platforms_rom:%d: %s (%s) %s\n", __LINE__, #x, edition,       \
                          inst_cart_error());                                                             \
            failures++;                                                                                   \
        }                                                                                                 \
    } while (0)

typedef struct {
    const char *id;
    long begin;
    size_t size;
} Edition;
/* The world slice of each cartridge: the root directory of 24 groups. */
static const Edition editions[] = {
    {"us", 0x50f768, 2691968}, {"us-rev1", 0x50f768, 2691968}, {"eu", 0x50f768, 2691992},
    {"eu-x", 0x5148a8, 2691976}, {"de", 0x510024, 2681176},
};

enum { ARENAS = 36, BASIC_TRAINING = 1, SECTION_ACTORS = 3, SECTION_SECTORS = 5 };
/* A placed actor, and a piece of a sector on the grid. */
enum { ACTOR_BYTES = 40, ACTOR_X = 4, ACTOR_Y = 8, ACTOR_Z = 12, ACTOR_TYPE = 30, TYPE_PLATFORM = 1602, TYPE_SPAWNER = 1604 };
enum { PIECE_BYTES = 28, PIECE_HEIGHT = 16, PIECE_EXTENTS = 18 };
/* The arenas with a platform that moves: Dire Straight, Warehouse, Breakdown and Spirit Temple. */
static const int moving[ARENAS] = {[7] = 2, [9] = 1, [25] = 2, [32] = 1};

/* Bytes of a converted section. */
typedef struct {
    const uint8_t *at;
    size_t size;
} Bytes;

static int32_t le32(const uint8_t *b)
{
    int32_t v;
    memcpy(&v, b, sizeof v);
    return v;
}

static Bytes section(Bytes from, uint32_t index)
{
    Bytes out = {0};
    if (inst_cart_section(from.at, from.size, index, &out.at, &out.size) != 0) return (Bytes){0};
    return out;
}

/* Reads record i of a part whose bytes stand one plane after the other. False past the last one. */
static int record(Bytes part, int32_t i, size_t size, uint8_t *out)
{
    if (part.size < 8 || i >= le32(part.at + 4) || (size_t)le32(part.at) != size) return 0;
    const size_t count = (size_t)le32(part.at + 4);
    if (count > (part.size - 8) / size) return 0;
    for (size_t k = 0; k < size; k++) out[k] = part.at[8 + k * count + (size_t)i];
    return 1;
}

static int type_of(const uint8_t *actor)
{
    uint16_t type;
    memcpy(&type, actor + ACTOR_TYPE, sizeof type);
    return type;
}

static float float_of(const uint8_t *b)
{
    float v;
    memcpy(&v, b, sizeof v);
    return v;
}

static int actors_of(Bytes level, int type)
{
    const Bytes actors = section(level, SECTION_ACTORS);
    uint8_t actor[ACTOR_BYTES];
    int found = 0;
    for (int32_t i = 0; record(actors, i, sizeof actor, actor); i++) found += type_of(actor) == type;
    return found;
}

/* Counts the slabs of a level whose top lies at a height: 6 metres square and 1 thick. The number of their model is another one in
 * the German edition. */
static int slabs_at(Bytes level, float top)
{
    const Bytes sectors = section(level, SECTION_SECTORS);
    const size_t count = inst_cart_section_count(sectors.at, sectors.size);
    int found = 0;
    for (uint32_t s = 0; s < count; s++) {
        const Bytes sector = section(sectors, s);
        if (sector.size < 24) continue; /* empty space */
        const Bytes pieces = section(sector, 0);
        uint8_t piece[PIECE_BYTES];
        for (int32_t i = 0; record(pieces, i, sizeof piece, piece); i++) {
            int16_t height;
            int8_t reach[6]; /* least and most along x, y and z */
            memcpy(reach, piece + PIECE_EXTENTS, sizeof reach);
            memcpy(&height, piece + PIECE_HEIGHT, sizeof height);
            const float high = (float)height * 5.12f + (float)reach[3] * 10.24f;
            const int square = reach[1] - reach[0] == 30 && reach[5] - reach[4] == 30;
            found += square && reach[3] - reach[2] == 5 && fabsf(high - top) < 1.0f;
        }
    }
    return found;
}

static void check(Bytes levels)
{
    for (uint32_t i = 0; i < ARENAS; i++) {
        const int found = actors_of(section(levels, i), TYPE_PLATFORM);
        if (found) (void)printf("%s arena %u moving platforms %d\n", edition, i, found);
        CHECK(found == moving[i]);
    }
    const Bytes level = section(levels, BASIC_TRAINING);
    const Bytes actors = section(level, SECTION_ACTORS);
    uint8_t actor[ACTOR_BYTES];
    int on_top = 0;
    for (int32_t i = 0; record(actors, i, sizeof actor, actor); i++) {
        const int across = fabsf(float_of(actor + ACTOR_X) + 102.4f) < 1.0f && fabsf(float_of(actor + ACTOR_Z) - 614.4f) < 1.0f;
        const float y = float_of(actor + ACTOR_Y);
        if (type_of(actor) != TYPE_SPAWNER || !across || !(y > 100.0f)) continue;
        on_top++;
        (void)printf("%s Basic Training spawner at height %.1f on %d slabs\n", edition, (double)y, slabs_at(level, y));
        CHECK(slabs_at(level, y) == 2);
    }
    CHECK(on_top == 1);
}

static int run(const char *dir, const Edition *ed)
{
    char path[1024];
    const int length = snprintf(path, sizeof path, "%s/baserom.%s.z64", dir, ed->id);
    if (length < 0 || (size_t)length >= sizeof path) {
        (void)fprintf(stderr, "floating_platforms_rom: the path of edition %s does not fit\n", ed->id);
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
    const InstCartBuffer *levels = &converted.group[INST_CART_LEVEL_GROUP];
    CHECK(levels->bytes != NULL);
    if (levels->bytes) check((Bytes){levels->bytes, levels->size});
    inst_cart_world_free(&converted);
    free(world);
    return 1;
}

int main(int argc, char **argv)
{
    if (argc < 2 || !argv[1][0]) {
        (void)puts("floating_platforms_rom: no ROM directory, skipped");
        return 77;
    }
    unsigned read = 0;
    for (size_t i = 0; i < sizeof editions / sizeof editions[0]; i++) read += (unsigned)run(argv[1], &editions[i]);
    if (read == 0) {
        (void)puts("floating_platforms_rom: no ROM found, skipped");
        return 77;
    }
    if (read != sizeof editions / sizeof editions[0]) {
        (void)fprintf(stderr, "floating_platforms_rom: only %u of %zu editions readable\n", read, sizeof editions / sizeof editions[0]);
        return 1;
    }
    return failures ? 1 : 0;
}
