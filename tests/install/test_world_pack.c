/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The world textures and sprites as PNG files, on a real USA v1.1 ROM: extraction, the textures' RGBA files and key
 * index, open, the served world against the ROM's, the sprite overlay's blocks, a damaged PNG, retaining the pack and the
 * overlay's memory. Skips without a ROM. */
#define _XOPEN_SOURCE 700
#include "../test_check.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_png.h"
#include "packaging/native/inst_texture_pack.h"
#include "packaging/native/inst_world.h"
#include "qcommon/com_sha256.h"
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

enum { SKIPPED = 77, WORLD_AT = 0x50f768, WORLD_SIZE = 0x7a0ae8 - 0x50f768 };

static uint32_t be32(const uint8_t *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static int remove_entry(const char *path, const struct stat *st, int flag, struct FTW *ftw) {
    (void)st, (void)flag, (void)ftw;
    return remove(path);
}

static void clear(const char *path) {
    if (!access(path, F_OK))
        Test_Check(!nftw(path, remove_entry, 16, FTW_DEPTH | FTW_PHYS), "clear a folder");
}

/* The boot's fact check, stood in for: every stream has one. */
static bool every_stream(uint32_t rom, const uint8_t *block, size_t size, void *context) {
    (void)rom, (void)block, (void)size, (void)context;
    return true;
}

static size_t max_rss_kib(void) {
    struct rusage usage;
    return getrusage(RUSAGE_SELF, &usage) ? 0 : (size_t)usage.ru_maxrss;
}

static uint8_t *slurp(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    Test_Check(f != NULL, "open a file");
    Test_Check(!fseek(f, 0, SEEK_END), "seek");
    long n = ftell(f);
    Test_Check(n >= 0 && !fseek(f, 0, SEEK_SET), "size");
    uint8_t *bytes = malloc((size_t)n + 1);
    Test_Check(bytes && fread(bytes, 1, (size_t)n, f) == (size_t)n, "read a file");
    fclose(f);
    bytes[n] = 0;
    *size = (size_t)n;
    return bytes;
}

static void spit(const char *path, const uint8_t *bytes, size_t size) {
    FILE *f = fopen(path, "wb");
    Test_Check(f && fwrite(bytes, 1, size, f) == size && !fclose(f), "write a file");
}

/* The entry of a group whose stream starts at slice offset start. */
static size_t entry_of(const uint8_t *world, unsigned group, size_t start) {
    size_t gs = be32(world + 4 * (group + 1)), n = be32(world + gs);
    for (size_t i = 0; i < n; i++)
        if (gs + be32(world + gs + 4 + 4 * i) == start && be32(world + gs + 8 + 4 * i) != be32(world + gs + 4 + 4 * i))
            return i;
    Test_Check(false, "the entry of a range");
    return 0;
}

int main(int argc, char **argv) {
    const char *rom_path = argc > 1 && argv[1][0] ? argv[1] : getenv("RAGE_TEST_ROM");
    const char *work = argc > 2 ? argv[2] : "world_pack_work";
    if (!rom_path || !rom_path[0]) {
        puts("world pack: no ROM given, skipped");
        return SKIPPED;
    }
    InstRom rom = {0};
    Test_Check(inst_rom_load(&rom, &inst_game, rom_path) == INST_ROM_SUPPORTED && rom.dump &&
                   !strcmp(rom.dump->id, "us-rev1"),
               "a USA v1.1 ROM");
    const uint8_t *original = rom.bytes + WORLD_AT;
    clear(work);
    Test_Check(!mkdir(work, 0755), "the work folder");
    char stage[1024], again[1024], edited[1024];
    snprintf(stage, sizeof stage, "%s/stage", work);
    snprintf(again, sizeof again, "%s/again", work);
    snprintf(edited, sizeof edited, "%s/edited", work);
    Test_Check(!mkdir(stage, 0755) && !mkdir(again, 0755) && !mkdir(edited, 0755), "the stages");

    /* without the boot's fact check nothing converts */
    Test_Check(!inst_ragewars_pack_stage(&inst_game, &rom, stage), "extract without a fact check");
    {
        InstPack *raw = inst_ragewars_pack_open(&inst_game, stage);
        Test_Check(raw && !inst_pack_world_ranges(raw, NULL, 0) && !inst_pack_world_pristine(raw) &&
                       !inst_pack_overlay_bytes(raw),
                   "the world stays raw");
        inst_pack_close(raw);
    }
    clear(stage);
    Test_Check(!mkdir(stage, 0755), "the stage again");

    inst_world_set_fact(every_stream, NULL);
    Test_Check(!inst_ragewars_pack_stage(&inst_game, &rom, stage), "extract with the facts");
    size_t before = max_rss_kib();
    InstPack *pack = inst_ragewars_pack_open(&inst_game, stage);
    Test_Check(pack != NULL, "open the extracted pack");
    size_t after = max_rss_kib();
    size_t ranges = inst_pack_world_ranges(pack, NULL, 0);
    Test_Check(ranges == 69, "the world's sprites are converted and its textures are not");
    InstWorldRange *list = calloc(ranges, sizeof *list);
    Test_Check(list && inst_pack_world_ranges(pack, list, ranges) == ranges, "the ranges");
    char digest[65];
    Com_SHA256(original, WORLD_SIZE, digest);
    Test_Check(inst_pack_world_pristine(pack) && !strcmp(inst_pack_world_pristine(pack), digest),
               "the pristine digest is the ROM's world");
    printf("world pack: %zu converted streams, overlay %zu bytes, peak resident %zu KiB before open and %zu KiB after\n",
           ranges, inst_pack_overlay_bytes(pack), before, after);

    /* the textures: one RGBA PNG for each frame in each palette, and a key for each frame and palette */
    {
        char index_path[INST_PATH];
        snprintf(index_path, sizeof index_path, "%s/%s/%s", stage, INST_WORLD_TEXTURE_DIR, INST_WORLD_TEXTURE_INDEX);
        size_t index_size;
        uint8_t *index = slurp(index_path, &index_size);
        size_t frame_keys = 0, palette_keys = 0, images = 0;
        for (const char *line = (const char *)index; *line;) {
            unsigned entry, frame;
            if (line[0] == 'f' && sscanf(line, "f %*16[0-9a-f] %u %u", &entry, &frame) == 2) {
                frame_keys++;
                char png_path[INST_PATH];
                snprintf(png_path, sizeof png_path, "%s/%s/" INST_WORLD_TEXTURE_IMAGE, stage, INST_WORLD_TEXTURE_DIR, entry,
                         frame, 0u);
                if (frame == 0 && !access(png_path, F_OK)) {
                    size_t png_size;
                    uint8_t *bytes = slurp(png_path, &png_size);
                    InstPng png;
                    Test_Check(!inst_png_read(bytes, png_size, &png) && png.type == INST_PNG_RGBA && png.depth == 8,
                               "a texture frame is a plain RGBA PNG");
                    inst_png_free(&png);
                    free(bytes);
                    images++;
                }
            } else {
                Test_Check(line[0] == 'p', "an index line is a frame or a palette key");
                palette_keys++;
            }
            line = strchr(line, '\n');
            Test_Check(line != NULL, "an index line ends");
            line++;
        }
        free(index);
        printf("world pack: %zu frame keys, %zu palette keys, %zu first frames read back\n", frame_keys, palette_keys,
               images);
        Test_Check(frame_keys > 500 && palette_keys > 0 && images > 400, "every texture has its files and keys");
    }

    /* the run time's lookup: each frame in each palette, keyed from the bytes the game holds, finds the picture the
     * importer decoded, also when its last section runs on past the data as in a rebuilt variation block */
    {
        /* the boot opens them from the folder of the pack in use, which the pack names */
        Test_Check(inst_pack_dir(pack) && !strcmp(inst_pack_dir(pack), stage), "the pack names the folder it opened");
        InstTexturePack *textures = inst_texture_pack_open(inst_pack_dir(pack));
        Test_Check(textures != NULL, "open the world textures");
        size_t gs = be32(original + 4 * (INST_WORLD_GROUP_TEXTURES + 1)), n = be32(original + gs), found = 0, missed = 0;
        for (size_t i = 0; i < n; i++) {
            uint8_t *owned = NULL;
            const uint8_t *block, *frame, *palette = NULL;
            size_t block_size, frame_size, palette_size = 0;
            InstWorldTexture shape;
            if (inst_world_texture_block(original, WORLD_SIZE, i, &owned, &block, &block_size) ||
                inst_world_texture_shape(block, block_size, &shape)) {
                free(owned);
                continue;
            }
            const uint8_t info[4] = {(uint8_t)shape.format, 0, block[be32(block + 4) + 2], block[be32(block + 4) + 3]};
            const size_t palettes = inst_world_paletted(shape.format) ? shape.palettes : 1;
            for (size_t f = 0; f < shape.frames; f++)
                for (size_t p = 0; p < palettes; p++) {
                    InstWorldImage want, got;
                    Test_Check(!inst_world_texture_frame(block, block_size, f, &frame, &frame_size), "a frame's bytes");
                    if (inst_world_paletted(shape.format)) {
                        Test_Check(!inst_world_texture_palette(block, block_size, p, &palette, &palette_size),
                                   "a palette's bytes");
                        palette_size = (size_t)(block + block_size - palette); /* open, as in a rebuilt block */
                    }
                    Test_Check(!inst_world_texture_rgba(block, block_size, f, p, &want), "the importer's picture");
                    /* the frame as an open section: the bytes after it are the rest of the block */
                    const size_t open_size = (size_t)(block + block_size - frame);
                    if (!inst_texture_pack_image(textures, info, frame, open_size, palette, palette_size, &got) &&
                        got.width == want.width && got.height == want.height &&
                        !memcmp(got.rgba, want.rgba, (size_t)want.width * want.height * 4))
                        found++;
                    else
                        missed++;
                    free(want.rgba);
                    free(got.rgba);
                }
            free(owned);
        }
        inst_texture_pack_close(textures);
        printf("world pack: %zu pictures found by their keys, %zu missed\n", found, missed);
        Test_Check(found == 6175 && !missed, "every frame in every palette is found as the importer decoded it");
    }

    /* the served world against the ROM's: only the patched words and the void ranges differ */
    uint8_t *served = malloc(WORLD_SIZE);
    Test_Check(served && !inst_pack_read(pack, WORLD_AT, served, WORLD_SIZE), "read the served world");
    uint8_t *allowed = calloc(WORLD_SIZE, 1);
    Test_Check(allowed != NULL, "the allowed map");
    size_t void_bytes = 0, patched_words = 0;
    for (size_t i = 0; i < ranges; i++) {
        size_t at = list[i].rom - WORLD_AT;
        Test_Check(list[i].rom >= WORLD_AT && at + list[i].bytes <= WORLD_SIZE, "a range inside the world");
        for (size_t b = 0; b < list[i].bytes; b++) {
            allowed[at + b] = 1;
            Test_Check(served[at + b] == 0, "a void range reads as zeros");
        }
        void_bytes += list[i].bytes;
    }
    {
        size_t gs = be32(original + 4 * (INST_WORLD_GROUP_SPRITES + 1)), n = be32(original + gs);
        for (size_t i = 0; i <= n; i++) {
            for (size_t k = 0; k < 4; k++)
                allowed[gs + 4 + 4 * i + k] = 1;
            patched_words++;
        }
    }
    size_t differing = 0;
    for (size_t at = 0; at < WORLD_SIZE; at++) {
        if (served[at] != original[at]) {
            Test_Check(allowed[at], "a byte differs outside the patched words and the void ranges");
            differing++;
        }
    }
    printf("world pack: %zu void bytes, %zu directory words patched, %zu bytes differ\n", void_bytes, patched_words,
           differing);

    /* the overlay: each block as the ROM's stream unpacks, 8 byte aligned and contiguous, the directory pointing at it */
    uint32_t next = 0;
    for (size_t i = 0; i < ranges; i++) {
        const InstWorldRange *r = &list[i];
        size_t start = r->rom - WORLD_AT, index = entry_of(original, r->group, start);
        uint8_t *owned;
        const uint8_t *block;
        size_t block_size;
        Test_Check(r->group == INST_WORLD_GROUP_SPRITES, "only sprites are in the overlay");
        int rc = inst_world_sprite_block(original, WORLD_SIZE, index, &owned, &block, &block_size);
        Test_Check(rc == 0 && r->hi - r->lo == block_size && !(r->lo & 7), "an aligned block of the unpacked size");
        Test_Check(!next || r->lo >= next, "blocks do not overlap");
        uint8_t *got = malloc(block_size + 8);
        Test_Check(got && !inst_pack_read(pack, r->lo, got, block_size), "read an overlay block");
        Test_Check(!memcmp(got, block, block_size), "an overlay block is the stream unpacked");
        size_t padded = (block_size + 7) & ~(size_t)7;
        if (padded > block_size) {
            Test_Check(!inst_pack_read(pack, r->lo + (uint32_t)block_size, got, padded - block_size), "read the padding");
            for (size_t b = 0; b < padded - block_size; b++)
                Test_Check(got[b] == 0, "the padding is zeros");
        }
        size_t gs = be32(original + 4 * (r->group + 1));
        Test_Check(be32(served + gs + 4 + 4 * index) == r->lo - (WORLD_AT + gs), "the directory points at the block");
        Test_Check(!next || r->lo == next, "the blocks are contiguous");
        next = r->lo + (uint32_t)padded;
        free(got);
        free(owned);
    }
    Test_Check(inst_pack_overlay_bytes(pack) > 0, "the overlay holds bytes");
    {
        size_t offset, size;
        Test_Check(inst_pack_range(pack, 4, &offset, &size) && !inst_pack_range(pack, 5, &offset, &size),
                   "the overlay is no file range");
    }

    /* retaining the pack keeps the PNG files and the digest */
    Test_Check(!inst_ragewars_pack_retain(pack, stage, again), "retain the pack");
    {
        InstPack *copy = inst_ragewars_pack_open(&inst_game, again);
        Test_Check(copy != NULL, "open the retained pack");
        uint8_t *copied = malloc(WORLD_SIZE);
        Test_Check(copied && !inst_pack_read(copy, WORLD_AT, copied, WORLD_SIZE) && !memcmp(copied, served, WORLD_SIZE),
                   "the retained pack serves the same world");
        Test_Check(inst_pack_world_ranges(copy, NULL, 0) == ranges && inst_pack_overlay_bytes(copy) == inst_pack_overlay_bytes(pack),
                   "and the same overlay");
        free(copied);
        inst_pack_close(copy);
    }

    /* a damaged sprite PNG refuses the open */
    InstManifest manifest;
    char json_path[INST_PATH];
    snprintf(json_path, sizeof json_path, "%s/%s", stage, INST_PACK_FILE);
    size_t json_size;
    uint8_t *json = slurp(json_path, &json_size);
    Test_Check(!inst_manifest_parse((char *)json, &manifest) && manifest.world && manifest.world->sprite_count,
               "read pack.json back");
    free(json);
    {
        const InstWorldEntry *e = &manifest.world->sprites[0];
        char a[INST_PATH];
        snprintf(a, sizeof a, "%s/textures/sprites/%04u/f00.png", stage, (unsigned)e->index);
        spit(a, (const uint8_t *)"not a png", 9);
        Test_Check(!inst_ragewars_pack_open(&inst_game, stage), "a damaged PNG is refused");
    }
    inst_manifest_release(&manifest);
    inst_pack_close(pack);
    free(list);
    free(served);
    free(allowed);
    inst_rom_free(&rom);
    clear(work);
    puts("world pack: ok");
    return 0;
}
