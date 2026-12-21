/**
 * @module Pack backed sections of the root world data and of the open levels.
 *
 * See SCENE/LEVEL_SECTIONS.H. A level opens through Pack_LevelOpen as one Sys_Jobs job and the caller waits on its
 * fence. Every section is mapped into a flat resource address space that Cache_SourceRead serves to the resource
 * cache, so the section bytes are read once and never copied until a request asks for them.
 */
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/pack.h"
#include "motech/status.h"
#include "PORT/GAME_FAIL.H"
#include "PORT/LOAD_SOURCE.H"
#include "qcommon/com_threads.h"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "SCENE/LEVEL_SECTIONS.H"
#include "sys/sys_jobs.h"

enum {
    REGION_MAX = 128,
    REGION_FIRST_ADDRESS = 0x10000,
    REGION_LAST_ADDRESS = 0x7FFFFFF0,
    REGION_ALIGN = 16,
    REGION_GAP = 32,
    REGION_SLACK = 16,
    LEVEL_SECTION_COUNT = 13,
    ROOT_SECTION_COUNT = 24,
    REQUEST_MODE_SECTION = 27
};

typedef struct Region {
    uint32_t base;
    uint32_t size;
    const uint8_t *bytes;
    bool used;
} Region;

typedef struct LevelOpenJob {
    MoTechVfs *vfs;
    uint32_t id;
    Pack_Level *out;
    int status;
} LevelOpenJob;

static const char *const k_levelNames[LEVEL_SECTION_COUNT] = {
    "level_info", "collision", "level_paths", "animated_instances", "grid_bounds", "scene_index", "sky_layers",
    "actor_links", "section_08", "nav_points", "nav_links", "nav_vision", "visibility"};

static const char *const k_rootNames[ROOT_SECTION_COUNT] = {
    "objects_index", "scene_geometry", "object_types", "textures_index", "particle_effects", "levels_index",
    "section_06", "section_07", "warp_dests", "binaries_index", "object_types_extra", "particle_swooshes",
    "section_12", "curves", "rumble_labels", "section_15", "sprites_index", "section_17", "cinemas_index",
    "link_group_types", "section_20", "bloodlust_levels_index", "section_22", "bloodlust_weapon_data"};

static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static Region s_regions[REGION_MAX];
static uint32_t s_next = REGION_FIRST_ADDRESS;
static MoTechVfs *s_vfs;
static CacheSectionSet *s_root;
static CacheSectionSet *s_levels[4];

/**
 * Gives the schema name of a root world section.
 * @param index Root section index 0 to 23.
 * @return The name, or null outside the table.
 */
const char *Cache_RootSectionName(s32 index) {
    return index >= 0 && index < ROOT_SECTION_COUNT ? k_rootNames[index] : NULL;
}

/**
 * Gives the schema name of a level section.
 * @param index Level section index 0 to 12.
 * @return The name, or null outside the table.
 */
const char *Cache_LevelSectionName(s32 index) {
    return index >= 0 && index < LEVEL_SECTION_COUNT ? k_levelNames[index] : NULL;
}

/**
 * Binds the section layer to the mounted pack.
 * @param vfs The mounted virtual file system.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null vfs.
 */
int Scene_LevelsBind(MoTechVfs *vfs) {
    if (vfs == NULL) {
        return MOTECH_ERR_INVALID;
    }
    s_vfs = vfs;
    return MOTECH_OK;
}

/**
 * Gives the bound virtual file system.
 * @return The vfs. An unbound layer stops the run.
 */
MoTechVfs *Scene_LevelsVfs(void) {
    if (s_vfs == NULL) {
        G_Fatal("the level section layer is not bound to a pack: Scene_LevelsBind was not called");
    }
    return s_vfs;
}

/**
 * Maps section bytes into the resource address space.
 * @param bytes Section bytes, which stay valid until Region_Remove.
 * @param size Section size in bytes.
 * @param name Section name for the failure text.
 * @return The base address of the mapping.
 */
static uint32_t region_add(const uint8_t *bytes, uint32_t size, const char *name) {
    uint32_t base;
    pthread_mutex_lock(&s_lock);
    base = (s_next + (REGION_ALIGN - 1)) & ~(uint32_t)(REGION_ALIGN - 1);
    if ((uint64_t)base + size + REGION_GAP > REGION_LAST_ADDRESS) {
        G_Fatal("the resource address space is exhausted at section %s of %u bytes", name, (unsigned)size);
    }
    for (int i = 0; i < REGION_MAX; i++) {
        if (!s_regions[i].used) {
            s_regions[i] = (Region){.base = base, .size = size, .bytes = bytes, .used = true};
            s_next = base + size + REGION_GAP;
            pthread_mutex_unlock(&s_lock);
            return base;
        }
    }
    G_Fatal("the resource section table is full at %d sections, adding %s", REGION_MAX, name);
}

/**
 * Drops the mapping that starts at an address.
 * @param base Base address returned by region_add.
 */
static void region_remove(uint32_t base) {
    pthread_mutex_lock(&s_lock);
    for (int i = 0; i < REGION_MAX; i++) {
        if (s_regions[i].used && s_regions[i].base == base) {
            s_regions[i].used = false;
            break;
        }
    }
    pthread_mutex_unlock(&s_lock);
}

/**
 * Finds the bytes behind a resource address.
 * @param source Address in the resource space.
 * @param bytes Bytes wanted.
 * @param destination Receives the bytes, with up to 16 bytes past the section end read as zero.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND when no section holds the address or the read runs past the slack.
 */
int Cache_SourceRead(uint32_t source, uint32_t bytes, void *destination) {
    int status = MOTECH_ERR_NOT_FOUND;
    pthread_mutex_lock(&s_lock);
    for (int i = 0; i < REGION_MAX; i++) {
        const Region *region = &s_regions[i];
        if (region->used && source >= region->base && source - region->base < region->size) {
            const uint32_t offset = source - region->base;
            const uint32_t available = region->size - offset;
            const uint32_t copied = bytes < available ? bytes : available;
            if (bytes - copied <= REGION_SLACK) {
                memcpy(destination, region->bytes + offset, copied);
                memset((uint8_t *)destination + copied, 0, bytes - copied);
                status = MOTECH_OK;
            }
            break;
        }
    }
    pthread_mutex_unlock(&s_lock);
    return status;
}

/**
 * Gives the highest present index plus one and stops the run when a required section is absent.
 * @param present Which indices were found.
 * @param total Entries in present.
 * @param required Indices below this must be present.
 * @param describe Set kind for the failure text.
 * @return The section count.
 */
static s32 section_count(const bool *present, int total, int required, const char *describe) {
    s32 count = 0;
    for (int i = 0; i < total; i++) {
        if (present[i]) {
            count = i + 1;
        } else if (i < required) {
            G_Fatal("required %s section %d is missing from the pack", describe, i);
        }
    }
    return count;
}

/**
 * Opens the root world sections the first time and gives the set afterwards.
 * @return The root set. A missing required section stops the run with its name.
 */
const CacheSectionSet *Cache_RootSections(void) {
    bool present[CACHE_SECTION_MAX] = {false};
    char path[96];
    if (s_root != NULL) {
        return s_root;
    }
    s_root = calloc(1, sizeof *s_root);
    if (s_root == NULL) {
        G_Fatal("no memory for the root world section set");
    }
    for (int i = 0; i < ROOT_SECTION_COUNT; i++) {
        void *data = NULL;
        size_t size = 0;
        int status;
        snprintf(path, sizeof path, "data/world/%s.bin", k_rootNames[i]);
        status = motech_vfs_read(Scene_LevelsVfs(), path, &data, &size);
        if (status == MOTECH_ERR_NOT_FOUND) {
            continue;
        }
        if (status != MOTECH_OK) {
            G_Fatal("reading %s failed with status %d", path, status);
        }
        s_root->root_data[i] = data;
        s_root->size[i] = (uint32_t)size;
        s_root->base[i] = region_add(data, (uint32_t)size, k_rootNames[i]);
        present[i] = true;
    }
    s_root->count = section_count(present, ROOT_SECTION_COUNT, CACHE_ROOT_REQUIRED, "root world");
    return s_root;
}

/**
 * Worker body of a level open.
 * @param context The LevelOpenJob to run.
 */
static void level_open_job(void *context) {
    LevelOpenJob *job = context;
    job->status = Pack_LevelOpen(job->vfs, job->id, job->out);
}

/**
 * Opens one level through Pack_LevelOpen on the Sys_Jobs pool and maps its sections.
 * @param id Level id.
 * @return The level set. A missing level stops the run.
 */
CacheSectionSet *Cache_LevelOpen(uint32_t id) {
    bool present[CACHE_SECTION_MAX] = {false};
    Sys_Jobs *pool = Com_ThreadsJobs();
    Sys_JobFence fence = {0};
    CacheSectionSet *set;
    LevelOpenJob job;
    int slot = -1;
    if (pool == NULL) {
        G_Fatal("level %u cannot open: the job pool is not running", (unsigned)id);
    }
    for (int i = 0; i < (int)(sizeof s_levels / sizeof s_levels[0]); i++) {
        if (s_levels[i] == NULL) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        G_Fatal("level %u cannot open: %d levels are already open", (unsigned)id, (int)(sizeof s_levels / sizeof s_levels[0]));
    }
    set = calloc(1, sizeof *set);
    if (set == NULL) {
        G_Fatal("no memory for the section set of level %u", (unsigned)id);
    }
    set->is_level = 1;
    set->id = id;
    job = (LevelOpenJob){.vfs = Scene_LevelsVfs(), .id = id, .out = &set->level};
    Sys_JobsSubmitOrRun(pool, level_open_job, &job, &fence);
    Sys_JobsWait(pool, &fence);
    if (job.status != MOTECH_OK) {
        G_Fatal("Pack_LevelOpen of level %u failed with status %d", (unsigned)id, job.status);
    }
    for (int i = 0; i < LEVEL_SECTION_COUNT; i++) {
        const uint8_t *bytes = NULL;
        size_t size = 0;
        const int status = Pack_LevelSection(&set->level, k_levelNames[i], &bytes, &size);
        if (status == MOTECH_ERR_NOT_FOUND) {
            continue;
        }
        if (status != MOTECH_OK) {
            G_Fatal("level %u section %s failed with status %d", (unsigned)id, k_levelNames[i], status);
        }
        set->size[i] = (uint32_t)size;
        set->base[i] = region_add(bytes, (uint32_t)size, k_levelNames[i]);
        present[i] = true;
    }
    set->count = section_count(present, LEVEL_SECTION_COUNT, CACHE_LEVEL_REQUIRED, "level");
    s_levels[slot] = set;
    return set;
}

/**
 * Waits for the loads that read the level, then closes it and drops its mapping.
 * @param set A set from Cache_LevelOpen.
 */
void Cache_LevelClose(CacheSectionSet *set) {
    if (set == NULL) {
        return;
    }
    Cache_WaitForResourceLoads();
    for (int i = 0; i < LEVEL_SECTION_COUNT; i++) {
        if (set->size[i] != 0 || set->base[i] != 0) {
            region_remove(set->base[i]);
        }
    }
    for (int i = 0; i < (int)(sizeof s_levels / sizeof s_levels[0]); i++) {
        if (s_levels[i] == set) {
            s_levels[i] = NULL;
        }
    }
    Pack_LevelClose(&set->level);
    free(set);
}

/**
 * Releases the root sections and every open level and clears the binding.
 */
void Scene_LevelsUnbind(void) {
    for (int i = 0; i < (int)(sizeof s_levels / sizeof s_levels[0]); i++) {
        Cache_LevelClose(s_levels[i]);
    }
    if (s_root != NULL) {
        Cache_WaitForResourceLoads();
        for (int i = 0; i < ROOT_SECTION_COUNT; i++) {
            if (s_root->root_data[i] != NULL) {
                region_remove(s_root->base[i]);
                motech_vfs_free(s_root->root_data[i]);
            }
        }
        free(s_root);
        s_root = NULL;
    }
    s_vfs = NULL;
}

/**
 * Checks that a section index is present in a set.
 * @param set A root or level set.
 * @param index Section index.
 * @return The index.
 */
static s32 section_checked(const CacheSectionSet *set, s32 index) {
    const char *name = set->is_level ? Cache_LevelSectionName(index) : Cache_RootSectionName(index);
    if (name == NULL || index >= set->count || set->base[index] == 0) {
        G_Fatal("%s section %d%s%s is not in the pack", set->is_level ? "level" : "root world", index,
                name != NULL ? " " : "", name != NULL ? name : "");
    }
    return index;
}

/**
 * Gives the resource address of a section.
 * @param set A root or level set.
 * @param index Section index.
 * @return The base address.
 */
s32 Cache_SectionKey(const CacheSectionSet *set, s32 index) {
    return (s32)set->base[section_checked(set, index)];
}

/**
 * Gives the byte size of a section.
 * @param set A root or level set.
 * @param index Section index.
 * @return The size.
 */
s32 Cache_SectionSize(const CacheSectionSet *set, s32 index) {
    return (s32)set->size[section_checked(set, index)];
}

/**
 * Requests one section of a set through the resource cache on the caller.
 * @param set A root or level set.
 * @param index Section index.
 * @param world Owner passed to the decoder.
 * @param decoder Decoder of the section, or null for raw bytes.
 * @param tag Spare tag passed to the request.
 * @return The cache node handle.
 */
void **Cache_RequestSection(const CacheSectionSet *set, s32 index, void *world, void *decoder, void *tag) {
    const u32 key = (u32)Cache_SectionKey(set, index);
    return (void **)Cache_RequestResource(0, key, key, (u32)Cache_SectionSize(set, index), REQUEST_MODE_SECTION,
                                          (uintptr_t)world, decoder, tag, 1);
}

/**
 * Reads one section of any level straight from the pack.
 * @param id Level id.
 * @param index Level section index.
 * @param destination Buffer that receives up to capacity bytes, zero filled past the section.
 * @param capacity Size of destination.
 * @return Bytes copied.
 */
s32 Cache_LevelSectionCopy(uint32_t id, s32 index, void *destination, s32 capacity) {
    char path[96];
    void *data = NULL;
    size_t size = 0;
    const char *name = Cache_LevelSectionName(index);
    s32 copied;
    int status;
    if (name == NULL) {
        G_Fatal("level section %d has no name in the pack schema", index);
    }
    snprintf(path, sizeof path, "levels/%04u/%s.bin", (unsigned)id, name);
    status = motech_vfs_read(Scene_LevelsVfs(), path, &data, &size);
    if (status != MOTECH_OK) {
        G_Fatal("reading %s failed with status %d", path, status);
    }
    copied = (s32)size < capacity ? (s32)size : capacity;
    memcpy(destination, data, (size_t)copied);
    memset((uint8_t *)destination + copied, 0, (size_t)(capacity - copied));
    motech_vfs_free(data);
    return copied;
}
