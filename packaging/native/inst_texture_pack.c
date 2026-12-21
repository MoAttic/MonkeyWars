/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_texture_pack.h"
#include "packaging/native/inst_png.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint64_t key;
    uint32_t entry, item, mode; /* item: the frame, or the palette */
    uint64_t whole;             /* a palette: the key of all its bytes, which are `bytes` long */
    uint32_t bytes;
} Key;

struct InstTexturePack {
    char dir[1024]; /* the world textures folder */
    Key *frames, *palettes;
    size_t frame_count, palette_count;
};

enum { INDEX_LIMIT = 16u << 20, PNG_LIMIT = 32u << 20 };

static int by_key(const void *a, const void *b) {
    const Key *x = a, *y = b;
    return x->key < y->key ? -1 : x->key > y->key ? 1 : x->entry < y->entry ? -1 : x->entry > y->entry ? 1 : 0;
}

static uint8_t *read_file(const char *path, size_t limit, size_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    uint8_t *bytes = NULL;
    long n = -1;
    if (!fseek(f, 0, SEEK_END))
        n = ftell(f);
    if (n >= 0 && (size_t)n <= limit && !fseek(f, 0, SEEK_SET) && (bytes = malloc((size_t)n + 1)) != NULL &&
        fread(bytes, 1, (size_t)n, f) == (size_t)n) {
        bytes[n] = 0;
        *size = (size_t)n;
    } else {
        free(bytes);
        bytes = NULL;
    }
    fclose(f);
    return bytes;
}

static int add_key(Key **list, size_t *count, size_t *capacity, Key key) {
    if (*count == *capacity) {
        const size_t grown = *capacity ? 2 * *capacity : 1024;
        Key *more = realloc(*list, grown * sizeof *more);
        if (!more)
            return -1;
        *list = more;
        *capacity = grown;
    }
    (*list)[(*count)++] = key;
    return 0;
}

InstTexturePack *inst_texture_pack_open(const char *dir) {
    InstTexturePack *pack = calloc(1, sizeof *pack);
    char path[1100];
    size_t size = 0, frame_capacity = 0, palette_capacity = 0;
    if (!pack)
        return NULL;
    int n = snprintf(pack->dir, sizeof pack->dir, "%s/%s", dir, INST_WORLD_TEXTURE_DIR);
    int m = snprintf(path, sizeof path, "%s/%s", pack->dir, INST_WORLD_TEXTURE_INDEX);
    char *text = n > 0 && (size_t)n < sizeof pack->dir && m > 0 && (size_t)m < sizeof path
                     ? (char *)read_file(path, INDEX_LIMIT, &size)
                     : NULL;
    if (!text) {
        free(pack);
        return NULL;
    }
    int bad = 0;
    for (char *line = text; !bad && *line;) {
        char *end = strchr(line, '\n');
        if (end)
            *end = 0;
        unsigned long long key, whole = 0;
        unsigned entry, item, mode = 0, bytes = 0;
        if (line[0] == 'f' && sscanf(line, "f %16llx %u %u", &key, &entry, &item) == 3)
            bad = add_key(&pack->frames, &pack->frame_count, &frame_capacity, (Key){key, entry, item, 0, 0, 0});
        else if (line[0] == 'p' &&
                 sscanf(line, "p %16llx %u %u %u %u %16llx", &key, &entry, &item, &mode, &bytes, &whole) == 6)
            bad = add_key(&pack->palettes, &pack->palette_count, &palette_capacity,
                          (Key){key, entry, item, mode, whole, bytes});
        else if (line[0])
            bad = -1;
        line = end ? end + 1 : line + strlen(line);
    }
    free(text);
    if (bad) {
        inst_texture_pack_close(pack);
        return NULL;
    }
    if (pack->frame_count)
        qsort(pack->frames, pack->frame_count, sizeof *pack->frames, by_key);
    if (pack->palette_count)
        qsort(pack->palettes, pack->palette_count, sizeof *pack->palettes, by_key);
    return pack;
}

void inst_texture_pack_close(InstTexturePack *pack) {
    if (!pack)
        return;
    free(pack->frames);
    free(pack->palettes);
    free(pack);
}

size_t inst_texture_pack_frames(const InstTexturePack *pack) { return pack ? pack->frame_count : 0; }
size_t inst_texture_pack_palettes(const InstTexturePack *pack) { return pack ? pack->palette_count : 0; }

/* The first key of a sorted list equal to key, or count when none is. */
static size_t first_key(const Key *list, size_t count, uint64_t key) {
    size_t lo = 0, hi = count;
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2;
        if (list[mid].key < key)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo < count && list[lo].key == key ? lo : count;
}

/* Reads one PNG of the pack as RGBA rows. */
static int read_image(const InstTexturePack *pack, uint32_t entry, uint32_t frame, uint32_t palette, InstWorldImage *out) {
    char path[1200];
    size_t size = 0;
    int n = snprintf(path, sizeof path, "%s/" INST_WORLD_TEXTURE_IMAGE, pack->dir, (unsigned)entry, (unsigned)frame,
                     (unsigned)palette);
    uint8_t *bytes = n > 0 && (size_t)n < sizeof path ? read_file(path, PNG_LIMIT, &size) : NULL;
    if (!bytes)
        return -1;
    InstPng png;
    int bad = inst_png_read(bytes, size, &png);
    free(bytes);
    if (bad)
        return -1;
    uint8_t *rgba = NULL;
    if (png.type == INST_PNG_RGBA && png.depth == 8 && png.width && png.height &&
        (rgba = malloc((size_t)png.width * png.height * 4)) != NULL) {
        for (uint32_t y = 0; y < png.height; ++y)
            memcpy(rgba + (size_t)y * png.width * 4, png.rows + (size_t)y * png.stride, (size_t)png.width * 4);
        *out = (InstWorldImage){png.width, png.height, rgba};
    }
    inst_png_free(&png);
    return rgba ? 0 : -1;
}

/* The game's colour mode on RGBA colours read from RGBA16: each to its RGBA16 value, the mode, and back. */
static void recolour(InstWorldImage *image, unsigned mode) {
    for (size_t i = 0; mode && i < (size_t)image->width * image->height; ++i) {
        uint8_t *o = image->rgba + 4 * i;
        const unsigned v = inst_world_recolour(mode, (unsigned)(o[0] >> 3) << 11 | (unsigned)(o[1] >> 3) << 6 |
                                                         (unsigned)(o[2] >> 3) << 1 | (o[3] >= 128 ? 1u : 0u));
        const unsigned r = v >> 11 & 31, g = v >> 6 & 31, b = v >> 1 & 31;
        o[0] = (uint8_t)(r << 3 | r >> 2);
        o[1] = (uint8_t)(g << 3 | g >> 2);
        o[2] = (uint8_t)(b << 3 | b >> 2);
        o[3] = v & 1 ? 255 : 0;
    }
}

int inst_texture_pack_image(const InstTexturePack *pack, const uint8_t info[4], const uint8_t *frame, size_t frame_size,
                            const uint8_t *palette, size_t palette_size, InstWorldImage *out) {
    *out = (InstWorldImage){0};
    if (!pack || !info || !frame)
        return -1;
    const uint64_t frame_key = inst_world_frame_key(info, frame, frame_size);
    const bool paletted = inst_world_paletted(info[0]);
    if (paletted && !palette)
        return -1;
    const uint64_t palette_key = paletted ? inst_world_palette_key(palette, palette_size) : 0;
    for (size_t f = first_key(pack->frames, pack->frame_count, frame_key);
         f < pack->frame_count && pack->frames[f].key == frame_key; ++f) {
        const Key *fk = &pack->frames[f];
        if (!paletted)
            return read_image(pack, fk->entry, fk->item, 0, out);
        for (size_t p = first_key(pack->palettes, pack->palette_count, palette_key);
             p < pack->palette_count && pack->palettes[p].key == palette_key; ++p) {
            const Key *pk = &pack->palettes[p];
            /* the palette of this texture whose whole bytes agree: the game's copy always holds that many */
            if (pk->entry != fk->entry || palette_size < pk->bytes ||
                inst_world_key(INST_WORLD_KEY_SEED, palette, pk->bytes) != pk->whole)
                continue;
            if (read_image(pack, fk->entry, fk->item, pk->item, out))
                return -1;
            recolour(out, pk->mode);
            return 0;
        }
    }
    return -1;
}
