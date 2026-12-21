/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The base pack: the startup check (DESIGN 3) and the atomic extraction (DESIGN 5.2) of <user>/base. Format 1
 * has one product, the verified big-endian cartridge image rom.z64; pack.json lists every file so more
 * extracted archives can join it. The cartridge path the game boots from is resolved through the VFS. */
#define _XOPEN_SOURCE 700
#include "assets/pack_cart.h"
#include "motech/pack.h"
#include "qcommon/com_sha256.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_import.h"
#include "packaging/native/inst_media.h"
#include "packaging/native/inst_midi.h"
#include "packaging/native/inst_png.h"
#include "packaging/native/inst_slideshow.h"
#include "packaging/native/inst_texture.h"
#include "packaging/native/inst_wav.h"
#include "packaging/native/inst_world.h"
#ifdef _WIN32
#include <io.h>
#include <windows.h>
#endif
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define PARTIAL "base.partial-"
#define OLD "base.old-"
#define CHUNK (1u << 20)
/* pack.json of a pack with a world descriptor is some tens of KiB: textures, sprites and the room for merges. */
#define INST_MANIFEST_LIMIT (8u << 20)
/* The largest PNG file of an overlay entry read back. */
#define WORLD_PNG_LIMIT (32u << 20)
#define WORLD_INDEX_LIMIT (16u << 20) /* the world textures' key index: some thousand lines of under 64 bytes */
/* The largest WAV file of an ADPCM sample, and the largest MIDI file of a song, read back. */
#define WAV_LIMIT (64u << 20)
#define MIDI_LIMIT (64u << 20)

static int join(char *out, size_t capacity, const char *a, const char *b) {
    int n = snprintf(out, capacity, "%s/%s", a, b);
    return n < 0 || (size_t)n >= capacity ? -1 : 0;
}

static bool is_dir(const char *path) {
    struct stat st;
    return !stat(path, &st) && S_ISDIR(st.st_mode);
}

static int remove_entry(const char *path, const struct stat *st, int flag, struct FTW *ftw) {
    (void)st, (void)flag, (void)ftw;
    return remove(path);
}

/* Deletes a directory tree of ours (never follows links out of it). */
static int remove_tree(const char *path) {
    if (access(path, F_OK))
        return 0;
    return nftw(path, remove_entry, 16, FTW_DEPTH | FTW_PHYS);
}

static int sync_dir(const char *path) {
#ifdef _WIN32
    (void)path;
    return 0;
#else
    int fd = open(path, O_RDONLY | O_DIRECTORY);
    if (fd < 0)
        return -1;
    int rc = fsync(fd);
    close(fd);
    return rc;
#endif
}

/* Whole file into memory, at most limit bytes. */
static uint8_t *read_all(const char *path, size_t limit, size_t *size) {
    FILE *f = fopen(path, "rb");
    struct stat st;
    if (!f)
        return NULL;
    if (fstat(fileno(f), &st) || !S_ISREG(st.st_mode) || (uint64_t)st.st_size > limit) {
        fclose(f);
        return NULL;
    }
    *size = (size_t)st.st_size;
    uint8_t *bytes = malloc(*size + 1);
    if (bytes && fread(bytes, 1, *size, f) != *size) {
        free(bytes);
        bytes = NULL;
    }
    fclose(f);
    if (bytes)
        bytes[*size] = 0;
    return bytes;
}

static int write_all(int fd, const uint8_t *bytes, size_t size) {
    while (size) {
        ssize_t n = write(fd, bytes, size);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return -1;
        bytes += n;
        size -= (size_t)n;
    }
    return 0;
}

static int write_product(const char *path, const uint8_t *bytes, size_t size) {
    int flags = O_WRONLY | O_CREAT | O_EXCL;
#ifdef O_BINARY
    flags |= O_BINARY;
#endif
    int fd = open(path, flags, 0600);
    if (fd < 0)
        return -1;
    int error = write_all(fd, bytes, size) || fsync(fd) ? errno : 0;
    if (close(fd) && !error)
        error = errno;
    if (!error)
        return 0;
    errno = error;
    return -1;
}

/* The gaps between payloads: the tables and padding the payload files leave out, one file per media folder. */
#define INST_TABLES_FILE "tables.bin"

/* Payload files are named by kind and by their number among the files of that kind in cartridge order:
 * <folder>/<kind>/<number>.bin. The number is derived from the tables, so no offset is spelled in a name. */
typedef struct {
    const char *kind[16];
    size_t count[16], kinds;
} InstKinds;

/* The next number of a kind, (size_t)-1 when there are more kinds than the table holds. */
static size_t next_ordinal(InstKinds *kinds, const char *kind) {
    for (size_t i = 0; i < kinds->kinds; ++i)
        if (!strcmp(kinds->kind[i], kind))
            return kinds->count[i]++;
    if (kinds->kinds == sizeof kinds->kind / sizeof *kinds->kind)
        return (size_t)-1;
    kinds->kind[kinds->kinds] = kind;
    kinds->count[kinds->kinds] = 1;
    kinds->kinds++;
    return 0;
}

/* A texture held as a PNG lives in the folder ui, every other kind in a folder of its own name. */
static const char *kind_folder(const char *kind) {
    return !strcmp(kind, "image") ? "ui" : kind;
}

static int payload_path_as(char *out, size_t capacity, const char *folder, const char *kind, size_t ordinal,
                           const char *extension) {
    int n = snprintf(out, capacity, "%s/%s/%04zu.%s", folder, kind_folder(kind), ordinal, extension);
    return n < 0 || (size_t)n >= capacity ? -1 : 0;
}

/* The file of a payload: a PNG, a WAV for an ADPCM sample, a MIDI file for a song's sequence, else raw bytes. */
static int payload_path(char *out, size_t capacity, const char *folder, const char *kind, size_t ordinal) {
    return payload_path_as(out, capacity, folder, kind, ordinal,
                           !strcmp(kind, "image")      ? "png"
                           : !strcmp(kind, "adpcm")    ? "wav"
                           : !strcmp(kind, "sequence") ? "mid"
                                                       : "bin");
}

static const char *media_dir(const InstPackSlice *slice) {
    if (!strcmp(slice->name, "graphics"))
        return "textures";
    if (!strcmp(slice->name, "world"))
        return "world";
    return !strcmp(slice->name, "audio") ? "audio" : NULL;
}

/* ---- the world slice's textures and sprites as PNG files ---- */

static InstWorldFact world_fact;
static void *world_fact_context;

void inst_world_set_fact(InstWorldFact check, void *context) {
    world_fact = check;
    world_fact_context = context;
}

static uint32_t be32(const uint8_t *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static bool ensure_dir(const char *path) {
    return !mkdir(path, 0755) || errno == EEXIST;
}

/* The converted entry of a sorted list whose stream is [start, start + size), NULL for none. */
static const InstWorldEntry *entry_at(const InstWorldEntry *list, size_t count, size_t start, size_t size) {
    size_t lo = 0, hi = count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (list[mid].start < start)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo < count && list[lo].start == start && list[lo].size == size ? &list[lo] : NULL;
}

/* Whether the payload of this kind at start in the world member lives in the overlay's PNG files: its range is void. */
static bool world_converted(const InstWorldDesc *world, const char *kind, size_t start, size_t size) {
    if (!world)
        return false;
    if (!strcmp(kind, "sprite"))
        return entry_at(world->sprites, world->sprite_count, start, size) != NULL;
    return false;
}

/* The directory of one root group of the world: where it starts in the slice and how many entries it holds. */
static bool group_dir(const uint8_t *world, size_t size, unsigned group, size_t *start, size_t *count) {
    if (size < 4u * (group + 3u))
        return false;
    size_t gs = be32(world + 4 * (group + 1)), end = be32(world + 4 * (group + 2));
    if (gs > size || size - gs < 8 || end > size || end < gs)
        return false;
    size_t n = be32(world + gs);
    if (!n || n > (size - gs - 8) / 4)
        return false;
    *start = gs;
    *count = n;
    return true;
}

static void entries_free(InstWorldEntry **list, size_t *count) {
    for (size_t i = 0; i < *count; i++)
        free((*list)[i].tags);
    free(*list);
    *list = NULL;
    *count = 0;
}

/* The sprite bundle of group 16 whose id is 103 is the whoosh transition flipbook. It is held as a slideshow folder of its
 * own, <textures>/transitions/whoosh/0000.png and on, whatever the number of frames. */
#define INST_WHOOSH_SPRITE_ID 103

static bool is_whoosh(size_t id) {
    return id == INST_WHOOSH_SPRITE_ID;
}

/* The folder holding the files of one sprite: the whoosh slideshow folder, else <textures>/sprites/<index>. */
static int entry_dir(char *out, size_t capacity, const char *top, size_t index, size_t id) {
    int n = is_whoosh(id) ? snprintf(out, capacity, "%s/transitions/whoosh", top)
                          : snprintf(out, capacity, "%s/sprites/%04zu", top, index);
    return n < 0 || (size_t)n >= capacity ? -1 : 0;
}

/* One frame file of a sprite's folder: the slideshow's frames are numbered 0000.png and on, the others f00 and on. */
static int entry_file(char *out, size_t capacity, const char *entry, bool slideshow, size_t k) {
    int n = slideshow ? snprintf(out, capacity, "%s/%04zu.png", entry, k) : snprintf(out, capacity, "%s/f%02zu.png", entry, k);
    return n < 0 || (size_t)n >= capacity ? -1 : 0;
}

/* Writes the files of one sprite into its folder under the textures folder top. */
static int write_entry_files(const char *top, size_t index, size_t id, const InstWorldFile *file, size_t frames) {
    char entry[INST_PATH], path[INST_PATH];
    const bool slideshow = is_whoosh(id);
    if (slideshow) {
        char transitions[INST_PATH];
        if (join(transitions, sizeof transitions, top, "transitions") || !ensure_dir(transitions))
            return -1;
    }
    if (entry_dir(entry, sizeof entry, top, index, id) || !ensure_dir(entry))
        return -1;
    for (size_t k = 0; k < frames; k++) {
        if (entry_file(path, sizeof path, entry, slideshow, k) ||
            write_product(path, file[k].data, file[k].size))
            return -1;
    }
    return 0;
}

/* A growing text buffer for the texture index. */
typedef struct {
    char *text;
    size_t size, capacity;
} IndexText;

static int index_line(IndexText *t, const char *line) {
    const size_t n = strlen(line);
    if (t->size + n + 1 > t->capacity) {
        size_t capacity = t->capacity ? 2 * t->capacity : 1u << 16;
        while (capacity < t->size + n + 1)
            capacity *= 2;
        char *grown = realloc(t->text, capacity);
        if (!grown)
            return -1;
        t->text = grown;
        t->capacity = capacity;
    }
    memcpy(t->text + t->size, line, n + 1);
    t->size += n;
    return 0;
}

/* The keys of one texture entry: each frame's, and each palette's under every colour mode the game may apply to it. */
static int index_entry(IndexText *t, size_t index, const uint8_t *block, size_t block_size, const InstWorldTexture *shape) {
    const uint8_t *palette;
    size_t palette_size;
    char line[96];
    for (size_t f = 0; f < shape->frames; f++) {
        uint64_t key;
        if (inst_world_texture_frame_key(block, block_size, f, &key))
            return -1;
        snprintf(line, sizeof line, "f %016llx %zu %zu\n", (unsigned long long)key, index, f);
        if (index_line(t, line))
            return -1;
    }
    if (!inst_world_paletted(shape->format))
        return 0;
    /* the game recolours the RGBA16 palettes of formats 0 and 1 only */
    const unsigned modes = shape->format == 3 ? 1u : INST_WORLD_COLOUR_MODES;
    for (size_t p = 0; p < shape->palettes; p++) {
        if (inst_world_texture_palette(block, block_size, p, &palette, &palette_size))
            return -1;
        uint8_t *recoloured = malloc(palette_size ? palette_size : 1);
        if (!recoloured)
            return -1;
        for (unsigned mode = 0; mode < modes; mode++) {
            for (size_t c = 0; c + 1 < palette_size; c += 2) {
                const unsigned v = inst_world_recolour(mode, (unsigned)palette[c] << 8 | palette[c + 1]);
                recoloured[c] = (uint8_t)(v >> 8);
                recoloured[c + 1] = (uint8_t)v;
            }
            if (palette_size & 1)
                recoloured[palette_size - 1] = palette[palette_size - 1];
            snprintf(line, sizeof line, "p %016llx %zu %zu %u %zu %016llx\n",
                     (unsigned long long)inst_world_palette_key(recoloured, palette_size), index, p, mode, palette_size,
                     (unsigned long long)inst_world_key(INST_WORLD_KEY_SEED, recoloured, palette_size));
            if (index_line(t, line)) {
                free(recoloured);
                return -1;
            }
        }
        free(recoloured);
    }
    return 0;
}

/* Writes one entry's frames in each of its palettes as plain RGBA PNG files into <dir>/<index>. */
static int write_texture_images(const char *dir, size_t index, const uint8_t *block, size_t block_size,
                                const InstWorldTexture *shape) {
    char path[INST_PATH], folder[INST_PATH];
    const size_t palettes = inst_world_paletted(shape->format) ? shape->palettes : 1;
    int n = snprintf(folder, sizeof folder, "%s/%04zu", dir, index);
    if (n < 0 || (size_t)n >= sizeof folder || !ensure_dir(folder))
        return -1;
    for (size_t f = 0; f < shape->frames; f++) {
        for (size_t p = 0; p < palettes; p++) {
            InstWorldImage image;
            if (inst_world_texture_rgba(block, block_size, f, p, &image))
                return -1;
            InstPng png = {.width = image.width, .height = image.height, .depth = 8, .type = INST_PNG_RGBA,
                           .stride = 4 * (size_t)image.width, .rows = image.rgba};
            uint8_t *bytes = NULL;
            size_t size = 0;
            n = snprintf(path, sizeof path, "%s/" INST_WORLD_TEXTURE_IMAGE, dir, (unsigned)index, (unsigned)f, (unsigned)p);
            int bad = n < 0 || (size_t)n >= sizeof path || inst_png_write(&png, &bytes, &size) ||
                      write_product(path, bytes, size);
            free(bytes);
            free(image.rgba);
            if (bad)
                return -1;
        }
    }
    return 0;
}

/* The world's texture group as plain RGBA PNG files and the key index the native renderer finds them by, decoded once
 * here so the game never decodes a texture format. An entry that does not read is left out: the renderer finds no
 * file for it. The world member keeps the textures' bytes, which the game's own code reads. */
static int export_world_textures(const char *stage, const uint8_t *world, size_t size) {
    char dir[INST_PATH], path[INST_PATH];
    size_t gs, n;
    IndexText index = {0};
    int result = -1;
    if (!group_dir(world, size, INST_WORLD_GROUP_TEXTURES, &gs, &n))
        return 0; /* a world with no texture group has nothing to export */
    char top[INST_PATH];
    if (join(top, sizeof top, stage, "textures") || !ensure_dir(top) || join(dir, sizeof dir, stage, INST_WORLD_TEXTURE_DIR) ||
        !ensure_dir(dir) || join(path, sizeof path, dir, INST_WORLD_TEXTURE_INDEX))
        return -1;
    for (size_t i = 0; i < n; i++) {
        uint8_t *owned = NULL;
        const uint8_t *block;
        size_t block_size = 0;
        InstWorldTexture shape;
        if (inst_world_texture_block(world, size, i, &owned, &block, &block_size) ||
            inst_world_texture_shape(block, block_size, &shape) ||
            (inst_world_paletted(shape.format) && !shape.palettes)) {
            free(owned);
            continue;
        }
        int bad = write_texture_images(dir, i, block, block_size, &shape) ||
                  index_entry(&index, i, block, block_size, &shape);
        free(owned);
        if (bad)
            goto done;
    }
    result = write_product(path, (const uint8_t *)(index.text ? index.text : ""), index.size);
done:
    free(index.text);
    return result;
}

/* The world's sprite group as PNG files. -1 leaves the group raw: an entry that does not read, that the boot has no
 * typed fact for, that cannot be held exactly or whose files do not read back to the same bytes. */
static int convert_sprites(const char *stage, const uint8_t *world, size_t size, size_t cart, InstWorldEntry **out,
                           size_t *out_count) {
    size_t gs, n, capacity = 0;
    char top[INST_PATH], group_path[INST_PATH];
    *out = NULL;
    *out_count = 0;
    if (!group_dir(world, size, INST_WORLD_GROUP_SPRITES, &gs, &n) || join(top, sizeof top, stage, "textures") ||
        join(group_path, sizeof group_path, top, "sprites") || !ensure_dir(top) || !ensure_dir(group_path))
        return -1;
    for (size_t i = 0; i < n; i++) {
        size_t a = be32(world + gs + 4 + 4 * i), b = be32(world + gs + 8 + 4 * i);
        if (a > b || b > size - gs)
            goto fail;
        if (a == b)
            continue;
        uint8_t *owned = NULL, *back = NULL;
        const uint8_t *block;
        size_t block_size = 0, back_size = 0;
        if (inst_world_sprite_block(world, size, i, &owned, &block, &block_size) ||
            !world_fact || !world_fact((uint32_t)(cart + gs + a), block, block_size, world_fact_context)) {
            free(owned);
            goto fail;
        }
        if (*out_count == capacity) {
            capacity = capacity ? 2 * capacity : 64;
            InstWorldEntry *grown = realloc(*out, capacity * sizeof **out);
            if (!grown) {
                free(owned);
                goto fail;
            }
            *out = grown;
        }
        InstWorldEntry *e = &(*out)[*out_count];
        *e = (InstWorldEntry){.index = (uint32_t)i, .start = (uint32_t)(gs + a), .size = (uint32_t)(b - a)};
        int bad = -1;
        {
            InstWorldSpriteFiles files;
            if (!inst_world_sprite_export(block, block_size, &files)) {
                e->tags = malloc(files.frames + 1);
                bad = !e->tags || files.frames > 4095 ||
                              inst_world_sprite_import(&files, &back, &back_size) || back_size != block_size ||
                              memcmp(back, block, block_size) ||
                              write_entry_files(top, i, files.id, files.file, files.frames)
                          ? -1
                          : 0;
                for (size_t k = 0; !bad && k < files.frames; k++) {
                    if (files.tags[k] > 1)
                        bad = -1;
                    else
                        e->tags[k] = (char)('0' + files.tags[k]);
                }
                if (e->tags)
                    e->tags[files.frames] = 0;
                e->id = files.id;
                inst_world_sprite_files_free(&files);
            }
        }
        free(back);
        free(owned);
        (*out_count)++;
        if (bad)
            goto fail;
    }
    return *out_count ? 0 : -1;
fail:
    entries_free(out, out_count);
    (void)remove_tree(group_path);
    {
        char transitions[INST_PATH];
        if (!join(transitions, sizeof transitions, top, "transitions"))
            (void)remove_tree(transitions);
    }
    return -1;
}

/* The world slice's textures and sprites turned into PNG files under stage/textures, each group whole or left raw.
 * NULL when neither group converts. Needs the boot's fact check, else nothing is converted. */
static InstWorldDesc *world_convert(const char *stage, const uint8_t *world, size_t size, size_t cart,
                                    uint32_t overlay) {
    if (!world_fact)
        return NULL;
    InstWorldDesc *w = calloc(1, sizeof *w);
    if (!w)
        return NULL;
    (void)convert_sprites(stage, world, size, cart, &w->sprites, &w->sprite_count);
    if (!w->sprite_count) {
        free(w);
        return NULL;
    }
    w->overlay = overlay;
    Com_SHA256(world, size, w->pristine);
    return w;
}

/* The digest of the world as it is stored: the converted streams' ranges read as zeros. */
static int world_stored_digest(const InstWorldDesc *w, const uint8_t *world, size_t size, char digest[65]) {
    uint8_t *copy = malloc(size);
    if (!copy)
        return -1;
    memcpy(copy, world, size);
    for (size_t i = 0; i < w->sprite_count; i++)
        memset(copy + w->sprites[i].start, 0, w->sprites[i].size);
    Com_SHA256(copy, size, digest);
    free(copy);
    return 0;
}

/* Keep only the gaps between payloads in index. The original logical digest
 * authenticates every byte, including the tables, padding and shared data. A payload the world descriptor holds as
 * PNG files has none of its own. */
static int media_files(const char *dir, const InstPackSlice *slice, const uint8_t *src, const InstWorldDesc *world) {
    char folder[INST_PATH], index_path[INST_PATH];
    if (join(folder, sizeof folder, dir, media_dir(slice)) ||
        join(index_path, sizeof index_path, folder, INST_TABLES_FILE) || mkdir(folder, 0755))
        return -1;
    InstKinds kinds = {0};
    size_t available = slice->size, count, pos = 0, used = 0;
    uint8_t *index = malloc(available);
    if (!index)
        return -1;
    int result = -1;
    InstPayload *list = inst_payloads(slice, src, available, &count);
    if (!list) {
        errno = EINVAL;
        goto done;
    }
    for (size_t i = 0; i <= count; ++i) {
        size_t next = i == count ? slice->size : list[i].start;
        size_t gap = next - pos;
        if (gap > available - used)
            goto done;
        memcpy(index + used, src + pos, gap);
        used += gap;
        if (i == count)
            break;
        pos = next + list[i].size;
        if (!strcmp(list[i].kind, "image_palette"))
            continue; /* the palette's bytes are in its image's PNG file */
        char path[INST_PATH], kind_dir[INST_PATH];
        size_t ordinal = next_ordinal(&kinds, list[i].kind);
        if (ordinal != (size_t)-1 && world_converted(world, list[i].kind, next, list[i].size))
            continue; /* its bytes are PNG files of the descriptor, the range reads as zeros */
        if (ordinal == (size_t)-1 || payload_path(path, sizeof path, folder, list[i].kind, ordinal) ||
            join(kind_dir, sizeof kind_dir, folder, kind_folder(list[i].kind)) ||
            (mkdir(kind_dir, 0755) && errno != EEXIST))
            goto done;
        if (!strcmp(list[i].kind, "image")) {
            uint8_t *png;
            size_t png_size;
            const InstPayload *image = &list[i];
            if (inst_texture_encode(image->bits, image->width, image->height, image->colors, src + next,
                                    image->colors ? src + list[image->partner].start : NULL, &png, &png_size))
                goto done;
            int bad = write_product(path, png, png_size);
            free(png);
            if (bad)
                goto done;
        } else if (!strcmp(list[i].kind, "sequence")) {
            /* a song is a MIDI file and a JSON of its header words. A sequence the converter cannot hold stays raw. */
            uint8_t *mid = NULL;
            char *json = NULL;
            size_t mid_size, json_size;
            char meta[INST_PATH];
            const uint8_t *song = src + next;
            int bad;
            if (!inst_midi_write(song + INST_SONG_HEADER_BYTES, list[i].size - INST_SONG_HEADER_BYTES, true, &mid,
                                 &mid_size) &&
                !inst_song_json_write(song, &json, &json_size) &&
                !payload_path_as(meta, sizeof meta, folder, list[i].kind, ordinal, "json"))
                bad = write_product(path, mid, mid_size) || write_product(meta, (const uint8_t *)json, json_size);
            else
                bad = payload_path_as(path, sizeof path, folder, list[i].kind, ordinal, "bin") ||
                      write_product(path, song, list[i].size);
            free(mid);
            free(json);
            if (bad)
                goto done;
        } else if (!strcmp(list[i].kind, "adpcm")) {
            int16_t book[INST_WAV_BOOK_HALVES];
            int np;
            uint8_t *wav;
            size_t wav_size;
            if (inst_payload_book(src, available, &list[i], book, &np) ||
                inst_wav_write(src + next, list[i].size / INST_WAV_FRAME_BYTES, book, np, &wav, &wav_size))
                goto done;
            int bad = write_product(path, wav, wav_size);
            free(wav);
            if (bad)
                goto done;
        } else if (write_product(path, src + next, list[i].size)) {
            goto done;
        }
    }
    result = write_product(index_path, index, used) ? -1 : sync_dir(folder);
done:
    free(list);
    free(index);
    return result;
}

/* The digest of the audio slice as it is stored: the ADPCM samples and the songs read as zeros, since the pack holds
 * them as WAV and MIDI files that may be edited. The tables and every other payload are in it as they are. */
static int audio_stored_digest(const InstPackSlice *slice, const uint8_t *audio, char digest[65]) {
    size_t count;
    InstPayload *list = inst_payloads(slice, audio, slice->size, &count);
    uint8_t *copy = list ? malloc(slice->size) : NULL;
    if (!copy) {
        free(list);
        return -1;
    }
    memcpy(copy, audio, slice->size);
    for (size_t i = 0; i < count; i++)
        if (!strcmp(list[i].kind, "adpcm") || !strcmp(list[i].kind, "sequence"))
            memset(copy + list[i].start, 0, list[i].size);
    Com_SHA256(copy, slice->size, digest);
    free(copy);
    free(list);
    return 0;
}

/* world_out receives the world descriptor when world_images is set and a group of the world slice converted, else NULL. */
static int extract_slices(const InstRom *rom, const char *stage, const InstPackSlice *slices,
                          size_t count, InstFile *files, bool split, bool world_images, InstWorldDesc **world_out) {
    if (world_out)
        *world_out = NULL;
    if (!rom || !rom->dump || !rom->bytes || rom->size != rom->dump->size ||
        (rom->kind != INST_ROM_SUPPORTED && rom->kind != INST_ROM_UNSUPPORTED) || !count) {
        errno = EINVAL;
        return -1;
    }
    for (size_t i = 0; i < count; ++i) {
        const InstPackSlice *slice = &slices[i];
        if (!inst_safe_path(slice->name) || strchr(slice->name, '/') ||
            strlen(slice->name) >= sizeof files[i].path || !slice->size ||
            slice->size == rom->size || slice->offset > rom->size ||
            slice->size > rom->size - slice->offset) {
            errno = EINVAL;
            return -1;
        }
        for (size_t j = 0; j < i; ++j) {
            if (strcmp(slice->name, slices[j].name) == 0) {
                errno = EINVAL;
                return -1;
            }
        }
    }
    for (size_t i = 0; i < count; ++i) {
        const InstPackSlice *slice = &slices[i];
        char path[INST_PATH];
        if (join(path, sizeof path, stage, slice->name)) {
            errno = ENAMETOOLONG;
            return -1;
        }
        const uint8_t *data = rom->bytes + slice->offset;
        InstWorldDesc *world = NULL;
        if (split && world_images && !strcmp(slice->name, "world") && export_world_textures(stage, data, slice->size))
            return -1;
        if (split && world_images && world_out && !strcmp(slice->name, "world"))
            world = world_convert(stage, data, slice->size, slice->offset, (uint32_t)rom->size);
        if (split && media_dir(slice) ? media_files(stage, slice, data, world)
                                      : write_product(path, data, slice->size)) {
            inst_world_desc_free(world);
            return -1;
        }
        strcpy(files[i].path, slice->name);
        files[i].size = slice->size;
        if (world) {
            /* the stored form has the converted ranges void: its digest is the one the pack checks */
            if (world_stored_digest(world, data, slice->size, files[i].sha256)) {
                inst_world_desc_free(world);
                return -1;
            }
            *world_out = world;
        } else if (split && !strcmp(slice->name, "audio")) {
            if (audio_stored_digest(slice, data, files[i].sha256))
                return -1;
        } else {
            Com_SHA256(data, slice->size, files[i].sha256);
        }
    }
    return sync_dir(stage);
}

int inst_pack_extract_slices(const InstRom *rom, const char *stage, const InstPackSlice *slices,
                             size_t count, InstFile *files) {
    return extract_slices(rom, stage, slices, count, files, false, false, NULL);
}

/* One run of a member's bytes: bytes of the member's index file (a gap between payloads), or one payload file. */
typedef struct {
    size_t start, size;
    size_t gap; /* where in the tables file the gap's bytes begin */
    const char *kind; /* the payload file's kind folder, NULL for a gap */
    size_t ordinal;   /* the payload file's number among its kind */
    const uint8_t *data; /* the bytes of a texture decoded from its PNG, NULL for a gap or a raw payload file */
    bool zero;           /* a void range: the world descriptor holds its bytes as PNG files, it reads as zeros */
    bool edit;           /* an ADPCM sample decoded from its WAV file: the stored digest has it as zeros */
} InstPackSegment;

/* A 32 bit word of a member the pack serves in place of the stored one, big endian, at an offset within the member. */
typedef struct {
    size_t at;
    uint32_t value;
} InstPackPatch;

/* A member's bytes live on disk and are read when asked for: a whole file (path), or the gaps of an index file with
 * the payload files between them (segments). Only a member that a fix up or a retain wrote into memory holds data. */
typedef struct {
    size_t offset, size;
    uint8_t *data;
    char path[INST_PATH]; /* the product file, or the media folder holding index and payloads */
    uint8_t *index;
    InstPackSegment *segments;
    size_t segment_count;
    uint8_t **blobs; /* the textures decoded from PNG files, which the segments point into */
    size_t blob_count;
    int fd; /* a product file kept open for the pack's life: the game reads the pack all through a run */
    bool has_fd;
    InstPackPatch *patches; /* ascending by place, applied to what a read gives (not to the digest) */
    size_t patch_count;
} InstPackMember;

struct InstPack {
    InstManifest manifest;
    bool split;
    InstPackMember members[INST_MAX_MEMBERS];
    size_t count;      /* the members held, the overlay one last when there is one */
    size_t file_count; /* the members of pack.json's file list: the ones the cartridge map ranges name */
    const InstDump *dump;
    InstWorldRange *ranges; /* the converted entries as the overlay serves them */
    size_t range_count;
    size_t overlay_bytes;
    char dir[INST_PATH]; /* the folder the pack was opened from */
};

void inst_pack_close(InstPack *pack) {
    if (!pack)
        return;
    inst_manifest_release(&pack->manifest);
    free(pack->ranges);
    for (size_t i = 0; i < pack->count; ++i) {
        free(pack->members[i].patches);
        free(pack->members[i].data);
        free(pack->members[i].index);
        free(pack->members[i].segments);
        for (size_t blob = 0; blob < pack->members[i].blob_count; ++blob)
            free(pack->members[i].blobs[blob]);
        free(pack->members[i].blobs);
        if (pack->members[i].has_fd)
            close(pack->members[i].fd);
    }
    free(pack);
}

static int segment_path(char *out, size_t capacity, const InstPackMember *member, const InstPackSegment *segment) {
    return payload_path(out, capacity, member->path, segment->kind, segment->ordinal);
}

#ifndef _WIN32
#define OPEN_READ_FLAGS (O_RDONLY | O_CLOEXEC)
#else
#define OPEN_READ_FLAGS (O_RDONLY | O_BINARY)
#endif

/* Reads size bytes at offset from an open file without moving a file position, so threads may read one file at once.
 * 0 on success. */
static int fd_read_at(int fd, uint64_t offset, uint8_t *out, size_t size) {
    while (size) {
#ifndef _WIN32
        ssize_t n = pread(fd, out, size, (off_t)offset);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return -1;
#else
        OVERLAPPED at;
        memset(&at, 0, sizeof at);
        at.Offset = (DWORD)(offset & 0xffffffffu);
        at.OffsetHigh = (DWORD)(offset >> 32);
        DWORD n = 0;
        if (!ReadFile((HANDLE)_get_osfhandle(fd), out, (DWORD)(size < CHUNK ? size : CHUNK), &n, &at) || !n)
            return -1;
#endif
        out += n;
        offset += (uint64_t)n;
        size -= (size_t)n;
    }
    return 0;
}

/* Reads size bytes of a file from offset, opening it for the one read. 0 on success. */
static int file_part(const char *path, size_t offset, uint8_t *out, size_t size) {
    int fd = open(path, OPEN_READ_FLAGS);
    if (fd < 0)
        return -1;
    int rc = fd_read_at(fd, offset, out, size);
    close(fd);
    return rc;
}

/* Copies size bytes of a member as it is stored, starting within it, from memory or from the files behind it. With
 * stored set the samples held as editable WAV files read as zeros, the form the member's digest is of. */
static int member_read_span(const InstPackMember *member, size_t within, uint8_t *out, size_t size, bool stored) {
    if (within > member->size || size > member->size - within)
        return -1;
    if (member->data) {
        memcpy(out, member->data + within, size);
        return 0;
    }
    if (!member->segments)
        return !size ? 0 : member->has_fd ? fd_read_at(member->fd, within, out, size)
                                           : file_part(member->path, within, out, size);
    for (size_t i = 0; i < member->segment_count && size; ++i) {
        const InstPackSegment *segment = &member->segments[i];
        if (within >= segment->start + segment->size)
            continue;
        size_t skip = within - segment->start;
        size_t part = segment->size - skip;
        if (part > size)
            part = size;
        if (segment->zero || (stored && segment->edit)) {
            memset(out, 0, part);
        } else if (segment->data) {
            memcpy(out, segment->data + skip, part);
        } else if (segment->kind) {
            char path[INST_PATH];
            if (segment_path(path, sizeof path, member, segment) || file_part(path, skip, out, part))
                return -1;
        } else {
            memcpy(out, member->index + segment->gap + skip, part);
        }
        out += part;
        within += part;
        size -= part;
    }
    return size ? -1 : 0;
}

static int member_read_raw(const InstPackMember *member, size_t within, uint8_t *out, size_t size) {
    return member_read_span(member, within, out, size, false);
}

/* What a read of a member gives: the stored bytes with the patched words over them. */
static int member_read(const InstPackMember *member, size_t within, uint8_t *out, size_t size) {
    if (member_read_raw(member, within, out, size))
        return -1;
    if (!member->patch_count)
        return 0;
    /* the first patch whose word ends after the read begins */
    size_t lo = 0, hi = member->patch_count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (member->patches[mid].at + 4 <= within)
            lo = mid + 1;
        else
            hi = mid;
    }
    for (; lo < member->patch_count && member->patches[lo].at < within + size; lo++) {
        const InstPackPatch *patch = &member->patches[lo];
        for (size_t k = 0; k < 4; k++) {
            size_t place = patch->at + k;
            if (place >= within && place < within + size)
                out[place - within] = (uint8_t)(patch->value >> (24 - 8 * k));
        }
    }
    return 0;
}

/* Brings a member's bytes into memory, for a fix up that changes them. */
static int member_resident(InstPackMember *member) {
    if (member->data)
        return 0;
    uint8_t *bytes = malloc(member->size);
    if (!bytes || member_read_raw(member, 0, bytes, member->size)) {
        free(bytes);
        return -1;
    }
    member->data = bytes;
    return 0;
}

/* The member's bytes whole, for a writer: the resident copy, or a fresh one the caller frees. */
static const uint8_t *member_bytes(const InstPackMember *member, uint8_t **owned) {
    *owned = NULL;
    if (member->data)
        return member->data;
    uint8_t *bytes = malloc(member->size);
    if (!bytes || member_read_raw(member, 0, bytes, member->size)) {
        free(bytes);
        return NULL;
    }
    *owned = bytes;
    return bytes;
}

/* The digest of a member, read through in chunks so the member never has to sit in memory whole. */
static int member_digest(const InstPackMember *member, char digest[65]) {
    uint8_t *chunk = malloc(CHUNK);
    if (!chunk)
        return -1;
    ComSHA256 state;
    Com_SHA256Begin(&state);
    int rc = 0;
    for (size_t done = 0; done < member->size && !rc;) {
        size_t part = member->size - done < CHUNK ? member->size - done : CHUNK;
        rc = member_read_span(member, done, chunk, part, true);
        Com_SHA256Update(&state, chunk, part);
        done += part;
    }
    free(chunk);
    Com_SHA256End(&state, digest);
    return rc;
}

/* A product file of exactly size bytes becomes a member read from the file. */
static int member_file(const char *path, size_t size, InstPackMember *member) {
    struct stat st;
    if (stat(path, &st) || !S_ISREG(st.st_mode) || (uint64_t)st.st_size != size || strlen(path) >= sizeof member->path)
        return -1;
    member->size = size;
    strcpy(member->path, path);
    /* Kept open when the system allows it; a member that cannot hold a descriptor opens its file for each read. */
    member->fd = open(path, OPEN_READ_FLAGS);
    member->has_fd = member->fd >= 0;
    return 0;
}

/* A texture's PNG file read back into the bytes the cartridge holds: the pixels, then the palette. NULL when the file
 * is missing, damaged or not the texture's shape. */
static uint8_t *decode_texture(const InstPackMember *member, const InstPayload *image, size_t ordinal) {
    char path[INST_PATH];
    if (payload_path(path, sizeof path, member->path, image->kind, ordinal))
        return NULL;
    size_t size, limit = (size_t)image->width * image->height * 4 + 2 * (size_t)image->height + 65536;
    uint8_t *png = read_all(path, limit, &size);
    if (!png)
        return NULL;
    uint8_t *bytes = malloc(image->size + 2 * (size_t)image->colors + 1);
    int bad = !bytes || inst_texture_decode(image->bits, image->width, image->height, image->colors, png, size, bytes,
                                            image->colors ? bytes + image->size : NULL);
    free(png);
    if (bad) {
        free(bytes);
        return NULL;
    }
    return bytes;
}

/* The bytes of a song (its header words, then its sequence) from the song's MIDI and JSON files, or from its raw file
 * when the converter had to leave it. The song keeps the room the tables give it. */
static int load_song(const InstPackMember *member, const InstPayload *song, size_t ordinal, uint8_t **out) {
    char path[INST_PATH], meta[INST_PATH];
    size_t size, room = song->size - INST_SONG_HEADER_BYTES;
    uint8_t *bytes = malloc(song->size);
    if (!bytes)
        return -1;
    if (payload_path(path, sizeof path, member->path, song->kind, ordinal) ||
        payload_path_as(meta, sizeof meta, member->path, song->kind, ordinal, "json"))
        goto fail;
    uint8_t *mid = read_all(path, MIDI_LIMIT, &size);
    if (mid) {
        size_t json_size;
        char *json = (char *)read_all(meta, MIDI_LIMIT, &json_size);
        int bad = !json || inst_song_json_read(json, json_size, bytes) ||
                  inst_midi_read(mid, size, room, bytes + INST_SONG_HEADER_BYTES);
        free(json);
        free(mid);
        if (bad)
            goto fail;
    } else {
        uint8_t *raw = payload_path_as(path, sizeof path, member->path, song->kind, ordinal, "bin")
                           ? NULL
                           : read_all(path, song->size, &size);
        if (!raw || size != song->size) {
            free(raw);
            goto fail;
        }
        memcpy(bytes, raw, size);
        free(raw);
    }
    *out = bytes;
    return 0;
fail:
    free(bytes);
    return -1;
}

/* A media slice becomes a member of the gaps in its tables file and the payload files between them. */
static int member_media(const char *dir, const InstPackSlice *slice, InstPackMember *member,
                        const InstWorldDesc *world) {
    char index_path[INST_PATH];
    size_t voided = 0;
    if (join(member->path, sizeof member->path, dir, media_dir(slice)) ||
        join(index_path, sizeof index_path, member->path, INST_TABLES_FILE))
        return -1;
    InstKinds kinds = {0};
    size_t available = slice->size, count = 0, pos = 0, used = 0;
    member->index = read_all(index_path, available, &available);
    if (!member->index)
        return -1;
    InstPayload *list = inst_payloads(slice, member->index, available, &count);
    if (!list) {
        errno = EINVAL;
        return -1;
    }
    member->segments = calloc(2 * count + 1, sizeof *member->segments);
    member->blobs = calloc(count + 1, sizeof *member->blobs);
    size_t *ordinals = calloc(count + 1, sizeof *ordinals);
    uint8_t **decoded = calloc(count + 1, sizeof *decoded); /* by the image's place in the list, not owned */
    int result = -1;
    /* the numbers of the files come first: a palette is met before or after its image, and the file is the image's */
    for (size_t i = 0; ordinals && i < count; ++i)
        if (strcmp(list[i].kind, "image_palette"))
            ordinals[i] = next_ordinal(&kinds, list[i].kind);
    for (size_t i = 0; member->segments && member->blobs && ordinals && decoded && i <= count; ++i) {
        size_t next = i == count ? slice->size : list[i].start;
        size_t gap = next - pos;
        if (next < pos || gap > available - used)
            goto done;
        if (gap) {
            member->segments[member->segment_count++] = (InstPackSegment){pos, gap, used, NULL, 0, NULL, false, false};
            used += gap;
        }
        if (i == count)
            break;
        bool image = !strcmp(list[i].kind, "image"), palette = !strcmp(list[i].kind, "image_palette");
        if (image || palette) {
            /* one PNG file holds both halves of a texture: it is decoded once, whichever half is met first */
            size_t owner = image ? i : list[i].partner;
            if (!decoded[owner]) {
                decoded[owner] = decode_texture(member, &list[owner], ordinals[owner]);
                if (!decoded[owner])
                    goto done;
                member->blobs[member->blob_count++] = decoded[owner];
            }
            const uint8_t *bytes = image ? decoded[owner] : decoded[owner] + list[owner].size;
            member->segments[member->segment_count++] =
                (InstPackSegment){next, list[i].size, 0, list[i].kind, ordinals[owner], bytes, false, false};
        } else if (world_converted(world, list[i].kind, next, list[i].size)) {
            /* a texture or sprite the descriptor holds as PNG files: the world reads zeros there */
            member->segments[member->segment_count++] = (InstPackSegment){.start = next, .size = list[i].size, .zero = true};
            voided++;
        } else if (!strcmp(list[i].kind, "sequence")) {
            InstPackSegment payload = {.start = next, .size = list[i].size, .kind = list[i].kind,
                                       .ordinal = ordinals[i], .edit = true};
            uint8_t *song;
            if (ordinals[i] == (size_t)-1 || load_song(member, &list[i], ordinals[i], &song))
                goto done;
            member->blobs[member->blob_count++] = song;
            payload.data = song;
            member->segments[member->segment_count++] = payload;
        } else if (!strcmp(list[i].kind, "adpcm")) {
            /* the sample is the WAV file's, encoded again to the frames the tables give it room for */
            int16_t book[INST_WAV_BOOK_HALVES];
            int np;
            char path[INST_PATH];
            size_t wav_size;
            InstPackSegment payload = {.start = next, .size = list[i].size, .kind = list[i].kind,
                                       .ordinal = ordinals[i], .edit = true};
            if (ordinals[i] == (size_t)-1 || segment_path(path, sizeof path, member, &payload) ||
                inst_payload_book(member->index, available, &list[i], book, &np))
                goto done;
            uint8_t *wav = read_all(path, WAV_LIMIT, &wav_size);
            uint8_t *frames = malloc(list[i].size);
            if (!wav || !frames || inst_wav_read(wav, wav_size, list[i].size / INST_WAV_FRAME_BYTES, book, np, frames)) {
                free(wav);
                free(frames);
                goto done;
            }
            free(wav);
            member->blobs[member->blob_count++] = frames;
            payload.data = frames;
            member->segments[member->segment_count++] = payload;
        } else {
            struct stat st;
            if (ordinals[i] == (size_t)-1)
                goto done;
            InstPackSegment payload = {next, list[i].size, 0, list[i].kind, ordinals[i], NULL, false, false};
            char path[INST_PATH];
            if (segment_path(path, sizeof path, member, &payload) || stat(path, &st) || !S_ISREG(st.st_mode) ||
                (uint64_t)st.st_size != list[i].size)
                goto done;
            member->segments[member->segment_count++] = payload;
        }
        pos = next + list[i].size;
    }
    /* every entry the descriptor holds is a payload of the tables, else the descriptor does not belong to them */
    if (used == available && voided == (world ? world->sprite_count : 0))
        result = 0;
done:
    free(ordinals);
    free(decoded);
    free(list);
    member->size = slice->size;
    return result;
}

/* ---- the overlay: the unpacked blocks of the world's converted entries, decoded from their PNG files ---- */

typedef struct {
    uint8_t *data;
    size_t size, capacity;
} Overlay;

/* Appends a block, padded with zeros to a multiple of 8, and says where it starts. */
static int overlay_append(Overlay *o, const uint8_t *block, size_t size, size_t limit, size_t *at) {
    size_t padded = (size + 7) & ~(size_t)7;
    if (padded > limit || o->size > limit - padded)
        return -1;
    if (o->size + padded > o->capacity) {
        size_t capacity = o->capacity ? 2 * o->capacity : (size_t)1 << 20;
        while (capacity < o->size + padded)
            capacity *= 2;
        uint8_t *grown = realloc(o->data, capacity);
        if (!grown)
            return -1;
        o->data = grown;
        o->capacity = capacity;
    }
    memcpy(o->data + o->size, block, size);
    memset(o->data + o->size + size, 0, padded - size);
    *at = o->size;
    o->size += padded;
    return 0;
}

static void world_files_release(InstWorldFile *file, size_t count) {
    for (size_t i = 0; file && i < count; i++)
        free(file[i].data);
    free(file);
}

/* The unpacked bundle of one descriptor sprite, read back from the PNG files of its folder. */
static int decode_entry(const char *top, const InstWorldEntry *e, uint8_t **block, size_t *size) {
    char entry[INST_PATH], path[INST_PATH];
    const bool slideshow = is_whoosh(e->id);
    InstSlideshow show = {0};
    size_t frames = strlen(e->tags);
    InstWorldFile *file = NULL;
    uint8_t *tags = NULL;
    int rc = -1;
    if (entry_dir(entry, sizeof entry, top, e->index, e->id))
        return -1;
    /* a slideshow folder holds as many frames as it has files: an edited pack may hold more or fewer than the stock ones */
    if (slideshow) {
        if (inst_slideshow_scan(entry, &show))
            return -1;
        frames = show.count;
    }
    if (!frames || frames > 4096 || !e->tags[0])
        goto done;
    file = calloc(frames, sizeof *file);
    if (!file)
        goto done;
    for (size_t k = 0; k < frames; k++) {
        if (slideshow ? join(path, sizeof path, entry, show.name[k]) : entry_file(path, sizeof path, entry, false, k))
            goto done;
        file[k].data = read_all(path, WORLD_PNG_LIMIT, &file[k].size);
        if (!file[k].data)
            goto done;
    }
    tags = malloc(frames);
    if (!tags)
        goto done;
    const size_t stock = strlen(e->tags);
    for (size_t k = 0; k < frames; k++) /* a frame past the stock ones has the kind of the last stock frame */
        tags[k] = (uint8_t)(e->tags[k < stock ? k : stock - 1] - '0');
    InstWorldSpriteFiles in = {.id = (uint16_t)e->id, .frames = frames, .tags = tags, .file = file};
    rc = inst_world_sprite_import(&in, block, size);
done:
    free(tags);
    world_files_release(file, frames);
    inst_slideshow_free(&show);
    return rc;
}

/* Decodes every converted sprite into the overlay member and lays the directory patches of the world member. The
 * overlay is not checked against anything: an edited PNG is what the game gets. The world textures are no part of it:
 * the world member keeps their bytes, and the native renderer loads their PNG files (INST_WORLD_TEXTURE_DIR). */
static int build_overlay(InstPack *pack, const char *dir, size_t world_index, const InstWorldDesc *w) {
    InstPackMember *world = &pack->members[world_index];
    const struct {
        unsigned group;
        const InstWorldEntry *list;
        size_t count;
    } groups[] = {{INST_WORLD_GROUP_SPRITES, w->sprites, w->sprite_count}};
    const size_t entries = w->sprite_count;
    Overlay o = {0};
    InstPackPatch *patches = NULL;
    InstWorldRange *ranges = calloc(entries ? entries : 1, sizeof *ranges);
    size_t patch_count = 0, range_count = 0, limit = INST_ROM_LIMIT - w->overlay;
    uint8_t root[4 * (INST_WORLD_GROUP_SPRITES + 3)], *words = NULL;
    int result = -1;
    if (!ranges || w->overlay > INST_ROM_LIMIT || member_read_raw(world, 0, root, sizeof root))
        goto done;
    for (size_t g = 0; g < sizeof groups / sizeof groups[0]; g++) {
        if (!groups[g].count)
            continue;
        uint8_t head[4];
        size_t gs = be32(root + 4 * (groups[g].group + 1)), n = 0;
        char textures[INST_PATH];
        if (gs > world->size || world->size - gs < 8 || member_read_raw(world, gs, head, 4) ||
            (n = be32(head)) == 0 || n > (world->size - gs - 8) / 4 || join(textures, sizeof textures, dir, "textures"))
            goto done;
        free(words);
        words = malloc(4 * (n + 1));
        InstPackPatch *more = realloc(patches, (patch_count + n + 1) * sizeof *patches);
        if (!words || !more)
            goto done;
        patches = more;
        if (member_read_raw(world, gs + 4, words, 4 * (n + 1)))
            goto done;
        const uint32_t origin = (uint32_t)(world->offset + gs);
        size_t used = 0;
        for (size_t i = 0; i < n; i++) {
            size_t a = be32(words + 4 * i), b = be32(words + 4 * i + 4);
            uint32_t value = (uint32_t)(w->overlay + o.size) - origin;
            if (a > b)
                goto done;
            if (used < groups[g].count && groups[g].list[used].index == i) {
                const InstWorldEntry *e = &groups[g].list[used++];
                uint8_t *block;
                size_t block_size, at;
                if (gs + a != e->start || b - a != e->size ||
                    decode_entry(textures, e, &block, &block_size))
                    goto done;
                int bad = overlay_append(&o, block, block_size, limit, &at);
                free(block);
                if (bad)
                    goto done;
                value = (uint32_t)(w->overlay + at) - origin;
                ranges[range_count++] = (InstWorldRange){.group = groups[g].group,
                                                          .rom = (uint32_t)(world->offset + e->start),
                                                          .bytes = e->size,
                                                          .lo = (uint32_t)(w->overlay + at),
                                                          .hi = (uint32_t)(w->overlay + at + block_size)};
            } else if (a != b) {
                goto done; /* a group is converted whole: what is not in the descriptor is empty */
            }
            patches[patch_count++] = (InstPackPatch){gs + 4 + 4 * i, value};
        }
        if (used != groups[g].count)
            goto done;
        patches[patch_count++] = (InstPackPatch){gs + 4 + 4 * n, (uint32_t)(w->overlay + o.size) - origin};
    }
    for (size_t i = 1; i < patch_count; i++)
        if (patches[i].at <= patches[i - 1].at)
            goto done;
    if (!o.size)
        goto done;
    for (size_t j = 0; j < pack->count; j++) {
        const InstPackMember *other = &pack->members[j];
        if (w->overlay < other->offset + other->size && other->offset < w->overlay + o.size)
            goto done;
    }
    {
        InstPackMember *member = &pack->members[pack->count++];
        member->offset = w->overlay;
        member->size = o.size;
        member->data = o.data;
    }
    world->patches = patches;
    world->patch_count = patch_count;
    pack->ranges = ranges;
    pack->range_count = range_count;
    pack->overlay_bytes = o.size;
    o.data = NULL;
    patches = NULL;
    ranges = NULL;
    result = 0;
done:
    free(words);
    free(o.data);
    free(patches);
    free(ranges);
    return result;
}

static InstPack *open_slices(const char *dir, const InstPackSlice *layout,
                             const InstFile *files, size_t count, bool split, const InstWorldDesc *world) {
    if (!count || count > INST_MAX_FILES)
        return NULL;
    InstPack *pack = calloc(1, sizeof *pack);
    size_t world_index = (size_t)-1;
    if (!pack)
        return NULL;
    pack->count = count;
    pack->file_count = count;
    pack->split = split;
    if (snprintf(pack->dir, sizeof pack->dir, "%s", dir) >= (int)sizeof pack->dir) {
        free(pack);
        return NULL;
    }
    for (size_t i = 0; i < count; ++i) {
        const InstPackSlice *slice = &layout[i];
        InstPackMember *member = &pack->members[i];
        char path[INST_PATH], digest[65];
        if (!inst_safe_path(slice->name) || strchr(slice->name, '/') ||
            strcmp(slice->name, files[i].path) || slice->size != files[i].size ||
            !slice->size || slice->offset > INST_ROM_LIMIT ||
            slice->size > INST_ROM_LIMIT - slice->offset ||
            join(path, sizeof path, dir, slice->name))
            goto fail;
        member->offset = slice->offset;
        const bool is_world = !strcmp(slice->name, "world");
        if (split && media_dir(slice)) {
            if (member_media(dir, slice, member, is_world ? world : NULL))
                goto fail;
        } else if (member_file(path, slice->size, member)) {
            goto fail;
        }
        if (is_world)
            world_index = i;
        if (member->size != slice->size || member_digest(member, digest) || strcmp(digest, files[i].sha256))
            goto fail;
        for (size_t j = 0; j < i; ++j) {
            const InstPackMember *other = &pack->members[j];
            if (member->offset < other->offset + other->size &&
                other->offset < member->offset + member->size)
                goto fail;
        }
    }
    /* The overlay and the directory patches come after the digest check: the digest is of the stored world. */
    if (world && world->sprite_count &&
        (!split || world_index == (size_t)-1 || build_overlay(pack, dir, world_index, world)))
        goto fail;
    return pack;
fail:
    inst_pack_close(pack);
    return NULL;
}

InstPack *inst_pack_open(const char *dir, const InstPackSlice *layout,
                         const InstFile *files, size_t count) {
    return open_slices(dir, layout, files, count, false, NULL);
}

/* The Android APK transport copies flat manifest members. Desktop installs
 * can use the individual files directly from the program folder. */
#ifdef __ANDROID__
static const bool split_media = false;
#else
static const bool split_media = true;
#endif

bool inst_pack_current(const InstPack *pack) {
    return pack->split == split_media;
}

static const InstPackMember *pack_member(const InstPack *pack, size_t offset) {
    for (size_t i = 0; i < pack->count; ++i) {
        const InstPackMember *member = &pack->members[i];
        if (offset >= member->offset && offset - member->offset < member->size)
            return member;
    }
    return NULL;
}

int inst_pack_read(const InstPack *pack, size_t offset, void *out, size_t size) {
    if (!pack || offset > INST_ROM_LIMIT || size > INST_ROM_LIMIT - offset)
        return -1;
    const size_t end = offset + size;
    for (size_t pos = offset; pos < end;) {
        const InstPackMember *member = pack_member(pack, pos);
        if (!member)
            return -1;
        pos = member->offset + member->size;
    }
    uint8_t *dest = out;
    while (offset < end) {
        const InstPackMember *member = pack_member(pack, offset);
        const size_t within = offset - member->offset;
        size_t part = member->size - within;
        if (part > end - offset)
            part = end - offset;
        if (member_read(member, within, dest, part))
            return -1;
        dest += part;
        offset += part;
    }
    return 0;
}

/* The ranges are the files of pack.json: the overlay member, which sits after the cartridge's end, has none. */
bool inst_pack_range(const InstPack *pack, size_t index, size_t *offset, size_t *size) {
    if (index >= pack->file_count)
        return false;
    *offset = pack->members[index].offset;
    *size = pack->members[index].size;
    return true;
}

size_t inst_pack_world_ranges(const InstPack *pack, InstWorldRange *out, size_t capacity) {
    for (size_t i = 0; out && i < pack->range_count && i < capacity; i++)
        out[i] = pack->ranges[i];
    return pack->range_count;
}

const char *inst_pack_world_pristine(const InstPack *pack) {
    return pack->manifest.world ? pack->manifest.world->pristine : NULL;
}

size_t inst_pack_overlay_bytes(const InstPack *pack) {
    return pack->overlay_bytes;
}

const char *inst_pack_dir(const InstPack *pack) {
    return pack ? pack->dir : NULL;
}

/* US v1.1 offsets from decomp 49455eea config.toml and the port manifest.
 * The boot product includes the exact IPL3 copy. The two debug regions and
 * the terminal fill begin at 0x101000, 0x1c0860 and 0x7a0ae8 respectively. */
static const InstPackSlice us_rev1_layout[] = {
    {"boot", 0, 0x101000},
    {"frontend-overlay", 0x16e000, 0x1c0860 - 0x16e000},
    {"graphics", 0x200000, 0x28b244 - 0x200000},
    {"audio", 0x28b244, 0x50f768 - 0x28b244},
    {"world", 0x50f768, 0x7a0ae8 - 0x50f768},
};
static const InstPackSlice de_layout[] = {
    {"boot", 0, 0x101000},
    {"frontend-overlay", 0x16e000, 0x52860},
    {"graphics", 0x200000, 0x28bb00 - 0x200000},
    {"audio", 0x28bb00, 0x510024 - 0x28bb00},
    {"world", 0x510024, 0x79e97c - 0x510024},
};
static const InstPackSlice eu_layout[] = {
    {"boot", 0, 0x101000},
    {"frontend-overlay", 0x16e000, 0x52bf0},
    {"graphics", 0x200000, 0x28b244 - 0x200000},
    {"audio", 0x28b244, 0x50f768 - 0x28b244},
    {"world", 0x50f768, 0x7a0b00 - 0x50f768},
};
static const InstPackSlice eu_x_layout[] = {
    {"boot", 0, 0x101000},
    {"frontend-overlay", 0x16e000, 0x52f5c},
    {"graphics", 0x200000, 0x290384 - 0x200000},
    {"audio", 0x290384, 0x5148a8 - 0x290384},
    {"world", 0x5148a8, 0x7a5c30 - 0x5148a8},
};
typedef struct {
    size_t target, source, bytes;
} InitializerCopy;

static const InitializerCopy us_initializers[] = {
#include "inst_us_trial.inc"
};
static const InitializerCopy de_initializers[] = {
#include "inst_de_trial.inc"
};
static const InitializerCopy eu_initializers[] = {
#include "inst_eu_trial.inc"
};
static const InitializerCopy eu_x_initializers[] = {
#include "inst_eu_x_trial.inc"
};

typedef struct {
    size_t record;
    uint16_t page, from, to, kind;
} WidgetIdMap;

static const WidgetIdMap de_widgets[] = {
#include "inst_de_widgets.inc"
};
static const WidgetIdMap eu_x_widgets[] = {
#include "inst_eu_x_widgets.inc"
};

typedef struct {
    const char *cart;
    size_t directory, data, end;
    const WidgetIdMap *widgets;
    size_t count;
} MenuArchiveLayout;

static const MenuArchiveLayout de_menu = {
    "de", 0x203b8c, 0x203d3c, 0x23bca0, de_widgets, sizeof de_widgets / sizeof de_widgets[0],
};
static const MenuArchiveLayout eu_menu = {"eu", 0x203898, 0x203a48, 0x23bc3c, NULL, 0};
static const MenuArchiveLayout eu_x_menu = {
    "eu-x", 0x2071a4, 0x207354, 0x240524, eu_x_widgets, sizeof eu_x_widgets / sizeof eu_x_widgets[0],
};

static uint16_t widget_word(const uint8_t *data) {
    return (uint16_t)((uint16_t)data[0] << 8 | data[1]);
}

static uint32_t widget_dword(const uint8_t *data) {
    return (uint32_t)widget_word(data) << 16 | widget_word(data + 2);
}

static bool map_menu_widgets(uint8_t *image, size_t bytes, const MenuArchiveLayout *layout) {
    enum { PAGE_COUNT = 36 };
    if (bytes < layout->end)
        return false;
    size_t starts[PAGE_COUNT], ends[PAGE_COUNT];
    size_t next = layout->data;
    for (size_t page = 0; page < PAGE_COUNT; page++) {
        const uint8_t *entry = image + layout->directory + page * 12;
        const size_t offset = widget_dword(entry), size = widget_dword(entry + 4);
        if (offset != next - layout->data || !size || size > layout->end - next) {
            fprintf(stderr, "installer: %s page %zu has invalid archive bounds\n", layout->cart, page);
            return false;
        }
        starts[page] = next;
        next += size;
        ends[page] = next;
    }
    if (next != layout->end)
        return false;
    for (size_t i = 0; i < layout->count; i++) {
        const WidgetIdMap *widget = &layout->widgets[i];
        if (widget->page >= PAGE_COUNT || widget->record < starts[widget->page] ||
            widget->record > ends[widget->page] || 16 > ends[widget->page] - widget->record ||
            widget_word(image + widget->record + 12) != widget->from ||
            widget_word(image + widget->record + 14) != widget->kind) {
            fprintf(stderr, "installer: %s page %u widget %u at 0x%zx has a different layout\n",
                    layout->cart, (unsigned)widget->page, (unsigned)widget->from, widget->record);
            return false;
        }
    }
    for (size_t i = 0; i < layout->count; i++) {
        const WidgetIdMap *widget = &layout->widgets[i];
        uint8_t *id = image + widget->record + 12;
        id[0] = (uint8_t)(widget->to >> 8);
        id[1] = (uint8_t)widget->to;
    }
    return true;
}

#ifdef RAGE_INSTALL_TEST
bool inst_test_map_de_widgets(uint8_t *image, size_t bytes) {
    return map_menu_widgets(image, bytes, &de_menu);
}

bool inst_test_map_eu_widgets(uint8_t *image, size_t bytes) {
    return map_menu_widgets(image, bytes, &eu_menu);
}

bool inst_test_map_eu_x_widgets(uint8_t *image, size_t bytes) {
    return map_menu_widgets(image, bytes, &eu_x_menu);
}
#endif

typedef struct {
    const char *cart;
    const char *version;
    const InstPackSlice *layout;
    size_t count;
    const InitializerCopy *initializers;
    size_t initializer_count;
    size_t overlay_source, overlay_source_size;
    int32_t collision_pointer_delta;
    const MenuArchiveLayout *menu;
    bool world_images; /* the world's textures and sprites may be held as PNG files (the boot has facts for this cart) */
} RageWarsPackRecipe;

static const RageWarsPackRecipe ragewars_recipes[] = {
    {.cart = "us-rev1", .version = "ragewars-us-rev1-pack-2", .layout = us_rev1_layout,
     .count = sizeof us_rev1_layout / sizeof us_rev1_layout[0], .world_images = true},
    {.cart = "us", .version = "ragewars-us-private-trial-1", .layout = us_rev1_layout,
     .count = sizeof us_rev1_layout / sizeof us_rev1_layout[0], .initializers = us_initializers,
     .initializer_count = sizeof us_initializers / sizeof us_initializers[0],
     .overlay_source = 0x164000, .overlay_source_size = 0x51a50, .collision_pointer_delta = 0x6000},
    {.cart = "de", .version = "ragewars-de-private-trial-1", .layout = de_layout,
     .count = sizeof de_layout / sizeof de_layout[0], .initializers = de_initializers,
     .initializer_count = sizeof de_initializers / sizeof de_initializers[0],
     .overlay_source = 0x166000, .overlay_source_size = 0x518d0, .collision_pointer_delta = 0x4000,
     .menu = &de_menu},
    {.cart = "eu", .version = "ragewars-eu-private-trial-1", .layout = eu_layout,
     .count = sizeof eu_layout / sizeof eu_layout[0], .initializers = eu_initializers,
     .initializer_count = sizeof eu_initializers / sizeof eu_initializers[0],
     .overlay_source = 0x176000, .overlay_source_size = 0x52bf0, .collision_pointer_delta = -0xc000,
     .menu = &eu_menu},
    {.cart = "eu-x", .version = "ragewars-eu-x-private-trial-1", .layout = eu_x_layout,
     .count = sizeof eu_x_layout / sizeof eu_x_layout[0], .initializers = eu_x_initializers,
     .initializer_count = sizeof eu_x_initializers / sizeof eu_x_initializers[0],
     .overlay_source = 0xf0000, .overlay_source_size = 0x52f5c, .collision_pointer_delta = -0x6000,
     .menu = &eu_x_menu},
};

static const RageWarsPackRecipe *ragewars_recipe(const char *cart) {
    for (size_t i = 0; i < sizeof ragewars_recipes / sizeof ragewars_recipes[0]; i++) {
        if (!strcmp(cart, ragewars_recipes[i].cart))
            return &ragewars_recipes[i];
    }
    return NULL;
}

static bool map_weapon_fields(uint8_t *image, const uint8_t *source, size_t bytes,
                              size_t source_records) {
    enum {
        target_records = 0x0d08ec, record_count = 22, stride = 0x60,
        charge = 0x18, end_links = 0x38, untyped_link_records = 3,
    };
    const size_t span = record_count * stride;
    if (source_records > bytes || span > bytes - source_records ||
        target_records > bytes || span > bytes - target_records)
        return false;
    /* Non-rev1 cartridges preserve the rev1 weapon record order. The first three
     * records also need the zeroed class and AI links absent from the native
     * resident image. These spans hold identical words across the verified carts. */
    for (size_t i = 0; i < record_count; ++i) {
        const size_t offset = i * stride + charge;
        const size_t count = i < untyped_link_records ? end_links - charge : sizeof(uint32_t);
        memcpy(image + target_records + offset, source + source_records + offset, count);
    }
    return true;
}

static bool map_us_weapon_fields(uint8_t *image, const uint8_t *source, size_t bytes) {
    return map_weapon_fields(image, source, bytes, 0x0cb5bc);
}

static bool map_eu_x_weapon_fields(uint8_t *image, const uint8_t *source, size_t bytes) {
    return map_weapon_fields(image, source, bytes, 0x0ccc5c);
}

static bool map_eu_x_catalogue_fields(uint8_t *image, const uint8_t *source, size_t bytes) {
    static const struct {
        size_t source, target, count, stride, id_words;
    } tables[] = {
        /* g_ResultsRefreshtrialcataloguewidgetsWords1 (36 x 7 words, word 0 is a widget id) */
        {0x0eca94, 0x0e5294, 36, 28, 1},
        /* g_arenaCompatibilityTable (64 x 3 words, all 3 words are widget ids) */
        {0x0ece84, 0x0e5684, 64, 12, 3},
        /* g_catalogueArenaRecordWords (40 x 4 words, words 0 and 1 are widget ids or -1) */
        {0x0ed364, 0x0e5b64, 40, 16, 2},
    };
    const uint32_t id_shift = 4u, sentinel = 0xffffffffu;
    for (size_t t = 0; t < sizeof tables / sizeof tables[0]; ++t) {
        const size_t span = tables[t].count * tables[t].stride;
        if (tables[t].source > bytes || span > bytes - tables[t].source ||
            tables[t].target > bytes || span > bytes - tables[t].target)
            return false;
        for (size_t i = 0; i < tables[t].count; ++i) {
            const uint8_t *row = source + tables[t].source + i * tables[t].stride;
            for (size_t w = 0; w < tables[t].id_words; ++w) {
                const uint32_t value = widget_dword(row + w * 4);
                if (value != sentinel && value < id_shift)
                    return false;
            }
        }
    }
    for (size_t t = 0; t < sizeof tables / sizeof tables[0]; ++t) {
        for (size_t i = 0; i < tables[t].count; ++i) {
            const uint8_t *src = source + tables[t].source + i * tables[t].stride;
            uint8_t *dst = image + tables[t].target + i * tables[t].stride;
            memcpy(dst, src, tables[t].stride);
            for (size_t w = 0; w < tables[t].id_words; ++w) {
                uint32_t value = widget_dword(src + w * 4);
                if (value != sentinel) {
                    value -= id_shift;
                    dst[w * 4] = (uint8_t)(value >> 24);
                    dst[w * 4 + 1] = (uint8_t)(value >> 16);
                    dst[w * 4 + 2] = (uint8_t)(value >> 8);
                    dst[w * 4 + 3] = (uint8_t)value;
                }
            }
        }
    }
    return true;
}

#ifdef RAGE_INSTALL_TEST
bool inst_test_map_us_weapon_fields(uint8_t *image, size_t bytes) {
    return map_us_weapon_fields(image, image, bytes);
}

bool inst_test_map_eu_x_weapon_fields(uint8_t *image, size_t bytes) {
    return map_eu_x_weapon_fields(image, image, bytes);
}

bool inst_test_map_eu_x_catalogue_fields(uint8_t *image, size_t bytes) {
    return map_eu_x_catalogue_fields(image, image, bytes);
}
#endif

static uint8_t *normalize_initializers(const InstRom *rom, const RageWarsPackRecipe *recipe) {
    enum { overlay_target = 0x16e000, collision_target = 0x1b94a0, collision_bytes = 1440 };
    const size_t overlay_size = recipe->layout[1].size;
    if (rom->size != 0x800000 || recipe->overlay_source > rom->size ||
        recipe->overlay_source_size > rom->size - recipe->overlay_source ||
        recipe->overlay_source_size > overlay_size) {
        errno = EINVAL;
        return NULL;
    }
    uint8_t *image = malloc(rom->size);
    if (!image)
        return NULL;
    memcpy(image, rom->bytes, rom->size);
    memset(image + overlay_target, 0, overlay_size);
    memcpy(image + overlay_target, rom->bytes + recipe->overlay_source, recipe->overlay_source_size);
    for (size_t i = 0; i < recipe->initializer_count; i++) {
        const InitializerCopy *row = &recipe->initializers[i];
        if (row->source > rom->size || row->bytes > rom->size - row->source ||
            row->target > rom->size || row->bytes > rom->size - row->target) {
            free(image);
            errno = EINVAL;
            return NULL;
        }
        memcpy(image + row->target, rom->bytes + row->source, row->bytes);
    }
    if (!strcmp(recipe->cart, "us") && !map_us_weapon_fields(image, rom->bytes, rom->size)) {
        free(image);
        errno = EINVAL;
        return NULL;
    }
    if (!strcmp(recipe->cart, "eu-x") &&
        (!map_eu_x_weapon_fields(image, rom->bytes, rom->size) ||
         !map_eu_x_catalogue_fields(image, rom->bytes, rom->size))) {
        free(image);
        errno = EINVAL;
        return NULL;
    }
    for (size_t offset = 0; offset < collision_bytes; offset += 40) {
        uint8_t *field = image + collision_target + offset;
        uint32_t value = ((uint32_t)field[0] << 24) | ((uint32_t)field[1] << 16) |
                         ((uint32_t)field[2] << 8) | field[3];
        if (value) {
            value += (uint32_t)recipe->collision_pointer_delta;
            field[0] = value >> 24;
            field[1] = value >> 16;
            field[2] = value >> 8;
            field[3] = value;
        }
    }
    char digest[65];
    Com_SHA256(image + collision_target, collision_bytes, digest);
    if (strcmp(digest, "71a44544c4112713cadc86ab5eb595b9f24ef1eaeade6c44ea692d0481bb7154")) {
        free(image);
        errno = EINVAL;
        return NULL;
    }
    if (recipe->menu && !map_menu_widgets(image, rom->size, recipe->menu)) {
        free(image);
        errno = EINVAL;
        return NULL;
    }
    return image;
}

static int write_manifest(const char *dir, const InstManifest *m);

int inst_ragewars_pack_stage(const InstGame *game, const InstRom *rom, const char *stage) {
    const RageWarsPackRecipe *recipe = rom->dump ? ragewars_recipe(rom->dump->id) : NULL;
    const InstDump *dump = recipe ? inst_dump_by_id(game, recipe->cart) : NULL;
    if (!dump || rom->dump != dump || strcmp(rom->sha256, dump->sha256)) {
        errno = EINVAL;
        return -1;
    }
    InstManifest manifest = {.format = INST_FORMAT, .file_count = recipe->count};
    snprintf(manifest.game, sizeof manifest.game, "%s", game->game);
    snprintf(manifest.dump, sizeof manifest.dump, "%s", dump->id);
    snprintf(manifest.dump_sha256, sizeof manifest.dump_sha256, "%s", dump->sha256);
    snprintf(manifest.source_order, sizeof manifest.source_order, "%s", inst_order_name(rom->order));
    snprintf(manifest.extracted, sizeof manifest.extracted, "%s%s", recipe->version, split_media ? "-media" : "");
    InstRom normalized = *rom;
    if (recipe->initializer_count) {
        normalized.bytes = normalize_initializers(rom, recipe);
        if (!normalized.bytes)
            return -1;
    }
    const int extracted = extract_slices(&normalized, stage, recipe->layout, recipe->count, manifest.files, split_media,
                                         recipe->world_images, &manifest.world);
    if (normalized.bytes != rom->bytes)
        free(normalized.bytes);
    const int written = extracted ? -1 : write_manifest(stage, &manifest);
    inst_manifest_release(&manifest);
    return written;
}

InstPack *inst_ragewars_pack_open(const InstGame *game, const char *dir) {
    char path[INST_PATH];
    if (join(path, sizeof path, dir, INST_PACK_FILE))
        return NULL;
    size_t bytes;
    uint8_t *text = read_all(path, INST_MANIFEST_LIMIT, &bytes);
    if (!text)
        return NULL;
    InstManifest manifest;
    int bad = memchr(text, 0, bytes) || inst_manifest_parse((char *)text, &manifest);
    free(text);
    if (bad)
        return NULL;
    if (manifest.format != INST_FORMAT || strcmp(manifest.game, game->game)) {
        inst_manifest_release(&manifest);
        return NULL;
    }
    const RageWarsPackRecipe *recipe = ragewars_recipe(manifest.dump);
    const InstDump *dump = recipe ? inst_dump_by_id(game, recipe->cart) : NULL;
    /* the overlay is no file of the list: the descriptor stands for it */
    if (!dump || strcmp(manifest.dump_sha256, dump->sha256) || manifest.file_count != recipe->count ||
        (manifest.world && !recipe->world_images)) {
        inst_manifest_release(&manifest);
        return NULL;
    }
    char current[sizeof manifest.extracted];
    snprintf(current, sizeof current, "%s-media", recipe->version);
    bool split = !strcmp(manifest.extracted, current);
    if ((!split && strcmp(manifest.extracted, recipe->version)) || (!split && manifest.world)) {
        inst_manifest_release(&manifest);
        return NULL;
    }
    InstPack *pack = open_slices(dir, recipe->layout, manifest.files, manifest.file_count, split, manifest.world);
    if (pack) {
        pack->manifest = manifest; /* the pack owns the descriptor now */
        manifest.world = NULL;
    }
    inst_manifest_release(&manifest);
    if (pack && !strcmp(recipe->cart, "us")) {
        InstPackMember *boot = &pack->members[0];
        /* Existing packs retain the original US fields in their boot product.
         * Apply their mapping in memory after verifying the on-disk digest. */
        if (member_resident(boot) || !map_us_weapon_fields(boot->data, boot->data, boot->size)) {
            inst_pack_close(pack);
            return NULL;
        }
    }
    if (pack && !strcmp(recipe->cart, "eu-x")) {
        InstPackMember *boot = &pack->members[0];
        /* Existing packs retain the original EU-X catalogue tables in their boot product.
         * Apply their widget-id shift in memory after verifying the on-disk digest. */
        if (member_resident(boot) || !map_eu_x_catalogue_fields(boot->data, boot->data, boot->size)) {
            inst_pack_close(pack);
            return NULL;
        }
    }
    if (pack)
        pack->dump = dump;
    return pack;
}

const InstDump *inst_ragewars_pack_dump(const InstPack *pack) {
    return pack->dump;
}

bool inst_ragewars_pack_supported(const InstDump *dump) {
    return dump && ragewars_recipe(dump->id);
}

typedef struct {
    char *bytes;
    const char **strings;
    size_t count;
} ArchiveStrings;

static void archive_strings_free(ArchiveStrings *table) {
    free(table->strings);
    free(table->bytes);
}

static bool archive_strings_read(const InstPack *pack, unsigned language, ArchiveStrings *table) {
    const size_t archive = 0x200000;
    uint8_t header[84], entries[64];
    if (inst_pack_read(pack, archive, header, sizeof header))
        return false;
    const size_t index = widget_dword(header + 32);
    const size_t index_size = widget_dword(header + 36);
    const size_t strings = widget_dword(header + 40);
    const size_t strings_size = widget_dword(header + 44);
    if (!index_size || index_size % 8 || index_size > sizeof entries ||
        language >= index_size / 8 || index > 0x100000 || strings > 0x100000 ||
        strings_size > 0x100000 - strings ||
        inst_pack_read(pack, archive + index, entries, index_size))
        return false;
    const size_t first = widget_dword(entries + language * 8);
    const size_t count = widget_dword(entries + language * 8 + 4);
    const size_t last = language + 1 < index_size / 8
        ? widget_dword(entries + (language + 1) * 8) : strings_size;
    if (first >= last || last > strings_size || !count || count > last - first)
        return false;
    table->bytes = malloc(last - first);
    table->strings = calloc(count, sizeof table->strings[0]);
    if (!table->bytes || !table->strings ||
        inst_pack_read(pack, archive + strings + first, table->bytes, last - first))
        return false;
    char *next = table->bytes;
    const char *end = next + (last - first);
    for (size_t i = 0; i < count; ++i) {
        char *zero = memchr(next, '\0', (size_t)(end - next));
        if (!zero) return false;
        table->strings[i] = next;
        next = zero + 1;
    }
    table->count = count;
    return true;
}

static int pack_i18n_read(void *context, size_t offset, void *out, size_t size) {
    return inst_pack_read(context, offset, out, size);
}

/* Adds the string tables of the pack's cart to the set: the text the set lacks, in every language the archive holds. */
int inst_ragewars_i18n_extract(const InstPack *pack, InstI18nSet *set, InstI18nMarkFind find, void *find_context,
                               size_t *added) {
    if (!pack || !pack->dump) return -1;
    return inst_i18n_extract(set, pack->dump->id, pack_i18n_read, (void *)pack, find, find_context, added);
}

/* The locale of the running cart: the languages of the set (taken) that hold its strings. NULL without memory or when the
 * pack's archive does not read. */
InstI18nLocale *inst_ragewars_i18n_locale(const InstPack *base, InstI18nSet *set) {
    ArchiveStrings keys = {0};
    InstI18nLocale *locale = NULL;
    if (base && archive_strings_read(base, 0, &keys)) locale = inst_i18n_locale_new(set, keys.strings, keys.count);
    else inst_i18n_set_free(set);
    archive_strings_free(&keys);
    return locale;
}

/* Copies a folder of folders of files (the PNG files of one world group) and the files at its top (the world textures'
 * key index). The files are copied byte for byte. */
static int copy_group_files(const char *from, const char *to) {
    DIR *top = opendir(from);
    if (!top)
        return -1;
    int rc = ensure_dir(to) ? 0 : -1;
    for (struct dirent *entry; !rc && (entry = readdir(top));) {
        if (entry->d_name[0] == '.')
            continue;
        char from_entry[INST_PATH], to_entry[INST_PATH];
        struct stat st;
        if (join(from_entry, sizeof from_entry, from, entry->d_name) || join(to_entry, sizeof to_entry, to, entry->d_name) ||
            stat(from_entry, &st)) {
            rc = -1;
            break;
        }
        if (!S_ISDIR(st.st_mode)) {
            size_t size;
            uint8_t *bytes = read_all(from_entry, WORLD_INDEX_LIMIT, &size);
            rc = !bytes || write_product(to_entry, bytes, size) ? -1 : 0;
            free(bytes);
            continue;
        }
        if (!ensure_dir(to_entry)) {
            rc = -1;
            break;
        }
        DIR *inner = opendir(from_entry);
        if (!inner) {
            rc = -1;
            break;
        }
        for (struct dirent *file; !rc && (file = readdir(inner));) {
            if (file->d_name[0] == '.')
                continue;
            char from_file[INST_PATH], to_file[INST_PATH];
            size_t size;
            if (join(from_file, sizeof from_file, from_entry, file->d_name) ||
                join(to_file, sizeof to_file, to_entry, file->d_name)) {
                rc = -1;
                break;
            }
            uint8_t *bytes = read_all(from_file, WORLD_PNG_LIMIT, &size);
            rc = !bytes || write_product(to_file, bytes, size) ? -1 : 0;
            free(bytes);
        }
        closedir(inner);
    }
    closedir(top);
    return rc;
}

/* The PNG files of the world textures and of a pack's world descriptor, from the pack at source into the stage. */
static int copy_world_files(const char *source, const char *stage) {
    static const char *const folders[] = {"world", "sprites", "transitions"};
    char from_top[INST_PATH], to_top[INST_PATH];
    if (join(from_top, sizeof from_top, source, "textures") || join(to_top, sizeof to_top, stage, "textures") ||
        !ensure_dir(to_top))
        return -1;
    for (size_t i = 0; i < sizeof folders / sizeof *folders; i++) {
        char from[INST_PATH], to[INST_PATH];
        if (join(from, sizeof from, from_top, folders[i]) || join(to, sizeof to, to_top, folders[i]))
            return -1;
        if (access(from, F_OK))
            continue; /* a group left raw has no folder */
        if (copy_group_files(from, to))
            return -1;
    }
    return 0;
}

int inst_ragewars_pack_retain(const InstPack *pack, const char *source, const char *stage) {
    const RageWarsPackRecipe *recipe = pack && pack->dump ? ragewars_recipe(pack->dump->id) : NULL;
    if (!recipe) {
        errno = EINVAL;
        return -1;
    }
    InstManifest manifest = pack->manifest;
    snprintf(manifest.extracted, sizeof manifest.extracted, "%s%s", recipe->version, split_media ? "-media" : "");
    for (size_t i = 0; i < recipe->count; ++i) {
        const InstPackSlice *slice = &recipe->layout[i];
        if (media_dir(slice)) {
            char path[INST_PATH];
            uint8_t *owned;
            const uint8_t *bytes = member_bytes(&pack->members[i], &owned);
            const bool is_world = !strcmp(slice->name, "world");
            int bad = !bytes || (split_media ? media_files(stage, slice, bytes, is_world ? manifest.world : NULL)
                                             : (join(path, sizeof path, stage, slice->name) ||
                                                write_product(path, bytes, slice->size)));
            /* the audio slice's samples and songs are files that may be edited: its digest is the stored one */
            if (!bad && split_media && !strcmp(slice->name, "audio"))
                bad = audio_stored_digest(slice, bytes, manifest.files[i].sha256);
            free(owned);
            if (bad || (is_world && copy_world_files(source, stage)))
                return -1;
            continue;
        }
        /* Boot may have in-memory regional fixups. Copy the original bytes
         * without linking the program tree to a writable user file. */
        char from[INST_PATH], to[INST_PATH], digest[65];
        if (join(from, sizeof from, source, slice->name) || join(to, sizeof to, stage, slice->name))
            return -1;
        size_t size;
        uint8_t *data = read_all(from, slice->size, &size);
        if (!data)
            return -1;
        Com_SHA256(data, size, digest);
        int bad = size != slice->size || strcmp(digest, manifest.files[i].sha256) || write_product(to, data, size);
        free(data);
        if (bad)
            return -1;
    }
    return write_manifest(stage, &manifest);
}

#ifdef RAGE_INSTALL_TEST
/* RAGE_INSTALL_FAIL_AFTER: the test suite's crash points inside an extraction. */
static void fail_point(const char *point, uint64_t written) {
    const char *at = getenv("RAGE_INSTALL_FAIL_AFTER");
    if (!at || !*at)
        return;
    char *end;
    unsigned long long bytes = strtoull(at, &end, 10);
    bool numeric = !*end && end != at;
    if ((numeric && !strcmp(point, "bytes") && written >= bytes) ||
        (!numeric && !strcmp(at, point)))
        _exit(9);
}
#else
#define fail_point(point, written) ((void)0)
#endif

/* Interrupted extractions: a partial tree is deleted; an old tree whose replacement never arrived
 * is put back. Directories of another live extraction (by pid) are left alone. */
static void clean_user(const char *user) {
    char assets[INST_PATH];
    if (join(assets, sizeof assets, user, MOTECH_PACK_BASE_DIR))
        return;
    DIR *dir = opendir(user);
    if (!dir)
        return;
    char names[64][64];
    size_t count = 0;
    for (struct dirent *e; (e = readdir(dir)) && count < 64;) {
        bool partial = !strncmp(e->d_name, PARTIAL, strlen(PARTIAL));
        bool old = !strncmp(e->d_name, OLD, strlen(OLD));
        if ((partial || old) && strlen(e->d_name) < sizeof names[0])
            strcpy(names[count++], e->d_name);
    }
    closedir(dir);
    for (size_t i = 0; i < count; i++) {
        const char *suffix = strchr(names[i] + strlen("base."), '-') + 1;
        char *end;
        long pid = strtol(suffix, &end, 10);
        if (!*end && pid > 0 && pid != (long)getpid() && (!kill((pid_t)pid, 0) || errno == EPERM))
            continue;
        char path[INST_PATH];
        if (join(path, sizeof path, user, names[i]))
            continue;
        if (!strncmp(names[i], OLD, strlen(OLD)) && !is_dir(assets) && !rename(path, assets))
            continue;
        (void)remove_tree(path);
    }
}

static bool hash_file(const char *path, uint64_t size, const char *sha256) {
    size_t got = 0;
    uint8_t *bytes = read_all(path, INST_ROM_LIMIT, &got);
    if (!bytes)
        return false;
    char digest[65];
    Com_SHA256(bytes, got, digest);
    free(bytes);
    return got == size && !strcmp(digest, sha256);
}

static void cart_name(char *out, size_t capacity, const InstDump *dump) {
    (void)dump;
    snprintf(out, capacity, "%s", PACK_CART_FILE);
}

static void extracted_line(char *out, size_t capacity, const InstGame *game) {
    char when[32] = "unknown";
    time_t now = time(NULL);
    struct tm tm;
    if (gmtime_r(&now, &tm))
        strftime(when, sizeof when, "%Y-%m-%dT%H:%M:%SZ", &tm);
    snprintf(out, capacity, "%s %s", when, game->version);
}

static int write_file(const char *path, const uint8_t *bytes, size_t size, InstProgress *progress,
                      bool cart) {
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
    if (fd < 0)
        return -1;
    for (size_t at = 0; at < size;) {
        if (progress && atomic_load(&progress->cancel)) {
            close(fd);
            errno = ECANCELED;
            return 1;
        }
        size_t n = size - at < CHUNK ? size - at : CHUNK;
        if (cart)
            fail_point("bytes", at);
        if (write_all(fd, bytes + at, n)) {
            close(fd);
            return -1;
        }
        at += n;
        if (progress)
            atomic_fetch_add(&progress->done, n);
    }
    if (cart)
        fail_point("bytes", size);
    int rc = fsync(fd);
    if (close(fd))
        rc = -1;
    return rc;
}

static void manifest_for(InstManifest *m, const InstGame *game, const InstDump *dump,
                         const char *order, const char *cart_sha256) {
    *m = (InstManifest){.format = INST_FORMAT, .file_count = 1};
    snprintf(m->game, sizeof m->game, "%s", game->game);
    snprintf(m->dump, sizeof m->dump, "%s", dump->id);
    snprintf(m->dump_sha256, sizeof m->dump_sha256, "%s", dump->sha256);
    snprintf(m->source_order, sizeof m->source_order, "%s", order);
    extracted_line(m->extracted, sizeof m->extracted, game);
    cart_name(m->files[0].path, sizeof m->files[0].path, dump);
    m->files[0].size = dump->size;
    snprintf(m->files[0].sha256, sizeof m->files[0].sha256, "%s", cart_sha256);
}

/* pack.json written next to the products: <dir>/pack.json.tmp, synced, renamed, directory synced. */
static int write_manifest(const char *dir, const InstManifest *m) {
    char tmp[INST_PATH], path[INST_PATH];
    size_t len = 0;
    char *text = inst_manifest_text(m, &len); /* a world descriptor is some tens of KiB: no fixed buffer */
    if (!text || !len || join(tmp, sizeof tmp, dir, INST_PACK_FILE ".tmp") ||
        join(path, sizeof path, dir, INST_PACK_FILE)) {
        free(text);
        return -1;
    }
    (void)remove(tmp);
    int rc = write_file(tmp, (const uint8_t *)text, len, NULL, false) || rename(tmp, path) ? -1 : 0;
    free(text);
    return rc ? -1 : sync_dir(dir);
}

static InstAssetsStatus set(InstAssets *a, InstAssetsStatus status, const char *message) {
    a->status = status;
    snprintf(a->message, sizeof a->message, "%s", message);
    return status;
}

/* Whether a base pack holds the first file of each kind the importer writes. A dump with an import recipe is not
 * usable without them. */
static bool media_complete(const char *dir) {
    MoTechVfs *vfs = motech_vfs_create();
    bool complete = false;
    if (vfs && motech_vfs_add_layer(vfs, MOTECH_PACK_BASE_DIR, dir) == MOTECH_OK)
        complete = motech_vfs_exists(vfs, "audio/0000.wav") && motech_vfs_exists(vfs, "music/0000.mid") &&
                   motech_vfs_exists(vfs, "data/music/0000.json") && motech_vfs_exists(vfs, "images/ui/0000.png");
    motech_vfs_destroy(vfs);
    return complete;
}

#define MEDIA_MISSING "the extracted game data lacks its audio, music or images. Choose your ROM again to extract it fresh"

/* One assets directory against the binary's dump table. */
static InstAssetsStatus check_dir(InstAssets *a, const InstGame *game, const char *dir,
                                  bool may_repair) {
    *a = (InstAssets){0};
    snprintf(a->dir, sizeof a->dir, "%s", dir);
    if (!is_dir(dir))
        return set(a, INST_ASSETS_MISSING, "no extracted game data");
    char path[INST_PATH];
    if (join(path, sizeof path, dir, INST_PACK_FILE))
        return set(a, INST_ASSETS_IO, "path too long");
    size_t size = 0;
    uint8_t *text = read_all(path, INST_MANIFEST_LIMIT, &size);
    if (!text && access(path, F_OK)) {
        /* no pack.json: data an older build extracted holds a MANIFEST text file instead */
        char old[INST_PATH];
        if (!join(old, sizeof old, dir, "MANIFEST") && !access(old, F_OK))
            return set(a, INST_ASSETS_OLDER,
                       "the game data was extracted by an older version. Choose your ROM again to extract it fresh. "
                       "Your saves and settings are kept");
    }
    InstManifest m;
    bool had_text = text != NULL;
    bool parsed = had_text && !inst_manifest_parse((const char *)text, &m);
    free(text);
    if (parsed)
        inst_manifest_release(&m); /* the check reads the file list only */
    if (parsed && m.format > INST_FORMAT)
        return set(a, INST_ASSETS_NEWER, "the game data was made by a newer version");
    if (parsed && m.format < INST_FORMAT)
        return set(a, INST_ASSETS_OLDER,
                   "the game data was extracted by an older version. Choose your ROM again to extract it fresh. "
                   "Your saves and settings are kept");
    const InstDump *dump =
        parsed && !strcmp(m.game, game->game) ? inst_dump_by_id(game, m.dump) : NULL;
    if (parsed && (!dump || !dump->supported || strcmp(dump->sha256, m.dump_sha256)))
        return set(a, INST_ASSETS_DAMAGED, "the game data names a dump this version cannot run");
    /* No usable pack.json, or one without the cart product: repair from a verified cart. */
    char name[300];
    const InstFile *cart = NULL;
    for (size_t i = 0; parsed && i < m.file_count; i++) {
        cart_name(name, sizeof name, dump);
        if (!strcmp(m.files[i].path, name))
            cart = &m.files[i];
    }
    if (!cart) {
        if (!parsed && had_text && !may_repair)
            return set(a, INST_ASSETS_DAMAGED, "the game data index is unreadable");
        bool present = false; /* a cartridge image that is no supported dump */
        for (size_t i = 0; i < game->dump_count; i++) {
            const InstDump *d = &game->dumps[i];
            if (!d->supported || (dump && d != dump))
                continue;
            cart_name(name, sizeof name, d);
            if (join(path, sizeof path, dir, name) || access(path, F_OK))
                continue;
            if (!hash_file(path, d->size, d->sha256)) {
                present = true;
                continue;
            }
            if (!may_repair)
                return set(a, INST_ASSETS_DAMAGED, "the game data index is missing");
            if (ragewars_recipe(d->id) && !media_complete(dir))
                return set(a, INST_ASSETS_DAMAGED, MEDIA_MISSING);
            InstManifest repaired;
            manifest_for(&repaired, game, d, parsed ? m.source_order : "", d->sha256);
            if (write_manifest(dir, &repaired))
                return set(a, INST_ASSETS_IO, "cannot rewrite the game data index");
            a->repaired = true;
            a->dump = d;
            snprintf(a->cart, sizeof a->cart, "%s", path);
            return set(a, INST_ASSETS_OK, "index rewritten from the verified cartridge image");
        }
        if (present)
            return set(a, INST_ASSETS_DAMAGED, "the extracted cartridge image is damaged");
        return parsed || had_text ? set(a, INST_ASSETS_DAMAGED, "the game data index is damaged")
                                  : set(a, INST_ASSETS_MISSING, "no extracted game data");
    }
    for (size_t i = 0; i < m.file_count; i++) {
        if (join(path, sizeof path, dir, m.files[i].path))
            return set(a, INST_ASSETS_IO, "path too long");
        if (!hash_file(path, m.files[i].size, m.files[i].sha256))
            return set(a, INST_ASSETS_DAMAGED, "an extracted file is missing or damaged");
    }
    if (cart->size != dump->size || strcmp(cart->sha256, dump->sha256))
        return set(a, INST_ASSETS_DAMAGED, "the extracted cartridge image is not the named dump");
    if (ragewars_recipe(dump->id) && !media_complete(dir))
        return set(a, INST_ASSETS_DAMAGED, MEDIA_MISSING);
    a->dump = dump;
    if (join(a->cart, sizeof a->cart, dir, cart->path))
        return set(a, INST_ASSETS_IO, "path too long");
    return set(a, INST_ASSETS_OK, "verified");
}

static char mod_name[65];

int inst_set_fs_game(const char *fs_game) {
    if (fs_game && *fs_game && !motech_pack_name_valid(fs_game))
        return -1;
    snprintf(mod_name, sizeof mod_name, "%s", fs_game ? fs_game : "");
    return 0;
}

/* The cartridge image the game maps: asked of the VFS, so a mod directory can stand in for it. With fs_game
 * empty that is the verified <user>/base/rom.z64. False when the mount or the lookup fails. */
static bool resolve_cart(InstAssets *a, const char *user) {
    MoTechVfs *vfs = motech_vfs_create();
    if (!vfs)
        return false;
    const char *mods[1] = {mod_name};
    char path[INST_PATH];
    bool found = motech_vfs_mount(vfs, user, mod_name[0] ? mods : NULL, mod_name[0] ? 1 : 0) == MOTECH_OK &&
                 motech_vfs_resolve(vfs, PACK_CART_FILE, path, sizeof path, NULL) == MOTECH_OK;
    if (found)
        snprintf(a->cart, sizeof a->cart, "%s", path);
    motech_vfs_destroy(vfs);
    return found;
}

InstAssetsStatus inst_assets_check(InstAssets *assets, const InstGame *game, const char *user,
                                   const char *prog) {
    char dir[INST_PATH];
    clean_user(user);
    if (join(dir, sizeof dir, user, MOTECH_PACK_BASE_DIR)) {
        *assets = (InstAssets){0};
        return set(assets, INST_ASSETS_IO, "path too long");
    }
    InstAssetsStatus status = check_dir(assets, game, dir, true);
    if (status == INST_ASSETS_OK) {
        if (!resolve_cart(assets, user))
            return set(assets, INST_ASSETS_IO, "the selected mod cannot be mounted over the base pack");
        return status;
    }
    if ((status == INST_ASSETS_MISSING || status == INST_ASSETS_DAMAGED) && prog && *prog) {
        InstAssets shipped;
        char other[INST_PATH];
        if (!join(other, sizeof other, prog, MOTECH_PACK_BASE_DIR) &&
            check_dir(&shipped, game, other, false) == INST_ASSETS_OK) {
            shipped.predistributed = true;
            *assets = shipped;
            return INST_ASSETS_OK;
        }
    }
    return status;
}

/* The importer's files of a dump that has an import recipe: written and validated in <dir>/.media, then moved into
 * dir beside the cartridge image. A dump without a recipe has no media to import. */
static int import_media(const InstRom *rom, const char *dir) {
    const RageWarsPackRecipe *recipe = ragewars_recipe(rom->dump->id);
    if (!recipe)
        return 0;
    InstRom normalized = *rom;
    if (recipe->initializer_count) {
        normalized.bytes = normalize_initializers(rom, recipe);
        if (!normalized.bytes)
            return -1;
    }
    char media[INST_PATH];
    int rc = join(media, sizeof media, dir, ".media") || mkdir(media, 0755);
    if (!rc)
        rc = inst_import_media(&normalized, recipe->layout, recipe->count, media, NULL);
    if (normalized.bytes != rom->bytes)
        free(normalized.bytes);
    static const char *const tops[] = {"audio", "music", "images", "data"};
    for (size_t i = 0; !rc && i < sizeof tops / sizeof tops[0]; i++) {
        char from[INST_PATH], to[INST_PATH];
        rc = join(from, sizeof from, media, tops[i]) || join(to, sizeof to, dir, tops[i]) || rename(from, to);
    }
    if (!rc)
        rc = rmdir(media);
    if (rc) {
        int saved = errno;
        (void)remove_tree(media);
        errno = saved;
        return -1;
    }
    return 0;
}

int inst_assets_extract(const InstGame *game, const char *user, const InstRom *rom,
                        InstProgress *progress, char *err, size_t capacity) {
    if (!rom || rom->kind != INST_ROM_SUPPORTED || !rom->dump) {
        snprintf(err, capacity, "only a supported dump can be extracted");
        return -1;
    }
    char partial[INST_PATH], cart[INST_PATH], assets[INST_PATH], old[INST_PATH],
        name[300], leaf[64];
    snprintf(leaf, sizeof leaf, PARTIAL "%ld", (long)getpid());
    cart_name(name, sizeof name, rom->dump);
    if (join(partial, sizeof partial, user, leaf) ||
        join(cart, sizeof cart, partial, name) || join(assets, sizeof assets, user, MOTECH_PACK_BASE_DIR)) {
        snprintf(err, capacity, "path too long");
        return -1;
    }
    snprintf(leaf, sizeof leaf, OLD "%ld", (long)getpid());
    if (join(old, sizeof old, user, leaf)) {
        snprintf(err, capacity, "path too long");
        return -1;
    }
    if (progress) {
        atomic_store(&progress->total, (uint_fast64_t)rom->size);
        atomic_store(&progress->done, 0);
    }
    (void)remove_tree(partial);
    InstManifest m;
    manifest_for(&m, game, rom->dump, inst_order_name(rom->order), rom->sha256);
    int rc = mkdir(partial, 0755) ? -1 : 0;
    if (!rc)
        rc = write_file(cart, rom->bytes, rom->size, progress, true);
    if (!rc)
        rc = import_media(rom, partial);
    if (!rc)
        rc = sync_dir(partial);
    if (!rc)
        fail_point("manifest", 0);
    if (!rc)
        rc = write_manifest(partial, &m);
    if (!rc)
        rc = sync_dir(user);
    if (rc) {
        int code = errno;
        (void)remove_tree(partial);
        if (rc > 0)
            return 1;
        snprintf(err, capacity, "cannot write %s: %s", partial, strerror(code));
        return -1;
    }
    bool replaced = is_dir(assets);
    if (replaced && rename(assets, old)) {
        snprintf(err, capacity, "cannot move %s aside: %s", assets, strerror(errno));
        (void)remove_tree(partial);
        return -1;
    }
    fail_point("rename", 0);
    if (rename(partial, assets)) {
        snprintf(err, capacity, "cannot install %s: %s", assets, strerror(errno));
        if (replaced)
            (void)rename(old, assets);
        (void)remove_tree(partial);
        return -1;
    }
    (void)sync_dir(user);
    if (replaced)
        (void)remove_tree(old);
    return 0;
}
