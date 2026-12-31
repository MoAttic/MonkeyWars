/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pack backed section layer of the resource cache: the root world sections read from data/world, a level opened
 * through Pack_LevelOpen on a Sys_Jobs pool, the resource address space that serves the cache, the slack of the word
 * counted reads, a closed level that leaves no mapping, and the stops for a missing section. Pack_LevelOpen is a faked
 * seam, the virtual file system is the real one over a generated tree. */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "assets/pack_additive.h"
#include "level/level_build.h"
#include "level/level_draw.h"
#include "level/level_root.h"
#include "motech/pack.h"
#include "motech/status.h"
#include "PORT/GAME_FAIL.H"
#include "qcommon/com_threads.h"
#include "SCENE/LEVEL_SECTIONS.H"
#include "sys/sys_jobs.h"

static int failures;
#define CHECK(x) do { if (!(x)) check_failed(__LINE__, #x); } while (0)

/* A report that cannot be written stops the test, so no failure passes unseen. */
static void check_failed(int line, const char *what) {
    if (fprintf(stderr, "cache_sections:%d: %s\n", line, what) < 0) {
        abort();
    }
    failures++;
}

/* Formats a test path or name, which must fit. */
static void format(char *out, size_t capacity, const char *pattern, ...) {
    va_list args;
    va_start(args, pattern);
    const int length = vsnprintf(out, capacity, pattern, args);
    va_end(args);
    if (length < 0 || (size_t)length >= capacity) {
        abort();
    }
}

enum { FATAL_EXIT = 42 };

static int s_fatalPipe = -1; /* Set only in the child of expects_fatal. */
static Sys_Jobs *s_pool;
static int s_levelOpens;
static int s_levelCloses;

/* The fatal seam ends the process, as the game's does. An expected stop runs in a child, which hands the text to its
 * parent. */
_Noreturn void G_Fatal(const char *pattern, ...) {
    char text[256];
    va_list args;
    va_start(args, pattern);
    if (vsnprintf(text, sizeof text, pattern, args) < 0) {
        abort();
    }
    va_end(args);
    if (s_fatalPipe < 0) {
        if (fprintf(stderr, "cache_sections: unexpected stop: %s\n", text) < 0) {
            _exit(1);
        }
        _exit(1);
    }
    _exit(write(s_fatalPipe, text, strlen(text)) == (ssize_t)strlen(text) ? FATAL_EXIT : 1);
}

Sys_Jobs *Com_ThreadsJobs(void) {
    return s_pool;
}

void Cache_WaitForResourceLoads(void) {}

void *Cache_RequestResource(s32, u32, u32, u32, u32, uintptr_t, void *, const char *, u32) {
    return NULL;
}

/* A level whose sections are named by the test. Sections 0 to 8 are the required ones. */
static int s_levelHasSection[13];

int Pack_LevelOpen(MoTechVfs *vfs, uint32_t id, Pack_Level *out) {
    (void)vfs;
    s_levelOpens++;
    memset(out, 0, sizeof *out);
    out->id = id;
    out->sections = calloc(13, sizeof out->sections[0]);
    if (out->sections == NULL) {
        abort();
    }
    for (int i = 0; i < 13; i++) {
        static const char *names[13] = {"level_info", "collision", "level_paths", "animated_instances", "grid_bounds",
                                        "scene_index", "sky_layers", "actor_links", "section_08", "nav_points",
                                        "nav_links", "nav_vision", "visibility"};
        if (!s_levelHasSection[i]) {
            continue;
        }
        Pack_LevelSectionData *section = &out->sections[out->section_count++];
        format(section->name, sizeof section->name, "%s", names[i]);
        section->size = 16 + (size_t)i;
        section->bytes = malloc(section->size);
        if (section->bytes == NULL) {
            abort();
        }
        memset(section->bytes, 0x40 + i + (int)id, section->size);
    }
    return MOTECH_OK;
}

void Pack_LevelClose(Pack_Level *level) {
    s_levelCloses++;
    for (size_t i = 0; i < level->section_count; i++) {
        free(level->sections[i].bytes);
    }
    free(level->sections);
    memset(level, 0, sizeof *level);
}

int Pack_LevelSection(const Pack_Level *level, const char *name, const uint8_t **bytes, size_t *size) {
    for (size_t i = 0; i < level->section_count; i++) {
        if (strcmp(level->sections[i].name, name) == 0) {
            *bytes = level->sections[i].bytes;
            *size = level->sections[i].size;
            return MOTECH_OK;
        }
    }
    return MOTECH_ERR_NOT_FOUND;
}

/* The pack arena seams: one arena of an invented pack whose sections are one byte longer than their index, and a root
 * extension that gives the warp group one row more. */
static const Pack_Arena s_yard = {.level = PACK_LEVEL_FIRST,
                                  .pack = "fixture",
                                  .id = "yard",
                                  .name = "fixture:yard",
                                  .title = "Yard",
                                  .directory = "levels/fixture/yard"};
struct Level {
    LevelBytes sections[LEVEL_PARTS];
    uint8_t bytes[LEVEL_PARTS][LEVEL_PARTS + 1];
};
static struct Level s_arena;
static const Level *s_inPlay;
static int s_arenaCloses;
static int s_drawReleases;

const Pack_Arena *Pack_ArenaByLevel(uint32_t level) {
    return level == PACK_LEVEL_FIRST ? &s_yard : NULL;
}

int Level_Open(MoTechVfs *vfs, uint32_t level, Level **out, char *why, size_t capacity) {
    (void)vfs;
    if (level != PACK_LEVEL_FIRST) {
        format(why, capacity, "level %u: no pack holds this arena", (unsigned)level);
        return MOTECH_ERR_NOT_FOUND;
    }
    for (int i = 0; i < LEVEL_PARTS; i++) {
        memset(s_arena.bytes[i], 0x70 + i, (size_t)i + 1);
        s_arena.sections[i] = (LevelBytes){.data = s_arena.bytes[i], .size = (size_t)i + 1};
    }
    *out = &s_arena;
    return MOTECH_OK;
}

void Level_Close(Level *level) {
    s_arenaCloses++;
    if (s_inPlay == level) {
        s_inPlay = NULL;
    }
}

const LevelBytes *Level_Section(const Level *level, int section) {
    return &level->sections[section];
}

void Level_SetInPlay(const Level *level) {
    s_inPlay = level;
}

void LevelDraw_Release(void) {
    s_drawReleases++;
}

static uint32_t s_arenaEnd = PACK_LEVEL_FIRST + 1;
static unsigned s_carried;

uint32_t LevelRoot_End(void) {
    return s_arenaEnd;
}

void LevelRoot_CarryBits(int group, void *old, size_t old_size, void *fresh, size_t size) {
    CHECK(old != NULL && fresh != NULL && old != fresh && old_size == size);
    s_carried |= 1u << (unsigned)group;
}

int LevelRoot_Extend(MoTechVfs *vfs, int group, void **bytes, size_t *size, char *why, size_t capacity) {
    (void)vfs;
    (void)why;
    (void)capacity;
    CHECK(group == 1 || (group >= 5 && group <= 8));
    if (group == 8) {
        uint8_t *longer = malloc(*size + 1);
        if (longer == NULL) {
            abort();
        }
        memcpy(longer, *bytes, *size);
        longer[*size] = 0x99;
        motech_vfs_free(*bytes);
        *bytes = longer;
        *size += 1;
    }
    return MOTECH_OK;
}

/* Runs a call in a child process and tells whether it stopped with both texts. The pool is stopped across the fork, so
 * the child starts from one thread and makes a pool of its own. */
static int expects_fatal(void (*call)(void), const char *want, const char *also) {
    char text[256] = "";
    int ends[2];
    int status = 0;
    Sys_JobsDestroy(s_pool);
    s_pool = NULL;
    if (pipe(ends) != 0) {
        return 0;
    }
    const pid_t child = fork();
    if (child == 0) {
        (void)close(ends[0]);
        s_fatalPipe = ends[1];
        s_pool = Sys_JobsCreate(1, 0);
        call();
        _exit(1);
    }
    (void)close(ends[1]);
    const ssize_t length = read(ends[0], text, sizeof text - 1);
    (void)close(ends[0]);
    const int waited = child > 0 && waitpid(child, &status, 0) == child;
    s_pool = Sys_JobsCreate(1, 0);
    return waited && s_pool != NULL && length > 0 && WIFEXITED(status) && WEXITSTATUS(status) == FATAL_EXIT
           && strstr(text, want) != NULL && strstr(text, also) != NULL;
}

static CacheSectionSet *s_stopSet;
static uint32_t s_stopLevel;

static void open_level(void) {
    (void)Cache_LevelOpen(s_stopLevel);
}

static void read_past_level(void) {
    (void)Cache_SectionKey(s_stopSet, 13);
}

static void request_collision(void) {
    (void)Cache_RequestSection(s_stopSet, 1, NULL, NULL, NULL);
}

static void open_root(void) {
    (void)Cache_RootSections();
}

static void key_retired_group(void) {
    (void)Cache_SectionKey(Cache_RootSections(), 22);
}

static void copy_arena_collision(void) {
    char name[64];
    (void)Cache_LevelSectionCopy(PACK_LEVEL_FIRST, 1, name, 63);
}

static void copy_absent_name(void) {
    char name[64];
    (void)Cache_LevelSectionCopy(8, 8, name, 63);
}

/* A pack arena opens through Level_Open, is in play until it closes and reads its title without being open. */
static void test_pack_arena(void) {
    uint8_t got[40];
    char name[64];
    const CacheSectionSet *root = Cache_RootSections();
    CHECK(Cache_SectionSize(root, 8) == 29 && Cache_SectionSize(root, 7) == 27);
    CHECK(Cache_SourceRead(root->base[8] + 28, 1, got) == MOTECH_OK && got[0] == 0x99);

    CacheSectionSet *set = Cache_LevelOpen(PACK_LEVEL_FIRST);
    CHECK(set->count == 13 && set->arena == &s_arena && s_inPlay == &s_arena && s_levelOpens == 2);
    CHECK(Cache_SectionSize(set, 12) == 13 && Cache_SourceRead(set->base[3], 4, got) == MOTECH_OK && got[0] == 0x73);
    Cache_LevelClose(set);
    CHECK(s_drawReleases == 1 && s_arenaCloses == 1 && s_inPlay == NULL && s_levelCloses == 2);

    memset(name, 0x7F, sizeof name);
    CHECK(Cache_LevelSectionCopy(PACK_LEVEL_FIRST, 8, name, 63) == 4);
    CHECK(strcmp(name, "Yard") == 0 && name[62] == 0 && name[63] == 0x7F);
    CHECK(expects_fatal(copy_arena_collision, "collision", ""));
    s_stopLevel = PACK_LEVEL_FIRST + 1;
    CHECK(expects_fatal(open_level, "no pack holds", ""));
}

/* Writes one file of a generated pack tree. */
static void put(const char *root, const char *relative, const void *bytes, size_t size) {
    char path[512];
    char parent[512];
    FILE *file;
    format(path, sizeof path, "%s/%s", root, relative);
    format(parent, sizeof parent, "%s", path);
    for (char *slash = strchr(parent + strlen(root) + 1, '/'); slash != NULL; slash = strchr(slash + 1, '/')) {
        *slash = 0;
        mkdir(parent, 0700);
        *slash = '/';
    }
    file = fopen(path, "wb");
    CHECK(file != NULL);
    if (file != NULL) {
        CHECK(fwrite(bytes, 1, size, file) == size);
        CHECK(fclose(file) == 0);
    }
}

static void put_root_section(const char *root, int index, size_t size) {
    uint8_t bytes[64];
    char relative[96];
    memset(bytes, 0x10 + index, sizeof bytes);
    format(relative, sizeof relative, "data/world/%s.bin", Cache_RootSectionName(index));
    put(root, relative, bytes, size);
}

static void test_names(void) {
    CHECK(strcmp(Cache_RootSectionName(0), "objects_index") == 0);
    CHECK(strcmp(Cache_RootSectionName(5), "levels_index") == 0);
    CHECK(strcmp(Cache_RootSectionName(8), "warp_dests") == 0);
    CHECK(strcmp(Cache_RootSectionName(21), "bloodlust_levels_index") == 0);
    CHECK(strcmp(Cache_RootSectionName(23), "bloodlust_weapon_data") == 0);
    CHECK(Cache_RootSectionName(20) == NULL && Cache_RootSectionName(22) == NULL);
    CHECK(Cache_RootSectionName(24) == NULL && Cache_RootSectionName(-1) == NULL);
    CHECK(strcmp(Cache_LevelSectionName(0), "level_info") == 0);
    CHECK(strcmp(Cache_LevelSectionName(1), "collision") == 0);
    CHECK(strcmp(Cache_LevelSectionName(12), "visibility") == 0);
    CHECK(Cache_LevelSectionName(13) == NULL);
}

/* Every named root section is required: a missing 21 stops the run with its name. */
static void test_missing_root_section(const char *root) {
    for (int i = 0; i < 24; i++) {
        if (Cache_RootSectionName(i) != NULL && i != 21) {
            put_root_section(root, i, 20 + (size_t)i);
        }
    }
    CHECK(expects_fatal(open_root, "bloodlust_levels_index", "section 21"));
}

static void test_root_and_levels(const char *root) {
    const CacheSectionSet *set;
    uint8_t got[40];
    /* Root sections 0 to 19, 21 and 23 are the 22 live groups. The game reads neither group 20 nor group 22. */
    put_root_section(root, 21, 24);
    set = Cache_RootSections();
    CHECK(set->count == 24);
    CHECK(set->base[20] == 0 && set->base[22] == 0 && set->base[21] != 0 && set->base[23] != 0);
    CHECK(set->base[0] != 0 && set->base[1] > set->base[0]);
    CHECK(Cache_SectionKey(set, 5) == (s32)set->base[5]);
    CHECK(Cache_SectionSize(set, 5) == 25);
    CHECK(Cache_SourceRead(set->base[3], 8, got) == MOTECH_OK && got[0] == 0x13 && got[7] == 0x13);

    /* A word counted read rounds past the end: up to 16 bytes read as zero, more is refused. */
    memset(got, 0xFF, sizeof got);
    CHECK(Cache_SourceRead(set->base[0] + 16, 20, got) == MOTECH_OK);
    CHECK(got[0] == 0x10 && got[3] == 0x10 && got[4] == 0 && got[19] == 0);
    CHECK(Cache_SourceRead(set->base[0] + 16, 40, got) == MOTECH_ERR_NOT_FOUND);
    CHECK(Cache_SourceRead(0x20, 4, got) == MOTECH_ERR_NOT_FOUND);
    CHECK(Cache_RootSections() == set);

    /* With no new arena the sections stay. A new one builds those with arena rows again, at new addresses. */
    CHECK(!Cache_RefreshRootSections() && s_carried == 0);
    const uint32_t levelsBase = set->base[5];
    const uint32_t texturesBase = set->base[3];
    const uint32_t warpsSize = set->size[8];
    s_arenaEnd++;
    CHECK(Cache_RefreshRootSections());
    CHECK(s_carried == ((1u << 1u) | (1u << 5u) | (1u << 6u) | (1u << 7u) | (1u << 8u)));
    CHECK(set->base[5] > levelsBase && set->base[3] == texturesBase && set->size[8] == warpsSize);
    CHECK(Cache_SourceRead(levelsBase, 4, got) == MOTECH_ERR_NOT_FOUND);
    CHECK(Cache_SourceRead(set->base[5], 4, got) == MOTECH_OK && got[0] == 0x15);
    CHECK(!Cache_RefreshRootSections());

    /* A level opens on the pool, maps its sections and counts one past the highest present. */
    for (int i = 0; i < 13; i++) {
        s_levelHasSection[i] = 1;
    }
    CacheSectionSet *first = Cache_LevelOpen(3);
    CHECK(first != NULL && first->count == 13 && s_levelOpens == 1);
    CHECK(Cache_SectionSize(first, 1) == 17 && Cache_SectionSize(first, 12) == 28);
    CHECK(Cache_SourceRead(first->base[2], 4, got) == MOTECH_OK && got[0] == 0x40 + 2 + 3);
    const uint32_t firstBase = first->base[0];
    CHECK(Cache_SectionKey(first, 10) == (s32)first->base[10]);
    s_stopSet = first;
    CHECK(expects_fatal(read_past_level, "section 13", ""));

    /* A request that yields no cache node stops the run naming the section. */
    CHECK(expects_fatal(request_collision, "collision", "did not load"));

    /* Closing the level removes its mapping, and a second level never reuses the address range. */
    Cache_LevelClose(first);
    CHECK(s_levelCloses == 1);
    CHECK(Cache_SourceRead(firstBase, 4, got) == MOTECH_ERR_NOT_FOUND);
    CacheSectionSet *second = Cache_LevelOpen(4);
    CHECK(second->base[0] > firstBase);
    Cache_LevelClose(second);
    Cache_LevelClose(NULL);
}

static void test_missing_sections(const char *root) {
    /* Section 5 was required before and so is 9: every level section is required. */
    static const int missing[] = {5, 9};
    for (size_t m = 0; m < sizeof missing / sizeof missing[0]; m++) {
        char want[16];
        s_levelHasSection[missing[m]] = 0;
        format(want, sizeof want, "section %d", missing[m]);
        s_stopLevel = 9;
        CHECK(expects_fatal(open_level, want, ""));
        s_levelHasSection[missing[m]] = 1;
    }

    /* Retired root group 22 has no name and no section. */
    CHECK(expects_fatal(key_retired_group, "section 22", ""));
    (void)root;
}

static void test_level_name(const char *root) {
    char name[64];
    memset(name, 0x7F, sizeof name);
    put(root, "levels/0007/section_08.bin", "Lava Pit", 8);
    CHECK(Cache_LevelSectionCopy(7, 8, name, 63) == 8);
    CHECK(memcmp(name, "Lava Pit", 8) == 0 && name[8] == 0 && name[62] == 0 && name[63] == 0x7F);
    CHECK(expects_fatal(copy_absent_name, "section_08", ""));
}

int main(void) {
    char root[] = "/tmp/cache_sections_XXXXXX";
    MoTechVfs *vfs;
    if (mkdtemp(root) == NULL) {
        check_failed(__LINE__, "no temp directory");
        return 1;
    }
    vfs = motech_vfs_create();
    motech_vfs_set_fs(vfs, motech_fs_host());
    CHECK(vfs != NULL && motech_vfs_add_layer(vfs, "pack", root) == MOTECH_OK);
    CHECK(Scene_LevelsBind(NULL) == MOTECH_ERR_INVALID);
    CHECK(Scene_LevelsBind(vfs) == MOTECH_OK && Scene_LevelsVfs() == vfs);
    s_pool = Sys_JobsCreate(1, 0);
    CHECK(s_pool != NULL);

    test_names();
    test_missing_root_section(root);
    test_root_and_levels(root);
    test_missing_sections(root);
    test_level_name(root);
    CHECK(s_levelOpens == 2 && s_levelCloses == 2);
    test_pack_arena();

    Scene_LevelsUnbind();
    Sys_JobsDestroy(s_pool);
    motech_vfs_destroy(vfs);
    if (failures == 0 && printf("cache_sections: all checks passed\n") < 0) {
        return 1;
    }
    return failures == 0 ? 0 : 1;
}
