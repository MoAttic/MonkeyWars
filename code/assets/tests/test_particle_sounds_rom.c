/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The impact sound repair on the real particle effects pack of every cartridge edition (a slice test: it reads the ROMs).
 *   test_particle_sounds_rom <dir holding baserom.<id>.z64>
 * With an empty directory the test skips (exit 77). Each edition's pack is converted exactly as the importer converts it
 * (inst_cart_convert over the ParticleEffects layout), verified, repaired, and checked against the sounds the repair is
 * meant to give, found by effect key and lifeBase and not by template index. */
#include "assets/particle_sounds.h"
#include "packaging/native/inst_cart_convert.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(x)                                                                                       \
    do {                                                                                               \
        if (!(x)) {                                                                                    \
            (void)fprintf(stderr, "particle_sounds_rom:%d: %s (%s) %s\n", __LINE__, #x, edition,       \
                          inst_cart_error());                                                          \
            failures++;                                                                                \
        }                                                                                              \
    } while (0)

static const char *edition;
typedef struct {
    const char *id;
    long begin, end;
} Edition;
static const Edition editions[] = {
    {"us", 0x731e68, 0x734000}, {"us-rev1", 0x731e68, 0x734000}, {"eu", 0x731e68, 0x734000},
    {"eu-x", 0x736fa8, 0x739140}, {"de", 0x72f7c4, 0x73183c},
};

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

/* The slot of the one template with the key and lifeBase, read without the repair's own code. -1: none or not one. */
static int sound(const uint8_t *pack, uint32_t key, int life, unsigned slot)
{
    const uint32_t pool = le32(pack + 4), keys = le32(pack + 8), entries = le32(pack + 12), n = le32(pack + keys + 4);
    int found = -1, count = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (le32(pack + keys + 8 + (size_t)4 * i) != key) continue;
        const uint8_t *e = pack + entries + 8 + (size_t)60 * i;
        const uint32_t model = le32(e + 0x18), params = le32(e + 0x38);
        if (!model || model == 0xFFFFFFFFu || !params || (int16_t)le16(pack + pool + params) != life) continue;
        found = le16(pack + pool + model + 0xA8 + (size_t)2 * slot);
        count++;
    }
    return count == 1 ? found : -1;
}

static void check(const uint8_t *pack)
{
    /* key, lifeBase, slot 3, slot 4 after the repair; 65535 for no sound */
    static const struct {
        uint32_t key;
        int life;
        int s3, s4;
    } want[] = {
        {1029, 200, 2630, 2650}, {1029, 3, 65535, 65535}, {1051, 200, 2680, 2650}, {1051, 3, 65535, 65535},
        {1004, 70, 3302, 3302},  {1233, 4000, 2860, 2860}, {1235, 4000, 2860, 2880},
        {1081, 90, 1623, 1623},  {1220, 90, 1623, 1623},
        /* untouched: the multiplayer Freeze Gun and the references the repair copies from */
        {1242, 200, 2630, 2650}, {1245, 200, 2680, 2650}, {1204, 70, 3302, 3302}, {1023, 4000, 2860, 2860},
        {1049, 4000, 2860, 2880}, {1219, 90, 65535, 1623},
    };
    for (size_t i = 0; i < sizeof want / sizeof want[0]; i++) {
        CHECK(sound(pack, want[i].key, want[i].life, 3) == want[i].s3);
        CHECK(sound(pack, want[i].key, want[i].life, 4) == want[i].s4);
    }
}

static int run(const char *dir, const Edition *ed)
{
    char path[1024];
    if (snprintf(path, sizeof path, "%s/baserom.%s.z64", dir, ed->id) < 0) return 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    const size_t length = (size_t)(ed->end - ed->begin);
    uint8_t *stream = malloc(length);
    int ok = stream && fseek(f, ed->begin, SEEK_SET) == 0 && fread(stream, 1, length, f) == length;
    ok = fclose(f) == 0 && ok;
    if (!ok) {
        free(stream);
        return 0;
    }
    edition = ed->id;
    const InstCartLayout *layout = inst_cart_root_layout(4);
    InstCartBuffer native = {0};
    CHECK(layout != NULL);
    CHECK(layout && inst_cart_convert(layout, layout->root, stream, length, &native, NULL) == 0);
    CHECK(layout && native.bytes && inst_cart_verify(layout, layout->root, native.bytes, native.size, NULL) == 0);
    if (native.bytes) {
        Pack_ParticleSoundReport report;
        const char *why = "";
        CHECK(pack_particle_sounds_repair(native.bytes, native.size, &report, &why) == 0);
        for (unsigned i = 0; i < PACK_PSOUND_RULES; i++) CHECK(report.status[i] == PACK_PSOUND_APPLIED);
        check(native.bytes);
        CHECK(pack_particle_sounds_repair(native.bytes, native.size, &report, &why) == 0);
        for (unsigned i = 0; i < PACK_PSOUND_RULES; i++) CHECK(report.status[i] == PACK_PSOUND_ALREADY);
    }
    inst_cart_buffer_free(&native);
    free(stream);
    return 1;
}

int main(int argc, char **argv)
{
    if (argc < 2 || !argv[1][0]) {
        (void)puts("particle_sounds_rom: no ROM directory, skipped");
        return 77;
    }
    unsigned read = 0;
    for (size_t i = 0; i < sizeof editions / sizeof editions[0]; i++) read += (unsigned)run(argv[1], &editions[i]);
    if (read == 0) {
        (void)puts("particle_sounds_rom: no ROM found, skipped");
        return 77;
    }
    if (read != sizeof editions / sizeof editions[0]) {
        (void)fprintf(stderr, "particle_sounds_rom: only %u of %zu editions readable\n", read,
                sizeof editions / sizeof editions[0]);
        return 1;
    }
    if (failures) return 1;
    (void)puts("particle_sounds_rom ok");
    return 0;
}
