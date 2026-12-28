/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The lifecycle of the pack backed cache sections over many restarts: bind, root sections, level
 * opens up to the limit, closes, reopens and unbind. Pack_LevelOpen is a faked seam over synthetic
 * sections, the virtual file system is the real one over a generated tree. Each cycle must lay out
 * and read the same, and leave no memory behind. */
#include <ftw.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "PORT/GAME_FAIL.H"
#include "assets/pack_additive.h"
#include "level/level_build.h"
#include "level/level_draw.h"
#include "level/level_root.h"
#include "SCENE/LEVEL_SECTIONS.H"
#include "motech/pack.h"
#include "motech/status.h"
#include "qcommon/com_threads.h"
#include "sys/sys_jobs.h"
#include "test_check.h"
#include "../test_text.h"

#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#include <sanitizer/allocator_interface.h>
#define HEAP_BYTES_KNOWN 1
#endif
#endif

#define CHECK(x) Test_Check((x), #x)

enum { LEVELS = 13, ROOTS = 24, OPEN_MAX = 4, CYCLES = 24, WARM_CYCLES = 3, SLACK = 16 };

static jmp_buf s_stop;
static char s_stopText[256];
static Sys_Jobs *s_pool;
static int s_liveLevels;
static int s_liveSections;
static int s_waits;

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    Test_TextList(s_stopText, sizeof s_stopText, format, args);
    va_end(args);
    longjmp(s_stop, 1);
}

Sys_Jobs *Com_ThreadsJobs(void) {
    return s_pool;
}

void Cache_WaitForResourceLoads(void) {
    s_waits++;
}

void *Cache_RequestResource(s32 unused, u32 key, u32 source, u32 size, u32 mode, uintptr_t owner,
                            void *tag, const char *spare, u32 direct) {
    (void)unused, (void)key, (void)source, (void)size, (void)mode;
    (void)owner, (void)tag, (void)spare, (void)direct;
    return NULL;
}

static size_t level_section_size(uint32_t id, int section) {
    return 5 + (size_t)section * 7 + (size_t)id;
}

static unsigned char level_section_byte(uint32_t id, int section) {
    return (unsigned char)(0x40 + section + (int)id * 16);
}

int Pack_LevelOpen(MoTechVfs *vfs, uint32_t id, Pack_Level *out) {
    (void)vfs;
    memset(out, 0, sizeof *out);
    out->id = id;
    out->sections = calloc(LEVELS, sizeof out->sections[0]);
    CHECK(out->sections != NULL);
    for (int i = 0; i < LEVELS; i++) {
        Pack_LevelSectionData *section = &out->sections[out->section_count++];
        Test_Text(section->name, sizeof section->name, "%s", Cache_LevelSectionName(i));
        section->size = level_section_size(id, i);
        section->bytes = malloc(section->size);
        CHECK(section->bytes != NULL);
        memset(section->bytes, level_section_byte(id, i), section->size);
        s_liveSections++;
    }
    s_liveLevels++;
    return MOTECH_OK;
}

void Pack_LevelClose(Pack_Level *level) {
    for (size_t i = 0; i < level->section_count; i++) {
        free(level->sections[i].bytes);
        s_liveSections--;
    }
    free(level->sections);
    memset(level, 0, sizeof *level);
    s_liveLevels--;
}

int Pack_LevelSection(const Pack_Level *level, const char *name, const uint8_t **bytes,
                      size_t *size) {
    for (size_t i = 0; i < level->section_count; i++) {
        if (strcmp(level->sections[i].name, name) == 0) {
            *bytes = level->sections[i].bytes;
            *size = level->sections[i].size;
            return MOTECH_OK;
        }
    }
    return MOTECH_ERR_NOT_FOUND;
}

/* No additive pack is mounted, so no level is a pack arena and no root group grows. */
const Pack_Arena *Pack_ArenaByLevel(uint32_t level) {
    (void)level;
    return NULL;
}

int Level_Open(MoTechVfs *vfs, uint32_t level, Level **out, char *why, size_t capacity) {
    (void)vfs, (void)level, (void)out, (void)why, (void)capacity;
    return MOTECH_ERR_NOT_FOUND;
}

void Level_Close(Level *level) {
    (void)level;
}

const LevelBytes *Level_Section(const Level *level, int section) {
    (void)level, (void)section;
    return NULL;
}

void Level_SetInPlay(const Level *level) {
    (void)level;
}

void LevelDraw_Release(void) {}

uint32_t LevelRoot_End(void) {
    return 0;
}

void LevelRoot_CarryBits(int group, void *old, size_t old_size, void *fresh, size_t size) {
    (void)group, (void)old, (void)old_size, (void)fresh, (void)size;
}

int LevelRoot_Extend(MoTechVfs *vfs, int group, void **bytes, size_t *size, char *why, size_t capacity) {
    (void)vfs, (void)group, (void)bytes, (void)size, (void)why, (void)capacity;
    return MOTECH_OK;
}

static void write_root_tree(const char *root) {
    char path[256];
    unsigned char bytes[64];
    Test_Text(path, sizeof path, "%s/data", root);
    CHECK(mkdir(path, 0700) == 0);
    Test_Text(path, sizeof path, "%s/data/world", root);
    CHECK(mkdir(path, 0700) == 0);
    for (int i = 0; i < ROOTS; i++) {
        if (Cache_RootSectionName(i) == NULL) {
            continue;
        }
        Test_Text(path, sizeof path, "%s/data/world/%s.bin", root, Cache_RootSectionName(i));
        memset(bytes, 0x10 + i, sizeof bytes);
        FILE *file = fopen(path, "wb");
        CHECK(file != NULL);
        CHECK(fwrite(bytes, 1, 20 + (size_t)i, file) == 20 + (size_t)i);
        CHECK(fclose(file) == 0);
    }
}

static int remove_entry(const char *path, const struct stat *status, int type, struct FTW *walk) {
    (void)status, (void)type, (void)walk;
    return remove(path);
}

static uint64_t mix(uint64_t digest, uint64_t value) {
    return (digest ^ value) * 0x100000001B3ULL;
}

/* What one mapped section holds: every byte of it is the same. */
typedef struct Mapping {
    uint32_t base;
    uint32_t size;
    unsigned char want;
} Mapping;

/* Reads a whole section and its slack into memory poisoned with fill, and returns a digest of what
 * arrived. */
static uint64_t read_section(const Mapping *mapping, int fill) {
    const uint32_t base = mapping->base;
    const uint32_t size = mapping->size;
    unsigned char got[256];
    uint64_t digest = 0;
    CHECK((size_t)size + SLACK + 1 < sizeof got);

    memset(got, fill, sizeof got);
    CHECK(Cache_SourceRead(base, size + SLACK + 1, got) == MOTECH_ERR_NOT_FOUND);
    for (size_t i = 0; i < sizeof got; i++) {
        CHECK(got[i] == (unsigned char)fill);
    }
    CHECK(Cache_SourceRead(base, size + SLACK, got) == MOTECH_OK);
    for (uint32_t i = 0; i < size + SLACK; i++) {
        CHECK(got[i] == (i < size ? mapping->want : 0));
        digest = mix(digest, got[i]);
    }
    CHECK(got[size + SLACK] == (unsigned char)fill);
    return digest;
}

/* One restart. Returns a digest of the layout relative to the first mapping and of every byte read.
 */
static uint64_t run_cycle(MoTechVfs *vfs, int cycle, int fill, uint32_t *highest) {
    CacheSectionSet *levels[OPEN_MAX];
    uint64_t digest = 0;

    CHECK(Scene_LevelsBind(vfs) == MOTECH_OK);
    const CacheSectionSet *root = Cache_RootSections();
    CHECK(Cache_RootSections() == root && root->count == ROOTS);
    const uint32_t origin = root->base[0];
    /* An address is never handed out twice, over restarts too. */
    CHECK(origin > *highest);
    for (int i = 0; i < ROOTS; i++) {
        if (Cache_RootSectionName(i) == NULL) {
            CHECK(root->base[i] == 0 && root->size[i] == 0 && root->root_data[i] == NULL);
            continue;
        }
        CHECK(root->base[i] % 16 == 0 && root->base[i] > *highest);
        CHECK(Cache_SectionSize(root, i) == 20 + i);
        CHECK((uint32_t)Cache_SectionKey(root, i) == root->base[i]);
        *highest = root->base[i] + root->size[i];
        digest = mix(digest, root->base[i] - origin);
        const Mapping mapping = {root->base[i], root->size[i], (unsigned char)(0x10 + i)};
        digest = mix(digest, read_section(&mapping, fill));
    }

    for (int slot = 0; slot < OPEN_MAX; slot++) {
        levels[slot] = Cache_LevelOpen((uint32_t)slot);
        CHECK(levels[slot]->count == LEVELS && levels[slot]->id == (uint32_t)slot);
        for (int i = 0; i < LEVELS; i++) {
            CHECK(levels[slot]->base[i] % 16 == 0 && levels[slot]->base[i] > *highest);
            CHECK(levels[slot]->size[i] == level_section_size((uint32_t)slot, i));
            *highest = levels[slot]->base[i] + levels[slot]->size[i];
            digest = mix(digest, levels[slot]->base[i] - origin);
            const Mapping mapping = {levels[slot]->base[i], levels[slot]->size[i],
                                     level_section_byte((uint32_t)slot, i)};
            digest = mix(digest, read_section(&mapping, fill));
        }
    }
    CHECK(s_liveLevels == OPEN_MAX && s_liveSections == OPEN_MAX * LEVELS);

    /* A fifth level stops the run before it opens or allocates anything. */
    if (setjmp(s_stop) == 0) {
        (void)Cache_LevelOpen(7);
        CHECK(!"a fifth level opened");
    }
    CHECK(strstr(s_stopText, "already open") != NULL && s_liveLevels == OPEN_MAX);

    /* Close one slot, flush its mapping and load another level into it. */
    const int victim = cycle % OPEN_MAX;
    const uint32_t gone = levels[victim]->base[0];
    const int waits = s_waits;
    Cache_LevelClose(levels[victim]);
    CHECK(s_waits == waits + 1 && s_liveLevels == OPEN_MAX - 1);
    unsigned char byte = (unsigned char)fill;
    CHECK(Cache_SourceRead(gone, 1, &byte) == MOTECH_ERR_NOT_FOUND && byte == (unsigned char)fill);
    levels[victim] = Cache_LevelOpen((uint32_t)victim);
    CHECK(levels[victim]->base[0] > *highest);
    *highest = levels[victim]->base[LEVELS - 1] + levels[victim]->size[LEVELS - 1];
    digest = mix(digest, levels[victim]->base[0] - origin);

    /* Every other cycle closes the levels itself. The rest leaves them to the unbind. */
    const uint32_t rootBase = root->base[0];
    const uint32_t levelBase = levels[(victim + 1) % OPEN_MAX]->base[0];
    if (cycle % 2 == 0) {
        for (int i = 0; i < OPEN_MAX; i++) {
            Cache_LevelClose(levels[(victim + i) % OPEN_MAX]);
        }
    }
    Scene_LevelsUnbind();
    CHECK(s_liveLevels == 0 && s_liveSections == 0);
    CHECK(Cache_SourceRead(rootBase, 1, &byte) == MOTECH_ERR_NOT_FOUND);
    CHECK(Cache_SourceRead(levelBase, 1, &byte) == MOTECH_ERR_NOT_FOUND);
    if (setjmp(s_stop) == 0) {
        (void)Scene_LevelsVfs();
        CHECK(!"the vfs stayed bound");
    }
    return digest;
}

int main(void) {
    char root[] = "/tmp/memory_sections_XXXXXX";
    uint32_t highest = 0;
    uint64_t expected[OPEN_MAX] = {0};

    CHECK(mkdtemp(root) != NULL);
    write_root_tree(root);
    MoTechVfs *vfs = motech_vfs_create();
    CHECK(vfs != NULL);
    motech_vfs_set_fs(vfs, motech_fs_host());
    CHECK(motech_vfs_add_layer(vfs, "pack", root) == MOTECH_OK);
    s_pool = Sys_JobsCreate(1, 0);
    CHECK(s_pool != NULL);

#ifdef HEAP_BYTES_KNOWN
    size_t settled = 0;
#endif
    for (int cycle = 0; cycle < CYCLES; cycle++) {
        /* The victim slot repeats every four cycles and the poison changes every four, so each
         * victim runs over both poisons and all of its runs must agree. */
        const int fill = cycle % (2 * OPEN_MAX) < OPEN_MAX ? 0xA5 : 0x5A;
        const uint64_t digest = run_cycle(vfs, cycle, fill, &highest);
        if (cycle < OPEN_MAX) {
            expected[cycle] = digest;
        }
        CHECK(digest == expected[cycle % OPEN_MAX]);
#ifdef HEAP_BYTES_KNOWN
        /* Reachable growth escapes the leak check at exit, so the live byte count is held to its
         * warm value. */
        if (cycle == WARM_CYCLES) {
            settled = __sanitizer_get_current_allocated_bytes();
        } else if (cycle > WARM_CYCLES) {
            CHECK(__sanitizer_get_current_allocated_bytes() == settled);
        }
#endif
    }

    Sys_JobsDestroy(s_pool);
    motech_vfs_destroy(vfs);
    CHECK(nftw(root, remove_entry, 8, FTW_DEPTH | FTW_PHYS) == 0);
    puts("memory cache sections: all checks passed");
    return 0;
}
