/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The audio and transition files of the real ROMs' packs: every ADPCM sample a WAV file, every song a MIDI file and a JSON
 * file, no raw file left in those folders, the whoosh sprite of the USA v1.1 ROM as sorted PNG frames, the pack serving the
 * ROM's own audio bytes back, and no N64 string in a pack manifest, a JSON file or a MIDI file. The argument is a folder
 * holding baserom.<id>.z64 for each ROM. A ROM that is not there is skipped, and none at all skips the test. */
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

enum { SKIPPED = 77, AUDIO_MEMBER = 3 };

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

/* The sorted names of a folder with the given suffix. */
static size_t list(const char *dir, const char *suffix, char ***names) {
    DIR *d = opendir(dir);
    Test_Check(d != NULL, "open a folder");
    size_t count = 0, capacity = 0;
    *names = NULL;
    for (struct dirent *e; (e = readdir(d));) {
        size_t n = strlen(e->d_name), k = strlen(suffix);
        if (e->d_name[0] == '.' || n < k || strcmp(e->d_name + n - k, suffix) != 0)
            continue;
        if (count == capacity) {
            capacity = capacity ? 2 * capacity : 64;
            char **grown = (char **)realloc((void *)*names, capacity * sizeof **names);
            Test_Check(grown != NULL, "grow the list");
            *names = grown;
        }
        (*names)[count] = strdup(e->d_name);
        Test_Check((*names)[count] != NULL, "name");
        count++;
    }
    closedir(d);
    if (count) /* an empty folder has no array to sort */
        qsort((void *)*names, count, sizeof **names, by_name);
    return count;
}

static void numbered(char **names, size_t count, const char *suffix, const char *what) {
    for (size_t i = 0; i < count; i++) {
        char want[32];
        (void)snprintf(want, sizeof want, "%04zu%s", i, suffix);
        if (strcmp(names[i], want) != 0) {
            (void)fprintf(stderr, "%s: file %zu is %s, want %s\n", what, i, names[i], want);
            Test_Check(false, "the files are numbered in order");
        }
    }
}

static void release(char **names, size_t count) {
    for (size_t i = 0; i < count; i++)
        free(names[i]);
    free((void *)names);
}

static bool mentions_n64(const char *text, size_t size) {
    for (size_t i = 0; i + 3 <= size; i++)
        if ((text[i] == 'n' || text[i] == 'N') &&text[i + 1] == '6' && text[i + 2] == '4')
            return true;
    return false;
}

static size_t audited;

/* No file name of a pack, and no text in its manifest, its JSON files or its MIDI files, names the N64. */
static int audit_entry(const char *path, const struct stat *st, int flag, struct FTW *ftw) {
    (void)ftw;
    const char *leaf = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;
    if (mentions_n64(leaf, strlen(leaf))) {
        (void)fprintf(stderr, "n64 in a file name: %s\n", path);
        Test_Check(false, "no file name names the N64");
    }
    size_t n = strlen(path);
    bool text = (n > 5 && !strcmp(path + n - 5, ".json")) || (n > 4 && !strcmp(path + n - 4, ".mid"));
    if (flag != FTW_F || !text)
        return 0;
    FILE *f = fopen(path, "rb");
    Test_Check(f != NULL, "open a text file of the pack");
    char *bytes = malloc((size_t)st->st_size + 1);
    Test_Check(bytes && fread(bytes, 1, (size_t)st->st_size, f) == (size_t)st->st_size, "read a text file of the pack");
    Test_Check(!fclose(f), "close a text file of the pack");
    if (mentions_n64(bytes, (size_t)st->st_size)) {
        (void)fprintf(stderr, "n64 in the text of %s\n", path);
        Test_Check(false, "no text of the pack names the N64");
    }
    free(bytes);
    audited++;
    return 0;
}

static void check_rom(const char *rom_dir, const char *id, const char *work) {
    char rom_path[1100], stage[1100], again[1100], dir[1200], path[1300];
    (void)snprintf(rom_path, sizeof rom_path, "%s/baserom.%s.z64", rom_dir, id);
    InstRom rom = {0};
    Test_Check(inst_rom_load(&rom, &inst_game, rom_path) == INST_ROM_SUPPORTED && rom.dump && !strcmp(rom.dump->id, id),
               "the ROM is the one its file name says");
    (void)snprintf(stage, sizeof stage, "%s/%s", work, id);
    (void)snprintf(again,sizeof again, "%s/%s-again", work, id);
    Test_Check(!mkdir(stage, 0755) && !mkdir(again, 0755), "the stages");
    Test_Check(!inst_ragewars_pack_stage(&inst_game, &rom, stage), "extract the pack");

    char **names, **songs, **json, **everything;
    (void)snprintf(dir, sizeof dir, "%s/audio/adpcm", stage);
    size_t wavs = list(dir, ".wav", &names), all = list(dir, "", &everything);
    printf("media pack %s: %zu wav files among %zu files in audio/adpcm\n", id, wavs, all);
    Test_Check(wavs > 0 && wavs == all, "every ADPCM sample is a wav file and nothing else is there");
    numbered(names, wavs, ".wav", "adpcm");
    if (!strcmp(id, "us-rev1"))
        Test_Check(wavs == 251, "the USA v1.1 ROM holds 251 samples");
    release(names, wavs);
    release(everything, all);
    (void)snprintf(dir, sizeof dir, "%s/audio/sequence", stage);
    size_t mids = list(dir, ".mid", &songs), jsons = list(dir, ".json", &json);
    all = list(dir, "", &everything);
    printf("media pack %s: %zu mid files and %zu json files among %zu files in audio/sequence\n", id, mids, jsons, all);
    Test_Check(mids > 0 && mids == jsons && all == mids + jsons, "every song is a mid and a json file and nothing else is there");
    numbered(songs, mids, ".mid", "sequence");
    numbered(json, jsons, ".json", "sequence");
    if (!strcmp(id, "us-rev1"))
        Test_Check(mids == 9, "the USA v1.1 ROM holds 9 songs");
    release(songs, mids);
    release(json, jsons);
    release(everything, all);
    (void)snprintf(path, sizeof path, "%s/audio/sequence_raw", stage);
    Test_Check(access(path, F_OK), "no song layout was left raw");

    if (!strcmp(id, "us-rev1")) {
        (void)snprintf(dir, sizeof dir, "%s/textures/transitions/whoosh", stage);
        size_t frames = list(dir, ".png", &names), others = list(dir, "", &everything);
        printf("media pack %s: %zu whoosh frames, first %s last %s\n", id, frames, frames ? names[0] : "-",
               frames ? names[frames - 1] : "-");
        Test_Check(frames == 12 && others == frames, "the whoosh sprite is a folder of its 12 PNG frames");
        numbered(names, frames, ".png", "whoosh");
        release(names, frames);
        release(everything, others);
        (void)snprintf(path, sizeof path, "%s/textures/sprites/0003", stage);
        Test_Check(access(path, F_OK), "sprite 103 is not a numbered sprite folder");
    }

    audited = 0;
    Test_Check(!nftw(stage, audit_entry, 16, FTW_PHYS), "walk the pack");
    printf("media pack %s: %zu manifest, JSON and MIDI files name no N64\n", id, audited);
    Test_Check(audited > 2, "the audit read the manifest, the JSON files and the MIDI files");

    /* the pack serves the ROM's audio bytes back, and keeps doing so when retained */
    InstPack *pack = inst_ragewars_pack_open(&inst_game, stage);
    Test_Check(pack != NULL, "open the extracted pack");
    size_t offset, size;
    Test_Check(inst_pack_range(pack, AUDIO_MEMBER, &offset, &size), "the audio member");
    uint8_t *served = malloc(size), *copied = malloc(size);
    Test_Check(served && copied && !inst_pack_read(pack, offset, served, size), "read the audio member");
    Test_Check(!memcmp(served, rom.bytes + offset, size), "the pack serves the ROM's audio byte for byte");
    Test_Check(!inst_ragewars_pack_retain(pack, stage, again), "retain the pack");
    InstPack *copy = inst_ragewars_pack_open(&inst_game, again);
    Test_Check(copy != NULL, "open the retained pack");
    Test_Check(!inst_pack_read(copy, offset, copied, size) && !memcmp(copied, served, size),
               "the retained pack serves the same audio");
    inst_pack_close(copy);
    inst_pack_close(pack);
    free(served);
    free(copied);
    inst_rom_free(&rom);
}

int main(int argc, char **argv) {
    static const char *const ids[] = {"us-rev1", "us", "eu", "eu-x", "de"};
    const char *rom_dir = argc > 1 ? argv[1] : "";
    const char *work = argc > 2 ? argv[2] : "media_pack_work";
    size_t checked = 0;
    clear(work);
    Test_Check(!mkdir(work, 0755), "the work folder");
    inst_world_set_fact(every_stream, NULL);
    for (size_t i = 0; rom_dir[0] && i < sizeof ids / sizeof *ids; i++) {
        char rom_path[1100];
        (void)snprintf(rom_path, sizeof rom_path, "%s/baserom.%s.z64", rom_dir, ids[i]);
        if (access(rom_path, R_OK)) {
            printf("media pack %s: no ROM, skipped\n", ids[i]);
            continue;
        }
        check_rom(rom_dir, ids[i], work);
        checked++;
    }
    if (!checked) {
        puts("media pack: no ROM given, skipped");
        return SKIPPED;
    }
    printf("media pack: %zu ROMs ok\n", checked);
    return 0;
}
