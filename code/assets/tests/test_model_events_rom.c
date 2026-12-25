/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The animation cue repair on the real model bundles of every cartridge edition (a slice test: it reads the ROMs).
 *   test_model_events_rom <dir holding baserom.<id>.z64>
 * With an empty directory the test skips (exit 77). Each edition's world slice is converted exactly as the importer
 * converts it, group 0 is verified against its layout, repaired, and verified again. The survey of the cartridge cues is
 * checked on the way: the Inflator, the Raptor Claw and the Assault Rifle, found by content and not by bundle index. */
#include "assets/model_events.h"
#include "packaging/native/inst_cart_convert.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
static const char *edition;
#define CHECK(x)                                                                                          \
    do {                                                                                                  \
        if (!(x)) {                                                                                       \
            (void)fprintf(stderr, "model_events_rom:%d: %s (%s) %s\n", __LINE__, #x, edition,             \
                          inst_cart_error());                                                             \
            failures++;                                                                                   \
        }                                                                                                 \
    } while (0)

typedef struct {
    const char *id;
    long begin;
    size_t size;
} Edition;
/* The world slice of each cartridge: the root directory of 24 groups, group 4 being the particle effects. */
static const Edition editions[] = {
    {"us", 0x50f768, 2691968}, {"us-rev1", 0x50f768, 2691968}, {"eu", 0x50f768, 2691992},
    {"eu-x", 0x5148a8, 2691976}, {"de", 0x510024, 2681176},
};

enum { STRIDE = 28, SOUND = 22, MAX_BUNDLES = 512, GROWTH = 32 };

static uint32_t le32(const uint8_t *b)
{
    uint32_t v;
    memcpy(&v, b, sizeof v);
    return v;
}
static uint16_t le16(const uint8_t *b)
{
    uint16_t v;
    memcpy(&v, b, sizeof v);
    return v;
}

/* Part i of a directory: the count, then one offset per part. */
static const uint8_t *part_at(const uint8_t *directory, size_t i)
{
    return directory + le32(directory + 4 + 4 * i);
}

/* The event table of animation a of bundle i: its count and first record. NULL when the bundle has no such animation. */
static const uint8_t *events(const uint8_t *g, uint32_t i, uint32_t a, uint32_t *count, uint32_t *animations)
{
    const uint8_t *bundle = part_at(g, i);
    if (le32(bundle) < 3) return NULL;
    const uint8_t *anims = part_at(bundle, 2);
    *animations = le32(anims);
    if (a >= *animations) return NULL;
    const uint8_t *anim = part_at(anims, a);
    if (le32(anim) < 5) return NULL;
    const uint8_t *table = part_at(anim, 4);
    *count = le32(table + 4);
    return table + 8;
}

/* The record of a play clip event with the sound (and the frame when frame >= 0) in the table, or NULL. */
static const uint8_t *clip(const uint8_t *records, uint32_t count, uint16_t sound, int frame)
{
    for (uint32_t k = 0; k < count; k++) {
        const uint8_t *r = records + (size_t)k * STRIDE;
        if (le16(r + 2) == 0 && le16(r + SOUND) == sound && (frame < 0 || le16(r) == frame)) return r;
    }
    return NULL;
}

/* Every bundle with a play clip of the sound in any animation: how many, the first one, its animation. */
static uint32_t holding(const uint8_t *g, uint16_t sound, uint32_t *first)
{
    uint32_t found = 0;
    for (uint32_t i = 0; i < le32(g); i++) {
        int has = 0;
        for (uint32_t a = 0; a < 64; a++) {
            uint32_t count = 0, animations = 0;
            const uint8_t *r = events(g, i, a, &count, &animations);
            if (!r) break;
            has = has || clip(r, count, sound, -1) != NULL;
        }
        if (has && !found++) *first = i;
    }
    return found;
}

static uint32_t total_events(const uint8_t *g)
{
    uint32_t total = 0;
    for (uint32_t i = 0; i < le32(g); i++)
        for (uint32_t a = 0; a < 64; a++) {
            uint32_t count = 0, animations = 0;
            if (!events(g, i, a, &count, &animations)) break;
            total += count;
        }
    return total;
}

/* The play clip events of the two bundles holding the sound: the same animation, frame and sound in the same order. */
static int same_cues(const uint8_t *g, uint32_t x, uint32_t y, uint16_t sound)
{
    for (uint32_t a = 0; a < 64; a++) {
        uint32_t cx = 0, cy = 0, ax = 0, ay = 0;
        const uint8_t *rx = events(g, x, a, &cx, &ax), *ry = events(g, y, a, &cy, &ay);
        if (!rx || !ry) return rx == ry && ax == ay;
        for (uint32_t k = 0, l = 0;; k++, l++) {
            while (k < cx && !(le16(rx + (size_t)k * STRIDE + 2) == 0 && le16(rx + (size_t)k * STRIDE + SOUND) == sound)) k++;
            while (l < cy && !(le16(ry + (size_t)l * STRIDE + 2) == 0 && le16(ry + (size_t)l * STRIDE + SOUND) == sound)) l++;
            if ((k < cx) != (l < cy)) return 0;
            if (k >= cx) break;
            if (le16(rx + (size_t)k * STRIDE) != le16(ry + (size_t)l * STRIDE)) return 0;
        }
    }
    return 1;
}

static void check(const InstCartLayout *layout, const uint8_t *g, size_t size)
{
    uint32_t first = 0, target = 0, source = 0;
    CHECK(le32(g) > 0 && le32(g) < MAX_BUNDLES);

    /* the survey: sound 1110 is in no event table, the Raptor Claw 3315 is the same in both bundles that hold it */
    CHECK(holding(g, 1110, &first) == 0);
    CHECK(holding(g, 3315, &first) == 2);
    {
        uint32_t second = 0;
        const uint32_t n = holding(g, 3315, &first);
        for (uint32_t i = first + 1; i < le32(g) && n == 2; i++) {
            uint32_t c = 0, an = 0;
            for (uint32_t a = 0; a < 64; a++) {
                const uint8_t *r = events(g, i, a, &c, &an);
                if (!r) break;
                if (clip(r, c, 3315, -1)) second = i;
            }
        }
        CHECK(second > first && same_cues(g, first, second, 3315) && same_cues(g, first, second, 3316));
    }

    /* the Inflator: the one bundle that holds 2510 is multiplayer, the one that plays 2521 at frame 5 of animation 6 is not */
    CHECK(holding(g, 2510, &source) == 1);
    {
        uint32_t found = 0;
        for (uint32_t i = 0; i < le32(g); i++) {
            uint32_t count = 0, animations = 0;
            const uint8_t *r = events(g, i, 6, &count, &animations);
            if (r && animations == 7 && clip(r, count, 2521, 5)) found++, target = i;
        }
        CHECK(found == 1);
    }
    CHECK(source != target);
    uint32_t count = 0, animations = 0;
    const uint8_t *r = events(g, target, 1, &count, &animations);
    CHECK(r && count == 0);
    const uint8_t *mp = events(g, source, 1, &count, &animations);
    CHECK(mp && count == 1 && clip(mp, 1, 2510, 0));
    uint8_t record[STRIDE];
    if (mp) memcpy(record, mp, STRIDE);

    CHECK(inst_cart_verify(layout, layout->root, g, size, NULL) == 0);
    const uint32_t before = total_events(g);

    void *out = NULL;
    size_t outSize = 0;
    Pack_ModelEventReport report;
    const char *why = "";
    CHECK(pack_model_events_repair(g, size, &out, &outSize, &report, &why) == 0);
    CHECK(report.status[0] == PACK_MEVENT_APPLIED);
    CHECK(outSize == size + GROWTH);
    if (!out) return;
    const uint8_t *fixed = out;
    CHECK(inst_cart_verify(layout, layout->root, fixed, outSize, NULL) == 0);
    CHECK(le32(fixed) == le32(g));
    CHECK(total_events(fixed) == before + 1);
    r = events(fixed, target, 1, &count, &animations);
    CHECK(r && count == 1 && memcmp(r, record, STRIDE) == 0);
    /* every other table is the one the cartridge has */
    for (uint32_t i = 0; i < le32(g); i++)
        for (uint32_t a = 0; a < 7; a++) {
            uint32_t c0 = 0, c1 = 0, an0 = 0, an1 = 0;
            const uint8_t *r0 = events(g, i, a, &c0, &an0), *r1 = events(fixed, i, a, &c1, &an1);
            if (i == target && a == 1) continue;
            CHECK((r0 == NULL) == (r1 == NULL));
            if (r0 && r1) CHECK(c0 == c1 && an0 == an1 && memcmp(r0, r1, (size_t)c0 * STRIDE) == 0);
        }
    void *again = NULL;
    size_t againSize = 0;
    CHECK(pack_model_events_repair(fixed, outSize, &again, &againSize, &report, &why) == 0);
    CHECK(report.status[0] == PACK_MEVENT_ALREADY);
    CHECK(againSize == outSize && again && memcmp(again, fixed, outSize) == 0);
    free(again);
    free(out);
}

static int run(const char *dir, const Edition *ed)
{
    char path[1024];
    (void)snprintf(path, sizeof path, "%s/baserom.%s.z64", dir, ed->id);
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
    const InstCartLayout *layout = inst_cart_root_layout(0);
    CHECK(layout != NULL);
    if (layout && converted.group[0].bytes) check(layout, converted.group[0].bytes, converted.group[0].size);
    inst_cart_world_free(&converted);
    free(world);
    return 1;
}

int main(int argc, char **argv)
{
    if (argc < 2 || !argv[1][0]) {
        (void)puts("model_events_rom: no ROM directory, skipped");
        return 77;
    }
    unsigned read = 0;
    for (size_t i = 0; i < sizeof editions / sizeof editions[0]; i++) read += (unsigned)run(argv[1], &editions[i]);
    if (read == 0) {
        (void)puts("model_events_rom: no ROM found, skipped");
        return 77;
    }
    if (read != sizeof editions / sizeof editions[0]) {
        (void)fprintf(stderr, "model_events_rom: only %u of %zu editions readable\n", read, sizeof editions / sizeof editions[0]);
        return 1;
    }
    if (failures) return 1;
    (void)puts("model_events_rom ok");
    return 0;
}
