/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_media.h"
#include "packaging/native/inst_midi.h"
#include "packaging/native/inst_texture.h"
#include "packaging/native/inst_audio.h"
#include <stdlib.h>
#include <string.h>

/* The layout of the cartridge UI archive the importer reads. */
enum {
    PACK_UI_HEADER_BYTES = 0x54, /* 21 big endian words */
    PACK_UI_TEXTURE_BYTES = 28
};

static uint32_t word(const uint8_t *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static unsigned half(const uint8_t *p) {
    return (unsigned)p[0] << 8 | p[1];
}

/* One texture record of the UI archive, checked against the section. */
typedef struct {
    size_t image, pixels, palette;
    unsigned bits, width, height, colors;
} TextureRecord;

static bool overlap(size_t a, size_t a_size, size_t b, size_t b_size) {
    return a_size && b_size && a < b + b_size && b < a + a_size;
}

/* UI archive offsets for pixels and palettes are relative to textureData. A texture that owns its pixels and palette
 * alone and converts exactly (inst_texture_convertible) is listed as an image with its palette, the rest as raw
 * pixels and palettes. */
static InstPayload *textures(const uint8_t *p, size_t available, size_t size, size_t *count) {
    if (available < PACK_UI_HEADER_BYTES)
        return NULL;
    size_t table = word(p), bytes = word(p + 4), base = word(p + 64), extent = word(p + 68);
    if (table < PACK_UI_HEADER_BYTES || table > available || bytes > available - table ||
        bytes % PACK_UI_TEXTURE_BYTES || base < table + bytes || base > size || extent > size - base)
        return NULL;
    size_t records = bytes / PACK_UI_TEXTURE_BYTES;
    TextureRecord *record = calloc(records ? records : 1, sizeof *record);
    InstPayload *list = calloc(records ? 2 * records : 1, sizeof *list);
    if (!record || !list) {
        free(record);
        free(list);
        return NULL;
    }
    for (size_t i = 0; i < records; ++i) {
        const uint8_t *r = p + table + i * PACK_UI_TEXTURE_BYTES;
        TextureRecord *t = &record[i];
        t->bits = half(r + 8);
        t->width = half(r + 10);
        t->height = half(r + 12);
        t->colors = half(r + 14);
        /* the rows are padded to 8 bytes, so a texture holds its row stride times its height */
        t->pixels = inst_texture_pixel_bytes(t->bits, t->width, t->height);
        t->image = word(r + 20);
        t->palette = word(r + 24);
        size_t palette_bytes = 2 * (size_t)t->colors;
        if ((t->bits != 4 && t->bits != 8 && t->bits != 16 && t->bits != 32) ||
            t->image > extent || t->pixels > extent - t->image || t->palette > extent || palette_bytes > extent - t->palette) {
            free(record);
            free(list);
            return NULL;
        }
    }
    for (size_t i = 0; i < records; ++i) {
        const TextureRecord *t = &record[i];
        size_t palette_bytes = 2 * (size_t)t->colors;
        bool convert = inst_texture_convertible(t->bits, t->width, t->height, t->colors) &&
                       !overlap(t->image, t->pixels, t->palette, palette_bytes);
        for (size_t j = 0; convert && j < records; ++j) {
            const TextureRecord *o = &record[j];
            size_t other_palette = 2 * (size_t)o->colors;
            convert = j == i || (!overlap(t->image, t->pixels, o->image, o->pixels) &&
                                 !overlap(t->image, t->pixels, o->palette, other_palette) &&
                                 !overlap(t->palette, palette_bytes, o->image, o->pixels) &&
                                 !overlap(t->palette, palette_bytes, o->palette, other_palette));
        }
        if (convert) {
            /* the palette's place rides in partner until the list is sorted */
            list[(*count)++] = (InstPayload){base + t->image, t->pixels, "image", t->bits, t->width, t->height, t->colors,
                                             base + t->palette, 0, 0, 0, 0};
            if (t->colors)
                list[(*count)++] = (InstPayload){base + t->palette, palette_bytes, "image_palette", t->bits, t->width,
                                                 t->height, t->colors, base + t->image, 0, 0, 0, 0};
        } else {
            if (t->pixels)
                list[(*count)++] = (InstPayload){.start = base + t->image, .size = t->pixels, .kind = "pixels"};
            if (t->colors)
                list[(*count)++] = (InstPayload){.start = base + t->palette, .size = palette_bytes, .kind = "palette"};
        }
    }
    free(record);
    return list;
}

/* An order 2 book of one to sixteen predictors, read from the control container ctl. */
static bool read_book(const uint8_t *ctl, size_t ctl_size, size_t offset, int16_t book[256], int *np) {
    int32_t order, n;
    if (offset > ctl_size || ctl_size > INT32_MAX ||
        !inst_al_book(ctl, (int32_t)ctl_size, (uint32_t)offset, &order, &n, NULL, 0) || order != 2 || n < 1 ||
        n > 16)
        return false;
    *np = n;
    return inst_al_book(ctl, (int32_t)ctl_size, (uint32_t)offset, &order, &n, book, order * n * 8) != 0;
}

int inst_payload_book(const uint8_t *data, size_t available, const InstPayload *payload, int16_t book[256], int *np) {
    if (strcmp(payload->kind, "adpcm") || payload->ctl > available || payload->ctl_size > available - payload->ctl)
        return -1;
    return read_book(data + payload->ctl, payload->ctl_size, payload->book, book, np) ? 0 : -1;
}

int inst_music_bank(const InstPackSlice *slice, const uint8_t *data, size_t available, uint8_t **out, size_t *size) {
    if (!slice || !data || available < 16 || !out || !size)
        return -1;
    const size_t ctl = word(data), tbl = word(data + 8), end = word(data + 12);
    if (ctl < slice->offset + 16 || ctl >= tbl || word(data + 4) != tbl || tbl >= end ||
        end > slice->offset + slice->size || tbl - slice->offset > available || tbl - ctl > INT32_MAX ||
        tbl - slice->offset > UINT32_MAX)
        return -1;
    /* the music sequencer's instruments are bank 0 of the first file of the container */
    return inst_al_bank_pack(data + (ctl - slice->offset), (int32_t)(tbl - ctl), 0, 0, (uint32_t)(tbl - slice->offset), out,
                             size);
}

static InstPayload *samples(const uint8_t *p, size_t available, const InstPackSlice *slice, size_t *count) {
    if (available < 16)
        return NULL;
    size_t ctl = word(p), tbl = word(p + 8), end = word(p + 12);
    if (ctl < slice->offset + 16 || ctl >= tbl || word(p + 4) != tbl || tbl >= end ||
        end > slice->offset + slice->size || tbl - slice->offset > available)
        return NULL;
    const uint8_t *bank = p + (ctl - slice->offset);
    int n = (int)inst_al_waves(bank, (int32_t)(tbl - ctl), NULL, 0);
    if (n <= 0)
        return NULL;
    InstAlWave *waves = calloc((size_t)n, sizeof *waves);
    InstPayload *list = calloc((size_t)n, sizeof *list);
    if (!waves || !list || inst_al_waves(bank, (int32_t)(tbl - ctl), waves, n) != n)
        goto fail;
    for (int i = 0; i < n; ++i) {
        const InstAlWave *w = &waves[i];
        if (w->base > end - tbl || w->len > end - tbl - w->base)
            goto fail;
        if (!w->len)
            continue;
        /* an ADPCM sample whose frames and book read is a WAV file, any other is held raw */
        int16_t book[256];
        int np;
        const bool wav = w->type == INST_AL_ADPCM_WAVE && w->len % 9 == 0 && read_book(bank, tbl - ctl, w->book, book, &np);
        const char *kind;
        if (wav)
            kind = "adpcm";
        else
            kind = w->type == INST_AL_ADPCM_WAVE ? "adpcm_raw" : "pcm16";
        list[(*count)++] = (InstPayload){.start = tbl - slice->offset + w->base,
                                         .size = w->len,
                                         .kind = kind,
                                         .ctl = ctl - slice->offset,
                                         .ctl_size = tbl - ctl,
                                         .book = w->book};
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
                list[(*count)++] = (InstPayload){.start = start + a, .size = b - a, .kind = groups[g].kind};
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
        /* a song is its 8 byte header and its sequence: both are files of an editable song, any other layout stays raw */
        list[(*count)++] = (InstPayload){.start = base + a,
                                         .size = end - a,
                                         .kind = b - a == INST_SONG_HEADER_BYTES ? "sequence" : "sequence_raw",
                                         .head = b - a};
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
    /* An image and its palette find each other by place now that the list is in order. */
    for (size_t i = 0; i < *count; ++i) {
        if (strcmp(list[i].kind, "image"))
            continue;
        if (!list[i].colors) {
            list[i].partner = (size_t)-1;
            continue;
        }
        size_t j = 0;
        while (j < *count && (list[j].start != list[i].partner || strcmp(list[j].kind, "image_palette")))
            ++j;
        if (j == *count) {
            free(list);
            return NULL;
        }
        list[i].partner = j;
        list[j].partner = i;
    }
    if (!strcmp(slice->name, "audio"))
        return songs(slice, data, available, list, count);
    return list;
}
