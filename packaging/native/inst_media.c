/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_media.h"
#include "../../shim/assets/ui_archive.h"
#include "../../shim/mixer/mixer_ctl.h"
#include <stdlib.h>
#include <string.h>

static uint32_t word(const uint8_t *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static unsigned half(const uint8_t *p) {
    return (unsigned)p[0] << 8 | p[1];
}

/* UI archive offsets for pixels and palettes are relative to textureData. */
static InstPayload *textures(const uint8_t *p, size_t available, size_t size, size_t *count) {
    if (available < N64C_UI_HEADER_BYTES)
        return NULL;
    size_t table = word(p), bytes = word(p + 4), base = word(p + 64), extent = word(p + 68);
    if (table < N64C_UI_HEADER_BYTES || table > available || bytes > available - table ||
        bytes % N64C_UI_TEXTURE_BYTES || base < table + bytes || base > size || extent > size - base)
        return NULL;
    InstPayload *list = calloc(2 * (bytes / N64C_UI_TEXTURE_BYTES), sizeof *list);
    if (!list)
        return NULL;
    for (size_t i = 0; i < bytes; i += N64C_UI_TEXTURE_BYTES) {
        const uint8_t *r = p + table + i;
        unsigned bits = half(r + 8);
        uint64_t pixels = ((uint64_t)half(r + 10) * half(r + 12) * bits + 7) / 8;
        size_t image = word(r + 20), palette = word(r + 24), colors = 2 * half(r + 14);
        if ((bits != 4 && bits != 8 && bits != 16 && bits != 32) ||
            image > extent || pixels > extent - image || palette > extent || colors > extent - palette) {
            free(list);
            return NULL;
        }
        if (pixels)
            list[(*count)++] = (InstPayload){base + image, (size_t)pixels, "pixels"};
        if (colors)
            list[(*count)++] = (InstPayload){base + palette, colors, "palette"};
    }
    return list;
}

static InstPayload *samples(const uint8_t *p, size_t available, const InstPackSlice *slice, size_t *count) {
    if (available < 16)
        return NULL;
    size_t ctl = word(p), tbl = word(p + 8), end = word(p + 12);
    if (ctl < slice->offset + 16 || ctl >= tbl || word(p + 4) != tbl || tbl >= end ||
        end > slice->offset + slice->size || tbl - slice->offset > available)
        return NULL;
    const uint8_t *bank = p + (ctl - slice->offset);
    int n = n64c_al_ctl_waves(bank, (int)(tbl - ctl), NULL, 0);
    if (n <= 0)
        return NULL;
    N64cAlWave *waves = calloc((size_t)n, sizeof *waves);
    InstPayload *list = calloc((size_t)n, sizeof *list);
    if (!waves || !list || n64c_al_ctl_waves(bank, (int)(tbl - ctl), waves, n) != n)
        goto fail;
    for (int i = 0; i < n; ++i) {
        const N64cAlWave *w = &waves[i];
        if (w->base > end - tbl || w->len > end - tbl - w->base)
            goto fail;
        if (w->len)
            list[(*count)++] = (InstPayload){tbl - slice->offset + w->base, w->len,
                                          w->type == N64C_AL_ADPCM_WAVE ? "adpcm" : "pcm16"};
    }
    free(waves);
    return list;
fail:
    free(waves);
    free(list);
    return NULL;
}

/* The resource root and each child directory hold a count followed by
 * relative offsets and an end offset. Preserve the allocation padding,
 * since reads may span two adjacent compressed resources. */
static InstPayload *world(const uint8_t *data, size_t available, size_t size, size_t *count) {
    static const struct {
        unsigned child;
        const char *kind;
    } groups[] = {{0, "model"}, {3, "texture"}, {5, "level"}, {16, "sprite"}};
    if (available < 8 || word(data) < 17 || word(data) > (available - 8) / 4)
        return NULL;
    size_t previous = 8 + 4 * (size_t)word(data), removed = 0;
    InstPayload *list = NULL;
    for (size_t g = 0; g < sizeof groups / sizeof *groups; ++g) {
        const uint8_t *entry = data + 4 * (groups[g].child + 1);
        size_t start = word(entry), end = word(entry + 4);
        if (start < previous || start >= end || end > size || end - start < 8)
            goto fail;
        size_t table = start - removed;
        if (table > available - 8)
            goto fail;
        const uint8_t *dir = data + table;
        size_t n = word(dir);
        if (!n || n > (available - table - 8) / 4 || n > (end - start - 8) / 4 ||
            word(dir + 4) < 8 + 4 * n)
            goto fail;
        InstPayload *more = realloc(list, (*count + n) * sizeof *list);
        if (!more)
            goto fail;
        list = more;
        for (size_t i = 0; i < n; ++i) {
            size_t a = word(dir + 4 + i * 4), b = word(dir + 8 + i * 4);
            if (a > b || b > end - start)
                goto fail;
            if (a != b)
                list[(*count)++] = (InstPayload){start + a, b - a, groups[g].kind};
            if (available != size)
                removed += b - a;
        }
        previous = end;
    }
    return list;
fail:
    free(list);
    return NULL;
}

/* Cue bank child 1 holds the song directory. Its second child alternates
 * header and sequence, which must stay together for the sequencer. */
static InstPayload *songs(const InstPackSlice *slice, const uint8_t *data, size_t available,
                          InstPayload *list, size_t *count) {
    size_t base = word(data + 12) - slice->offset;
    size_t table = base;
    if (available != slice->size)
        for (size_t i = 0; i < *count; ++i)
            table -= list[i].size;
    for (unsigned depth = 0; depth < 2; ++depth) {
        if (table > available || available - table < 16 || word(data + table) != 2)
            goto fail;
        size_t offset = word(data + table + 8);
        if (offset < 16 || offset > available - table || offset > slice->size - base)
            goto fail;
        table += offset;
        base += offset;
    }
    if (available - table < 8)
        goto fail;
    size_t n = word(data + table);
    if (!n || n % 2 || n > (available - table - 8) / 4 || word(data + table + 4) < 8 + n * 4)
        goto fail;
    InstPayload *more = realloc(list, (*count + n / 2) * sizeof *list);
    if (!more)
        goto fail;
    list = more;
    for (size_t i = 0; i < n; i += 2) {
        const uint8_t *row = data + table + 4 + 4 * i;
        size_t a = word(row), b = word(row + 4), end = word(row + 8);
        if (a >= b || b >= end || end > slice->size - base)
            goto fail;
        list[(*count)++] = (InstPayload){base + a, end - a, "sequence"};
    }
    return list;
fail:
    free(list);
    return NULL;
}

static int by_start(const void *a, const void *b) {
    const InstPayload *x = a, *y = b;
    if (x->start != y->start)
        return x->start < y->start ? -1 : 1;
    if (x->size != y->size)
        return x->size > y->size ? -1 : 1;
    return strcmp(x->kind, y->kind);
}

InstPayload *inst_payloads(const InstPackSlice *slice, const uint8_t *data, size_t available,
                           size_t *count) {
    *count = 0;
    if (!strcmp(slice->name, "world"))
        return world(data, available, slice->size, count);
    InstPayload *list = !strcmp(slice->name, "graphics") ? textures(data, available, slice->size, count)
                                                         : samples(data, available, slice, count);
    if (!list || !*count) {
        free(list);
        return NULL;
    }
    qsort(list, *count, sizeof *list, by_start);
    /* Multiple records can point at one physical palette or wave. */
    size_t used = 0, end = 0;
    for (size_t i = 0; i < *count; ++i) {
        if (list[i].start < end) {
            if (list[i].start + list[i].size <= end)
                continue;
            free(list);
            return NULL;
        }
        end = list[i].start + list[i].size;
        list[used++] = list[i];
    }
    *count = used;
    if (!strcmp(slice->name, "audio"))
        return songs(slice, data, available, list, count);
    return list;
}
