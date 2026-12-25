/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The impact sound repair of the particle effects pack on built packs: every rule in the cartridge shape, in the repaired
 * shape and with its key missing, the template order of the German cartridge and the refusals of every unexpected shape. */
#include "assets/particle_sounds.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(x) do { if (!(x)) { (void)fprintf(stderr, "particle_sounds:%d: %s\n", __LINE__, #x); failures++; } } while (0)

#define NONE 0xFFFFu
enum { MAXT = 24, EVENTS = 0xC4, SOUNDS = 0xA8, STRIDE = 60 };

typedef struct {
    uint32_t key;
    int life;
    int events;         /* index of the impact record, -1 for none */
    uint16_t sound[14]; /* the slots of that record */
} Spec;

typedef struct {
    uint8_t bytes[8192];
    size_t size;
    uint32_t record[MAXT]; /* pool offset of each impact record */
    uint32_t params[MAXT];
    uint32_t entries;
    uint32_t pool;
} Built;

/* The packs are little endian, as the importer writes them: the host of every supported build. */
static void put32(uint8_t *b, uint32_t v)
{
    memcpy(b, &v, 4);
}
static void put16(uint8_t *b, uint16_t v)
{
    memcpy(b, &v, 2);
}
static uint16_t get16(const uint8_t *b)
{
    uint16_t v;
    memcpy(&v, b, 2);
    return v;
}
static uint32_t align8(uint32_t v)
{
    return (v + 7u) & ~7u;
}

/* Templates 0..n-1 in the order given. share[i] >= 0 makes template i use the impact record of template share[i]. */
static void build(Built *p, const Spec *s, int n, const int *share)
{
    memset(p, 0, sizeof *p);
    const uint32_t header = 5 * 4 + 4, pool = header; /* 3, three offsets, the end, then padding to 8 */
    uint32_t at = 0;
    for (int i = 0; i < n; i++) {
        p->params[i] = at + 4; /* never 0, so 0 stays the null params */
        at += 8;
    }
    for (int i = 0; i < n; i++) {
        if (s[i].events < 0) continue;
        p->record[i] = at + 4; /* never 0, so 0 stays the null record */
        at += EVENTS + 4;
    }
    const uint32_t keys = pool + at, entries = align8(keys + 8 + 4u * (uint32_t)n);
    const uint32_t end = align8(entries + 8 + STRIDE * (uint32_t)n);
    uint8_t *b = p->bytes;
    put32(b, 3);
    put32(b + 4, pool);
    put32(b + 8, keys);
    put32(b + 12, entries);
    put32(b + 16, end);
    for (int i = 0; i < n; i++) {
        put16(b + pool + p->params[i], (uint16_t)(int16_t)s[i].life);
        if (s[i].events >= 0) {
            memset(b + pool + p->record[i], 0xFF, EVENTS);
            for (size_t k = 0; k < 14; k++) put16(b + pool + p->record[i] + SOUNDS + 2 * k, s[i].sound[k]);
        }
    }
    put32(b + keys, 4);
    put32(b + keys + 4, (uint32_t)n);
    put32(b + entries, STRIDE);
    put32(b + entries + 4, (uint32_t)n);
    for (int i = 0; i < n; i++) {
        put32(b + keys + 8 + (size_t)4 * (size_t)i, s[i].key);
        uint8_t *e = b + entries + 8 + (size_t)STRIDE * (size_t)i;
        int from = share && share[i] >= 0 ? share[i] : i;
        put32(e + 0x18, s[from].events >= 0 ? p->record[from] : 0);
        put32(e + 0x38, p->params[i]);
    }
    p->entries = entries + 8;
    p->pool = pool;
    p->size = end;
}
static uint16_t slot(const Built *p, int template, int slotIndex)
{
    uint32_t model;
    const uint8_t *e = p->bytes + p->entries + (size_t)STRIDE * (size_t)template;
    memcpy(&model, e + 0x18, 4);
    return get16(p->bytes + p->pool + model + SOUNDS + (size_t)2 * (size_t)slotIndex);
}

static Spec spec(uint32_t key, int life, int events, uint16_t s3, uint16_t s4)
{
    Spec s = {key, life, events, {0}};
    for (int k = 0; k < 14; k++) s.sound[k] = NONE;
    s.sound[3] = s3;
    s.sound[4] = s4;
    return s;
}

/* The pack of the US cartridges: the effects of every rule in their shipped shape. */
static int cartridge(Spec *s, int swapFreezeOrder)
{
    int n = 0;
    if (!swapFreezeOrder) {
        s[n++] = spec(1029, 3, 0, 2630, 2650);
        s[n++] = spec(1029, 200, 0, NONE, NONE);
        s[n++] = spec(1029, 30, -1, NONE, NONE);
    } else { /* the German order: the projectile first, the flash last */
        s[n++] = spec(1029, 200, 0, NONE, NONE);
        s[n++] = spec(1029, 30, 0, NONE, NONE);
        s[n++] = spec(1029, 3, 0, 2630, 2650);
    }
    s[n++] = spec(1051, 200, 0, NONE, NONE);
    s[n++] = spec(1051, 30, -1, NONE, NONE);
    s[n++] = spec(1051, 3, 0, 2680, 2650);
    s[n++] = spec(1004, 70, 0, NONE, 3302);
    s[n++] = spec(1204, 70, 0, 3302, 3302);
    s[n++] = spec(1023, 8, -1, NONE, NONE);
    s[n++] = spec(1023, 4000, 0, 2860, 2860);
    s[n++] = spec(1049, 4000, 0, 2860, 2880);
    s[n++] = spec(1233, 4000, 0, NONE, NONE);
    s[n++] = spec(1235, 4000, 0, NONE, NONE);
    s[n++] = spec(1081, 90, 0, 1623, NONE);
    s[n++] = spec(1220, 90, 0, 1623, NONE);
    s[n++] = spec(1219, 90, 0, NONE, 1623);
    return n;
}
static int find(const Spec *s, int n, uint32_t key, int life)
{
    for (int i = 0; i < n; i++) if (s[i].key == key && s[i].life == life && s[i].events >= 0) return i;
    return -1;
}

static void repaired_pack(const Built *p, const Spec *s, int n)
{
    int t;
    t = find(s, n, 1029, 200); CHECK(slot(p, t, 3) == 2630 && slot(p, t, 4) == 2650);
    t = find(s, n, 1029, 3);   CHECK(slot(p, t, 3) == NONE && slot(p, t, 4) == NONE);
    t = find(s, n, 1051, 200); CHECK(slot(p, t, 3) == 2680 && slot(p, t, 4) == 2650);
    t = find(s, n, 1051, 3);   CHECK(slot(p, t, 3) == NONE && slot(p, t, 4) == NONE);
    t = find(s, n, 1004, 70);  CHECK(slot(p, t, 3) == 3302 && slot(p, t, 4) == 3302);
    t = find(s, n, 1233, 4000); CHECK(slot(p, t, 3) == 2860 && slot(p, t, 4) == 2860);
    t = find(s, n, 1235, 4000); CHECK(slot(p, t, 3) == 2860 && slot(p, t, 4) == 2880);
    t = find(s, n, 1081, 90);  CHECK(slot(p, t, 3) == 1623 && slot(p, t, 4) == 1623);
    t = find(s, n, 1220, 90);  CHECK(slot(p, t, 3) == 1623 && slot(p, t, 4) == 1623);
    t = find(s, n, 1219, 90);  CHECK(slot(p, t, 3) == NONE && slot(p, t, 4) == 1623);
    t = find(s, n, 1204, 70);  CHECK(slot(p, t, 3) == 3302 && slot(p, t, 4) == 3302);
}

static void all_rules(int swapFreezeOrder)
{
    Spec s[MAXT];
    Built p;
    Pack_ParticleSoundReport report;
    const char *why = "";
    const int n = cartridge(s, swapFreezeOrder);
    build(&p, s, n, NULL);
    CHECK(pack_particle_sounds_repair(p.bytes, p.size,&report, &why) == 0);
    for (unsigned i = 0; i < PACK_PSOUND_RULES; i++) CHECK(report.status[i] == PACK_PSOUND_APPLIED);
    repaired_pack(&p, s, n);
    /* A second pass finds the repaired shape and changes nothing. */
    uint8_t copy[sizeof p.bytes];
    memcpy(copy, p.bytes, sizeof copy);
    CHECK(pack_particle_sounds_repair(p.bytes, p.size,&report, &why) == 0);
    for (unsigned i = 0; i < PACK_PSOUND_RULES; i++) CHECK(report.status[i] == PACK_PSOUND_ALREADY);
    CHECK(memcmp(copy, p.bytes, sizeof copy) == 0);
}

static void single_rules(void)
{
    Spec s[MAXT];
    Built p;
    Pack_ParticleSoundReport report;
    const char *why = "";
    /* A custom pack with only the Freeze Gun: the other six keys are absent, not errors. */
    int n = 0;
    s[n++] = spec(1029, 3, 0, 2630, 2650);
    s[n++] = spec(1029, 200, 0, NONE, NONE);
    s[n++] = spec(7, 5, 0, NONE, NONE);
    build(&p, s, n, NULL);
    CHECK(pack_particle_sounds_repair(p.bytes, p.size,&report, &why) == 0);
    CHECK(report.status[0] == PACK_PSOUND_APPLIED && report.status[1] == PACK_PSOUND_ABSENT &&
          report.status[2] == PACK_PSOUND_ABSENT && report.status[6] == PACK_PSOUND_ABSENT);
    CHECK(slot(&p, 1, 3) == 2630 && slot(&p, 1, 4) == 2650 && slot(&p, 0, 3) == NONE && slot(&p, 0, 4) == NONE);
    CHECK(slot(&p, 2, 3) == NONE);
}

static void refusals(void)
{
    Spec s[MAXT];
    Built p;
    const char *why = "";
    int n;
    /* The Freeze Gun with its flash and its projectile sharing one impact record: refused, nothing written. */
    n = 0;
    s[n++] = spec(1029, 3, 0, 2630, 2650);
    s[n++] = spec(1029, 200, 0, 2630, 2650);
    int share[MAXT] = {-1, 0};
    build(&p, s, n, share);
    uint8_t before[sizeof p.bytes];
    memcpy(before, p.bytes, sizeof before);
    CHECK(pack_particle_sounds_repair(p.bytes, p.size, NULL, &why) == -1 && strstr(why, "freeze-gun-1p-primary"));
    CHECK(memcmp(before, p.bytes, sizeof before) == 0);
    /* The projectile of a Scorpion Launcher record shared with another effect. */
    n = 0;
    s[n++] = spec(1004, 70, 0, NONE, 3302);
    s[n++] = spec(1204, 70, 0, 3302, 3302);
    s[n++] = spec(99, 70, 0, NONE, 3302);
    int shared[MAXT] = {-1, -1, 0};
    build(&p, s, n, shared);
    CHECK(pack_particle_sounds_repair(p.bytes, p.size, NULL, &why) == -1 && strstr(why, "scorpion"));
    /* The key is there but no template has the life: neither shape. */
    n = 0;
    s[n++] = spec(1233, 7, 0, NONE, NONE);
    s[n++] = spec(1023, 4000, 0, 2860, 2860);
    build(&p, s, n, NULL);
    CHECK(pack_particle_sounds_repair(p.bytes, p.size, NULL, &why) == -1 && strstr(why, "chest-burster-mp-primary"));
    /* A target with other sounds than the reference is neither shape either. */
    n = 0;
    s[n++] = spec(1233, 4000, 0, 1111, NONE);
    s[n++] = spec(1023, 4000, 0, 2860, 2860);
    build(&p, s, n, NULL);
    CHECK(pack_particle_sounds_repair(p.bytes, p.size, NULL, &why) == -1);
    /* Two templates with one key, one life and a record are ambiguous. */
    n = 0;
    s[n++] = spec(1235, 4000, 0, NONE, NONE);
    s[n++] = spec(1235, 4000, 0, NONE, NONE);
    s[n++] = spec(1049, 4000, 0, 2860, 2880);
    build(&p, s, n, NULL);
    CHECK(pack_particle_sounds_repair(p.bytes, p.size, NULL, &why) == -1);
    /* A reference key the pack lacks. */
    n = 0;
    s[n++] = spec(1235, 4000, 0, NONE, NONE);
    build(&p, s, n, NULL);
    CHECK(pack_particle_sounds_repair(p.bytes, p.size, NULL, &why) == -1);
    /* A damaged directory. */
    n = 0;
    s[n++] = spec(1, 1, 0, NONE, NONE);
    build(&p, s, n, NULL);
    CHECK(pack_particle_sounds_repair(p.bytes, 12, NULL, &why) == -1 && !strcmp(why, "directory"));
    CHECK(pack_particle_sounds_repair(p.bytes, p.size - 8, NULL, &why) == -1 && !strcmp(why, "directory"));
    put32(p.bytes + 8, 0xFFFFFF);
    CHECK(pack_particle_sounds_repair(p.bytes, p.size, NULL, &why) == -1);
    CHECK(pack_particle_sounds_repair(NULL, 0, NULL, &why) == -1);
    /* Another section count than three, and an offset off the 8 byte grid. */
    build(&p, s, n, NULL);
    put32(p.bytes, 4);
    CHECK(pack_particle_sounds_repair(p.bytes, p.size, NULL, &why) == -1 && !strcmp(why, "directory"));
    build(&p, s, n, NULL);
    put32(p.bytes + 8, p.pool + 4);
    CHECK(pack_particle_sounds_repair(p.bytes, p.size, NULL, &why) == -1 && !strcmp(why, "directory"));
}

int main(void)
{
    all_rules(0);
    all_rules(1);
    single_rules();
    refusals();
    if (failures) {
        (void)fprintf(stderr, "particle_sounds: %d failures\n", failures);
        return 1;
    }
    (void)puts("particle_sounds ok");
    return 0;
}
