/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "model_events.h"
#include <stdlib.h>
#include <string.h>

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "the native packs are little endian");

enum {
    MAX_SECTIONS = 65536,
    BUNDLE_ANIMATIONS = 2, /* section of a model bundle that holds its animations */
    ANIMATION_EVENTS = 4,  /* section of an animation that holds its event table */
    ANIMATION_MIN_SECTIONS = 5,
    EVENT_STRIDE = 28,
    EVENT_FRAME = 0,
    EVENT_EFFECT = 2,
    EVENT_SOUND = 22,
    EFFECT_PLAY_CLIP = 0,
    EMPTY_TABLE = 8,                 /* stride 0, count 0 */
    FULL_TABLE = 8 + EVENT_STRIDE + 4, /* stride, count, one record, padding to 8 bytes */
    GROWTH = FULL_TABLE - EMPTY_TABLE
};

typedef struct {
    const char *name;
    uint32_t animations;   /* animations of both bundles */
    uint32_t animation;    /* the animation that gets the event */
    uint16_t frame, sound; /* the event: play clip sound at frame */
    uint32_t anchorAnimation;
    uint16_t anchorFrame, anchorSound; /* the play clip event that names the bundle to repair */
} Rule;

static const Rule rules[PACK_MEVENT_RULES] = {
    {"inflator-1p-primary", 7, 1, 0, 2510, 6, 5, 2521},
};

typedef struct {
    size_t at, len;
} Span;

static uint32_t rd32(const uint8_t *b, size_t at)
{
    uint32_t v;
    memcpy(&v, b + at, sizeof v);
    return v;
}
static uint16_t rd16(const uint8_t *b, size_t at)
{
    uint16_t v;
    memcpy(&v, b + at, sizeof v);
    return v;
}
static void wr32(uint8_t *b, size_t at, uint32_t v)
{
    memcpy(b + at, &v, sizeof v);
}

/* The section count of the directory d, or -1 when d is not a directory: a count, count + 1 offsets that are 8 byte aligned,
 * start behind the offset list, never decrease and end exactly at the extent. */
static int64_t dir_count(const uint8_t *b, Span d)
{
    if (d.len < 8) return -1;
    const uint32_t n = rd32(b, d.at);
    const size_t head = 4 * ((size_t)n + 2);
    if (n > MAX_SECTIONS || head > d.len) return -1;
    uint32_t previous = (uint32_t)head;
    for (uint32_t i = 0; i <= n; i++) {
        const uint32_t off = rd32(b, d.at + 4 + (size_t)i * 4);
        if (off < previous || off % 8) return -1;
        previous = off;
    }
    return previous == d.len ? (int64_t)n : -1;
}
static int section(const uint8_t *b, Span d, uint32_t i, Span *out)
{
    const int64_t n = dir_count(b, d);
    if (n < 0 || i >= (uint64_t)n) return -1;
    const uint32_t lo = rd32(b, d.at + 4 + (size_t)i * 4), hi = rd32(b, d.at + 8 + (size_t)i * 4);
    out->at = d.at + lo;
    out->len = hi - lo;
    return 0;
}

typedef struct {
    Span bundle, animations, animation, table; /* the spans down to the event table of rule.animation */
    uint32_t count;                            /* its events */
    const uint8_t *record;                     /* its first event, when count is 1 */
} Hit;

/* Reads the event table of animation i of the animations directory. 0 and the table, -1 when the animation has none. */
static int table_of(const uint8_t *b, Span animations, uint32_t i, Span *animation, Span *table, uint32_t *count)
{
    if (section(b, animations, i, animation) || dir_count(b, *animation) < ANIMATION_MIN_SECTIONS ||
        section(b, *animation, ANIMATION_EVENTS, table) || table->len < 8)
        return -1;
    const uint32_t stride = rd32(b, table->at), n = rd32(b, table->at + 4);
    if (n && stride != EVENT_STRIDE) return -1;
    if ((uint64_t)n * stride + 8 > table->len) return -1;
    *count = n;
    return 0;
}

static int play_clip_at(const uint8_t *b, Span table, uint32_t count, uint16_t frame, uint16_t sound)
{
    for (uint32_t k = 0; k < count; k++) {
        const size_t at = table.at + 8 + (size_t)k * EVENT_STRIDE;
        if (rd16(b, at + EVENT_EFFECT) == EFFECT_PLAY_CLIP && rd16(b, at + EVENT_FRAME) == frame &&
            rd16(b, at + EVENT_SOUND) == sound)
            return 1;
    }
    return 0;
}

typedef enum { ROLE_NONE, ROLE_TARGET, ROLE_SOURCE } Role;

/* What bundle i is for the rule. -1 when the bundle is the target and its animation holds something else. */
static int classify(const uint8_t *b, Span root, uint32_t i, const Rule *r, Role *role, Hit *hit)
{
    Span anchorAnimation, anchorTable;
    uint32_t anchorCount = 0;
    *role = ROLE_NONE;
    memset(hit, 0, sizeof *hit);
    if (section(b, root, i, &hit->bundle) || section(b, hit->bundle, BUNDLE_ANIMATIONS, &hit->animations) ||
        dir_count(b, hit->animations) != (int64_t)r->animations)
        return 0;
    if (table_of(b, hit->animations, r->animation, &hit->animation, &hit->table, &hit->count)) return 0;
    const int anchored = table_of(b, hit->animations, r->anchorAnimation, &anchorAnimation, &anchorTable, &anchorCount) == 0 &&
                         play_clip_at(b, anchorTable, anchorCount, r->anchorFrame, r->anchorSound);
    const int has = hit->count == 1 && play_clip_at(b, hit->table, 1, r->frame, r->sound);
    if (anchored) {
        if (hit->count == 0 ? hit->table.len != EMPTY_TABLE || rd32(b, hit->table.at) != 0 : !has) return -1;
        *role = ROLE_TARGET;
        if (has) hit->record = b + hit->table.at + 8;
    } else if (has) {
        *role = ROLE_SOURCE;
        hit->record = b + hit->table.at + 8;
    }
    return 0;
}

/* Adds delta to the offsets of directory d from section first on (the end offset included). */
static int bump(uint8_t *b, size_t d, uint32_t first)
{
    const uint32_t n = rd32(b, d);
    for (uint32_t j = first; j <= n; j++) {
        const uint32_t off = rd32(b, d + 4 + (size_t)j * 4);
        if (off > UINT32_MAX - GROWTH) return -1;
        wr32(b, d + 4 + (size_t)j * 4, off + GROWTH);
    }
    return 0;
}

static int apply(const uint8_t *in, size_t size, const Rule *r, uint8_t **out, size_t *outSize,
                 Pack_ModelEventStatus *status, const char **why)
{
    const Span root = {0, size};
    *why = r->name;
    *out = NULL;
    const int64_t bundles = dir_count(in, root);
    if (bundles < 0) {
        *why = "directory";
        return -1;
    }
    uint32_t targets = 0, sources = 0, targetIndex = 0;
    Hit target = {0}, source = {0};
    for (uint32_t i = 0; i < (uint64_t)bundles; i++) {
        Role role;
        Hit hit;
        if (classify(in, root, i, r, &role, &hit)) return -1;
        if (role == ROLE_TARGET) {
            targets++, target = hit, targetIndex = i;
        } else if (role == ROLE_SOURCE) {
            sources++, source = hit;
        }
    }
    if (!targets && !sources) {
        *status = PACK_MEVENT_ABSENT;
    } else if (targets != 1 || sources != 1) {
        return -1;
    } else if (target.count == 1) {
        if (memcmp(target.record, source.record, EVENT_STRIDE) != 0) return -1;
        *status = PACK_MEVENT_ALREADY;
    } else {
        *status = PACK_MEVENT_APPLIED;
    }
    const size_t grown = *status == PACK_MEVENT_APPLIED ? size + GROWTH : size;
    if (grown > UINT32_MAX) return -1;
    uint8_t *copy = malloc(grown ? grown : 1);
    if (!copy) {
        *why = "memory";
        return -1;
    }
    if (*status != PACK_MEVENT_APPLIED) {
        memcpy(copy, in, size);
    } else {
        const size_t at = target.table.at, behind = at + target.table.len;
        memcpy(copy, in, at);
        memset(copy + at, 0, FULL_TABLE);
        wr32(copy, at, EVENT_STRIDE);
        wr32(copy, at + 4, 1);
        memcpy(copy + at + 8, source.record, EVENT_STRIDE);
        memcpy(copy + at + FULL_TABLE, in + behind, size - behind);
        if (bump(copy, 0, targetIndex + 1) || bump(copy, target.bundle.at, BUNDLE_ANIMATIONS + 1) ||
            bump(copy, target.animations.at, r->animation + 1) || bump(copy, target.animation.at, ANIMATION_EVENTS + 1)) {
            free(copy);
            return -1;
        }
        /* The repaired pack must read back as repaired. */
        Pack_ModelEventStatus again;
        uint8_t *probe;
        size_t probeSize = 0;
        const char *probeWhy;
        const int rc = apply(copy, grown, r, &probe, &probeSize, &again, &probeWhy);
        free(probe);
        if (rc || again != PACK_MEVENT_ALREADY || probeSize != grown) {
            free(copy);
            *why = "readback";
            return -1;
        }
    }
    *out = copy;
    *outSize = grown;
    return 0;
}

int pack_model_events_repair(const void *pack, size_t size, void **out, size_t *outSize, Pack_ModelEventReport *report,
                             const char **why)
{
    Pack_ModelEventReport local;
    const char *reason = "arguments";
    if (!report) report = &local;
    memset(report, 0, sizeof *report);
    if (out) *out = NULL;
    if (outSize) *outSize = 0;
    int rc = -1;
    if (pack && out && outSize && size >= 8 && size <= UINT32_MAX) {
        uint8_t *current = malloc(size);
        size_t currentSize = size;
        if (!current) {
            reason = "memory";
        } else {
            memcpy(current, pack, size);
            rc = 0;
            for (unsigned i = 0; rc == 0 && i < PACK_MEVENT_RULES; i++) {
                uint8_t *next;
                size_t nextSize;
                rc = apply(current, currentSize, &rules[i], &next, &nextSize, &report->status[i], &reason);
                if (rc == 0) {
                    free(current);
                    current = next;
                    currentSize = nextSize;
                }
            }
            if (rc == 0) {
                *out = current;
                *outSize = currentSize;
            } else {
                free(current);
            }
        }
    }
    if (why) *why = reason;
    return rc;
}
