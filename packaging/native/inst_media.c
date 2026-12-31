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
    const bool both = a_size && b_size;
    return both && a < b + b_size && b < a + a_size;
}

/* Tells whether the record table and the texture data of the UI archive lie inside the section. */
static bool ui_table_ok(size_t table, size_t bytes, size_t base, size_t extent, size_t available, size_t size) {
    const bool table_inside = table >= PACK_UI_HEADER_BYTES && table <= available;
    if (!table_inside || bytes > available - table)
        return false;
    if (bytes % PACK_UI_TEXTURE_BYTES || base < table + bytes)
        return false;
    return base <= size && extent <= size - base;
}

/* Reads one texture record and checks that its pixels and palette lie inside the texture data. */
static bool read_record(const uint8_t *r, size_t extent, TextureRecord *t) {
    t->bits = half(r + 8);
    t->width = half(r + 10);
    t->height = half(r + 12);
    t->colors = half(r + 14);
    /* the rows are padded to 8 bytes, so a texture holds its row stride times its height */
    t->pixels = inst_texture_pixel_bytes(t->bits, t->width, t->height);
    t->image = word(r + 20);
    t->palette = word(r + 24);
    size_t palette_bytes = 2 * (size_t)t->colors;
    const bool narrow = t->bits == 4 || t->bits == 8;
    const bool wide = t->bits == 16 || t->bits == 32;
    if (!narrow && !wide)
        return false;
    const bool pixels_inside = t->image <= extent && t->pixels <= extent - t->image;
    const bool palette_inside = t->palette <= extent && palette_bytes <= extent - t->palette;
    return pixels_inside && palette_inside;
}

/* Tells whether two records share no byte of their pixels and palettes. */
static bool apart(const TextureRecord *t, const TextureRecord *o) {
    size_t palette_bytes = 2 * (size_t)t->colors;
    size_t other_palette = 2 * (size_t)o->colors;
    if (overlap(t->image, t->pixels, o->image, o->pixels))
        return false;
    if (overlap(t->image, t->pixels, o->palette, other_palette))
        return false;
    if (overlap(t->palette, palette_bytes, o->image, o->pixels))
        return false;
    return !overlap(t->palette, palette_bytes, o->palette, other_palette);
}

/* Tells whether record i converts exactly and owns its pixels and palette alone. */
static bool owns_alone(const TextureRecord *record, size_t records, size_t i) {
    const TextureRecord *t = &record[i];
    size_t palette_bytes = 2 * (size_t)t->colors;
    bool convert = inst_texture_convertible(t->bits, t->width, t->height, t->colors) &&
                   !overlap(t->image, t->pixels, t->palette, palette_bytes);
    for (size_t j = 0; convert && j < records; ++j)
        convert = j == i || apart(t, &record[j]);
    return convert;
}

/* Lists the payloads of one texture record. */
static void list_texture(const TextureRecord *t, size_t base, bool convert, InstPayload *list, size_t *count) {
    size_t palette_bytes = 2 * (size_t)t->colors;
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

/* UI archive offsets for pixels and palettes are relative to textureData. A texture that owns its pixels and palette
 * alone and converts exactly (inst_texture_convertible) is listed as an image with its palette, the rest as raw
 * pixels and palettes. */
static InstPayload *textures(const uint8_t *p, size_t available, size_t size, size_t *count) {
    if (available < PACK_UI_HEADER_BYTES)
        return NULL;
    size_t table = word(p), bytes = word(p + 4), base = word(p + 64), extent = word(p + 68);
    if (!ui_table_ok(table, bytes, base, extent, available, size))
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
        if (!read_record(p + table + i * PACK_UI_TEXTURE_BYTES, extent, &record[i])) {
            free(record);
            free(list);
            return NULL;
        }
    }
    for (size_t i = 0; i < records; ++i)
        list_texture(&record[i], base, owns_alone(record, records, i), list, count);
    free(record);
    return list;
}

/* An order 2 book of one to sixteen predictors, read from the control container ctl. */
static bool read_book(const uint8_t *ctl, size_t ctl_size, size_t offset, int16_t book[256], int *np) {
    int32_t order, n;
    if (offset > ctl_size || ctl_size > INT32_MAX)
        return false;
    if (!inst_al_book(ctl, (int32_t)ctl_size, (uint32_t)offset, &order, &n, NULL, 0))
        return false;
    if (order != 2 || n < 1 || n > 16)
        return false;
    *np = n;
    return inst_al_book(ctl, (int32_t)ctl_size, (uint32_t)offset, &order, &n, book, order * n * 8) != 0;
}

int inst_payload_book(const uint8_t *data, size_t available, const InstPayload *payload, int16_t book[256], int *np) {
    if (strcmp(payload->kind, "adpcm") || payload->ctl > available || payload->ctl_size > available - payload->ctl)
        return -1;
    return read_book(data + payload->ctl, payload->ctl_size, payload->book, book, np) ? 0 : -1;
}

/* The cartridge addresses of a sound bank's control data, its samples and their end. */
typedef struct {
    size_t ctl, tbl, end;
} BankLayout;

/* Reads the layout from a bank of at least 16 bytes and checks it against its slice. */
static bool bank_layout(const InstPackSlice *slice, const uint8_t *data, size_t available, BankLayout *at) {
    *at = (BankLayout){.ctl = word(data), .tbl = word(data + 8), .end = word(data + 12)};
    const bool ctl_ok = at->ctl >= slice->offset + 16 && at->ctl < at->tbl;
    const bool tbl_ok = word(data + 4) == at->tbl && at->tbl < at->end;
    if (!ctl_ok || !tbl_ok)
        return false;
    return at->end <= slice->offset + slice->size && at->tbl - slice->offset <= available;
}

int inst_music_bank(const InstPackSlice *slice, const uint8_t *data, size_t available, uint8_t **out, size_t *size) {
    const bool source_ok = slice && data && available >= 16;
    if (!source_ok || !out || !size)
        return -1;
    BankLayout at;
    if (!bank_layout(slice, data, available, &at))
        return -1;
    const size_t ctl = at.ctl, tbl = at.tbl;
    if (tbl - ctl > INT32_MAX || tbl - slice->offset > UINT32_MAX)
        return -1;
    /* the music sequencer's instruments are bank 0 of the first file of the container */
    return inst_al_bank_pack(data + (ctl - slice->offset), (int32_t)(tbl - ctl), 0, 0, (uint32_t)(tbl - slice->offset), out,
                             size);
}

/* An ADPCM sample whose frames and book read is a WAV file, any other is held raw. */
static const char *wave_kind(const InstAlWave *w, const uint8_t *bank, size_t bank_size) {
    if (w->type != INST_AL_ADPCM_WAVE)
        return "pcm16";
    int16_t book[256];
    int np;
    const bool wav = w->len % 9 == 0 && read_book(bank, bank_size, w->book, book, &np);
    return wav ? "adpcm" : "adpcm_raw";
}

static InstPayload *samples(const uint8_t *p, size_t available, const InstPackSlice *slice, size_t *count) {
    if (available < 16)
        return NULL;
    BankLayout at;
    if (!bank_layout(slice, p, available, &at))
        return NULL;
    const size_t ctl = at.ctl, tbl = at.tbl, end = at.end;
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
        list[(*count)++] = (InstPayload){.start = tbl - slice->offset + w->base,
                                         .size = w->len,
                                         .kind = wave_kind(w, bank, tbl - ctl),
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

/* One child directory of the resource root: its place in the cartridge slice and its number of entries. */
typedef struct {
    size_t start, end, count;
} Directory;

/* Finds the directory a root entry names, past the bytes the earlier groups took out of the data. NULL on a bad one. */
static const uint8_t *group_directory(const uint8_t *data, size_t available, size_t size, const uint8_t *entry,
                                      size_t previous, size_t removed, Directory *found) {
    size_t start = word(entry), end = word(entry + 4);
    const bool span_ok = start >= previous && start < end && end <= size;
    if (!span_ok || end - start < 8)
        return NULL;
    size_t table = start - removed;
    if (table > available - 8)
        return NULL;
    const uint8_t *dir = data + table;
    size_t n = word(dir);
    if (!n || n > (available - table - 8) / 4)
        return NULL;
    if (n > (end - start - 8) / 4 || word(dir + 4) < 8 + 4 * n)
        return NULL;
    *found = (Directory){.start = start, .end = end, .count = n};
    return dir;
}

/* Lists the entries of one directory and adds up their bytes. */
static bool list_children(const uint8_t *dir, const Directory *at, const char *kind, InstPayload *list, size_t *count,
                          size_t *taken) {
    for (size_t i = 0; i < at->count; ++i) {
        size_t a = word(dir + 4 + i * 4), b = word(dir + 8 + i * 4);
        if (a > b || b > at->end - at->start)
            return false;
        if (a != b)
            list[(*count)++] = (InstPayload){.start = at->start + a, .size = b - a, .kind = kind};
        *taken += b - a;
    }
    return true;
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
        Directory at;
        const uint8_t *dir = group_directory(data, available, size, entry, previous, removed, &at);
        if (!dir)
            goto fail;
        InstPayload *more = realloc(list, (*count + at.count) * sizeof *list);
        if (!more)
            goto fail;
        list = more;
        size_t taken = 0;
        if (!list_children(dir, &at, groups[g].kind, list, count, &taken))
            goto fail;
        if (available != size)
            removed += taken;
        previous = at.end;
    }
    return list;
fail:
    free(list);
    return NULL;
}

/* Walks the two directories above the songs. Receives the song table's place in the data and in the slice. */
static bool song_table(const InstPackSlice *slice, const uint8_t *data, size_t available, const InstPayload *list,
                       size_t count, size_t *table_at, size_t *base_at) {
    size_t base = word(data + 12) - slice->offset;
    size_t table = base;
    if (available != slice->size)
        for (size_t i = 0; i < count; ++i)
            table -= list[i].size;
    for (unsigned depth = 0; depth < 2; ++depth) {
        if (table > available || available - table < 16 || word(data + table) != 2)
            return false;
        size_t offset = word(data + table + 8);
        if (offset < 16 || offset > available - table || offset > slice->size - base)
            return false;
        table += offset;
        base += offset;
    }
    *table_at = table;
    *base_at = base;
    return available - table >= 8;
}

/* Cue bank child 1 holds the song directory. Its second child alternates
 * header and sequence, which must stay together for the sequencer. */
static InstPayload *songs(const InstPackSlice *slice, const uint8_t *data, size_t available,
                          InstPayload *list, size_t *count) {
    size_t table, base;
    if (!song_table(slice, data, available, list, *count, &table, &base))
        goto fail;
    size_t n = word(data + table);
    const bool paired = n && !(n % 2);
    if (!paired || n > (available - table - 8) / 4 || word(data + table + 4) < 8 + n * 4)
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

/* The place of the image palette that starts at a byte, or count when there is none. */
static size_t find_palette(const InstPayload *list, size_t count, size_t start) {
    size_t j = 0;
    for (; j < count; ++j)
        if (list[j].start == start && !strcmp(list[j].kind, "image_palette"))
            break;
    return j;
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
        size_t j = find_palette(list, *count, list[i].partner);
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
