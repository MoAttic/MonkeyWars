/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "particle_sounds.h"
#include "../debug/dbg_diag.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    ENTRY_STRIDE = 60,
    ENTRY_MODEL = 0x18,
    ENTRY_PARAMS = 0x38,
    EVENTS_SIZE = 0xC4,
    EVENTS_SOUNDS = 0xA8,
    SOUND_SLOTS = 14,
    SOUND_NONE = 0xFFFF,
    MAX_ENTRIES = 4096
};

typedef enum { RULE_MOVE, RULE_COPY } RuleKind;
typedef struct {
    uint32_t key;
    RuleKind kind;
    uint32_t refKey;  /* RULE_COPY: the key the sounds are copied from */
    int16_t sourceLife, targetLife; /* RULE_MOVE: flash then projectile; RULE_COPY: sourceLife is the lifeBase of both */
    uint32_t slots;   /* bit mask of the sound slots */
    const char *name;
} Rule;

static const Rule rules[PACK_PSOUND_RULES] = {
    {1029, RULE_MOVE, 0, 3, 200, 1u << 3 | 1u << 4, "freeze-gun-1p-primary"},
    {1051, RULE_MOVE, 0, 3, 200, 1u << 3 | 1u << 4, "freeze-gun-1p-alternate"},
    {1004, RULE_COPY, 1204, 70, 70, 1u << 3, "scorpion-launcher-1p"},
    {1233, RULE_COPY, 1023, 4000, 4000, 1u << 3 | 1u << 4, "chest-burster-mp-primary"},
    {1235, RULE_COPY, 1049, 4000, 4000, 1u << 3 | 1u << 4, "chest-burster-mp-alternate"},
    {1081, RULE_COPY, 1219, 90, 90, 1u << 4, "shotgun-1p-alternate"},
    {1220, RULE_COPY, 1219, 90, 90, 1u << 4, "shotgun-mp-alternate"},
};

typedef struct {
    uint8_t *pack;
    size_t size;
    Pack_ParticleSoundOrder order;
    uint32_t s0, s0Size; /* the component pool */
    uint32_t keys;       /* offset of the first key */
    uint32_t entries;    /* offset of the first template */
    uint32_t count;
} Pack;

static uint32_t rd32(const Pack *p, size_t at)
{
    const uint8_t *b = p->pack + at;
    if (p->order == PACK_PSOUND_ORDER_BIG) return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3];
    uint32_t v;
    memcpy(&v, b, sizeof v);
    return v;
}
static uint16_t rd16(const Pack *p, size_t at)
{
    const uint8_t *b = p->pack + at;
    if (p->order == PACK_PSOUND_ORDER_BIG) return (uint16_t)(b[0] << 8 | b[1]);
    uint16_t v;
    memcpy(&v, b, sizeof v);
    return v;
}
static void wr16(const Pack *p, size_t at, uint16_t v)
{
    uint8_t *b = p->pack + at;
    if (p->order == PACK_PSOUND_ORDER_BIG) {
        b[0] = (uint8_t)(v >> 8);
        b[1] = (uint8_t)v;
    } else {
        memcpy(b, &v, sizeof v);
    }
}

static int parse(Pack *p, const char **why)
{
    *why = "directory";
    if (!p->pack || p->size < 20 || p->size > UINT32_MAX) return -1;
    const uint32_t sections = rd32(p, 0);
    if (sections < 3 || sections > 64 || ((size_t)sections + 2) * 4 > p->size) return -1;
    uint32_t off[4], previous = (uint32_t)(((size_t)sections + 2) * 4);
    for (unsigned i = 0; i < 4; i++) {
        off[i] = rd32(p, 4 + (size_t)i * 4);
        if (off[i] < previous || off[i] > p->size) return -1;
        previous = off[i];
    }
    const uint32_t end = rd32(p, 4 + (size_t)sections * 4);
    if (end < off[3] || end > p->size) return -1;
    p->s0 = off[0];
    p->s0Size = off[1] - off[0];
    *why = "key section";
    if (off[2] - off[1] < 8 || rd32(p, off[1]) != 4) return -1;
    p->count = rd32(p, (size_t)off[1] + 4);
    if (p->count == 0 || p->count > MAX_ENTRIES || (uint64_t)p->count * 4 + 8 > off[2] - off[1]) return -1;
    p->keys = off[1] + 8;
    *why = "template section";
    if (end - off[2] < 8 || rd32(p, off[2]) != ENTRY_STRIDE || rd32(p, (size_t)off[2] + 4) != p->count ||
        (uint64_t)p->count * ENTRY_STRIDE + 8 > end - off[2])
        return -1;
    p->entries = off[2] + 8;
    return 0;
}

static uint32_t key_of(const Pack *p, uint32_t i)
{
    return rd32(p, (size_t)p->keys + (size_t)i * 4);
}
/* The impact record offset of template i inside the pool, or 0 for none. */
static uint32_t model_of(const Pack *p, uint32_t i)
{
    const uint32_t m = rd32(p, (size_t)p->entries + (size_t)i * ENTRY_STRIDE + ENTRY_MODEL);
    return m == 0 || m == 0xFFFFFFFFu ? 0 : m;
}
/* The lifeBase of template i, or -32768 when it has no params record. */
static int life_of(const Pack *p, uint32_t i)
{
    const uint32_t q = rd32(p, (size_t)p->entries + (size_t)i * ENTRY_STRIDE + ENTRY_PARAMS);
    if (q == 0 || q == 0xFFFFFFFFu || (uint64_t)q + 2 > p->s0Size) return -32768;
    return (int16_t)rd16(p, (size_t)p->s0 + q);
}
static uint16_t sound_at(const Pack *p, uint32_t model, unsigned slot)
{
    return rd16(p, (size_t)p->s0 + model + EVENTS_SOUNDS + 2u * slot);
}
static unsigned references(const Pack *p, uint32_t model)
{
    unsigned n = 0;
    for (uint32_t i = 0; i < p->count; i++) n += model_of(p, i) == model;
    return n;
}

typedef struct {
    int present;     /* some template has the key */
    uint32_t model;  /* the impact record of the one template with the life, 0 when none */
} Pick;

/* The template of key whose impact record is not null and whose lifeBase is life. A second one is ambiguous (-1). */
static int pick(const Pack *p, uint32_t key, int life, Pick *out)
{
    out->present = 0;
    out->model = 0;
    unsigned found = 0;
    for (uint32_t i = 0; i < p->count; i++) {
        if (key_of(p, i) != key) continue;
        out->present = 1;
        const uint32_t m = model_of(p, i);
        if (!m || life_of(p, i) != life) continue;
        if ((uint64_t)m + EVENTS_SIZE > p->s0Size) return -1;
        out->model = m;
        found++;
    }
    return found > 1 ? -1 : 0;
}

static int slots_all(const Pack *p, uint32_t model, uint32_t mask, int set)
{
    for (unsigned s = 0; s < SOUND_SLOTS; s++) {
        if (!(mask & 1u << s)) continue;
        if ((sound_at(p, model, s) != SOUND_NONE) != set) return 0;
    }
    return 1;
}

static int apply(Pack *p, const Rule *r, Pack_ParticleSoundStatus *status, const char **why)
{
    Pick source, target;
    *why = r->name;
    if (pick(p, r->key, r->kind == RULE_MOVE ? r->targetLife : r->sourceLife, &target) != 0) return -1;
    if (!target.present) {
        *status = PACK_PSOUND_ABSENT;
        return 0;
    }
    if (r->kind == RULE_MOVE) {
        if (pick(p, r->key, r->sourceLife, &source) != 0) return -1;
    } else if (pick(p, r->refKey, r->sourceLife, &source) != 0 || !source.present) {
        return -1;
    }
    if (!target.model) return -1;
    if (r->kind == RULE_MOVE) {
        if (!source.model) return -1;
        if (slots_all(p, target.model, r->slots, 1) && slots_all(p, source.model, r->slots, 0)) {
            *status = PACK_PSOUND_ALREADY;
            return 0;
        }
        if (!slots_all(p, source.model, r->slots, 1) || !slots_all(p, target.model, r->slots, 0)) return -1;
        if (source.model == target.model || references(p, source.model) != 1 || references(p, target.model) != 1) return -1;
        for (unsigned s = 0; s < SOUND_SLOTS; s++) {
            if (!(r->slots & 1u << s)) continue;
            wr16(p, (size_t)p->s0 + target.model + EVENTS_SOUNDS + 2u * s, sound_at(p, source.model, s));
            wr16(p, (size_t)p->s0 + source.model + EVENTS_SOUNDS + 2u * s, SOUND_NONE);
        }
    } else {
        if (!source.model || !slots_all(p, source.model, r->slots, 1)) return -1;
        int same = 1;
        for (unsigned s = 0; s < SOUND_SLOTS; s++)
            if ((r->slots & 1u << s) && sound_at(p, target.model, s) != sound_at(p, source.model, s)) same = 0;
        if (same) {
            *status = PACK_PSOUND_ALREADY;
            return 0;
        }
        if (!slots_all(p, target.model, r->slots, 0) || references(p, target.model) != 1) return -1;
        for (unsigned s = 0; s < SOUND_SLOTS; s++)
            if (r->slots & 1u << s)
                wr16(p, (size_t)p->s0 + target.model + EVENTS_SOUNDS + 2u * s, sound_at(p, source.model, s));
    }
    *status = PACK_PSOUND_APPLIED;
    return 0;
}

int pack_particle_sounds_repair(void *pack, size_t size, Pack_ParticleSoundOrder order, Pack_ParticleSoundReport *report,
                                const char **why)
{
    Pack p = {pack, size, order, 0, 0, 0, 0, 0};
    const char *reason = "";
    Pack_ParticleSoundReport local;
    if (!report) report = &local;
    memset(report, 0, sizeof *report);
    int rc = parse(&p, &reason);
    for (unsigned i = 0; rc == 0 && i < PACK_PSOUND_RULES; i++) {
        report->key[i] = rules[i].key;
        rc = apply(&p, &rules[i], &report->status[i], &reason);
    }
    if (why) *why = reason;
    return rc;
}

void pack_particle_sounds_repair_resident(void *pack, uint32_t total)
{
    const char *why = "";
    if (pack_particle_sounds_repair(pack, total, PACK_PSOUND_ORDER_HOST, NULL, &why) == 0) return;
    char subject[48];
    snprintf(subject, sizeof subject, "particle-sounds-%s", why);
    if (Dbg_DiagStop && Dbg_DiagStop(subject, 1)) return; /* run-on: recorded, the effects keep the cartridge sounds */
    fprintf(stderr, "boot-missing: %s\n", subject);
    fflush(stderr);
    _Exit(78);
}
