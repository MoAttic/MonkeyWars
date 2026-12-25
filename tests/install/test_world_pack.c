/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The world textures and sprites as PNG files, on a real USA v1.1 ROM: extraction, the textures' RGBA files and key
 * index, open, the served world against the ROM's, the sprite overlay's blocks, a damaged PNG, retaining the pack and the
 * overlay's memory. Skips without a ROM. */
#include "../test_check.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_images.h"
#include "packaging/native/inst_png.h"
#include "packaging/native/inst_world.h"
#include "qcommon/com_sha256.h"
#include <errno.h>
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

enum { SKIPPED = 77, WORLD_AT = 0x50f768, WORLD_SIZE = 0x7a0ae8 - 0x50f768 };

static uint32_t be32(const uint8_t *p) {
    return (uint32_t)p[0] << 24U | (uint32_t)p[1] << 16U | (uint32_t)p[2] << 8U | p[3];
}

/* The next field of a texture index line: one space, then a number in the given base. */
static unsigned long long field(const char **at, int base) {
    Test_Check(**at == ' ', "an index field follows a space");
    char *end = NULL;
    errno = 0;
    const unsigned long long value = strtoull(*at + 1, &end, base);
    Test_Check(end != *at + 1 && !errno, "an index field is a number");
    *at = end;
    return value;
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
    if (n < 0 || fseek(f, 0, SEEK_SET))
        abort();
    uint8_t *bytes = calloc((size_t)n + 1, 1); /* one spare zero byte NUL-terminates */
    if (!bytes || fread(bytes, 1, (size_t)n, f) != (size_t)n)
        abort();
    Test_Check(!fclose(f), "close a file");
    *size = (size_t)n;
    return bytes;
}

static void spit(const char *path, const uint8_t *bytes, size_t size) {
    FILE *f = fopen(path, "wb");
    Test_Check(f && fwrite(bytes, 1, size, f) == size && !fclose(f), "write a file");
}

/* The entry of a group whose stream starts at slice offset start. */
static size_t entry_of(const uint8_t *world, unsigned group, size_t start) {
    size_t gs = be32(world + (size_t)4 * (group + 1)), n = be32(world + gs);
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
    (void)snprintf(stage, sizeof stage, "%s/stage", work);
    (void)snprintf(again, sizeof again, "%s/again", work);
    (void)snprintf(edited,sizeof edited, "%s/edited", work);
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

    /* the textures: images/world/<frame key>_<palette key>.png for each frame and palette key of the index */
    {
        char index_path[INST_PATH];
        (void)snprintf(index_path,sizeof index_path, "%s/" INST_IMAGES_DIR "/" INST_IMAGES_INDEX, stage);
        size_t index_size;
        uint8_t *index = slurp(index_path, &index_size);
        size_t frame_keys = 0, palette_keys = 0, images = 0, entry_frame_key_count = 0;
        unsigned long long entry_frame_key[1024];
        unsigned entry_of_key[1024];
        for (const char *line = (const char *)index; *line;) {
            const char *at = line + 1;
            if (line[0] == 'f') { /* f <key> <entry> <frame> */
                const unsigned long long key = field(&at, 16);
                const unsigned entry = (unsigned)field(&at, 10);
                const unsigned frame = (unsigned)field(&at, 10);
                frame_keys++;
                if (frame == 0 && entry_frame_key_count < 1024) {
                    entry_frame_key[entry_frame_key_count] = key;
                    entry_of_key[entry_frame_key_count++] = entry;
                }
            } else { /* p <palette key> <entry> <frame> <mode> <palette bytes> <whole key> */
                Test_Check(line[0] == 'p', "an index line is a frame or a palette key");
                const unsigned long long palette_key = field(&at, 16);
                const unsigned entry = (unsigned)field(&at, 10);
                (void)field(&at, 10);
                (void)field(&at, 10);
                (void)field(&at, 10);
                (void)field(&at, 16);
                palette_keys++;
                for (size_t k = 0; k < entry_frame_key_count; k++) {
                    if (entry_of_key[k] != entry)
                        continue;
                    char name[64], png_path[INST_PATH];
                    Test_Check(!inst_images_name(name, sizeof name, entry_frame_key[k], palette_key), "a name");
                    (void)snprintf(png_path,sizeof png_path, "%s/" INST_IMAGES_DIR "/%s", stage, name);
                    size_t png_size;
                    uint8_t *bytes = slurp(png_path, &png_size);
                    InstPng png;
                    Test_Check(!inst_png_read(bytes, png_size, &png) && png.type == INST_PNG_RGBA && png.depth == 8,
                               "a texture frame is a plain RGBA PNG named by its keys");
                    inst_png_free(&png);
                    free(bytes);
                    images++;
                }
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

    /* models, levels, root groups and cues: every product of the schema is there */
    {
        char path[INST_PATH];
        size_t glbs = 0, levels = 0;
        for (unsigned i = 0; i < 347; i++) {
            (void)snprintf(path, sizeof path, "%s/models/%04u.glb", stage, i);
            glbs += !access(path, F_OK);
        }
        for (unsigned i = 0; i < 37; i++) {
            (void)snprintf(path, sizeof path, "%s/levels/%04u/level.json", stage, i);
            levels += !access(path, F_OK);
        }
        Test_Check(glbs == 347 && levels == 37, "347 models and 37 levels are written");
        (void)snprintf(path, sizeof path, "%s/data/world/objects_index.bin", stage);
        Test_Check(!access(path, F_OK), "the root groups are written");
        (void)snprintf(path, sizeof path, "%s/data/audio/cues.json", stage);
        size_t cues_size;
        uint8_t *cues = slurp(path, &cues_size);
        Test_Check(strstr((const char *)cues, "\"id\":1130,") && strstr((const char *)cues, "\"id\":3715,") &&
                       strstr((const char *)cues, "\"tracks\":[") && strstr((const char *)cues, "\"id\":52,"),
                   "cues.json holds the cues and the track the screens play");
        free(cues);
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
        size_t gs = be32(original + (size_t)4 * (INST_WORLD_GROUP_SPRITES + 1)), n = be32(original + gs);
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
        Test_Check(rc == 0 && r->hi - r->lo == block_size && !(r->lo & 7U),"an aligned block of the unpacked size");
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
        size_t gs = be32(original + (size_t)4 * (r->group + 1));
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
    (void)snprintf(json_path,sizeof json_path, "%s/%s", stage, INST_PACK_FILE);
    size_t json_size;
    uint8_t *json = slurp(json_path, &json_size);
    Test_Check(!inst_manifest_parse((char *)json, &manifest) && manifest.world && manifest.world->sprite_count,
               "read pack.json back");
    free(json);
    {
        const InstWorldEntry *e = &manifest.world->sprites[0];
        char a[INST_PATH];
        (void)snprintf(a, sizeof a,"%s/textures/sprites/%04u/f00.png", stage, (unsigned)e->index);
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
