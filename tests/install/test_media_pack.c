/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The audio and transition files of a real USA v1.1 ROM's pack: every ADPCM sample a WAV file, every song a MIDI file and
 * a JSON file, no raw payload file left in those folders, the whoosh sprite as sorted PNG frames, and the pack serving
 * the ROM's own audio bytes back. Skips without a ROM. */
#define _XOPEN_SOURCE 700
#include "../test_check.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_world.h"
#include <dirent.h>
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { SKIPPED = 77, AUDIO_MEMBER = 3, SAMPLES = 251, SONGS = 9 };

static int remove_entry(const char *path, const struct stat *st, int flag, struct FTW *ftw) {
    (void)st, (void)flag, (void)ftw;
    return remove(path);
}

static void clear(const char *path) {
    if (!access(path, F_OK))
        Test_Check(!nftw(path, remove_entry, 16, FTW_DEPTH | FTW_PHYS), "clear a folder");
}

static bool every_stream(uint32_t rom, const uint8_t *block, size_t size, void *context) {
    (void)rom, (void)block, (void)size, (void)context;
    return true;
}

static int by_name(const void *a, const void *b) {
    return strcmp(*(char *const *)a, *(char *const *)b);
}

/* The sorted names of a folder with the given suffix. Others are counted in other. */
static size_t list(const char *dir, const char *suffix, char ***names, size_t *other) {
    DIR *d = opendir(dir);
    Test_Check(d != NULL, "open a folder");
    size_t count = 0, capacity = 0;
    *names = NULL;
    *other = 0;
    for (struct dirent *e; (e = readdir(d));) {
        size_t n = strlen(e->d_name), k = strlen(suffix);
        if (e->d_name[0] == '.')
            continue;
        if (n < k || strcmp(e->d_name + n - k, suffix)) {
            ++*other;
            continue;
        }
        if (count == capacity) {
            capacity = capacity ? 2 * capacity : 64;
            *names = realloc(*names, capacity * sizeof **names);
            Test_Check(*names != NULL, "grow the list");
        }
        (*names)[count] = strdup(e->d_name);
        Test_Check((*names)[count] != NULL, "name");
        count++;
    }
    closedir(d);
    qsort(*names, count, sizeof **names, by_name);
    return count;
}

static void numbered(char **names, size_t count, const char *suffix, const char *what) {
    for (size_t i = 0; i < count; i++) {
        char want[32];
        snprintf(want, sizeof want, "%04zu%s", i, suffix);
        if (strcmp(names[i], want)) {
            fprintf(stderr, "%s: file %zu is %s, want %s\n", what, i, names[i], want);
            Test_Check(false, "the files are numbered in order");
        }
    }
}

int main(int argc, char **argv) {
    const char *rom_path = argc > 1 && argv[1][0] ? argv[1] : getenv("RAGE_TEST_ROM");
    const char *work = argc > 2 ? argv[2] : "media_pack_work";
    if (!rom_path || !rom_path[0]) {
        puts("media pack: no ROM given, skipped");
        return SKIPPED;
    }
    InstRom rom = {0};
    Test_Check(inst_rom_load(&rom, &inst_game, rom_path) == INST_ROM_SUPPORTED && rom.dump &&
                   !strcmp(rom.dump->id, "us-rev1"),
               "a USA v1.1 ROM");
    clear(work);
    Test_Check(!mkdir(work, 0755), "the work folder");
    char stage[1024], again[1024], dir[1100];
    snprintf(stage, sizeof stage, "%s/stage", work);
    snprintf(again, sizeof again, "%s/again", work);
    Test_Check(!mkdir(stage, 0755) && !mkdir(again, 0755), "the stages");
    inst_world_set_fact(every_stream, NULL);
    Test_Check(!inst_ragewars_pack_stage(&inst_game, &rom, stage), "extract the pack");

    char **names;
    size_t other;
    snprintf(dir, sizeof dir, "%s/audio/adpcm", stage);
    size_t wavs = list(dir, ".wav", &names, &other);
    printf("media pack: %zu wav files, %zu other files in audio/adpcm\n", wavs, other);
    Test_Check(wavs == SAMPLES && !other, "all 251 samples are wav files and nothing else is there");
    numbered(names, wavs, ".wav", "adpcm");
    snprintf(dir, sizeof dir, "%s/audio/sequence", stage);
    size_t songs = list(dir, ".mid", &names, &other);
    char **json;
    size_t json_count = list(dir, ".json", &json, &other);
    char **everything;
    size_t entries = list(dir, "", &everything, &other);
    printf("media pack: %zu mid files and %zu json files among %zu files in audio/sequence\n", songs, json_count, entries);
    Test_Check(songs == SONGS && json_count == SONGS && entries == 2 * SONGS,
               "all 9 songs are mid and json files and nothing else is there");
    numbered(names, songs, ".mid", "sequence");
    numbered(json, json_count, ".json", "sequence");
    char path[1200];
    snprintf(path, sizeof path, "%s/audio/sequence_raw", stage);
    Test_Check(access(path, F_OK), "no song layout was left raw");
    snprintf(dir, sizeof dir, "%s/textures/transitions/whoosh", stage);
    size_t frames = list(dir, ".png", &names, &other);
    printf("media pack: %zu whoosh frames, first %s last %s, %zu other files\n", frames, frames ? names[0] : "-",
           frames ? names[frames - 1] : "-", other);
    Test_Check(frames == 12 && !other, "the whoosh sprite is a folder of its 12 PNG frames");
    numbered(names, frames, ".png", "whoosh");
    snprintf(path, sizeof path, "%s/textures/sprites/0003", stage);
    Test_Check(access(path, F_OK), "sprite 103 is not a numbered sprite folder");

    /* the pack serves the ROM's audio bytes back, and keeps doing so when retained */
    InstPack *pack = inst_ragewars_pack_open(&inst_game, stage);
    Test_Check(pack != NULL, "open the extracted pack");
    size_t offset, size;
    Test_Check(inst_pack_range(pack, AUDIO_MEMBER, &offset, &size), "the audio member");
    uint8_t *served = malloc(size);
    Test_Check(served && !inst_pack_read(pack, offset, served, size), "read the audio member");
    Test_Check(!memcmp(served, rom.bytes + offset, size), "the pack serves the ROM's audio byte for byte");
    Test_Check(!inst_ragewars_pack_retain(pack, stage, again), "retain the pack");
    InstPack *copy = inst_ragewars_pack_open(&inst_game, again);
    Test_Check(copy != NULL, "open the retained pack");
    uint8_t *copied = malloc(size);
    Test_Check(copied && !inst_pack_read(copy, offset, copied, size) && !memcmp(copied, served, size),
               "the retained pack serves the same audio");
    inst_pack_close(copy);
    inst_pack_close(pack);
    free(served);
    free(copied);
    inst_rom_free(&rom);
    puts("media pack: ok");
    return 0;
}
