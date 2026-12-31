/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "particle_sounds.h"
#include <string.h>

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "the native packs are little endian");

enum {
    SECTIONS = 3,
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
    {1029, RULE_MOVE, 0, 3, 200, 1u << 3u | 1u << 4u, "freeze-gun-1p-primary"},
    {1051, RULE_MOVE, 0, 3, 200, 1u << 3u | 1u << 4u, "freeze-gun-1p-alternate"},
    {1004, RULE_COPY, 1204, 70, 70, 1u << 3u, "scorpion-launcher-1p"},
    {1233, RULE_COPY, 1023, 4000, 4000, 1u << 3u | 1u << 4u, "chest-burster-mp-primary"},
    {1235, RULE_COPY, 1049, 4000, 4000, 1u << 3u | 1u << 4u, "chest-burster-mp-alternate"},
    {1081, RULE_COPY, 1219, 90, 90, 1u << 4u, "shotgun-1p-alternate"},
    {1220, RULE_COPY, 1219, 90, 90, 1u << 4u, "shotgun-mp-alternate"},
};

typedef struct {
    uint8_t *pack;
    size_t size;
    uint32_t s0, s0Size; /* the component pool */
    uint32_t keys;       /* offset of the first key */
    uint32_t entries;    /* offset of the first template */
    uint32_t count;
} Pack;

static uint32_t rd32(const Pack *p, size_t at)
{
    uint32_t v;
    memcpy(&v, p->pack + at, sizeof v);
    return v;
}
static uint16_t rd16(const Pack *p, size_t at)
{
    uint16_t v;
    memcpy(&v, p->pack + at, sizeof v);
    return v;
}
static void wr16(const Pack *p, size_t at, uint16_t v)
{
    memcpy(p->pack + at, &v, sizeof v);
}

/* The directory the importer writes: three sections at 8 byte aligned offsets, the end offset being the pack size. */
static int parse_directory(const Pack *p, uint32_t off[SECTIONS + 1])
{
    if (!p->pack || p->size < ((size_t)SECTIONS + 2u) * 4u || p->size > UINT32_MAX) return -1;
    if (rd32(p, 0) != SECTIONS) return -1;
    uint32_t previous = (SECTIONS + 2) * 4;
    for (unsigned i = 0; i <= SECTIONS; i++) {
        off[i] = rd32(p, 4 + (size_t)i * 4);
        if (off[i] < previous || off[i] > p->size || off[i] % 8) return -1;
        previous = off[i];
    }
    return off[SECTIONS] != p->size ? -1 : 0;
}

/* The key section from at to end. */
static int parse_keys(Pack *p, uint32_t at, uint32_t end)
{
    if (end - at < 8 || rd32(p, at) != 4) return -1;
    p->count = rd32(p, (size_t)at + 4);
    if (p->count == 0 || p->count > MAX_ENTRIES || (uint64_t)p->count * 4 + 8 > end - at) return -1;
    p->keys = at + 8;
    return 0;
}

/* The template section from at to end, with one template for each key. */
static int parse_templates(Pack *p, uint32_t at, uint32_t end)
{
    if (end - at < 8 || rd32(p, at) != ENTRY_STRIDE) return -1;
    if (rd32(p, (size_t)at + 4) != p->count || (uint64_t)p->count * ENTRY_STRIDE + 8 > end - at) return -1;
    p->entries = at + 8;
    return 0;
}

static int parse(Pack *p, const char **why)
{
    *why = "directory";
    uint32_t off[SECTIONS + 1];
    if (parse_directory(p, off) != 0) return -1;
    p->s0 = off[0];
    p->s0Size = off[1] - off[0];
    *why = "key section";
    if (parse_keys(p, off[1], off[2]) != 0) return -1;
    *why = "template section";
    return parse_templates(p, off[2], off[SECTIONS]);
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
    return rd16(p, (size_t)p->s0 + model + EVENTS_SOUNDS + (size_t)slot * 2u);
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

/* RULE_MOVE: the sounds of the source record go to the target record. */
static int move_sounds(Pack *p, const Rule *r, uint32_t target, uint32_t source, Pack_ParticleSoundStatus *status)
{
    if (!source) return -1;
    if (slots_all(p, target, r->slots, 1) && slots_all(p, source, r->slots, 0)) {
        *status = PACK_PSOUND_ALREADY;
        return 0;
    }
    if (!slots_all(p, source, r->slots, 1) || !slots_all(p, target, r->slots, 0)) return -1;
    if (source == target || references(p, source) != 1 || references(p, target) != 1) return -1;
    for (unsigned s = 0; s < SOUND_SLOTS; s++) {
        if (!(r->slots & 1u << s)) continue;
        wr16(p, (size_t)p->s0 + target + EVENTS_SOUNDS + (size_t)s * 2u, sound_at(p, source, s));
        wr16(p, (size_t)p->s0 + source + EVENTS_SOUNDS + (size_t)s * 2u, SOUND_NONE);
    }
    *status = PACK_PSOUND_APPLIED;
    return 0;
}

/* Whether the target record already plays the sounds of the source record. */
static int sounds_match(const Pack *p, uint32_t mask, uint32_t target, uint32_t source)
{
    int same = 1;
    for (unsigned s = 0; s < SOUND_SLOTS; s++)
        if ((mask & 1u << s) && sound_at(p, target, s) != sound_at(p, source, s)) same = 0;
    return same;
}

/* RULE_COPY: the target record gets a copy of the sounds of the source record. */
static int copy_sounds(Pack *p, const Rule *r, uint32_t target, uint32_t source, Pack_ParticleSoundStatus *status)
{
    if (!source || !slots_all(p, source, r->slots, 1)) return -1;
    if (sounds_match(p, r->slots, target, source)) {
        *status = PACK_PSOUND_ALREADY;
        return 0;
    }
    if (!slots_all(p, target, r->slots, 0) || references(p, target) != 1) return -1;
    for (unsigned s = 0; s < SOUND_SLOTS; s++)
        if (r->slots & 1u << s)
            wr16(p, (size_t)p->s0 + target + EVENTS_SOUNDS + (size_t)s * 2u, sound_at(p, source, s));
    *status = PACK_PSOUND_APPLIED;
    return 0;
}

/* The template the sounds come from. A copy rule needs its key to be in the pack. */
static int pick_source(const Pack *p, const Rule *r, Pick *source)
{
    if (r->kind == RULE_MOVE) return pick(p, r->key, r->sourceLife, source);
    if (pick(p, r->refKey, r->sourceLife, source) != 0) return -1;
    return source->present ? 0 : -1;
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
    if (pick_source(p, r, &source) != 0) return -1;
    if (!target.model) return -1;
    return r->kind == RULE_MOVE ? move_sounds(p, r, target.model, source.model, status)
                                : copy_sounds(p, r, target.model, source.model, status);
}

int pack_particle_sounds_repair(void *pack, size_t size, Pack_ParticleSoundReport *report, const char **why)
{
    Pack p = {pack, size, 0, 0, 0, 0, 0};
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
