/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The world textures and sprites as PNG files, on a real USA v1.1 ROM: extraction, open, the served world against the
 * ROM's, the overlay's blocks, an edited PNG, retaining the pack and the overlay's memory. Skips without a ROM. */
#define _XOPEN_SOURCE 700
#include "../test_check.h"
#include "packaging/native/inst.h"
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
    Test_Check(ranges > 500 && ranges <= 507 + 69, "most of the world's streams are converted");
    InstWorldRange *list = calloc(ranges, sizeof *list);
    Test_Check(list && inst_pack_world_ranges(pack, list, ranges) == ranges, "the ranges");
    char digest[65];
    Com_SHA256(original, WORLD_SIZE, digest);
    Test_Check(inst_pack_world_pristine(pack) && !strcmp(inst_pack_world_pristine(pack), digest),
               "the pristine digest is the ROM's world");
    printf("world pack: %zu converted streams, overlay %zu bytes, peak resident %zu KiB before open and %zu KiB after\n",
           ranges, inst_pack_overlay_bytes(pack), before, after);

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
    const unsigned groups[2] = {INST_WORLD_GROUP_TEXTURES, INST_WORLD_GROUP_SPRITES};
    for (size_t g = 0; g < 2; g++) {
        size_t gs = be32(original + 4 * (groups[g] + 1)), n = be32(original + gs);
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
        int rc = r->group == INST_WORLD_GROUP_TEXTURES ? inst_world_texture_block(original, WORLD_SIZE, index, &owned, &block, &block_size)
                                                       : inst_world_sprite_block(original, WORLD_SIZE, index, &owned, &block, &block_size);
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

    /* an edited PNG takes effect with no digest to refresh: a texture takes the picture of another of its shape */
    InstManifest manifest;
    char json_path[INST_PATH];
    snprintf(json_path, sizeof json_path, "%s/%s", stage, INST_PACK_FILE);
    size_t json_size;
    uint8_t *json = slurp(json_path, &json_size);
    Test_Check(!inst_manifest_parse((char *)json, &manifest) && manifest.world, "read pack.json back");
    free(json);
    const InstWorldDesc *w = manifest.world;
    size_t from = (size_t)-1, to = (size_t)-1;
    for (size_t i = 0; i < w->texture_count && to == (size_t)-1; i++)
        for (size_t j = i + 1; j < w->texture_count; j++)
            if (!memcmp(w->textures[i].info, w->textures[j].info, 4) && w->textures[i].frames == w->textures[j].frames &&
                w->textures[i].palettes == w->textures[j].palettes && w->textures[i].frames == 1) {
                size_t a_size, b_size;
                char a[INST_PATH], b[INST_PATH];
                snprintf(a, sizeof a, "%s/textures/world/%04u/f00.png", stage, (unsigned)w->textures[i].index);
                snprintf(b, sizeof b, "%s/textures/world/%04u/f00.png", stage, (unsigned)w->textures[j].index);
                uint8_t *pa = slurp(a, &a_size), *pb = slurp(b, &b_size);
                bool different = a_size != b_size || memcmp(pa, pb, a_size);
                free(pa);
                free(pb);
                if (different) {
                    from = j;
                    to = i;
                    break;
                }
            }
    Test_Check(to != (size_t)-1, "two textures of one shape with different pictures");
    {
        char a[INST_PATH], b[INST_PATH];
        size_t size;
        snprintf(a, sizeof a, "%s/textures/world/%04u/f00.png", stage, (unsigned)w->textures[to].index);
        snprintf(b, sizeof b, "%s/textures/world/%04u/f00.png", stage, (unsigned)w->textures[from].index);
        uint8_t *picture = slurp(b, &size);
        spit(a, picture, size);
        free(picture);
        InstPack *changed = inst_ragewars_pack_open(&inst_game, stage);
        Test_Check(changed != NULL, "a PNG edit opens with no digest to refresh");
        size_t k = 0;
        InstWorldRange *now = calloc(inst_pack_world_ranges(changed, NULL, 0), sizeof *now);
        Test_Check(now && inst_pack_world_ranges(changed, now, ranges) == ranges, "the ranges of the edited pack");
        for (; k < ranges; k++)
            if (now[k].rom - WORLD_AT == w->textures[to].start)
                break;
        Test_Check(k < ranges, "the edited texture's range");
        uint8_t *was = malloc(list[k].hi - list[k].lo), *is = malloc(now[k].hi - now[k].lo);
        Test_Check(was && is && now[k].hi - now[k].lo == list[k].hi - list[k].lo &&
                       !inst_pack_read(pack, list[k].lo, was, list[k].hi - list[k].lo) &&
                       !inst_pack_read(changed, now[k].lo, is, now[k].hi - now[k].lo) &&
                       memcmp(was, is, list[k].hi - list[k].lo),
                   "the edited picture is what the overlay serves");
        free(was);
        free(is);
        free(now);
        inst_pack_close(changed);
        /* a damaged PNG refuses the open */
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
