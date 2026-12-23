/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The animation cue repair of the model bundles on built packs: the cartridge shape in both bundle orders, the repaired
 * shape, a pack without the bundles, and the refusals of every partial, ambiguous or malformed shape. */
#include "assets/model_events.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(x)                                                         \
    do {                                                                 \
        if (!(x)) {                                                      \
            fprintf(stderr, "model_events:%d: %s\n", __LINE__, #x);      \
            failures++;                                                  \
        }                                                                \
    } while (0)

enum { STRIDE = 28, ANIMS = 7, BUF = 1 << 16, GROWTH = 32 };

typedef struct {
    uint8_t b[BUF];
    size_t n;
} Blob;

typedef struct {
    uint16_t frame, sound;
    int16_t bone; /* -1 as the cartridge writes it */
} Event;

static void put32(uint8_t *b, uint32_t v)
{
    memcpy(b, &v, 4);
}
static void put16(uint8_t *b, uint16_t v)
{
    memcpy(b, &v, 2);
}
static uint32_t get32(const uint8_t *b)
{
    uint32_t v;
    memcpy(&v, b, 4);
    return v;
}

static void pad8(Blob *o)
{
    while (o->n % 8) o->b[o->n++] = 0;
}

/* A directory of the parts, as the importer rebuilds one. */
static void dir(Blob *out, const Blob *const *part, uint32_t n)
{
    memset(out, 0, sizeof *out);
    size_t at = 4 * ((size_t)n + 2);
    at = (at + 7) & ~(size_t)7;
    put32(out->b, n);
    for (uint32_t i = 0; i < n; i++) {
        put32(out->b + 4 + 4 * i, (uint32_t)at);
        memcpy(out->b + at, part[i]->b, part[i]->n);
        at += part[i]->n;
        at = (at + 7) & ~(size_t)7;
    }
    put32(out->b + 4 + 4 * n, (uint32_t)at);
    out->n = at;
}

static void blank(Blob *o)
{
    memset(o, 0, sizeof *o);
    o->n = 8;
}

/* An event table of k events: stride 28 count k, or 8 zero bytes for none. */
static void table(Blob *o, const Event *e, uint32_t k)
{
    memset(o, 0, sizeof *o);
    o->n = 8;
    if (!k) return;
    put32(o->b, STRIDE);
    put32(o->b + 4, k);
    for (uint32_t i = 0; i < k; i++) {
        uint8_t *r = o->b + o->n;
        put16(r, e[i].frame);
        put16(r + 2, 0); /* play clip */
        put16(r + 4, (uint16_t)e[i].bone);
        put16(r + 22, e[i].sound);
        o->n += STRIDE;
    }
    pad8(o);
}

typedef struct {
    int anims;       /* animations of the bundle */
    Event a1[2];     /* events of animation 1 */
    uint32_t a1n;
    Event a6[2];     /* events of animation 6 */
    uint32_t a6n;
    Event a0[1];     /* a sound on animation 0, to tell bundles apart */
    uint32_t a0n;
} Bundle;

static void bundle(Blob *out, const Bundle *s)
{
    static Blob anim[ANIMS], tab, mid, empty, animations;
    const Blob *part[8];
    blank(&empty);
    for (int a = 0; a < s->anims; a++) {
        const Event *e = a == 0 ? s->a0 : a == 1 ? s->a1 : a == 6 ? s->a6 : NULL;
        const uint32_t k = a == 0 ? s->a0n : a == 1 ? s->a1n : a == 6 ? s->a6n : 0;
        table(&tab, e, k);
        const Blob *sections[6] = {&empty, &empty, &empty, &empty, &tab, &empty};
        dir(&anim[a], sections, 6);
        part[a] = &anim[a];
    }
    /* the animations directory must hold at most 8 parts here */
    dir(&animations, part, (uint32_t)s->anims);
    blank(&mid);
    const Blob *sections[4] = {&mid, &mid, &animations, &empty};
    dir(out, sections, 4);
}

/* The roles of the pack's bundles. */
static const Bundle other = {ANIMS, {{0}}, 0, {{0}}, 0, {{0, 3400, -1}}, 1};
static const Bundle target = {ANIMS, {{0}}, 0, {{5, 2521, -1}}, 1, {{0, 2500, -1}}, 1};
static const Bundle source = {ANIMS, {{0, 2510, -1}}, 1, {{0}}, 0, {{0, 3400, -1}}, 1};
static const Bundle shorter = {3, {{0}}, 0, {{0}}, 0, {{0, 3400, -1}}, 1};

static void pack(Blob *out, const Bundle *const *list, uint32_t n)
{
    static Blob held[8];
    const Blob *part[8];
    for (uint32_t i = 0; i < n; i++) {
        bundle(&held[i], list[i]);
        part[i] = &held[i];
    }
    dir(out, part, n);
}

/* An independent reader: the dump of every event of every bundle as bytes, in order. */
static size_t dump(const uint8_t *p, size_t size, uint8_t *out)
{
    size_t o = 0;
    CHECK(get32(p + 4 + 4 * get32(p)) == size);
    for (uint32_t i = 0; i < get32(p); i++) {
        const uint8_t *bun = p + get32(p + 4 + 4 * i);
        const uint8_t *anims = bun + get32(bun + 4 + 4 * 2);
        for (uint32_t a = 0; a < get32(anims); a++) {
            const uint8_t *an = anims + get32(anims + 4 + 4 * a);
            const uint8_t *ev = an + get32(an + 4 + 4 * 4);
            const uint32_t k = get32(ev + 4);
            put32(out + o, i), put32(out + o + 4, a), put32(out + o + 8, k);
            o += 12;
            memcpy(out + o, ev + 8, (size_t)k * STRIDE);
            o += (size_t)k * STRIDE;
        }
    }
    return o;
}

static int run(const Bundle *const *list, uint32_t n, Blob *in, void **out, size_t *outSize, Pack_ModelEventReport *report,
               const char **why)
{
    pack(in, list, n);
    return pack_model_events_repair(in->b, in->n, out, outSize, report, why);
}

/* After a repair the target's animation 1 holds exactly the source's event, the pack grew by 32 bytes and nothing else moved. */
static void check_applied(const Bundle *const *list, uint32_t n, uint32_t targetAt, uint32_t sourceAt)
{
    static Blob in;
    static uint8_t before[BUF], after[BUF];
    void *out = NULL;
    size_t outSize = 0;
    Pack_ModelEventReport report;
    const char *why = "";
    CHECK(run(list, n, &in, &out, &outSize, &report, &why) == 0);
    CHECK(report.status[0] == PACK_MEVENT_APPLIED);
    CHECK(outSize == in.n + GROWTH);
    if (!out) return;
    const size_t a = dump(in.b, in.n, before), b = dump(out, outSize, after);
    CHECK(b == a + STRIDE);
    /* every table of every other bundle, in order, is the same bytes */
    size_t x = 0, y = 0;
    while (x < a) {
        const uint32_t bundleAt = get32(before + x), anim = get32(before + x + 4), k = get32(before + x + 8);
        const size_t len = 12 + (size_t)k * STRIDE;
        const uint32_t k2 = get32(after + y + 8);
        if (bundleAt == targetAt && anim == 1) {
            CHECK(k == 0 && k2 == 1);
            /* the event is the source's, byte for byte */
            const uint8_t *src = in.b + get32(in.b + 4 + 4 * sourceAt);
            const uint8_t *an = src + get32(src + 4 + 4 * 2);
            const uint8_t *a1 = an + get32(an + 4 + 4 * 1);
            const uint8_t *tab = a1 + get32(a1 + 4 + 4 * 4);
            CHECK(get32(tab + 4) == 1);
            CHECK(memcmp(after + y + 12, tab + 8, STRIDE) == 0);
            y += 12 + STRIDE;
            x += len;
            continue;
        }
        CHECK(len == 12 + (size_t)k2 * STRIDE && memcmp(before + x, after + y, len) == 0);
        x += len;
        y += len;
    }
    /* the repaired pack is stable */
    void *again = NULL;
    size_t againSize = 0;
    CHECK(pack_model_events_repair(out, outSize, &again, &againSize, &report, &why) == 0);
    CHECK(report.status[0] == PACK_MEVENT_ALREADY);
    CHECK(againSize == outSize && again && memcmp(again, out, outSize) == 0);
    free(again);
    free(out);
}

static void check_refused(const Bundle *const *list, uint32_t n)
{
    static Blob in;
    void *out = (void *)1;
    size_t outSize = 5;
    Pack_ModelEventReport report;
    const char *why = "";
    CHECK(run(list, n, &in, &out, &outSize, &report, &why) != 0);
    CHECK(out == NULL && outSize == 0);
    CHECK(why[0] != 0);
}

int main(void)
{
    static Blob in;
    void *out;
    size_t outSize;
    Pack_ModelEventReport report;
    const char *why;

    /* the cartridge shape, the multiplayer bundle behind and before the first person one */
    {
        const Bundle *const a[] = {&other, &shorter, &target, &other, &source, &shorter};
        check_applied(a, 6, 2, 4);
        const Bundle *const b[] = {&source, &other, &target};
        check_applied(b, 3, 2, 0);
        const Bundle *const c[] = {&target, &source};
        check_applied(c, 2, 0, 1);
    }

    /* no bundle of the rule: skipped, the pack comes back unchanged */
    {
        const Bundle *const a[] = {&other, &shorter, &other};
        out = NULL;
        CHECK(run(a, 3, &in, &out, &outSize, &report, &why) == 0);
        CHECK(report.status[0] == PACK_MEVENT_ABSENT);
        CHECK(out && outSize == in.n && memcmp(out, in.b, in.n) == 0);
        free(out);
    }

    /* the input is never written */
    {
        static uint8_t keep[BUF];
        const Bundle *const a[] = {&target, &source};
        pack(&in, a, 2);
        memcpy(keep, in.b, in.n);
        out = NULL;
        CHECK(pack_model_events_repair(in.b, in.n, &out, &outSize, NULL, NULL) == 0);
        CHECK(memcmp(keep, in.b, in.n) == 0);
        free(out);
    }

    /* partial and ambiguous packs */
    {
        const Bundle *const noSource[] = {&other, &target};
        check_refused(noSource, 2);
        const Bundle *const noTarget[] = {&other, &source};
        check_refused(noTarget, 2);
        const Bundle *const twoTargets[] = {&target, &source, &target};
        check_refused(twoTargets, 3);
        const Bundle *const twoSources[] = {&target, &source, &source};
        check_refused(twoSources, 3);
    }

    /* a first person bundle whose animation 1 holds something else */
    {
        Bundle other1 = target;
        other1.a1n = 1;
        other1.a1[0] = (Event){0, 9999, -1};
        const Bundle *const a[] = {&other1, &source};
        check_refused(a, 2);
        Bundle two = target;
        two.a1n = 2;
        two.a1[0] = (Event){0, 2510, -1};
        two.a1[1] = (Event){1, 2510, -1};
        const Bundle *const b[] = {&two, &source};
        check_refused(b, 2);
        /* the event is there but not the source's bytes */
        Bundle bone = target;
        bone.a1n = 1;
        bone.a1[0] = (Event){0, 2510, 3};
        const Bundle *const c[] = {&bone, &source};
        check_refused(c, 2);
    }

    /* the repaired shape is accepted as it is */
    {
        Bundle done = target;
        done.a1n = 1;
        done.a1[0] = (Event){0, 2510, -1};
        const Bundle *const a[] = {&done, &source};
        out = NULL;
        CHECK(run(a, 2, &in, &out, &outSize, &report, &why) == 0);
        CHECK(report.status[0] == PACK_MEVENT_ALREADY);
        CHECK(out && outSize == in.n && memcmp(out, in.b, in.n) == 0);
        free(out);
    }

    /* malformed packs: a wrong end offset, an unaligned section, a table longer than its section, and bad arguments */
    {
        const Bundle *const a[] = {&target, &source};
        pack(&in, a, 2);
        out = NULL;
        CHECK(pack_model_events_repair(in.b, in.n - 8, &out, &outSize, &report, &why) != 0 && !out);
        CHECK(pack_model_events_repair(in.b, 4, &out, &outSize, &report, &why) != 0 && !out);
        CHECK(pack_model_events_repair(NULL, in.n, &out, &outSize, &report, &why) != 0);
        CHECK(pack_model_events_repair(in.b, in.n, NULL, &outSize, &report, &why) != 0);
        CHECK(pack_model_events_repair(in.b, in.n, &out, NULL, &report, &why) != 0);
        static Blob bad;
        bad = in;
        put32(bad.b + 4, get32(bad.b + 4) + 4);
        CHECK(pack_model_events_repair(bad.b, bad.n, &out, &outSize, &report, &why) != 0 && !out);
        bad = in;
        /* the first bundle's first section claims a count of events that does not fit */
        const uint8_t *bun = bad.b + get32(bad.b + 4);
        const uint8_t *anims = bun + get32(bun + 4 + 4 * 2);
        const uint8_t *an = anims + get32(anims + 4 + 4 * 6);
        const uint8_t *tab = an + get32(an + 4 + 4 * 4);
        put32(bad.b + (size_t)(tab - bad.b) + 4, 1000);
        put32(bad.b + (size_t)(tab - bad.b), STRIDE);
        CHECK(pack_model_events_repair(bad.b, bad.n, &out, &outSize, &report, &why) != 0 && !out);
    }

    if (failures) return 1;
    puts("model_events ok");
    return 0;
}
