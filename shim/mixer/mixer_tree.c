/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Program tables of a control container, decoded once (mixer_tree.h). Two passes over the container bytes: the first
 * walks every record reachable from the header, checking each count, offset and record extent against the buffer and
 * collecting the distinct record offsets of each type; the second allocates the descriptors exactly once and fills them,
 * resolving every link by offset. Record layouts are the public bank file layout, the one n64c_alctl.c maps. */
#include "mixer_tree.h"
#include <stdlib.h>
#include <string.h>

enum {
    FLAG_MASK = 0x7FFFFFu, MAX_LEN = 0x01000000u, MAX_FILES = 256, MAX_BANKS = 256, MAX_LIST = 4096,
    SOUND_BYTES = 15, ENVELOPE_BYTES = 14, KEYMAP_BYTES = 6
};
enum { K_NONE, K_BANK, K_INST, K_SOUND, K_ENV, K_KEY, KINDS };

typedef struct {
    const uint8_t *c;
    uint32_t len;
    int bad;
} Rd;

static uint32_t u8at(Rd *r, uint32_t o)
{
    if (o >= r->len) { r->bad = 1; return 0; }
    return r->c[o];
}
static uint32_t u16at(Rd *r, uint32_t o)
{
    if (o > r->len || r->len - o < 2) { r->bad = 1; return 0; }
    return (uint32_t)r->c[o] << 8 | r->c[o + 1];
}
static uint32_t u32at(Rd *r, uint32_t o)
{
    if (o > r->len || r->len - o < 4) { r->bad = 1; return 0; }
    return (uint32_t)r->c[o] << 24 | (uint32_t)r->c[o + 1] << 16 | (uint32_t)r->c[o + 2] << 8 | r->c[o + 3];
}
static int32_t s32at(Rd *r, uint32_t o) { return (int32_t)u32at(r, o); }
static int16_t s16at(Rd *r, uint32_t o) { return (int16_t)(uint16_t)u16at(r, o); }
static uint32_t offat(Rd *r, uint32_t o) { return u32at(r, o) & FLAG_MASK; }
/* The i-th link of an array that starts at base. The index is bounded by the caller's count, the offset by the reader. */
static uint32_t linkat(Rd *r, uint32_t base, uint32_t i) { return offat(r, base + 4 * i); }

typedef struct {
    uint32_t *v;
    size_t n, cap;
} Vec;

struct MixerTree {
    MixerEnvelope *envs;
    uint32_t *envIds;
    MixerKeyMap *keys;
    uint32_t *keyIds;
    MixerSound *sounds;
    MixerInstrument *insts;
    MixerProgramBank *progs;
    const MixerSound **soundRefs;
    const MixerInstrument **instRefs;
    const MixerProgramBank **fileRefs;
    struct { uint32_t offset; size_t count; const MixerProgramBank **programs; } *files;
    size_t nenv, nkey, nsound, ninst, nprog, nfile;
    uint32_t head[4]; /* the container's first four words as stored, 0 where the buffer is shorter */
};

typedef struct {
    Rd r;
    uint8_t *kind; /* one type tag per 4-byte slot of the buffer: a record offset is read as one type only */
    Vec vec[KINDS];
    size_t refs, maxRefs;
    int oom;
} Disc;

static void vec_push(Disc *d, Vec *v, uint32_t x)
{
    if (v->n == v->cap) {
        size_t cap = v->cap ? v->cap * 2 : 64;
        uint32_t *grown = realloc(v->v, cap * sizeof *grown);
        if (!grown) { d->oom = 1; return; }
        v->v = grown;
        v->cap = cap;
    }
    v->v[v->n++] = x;
}

static int by_u32(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

static void unique(Vec *v)
{
    if (!v->n) return;
    qsort(v->v, v->n, sizeof *v->v, by_u32);
    size_t out = 1;
    for (size_t i = 1; i < v->n; i++)
        if (v->v[i] != v->v[out - 1]) v->v[out++] = v->v[i];
    v->n = out;
}

static size_t find(const uint32_t *ids, size_t n, uint32_t id)
{
    size_t lo = 0, hi = n;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (ids[mid] == id) return mid;
        if (ids[mid] < id) lo = mid + 1; else hi = mid;
    }
    return (size_t)-1;
}

/* True the first time the record at o is met as this type. A record offset must be in the buffer and, but for a key
 * map (single bytes), 4-byte aligned; meeting it as another type, or a count of links the buffer cannot hold, is bad. */
static int fresh(Disc *d, int kind, uint32_t o, uint32_t extent)
{
    if (d->r.bad || d->oom) return 0;
    if (o > d->r.len || d->r.len - o < extent || (kind != K_KEY && (o & 3u))) { d->r.bad = 1; return 0; }
    if (kind != K_KEY) {
        uint8_t *tag = &d->kind[o >> 2];
        if (*tag == kind) return 0;
        if (*tag) { d->r.bad = 1; return 0; }
        *tag = (uint8_t)kind;
    }
    vec_push(d, &d->vec[kind], o);
    return !d->oom;
}

static void spend(Disc *d, uint32_t links)
{
    if (links > d->maxRefs - d->refs) { d->r.bad = 1; return; }
    d->refs += links;
}

static void walk_sound(Disc *d, uint32_t o)
{
    if (!o || !fresh(d, K_SOUND, o, SOUND_BYTES)) return;
    uint32_t env = offat(&d->r, o), key = offat(&d->r, o + 4);
    if (env) fresh(d, K_ENV, env, ENVELOPE_BYTES); /* both are fixed size records: nothing below them */
    if (key) fresh(d, K_KEY, key, KEYMAP_BYTES);
}

static void walk_inst(Disc *d, uint32_t o)
{
    if (!o || !fresh(d, K_INST, o, 16)) return;
    int n = s16at(&d->r, o + 14);
    if (n < 0 || n > MAX_LIST) { d->r.bad = 1; return; }
    spend(d, (uint32_t)n);
    for (int i = 0; i < n && !d->r.bad && !d->oom; i++) walk_sound(d, linkat(&d->r, o + 16, (uint32_t)i));
}

static void walk_bank(Disc *d, uint32_t o)
{
    if (!o || !fresh(d, K_BANK, o, 12)) return;
    int n = s16at(&d->r, o);
    if (n < 0 || n > MAX_LIST) { d->r.bad = 1; return; }
    spend(d, (uint32_t)n + 1);
    walk_inst(d, offat(&d->r, o + 8));
    for (int i = 0; i < n && !d->r.bad && !d->oom; i++) walk_inst(d, linkat(&d->r, o + 12, (uint32_t)i));
}

static void free_disc(Disc *d)
{
    for (int k = 0; k < KINDS; k++) free(d->vec[k].v);
    free(d->kind);
}

void mixer_tree_free(MixerTree *t)
{
    if (!t) return;
    free(t->envs); free(t->envIds); free(t->keys); free(t->keyIds); free(t->sounds); free(t->insts); free(t->progs);
    free(t->soundRefs); free(t->instRefs); free(t->fileRefs); free(t->files);
    free(t);
}

static void *table(size_t n, size_t size) { return calloc(n ? n : 1, size); }

/* Pass two. The pass-one vectors are sorted, distinct and already checked, so each link resolves or the tree fails. */
static int fill(MixerTree *t, Disc *d, const uint32_t *fileOffsets, const MixerBank *waves)
{
    Rd *r = &d->r;
    Vec *banks = &d->vec[K_BANK], *insts = &d->vec[K_INST], *sounds = &d->vec[K_SOUND];
    t->nenv = d->vec[K_ENV].n; t->nkey = d->vec[K_KEY].n; t->nsound = sounds->n; t->ninst = insts->n;
    t->nprog = banks->n;
    t->envs = table(t->nenv, sizeof *t->envs); t->envIds = table(t->nenv, sizeof *t->envIds);
    t->keys = table(t->nkey, sizeof *t->keys); t->keyIds = table(t->nkey, sizeof *t->keyIds);
    t->sounds = table(t->nsound, sizeof *t->sounds); t->insts = table(t->ninst, sizeof *t->insts);
    t->progs = table(t->nprog, sizeof *t->progs);
    t->soundRefs = table(d->refs, sizeof *t->soundRefs); t->instRefs = table(d->refs, sizeof *t->instRefs);
    t->fileRefs = table(d->refs, sizeof *t->fileRefs);
    t->files = table(t->nfile, sizeof *t->files);
    if (!t->envs || !t->envIds || !t->keys || !t->keyIds || !t->sounds || !t->insts || !t->progs || !t->soundRefs ||
        !t->instRefs || !t->fileRefs || !t->files) return 0;
    for (size_t i = 0; i < t->nenv; i++) {
        uint32_t o = d->vec[K_ENV].v[i];
        t->envIds[i] = o;
        t->envs[i] = (MixerEnvelope){.attack = s32at(r, o), .decay = s32at(r, o + 4), .release = s32at(r, o + 8),
                                     .attackVolume = (uint8_t)u8at(r, o + 12), .decayVolume = (uint8_t)u8at(r, o + 13)};
    }
    for (size_t i = 0; i < t->nkey; i++) {
        uint32_t o = d->vec[K_KEY].v[i];
        t->keyIds[i] = o;
        t->keys[i] = (MixerKeyMap){.velocityMin = (uint8_t)u8at(r, o), .velocityMax = (uint8_t)u8at(r, o + 1),
                                   .keyMin = (uint8_t)u8at(r, o + 2), .keyMax = (uint8_t)u8at(r, o + 3),
                                   .keyBase = (uint8_t)u8at(r, o + 4), .detune = (int8_t)u8at(r, o + 5)};
    }
    for (size_t i = 0; i < t->nsound; i++) {
        uint32_t o = sounds->v[i], env = offat(r, o), key = offat(r, o + 4), wave = offat(r, o + 8);
        MixerSound *s = &t->sounds[i];
        *s = (MixerSound){.id = o, .pan = (uint8_t)u8at(r, o + 12), .volume = (uint8_t)u8at(r, o + 13),
                          .flags = (uint8_t)u8at(r, o + 14)};
        if (env) { size_t k = find(t->envIds, t->nenv, env); if (k == (size_t)-1) return 0; s->envelope = &t->envs[k]; }
        if (key) { size_t k = find(t->keyIds, t->nkey, key); if (k == (size_t)-1) return 0; s->keyMap = &t->keys[k]; }
        if (wave && !(s->wave = mixer_bank_find(waves, wave))) return 0;
    }
    size_t cursor = 0;
    for (size_t i = 0; i < t->ninst; i++) {
        uint32_t o = insts->v[i];
        MixerInstrument *n = &t->insts[i];
        int count = s16at(r, o + 14);
        *n = (MixerInstrument){.id = o, .volume = (uint8_t)u8at(r, o), .pan = (uint8_t)u8at(r, o + 1),
                               .priority = (uint8_t)u8at(r, o + 2), .flags = (uint8_t)u8at(r, o + 3),
                               .bendRange = s16at(r, o + 12), .soundCount = (uint32_t)count,
                               .sounds = &t->soundRefs[cursor]};
        for (int k = 0; k < count; k++, cursor++) {
            uint32_t link = linkat(r, o + 16, (uint32_t)k);
            if (!link) continue;
            size_t at = find(&sounds->v[0], t->nsound, link);
            if (at == (size_t)-1) return 0;
            t->soundRefs[cursor] = &t->sounds[at];
        }
    }
    size_t instCursor = 0;
    for (size_t i = 0; i < t->nprog; i++) {
        uint32_t o = banks->v[i], perc = offat(r, o + 8);
        MixerProgramBank *p = &t->progs[i];
        int count = s16at(r, o);
        *p = (MixerProgramBank){.id = o, .sampleRate = s32at(r, o + 4), .instrumentCount = (uint32_t)count,
                                .instruments = &t->instRefs[instCursor]};
        if (perc) {
            size_t at = find(insts->v, t->ninst, perc);
            if (at == (size_t)-1) return 0;
            p->percussion = &t->insts[at];
        }
        for (int k = 0; k < count; k++, instCursor++) {
            uint32_t link = linkat(r, o + 12, (uint32_t)k);
            if (!link) continue;
            size_t at = find(insts->v, t->ninst, link);
            if (at == (size_t)-1) return 0;
            t->instRefs[instCursor] = &t->insts[at];
        }
    }
    size_t fileCursor = 0;
    for (size_t f = 0; f < t->nfile; f++) {
        uint32_t o = fileOffsets[f];
        int count = s16at(r, o + 2);
        t->files[f].offset = o;
        t->files[f].count = (size_t)count;
        t->files[f].programs = &t->fileRefs[fileCursor];
        for (int k = 0; k < count; k++, fileCursor++) {
            uint32_t link = linkat(r, o + 4, (uint32_t)k);
            if (!link) continue;
            size_t at = find(banks->v, t->nprog, link);
            if (at == (size_t)-1) return 0;
            t->fileRefs[fileCursor] = &t->progs[at];
        }
    }
    return !r->bad;
}

MixerTree *mixer_tree_load(const uint8_t *ctl, size_t len, const MixerBank *waves)
{
    if (!ctl || len < 4 || len > MAX_LEN) return NULL;
    Disc d = {.r = {.c = ctl, .len = (uint32_t)len}, .maxRefs = len / 4};
    MixerTree *t = calloc(1, sizeof *t);
    uint32_t *fileOffsets = NULL;
    int32_t files;
    d.kind = calloc(len / 4 + 1, 1);
    if (!t || !d.kind) goto fail;
    files = s32at(&d.r, 0);
    if (files <= 0 || files > MAX_FILES) goto fail;
    fileOffsets = calloc((size_t)files, sizeof *fileOffsets);
    if (!fileOffsets) goto fail;
    for (int32_t f = 0; f < files && !d.r.bad && !d.oom; f++) {
        uint32_t o = offat(&d.r, 4 + 8 * (uint32_t)f);
        if (d.r.bad || o >= len || (o & 3u) || o + 4 > len) goto fail;
        fileOffsets[f] = o;
        int n = s16at(&d.r, o + 2);
        if (n < 0 || n > MAX_BANKS) goto fail;
        spend(&d, (uint32_t)n);
        for (int i = 0; i < n && !d.r.bad && !d.oom; i++) walk_bank(&d, linkat(&d.r, o + 4, (uint32_t)i));
    }
    if (d.r.bad || d.oom) goto fail;
    for (int k = K_BANK; k < KINDS; k++) unique(&d.vec[k]);
    t->nfile = (size_t)files;
    for (uint32_t i = 0; i < 4 && len - 4 * (size_t)i >= 4; i++) t->head[i] = u32at(&d.r, 4 * i);
    if (!fill(t, &d, fileOffsets, waves)) goto fail;
    free(fileOffsets);
    free_disc(&d);
    return t;
fail:
    free(fileOffsets);
    free_disc(&d);
    mixer_tree_free(t);
    return NULL;
}

const MixerSound *mixer_tree_sound(const MixerTree *t, uint32_t id)
{
    if (!t) return NULL;
    size_t lo = 0, hi = t->nsound;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (t->sounds[mid].id == id) return &t->sounds[mid];
        if (t->sounds[mid].id < id) lo = mid + 1; else hi = mid;
    }
    return NULL;
}
const MixerInstrument *mixer_tree_instrument(const MixerTree *t, uint32_t id)
{
    if (!t) return NULL;
    size_t lo = 0, hi = t->ninst;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (t->insts[mid].id == id) return &t->insts[mid];
        if (t->insts[mid].id < id) lo = mid + 1; else hi = mid;
    }
    return NULL;
}
const MixerProgramBank *mixer_tree_program(const MixerTree *t, uint32_t id)
{
    if (!t) return NULL;
    size_t lo = 0, hi = t->nprog;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (t->progs[mid].id == id) return &t->progs[mid];
        if (t->progs[mid].id < id) lo = mid + 1; else hi = mid;
    }
    return NULL;
}
uint32_t mixer_tree_head(const MixerTree *t, unsigned n) { return t && n < 4 ? t->head[n] : 0; }
size_t mixer_tree_file_count(const MixerTree *t) { return t ? t->nfile : 0; }
uint32_t mixer_tree_file_offset(const MixerTree *t, size_t file) { return t && file < t->nfile ? t->files[file].offset : 0; }
size_t mixer_tree_file_programs(const MixerTree *t, size_t file) { return t && file < t->nfile ? t->files[file].count : 0; }
const MixerProgramBank *mixer_tree_file_program(const MixerTree *t, size_t file, size_t n)
{
    return t && file < t->nfile && n < t->files[file].count ? t->files[file].programs[n] : NULL;
}
