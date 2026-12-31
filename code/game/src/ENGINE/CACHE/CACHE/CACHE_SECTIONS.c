/**
 * @module Pack backed sections of the root world data and of the open levels.
 *
 * See SCENE/LEVEL_SECTIONS.H. A level opens through Pack_LevelOpen as one Sys_Jobs job and the caller waits on its
 * fence. Every section is mapped into a flat resource address space that Cache_SourceRead serves to the resource
 * cache, so the section bytes are read once and never copied until a request asks for them.
 */
#include <assert.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_additive.h"
#include "level/level_build.h"
#include "level/level_draw.h"
#include "level/level_root.h"
#include "motech/pack.h"
#include "motech/status.h"
#include "PORT/GAME_FAIL.H"
#include "PORT/LOAD_SOURCE.H"
#include "qcommon/com_threads.h"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "SCENE/LEVEL_SECTIONS.H"
#include "sys/sys_jobs.h"

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "the pack binaries are little endian");

enum {
    REGION_MAX = 128,
    REGION_FIRST_ADDRESS = 0x10000,
    REGION_LAST_ADDRESS = 0x7FFFFFF0,
    REGION_ALIGN = 16,
    REGION_GAP = 32,
    REGION_SLACK = 16,
    LEVEL_SECTION_COUNT = 13,
    ROOT_SECTION_COUNT = 24,
    REQUEST_MODE_SECTION = 27,
    LEVEL_NAME_SECTION = 8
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
    "link_group_types", NULL, "bloodlust_levels_index", NULL, "bloodlust_weapon_data"};

static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static Region s_regions[REGION_MAX];
static uint32_t s_next = REGION_FIRST_ADDRESS;
static MoTechVfs *s_vfs;
static CacheSectionSet *s_root;
static uint32_t s_rootArenaEnd; /* LevelRoot_End when the root sections were extended */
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

/* The groups read by level number: the warp destinations and the four lists beside the level index. */
static bool root_group_grows(int index) {
    if (index == 1) {
        return true;
    }
    return index >= 5 && index <= 8;
}

/**
 * Adds the rows of the pack arenas to a root group that is read by level number.
 * @param root The root set, which records a section that grew.
 * @param index Root section index.
 * @param data The bytes of the section, replaced by a longer copy when it grew.
 * @param size Their count.
 */
static void root_extend(CacheSectionSet *root, int index, void **data, size_t *size) {
    char why[256] = "";
    const void *read = *data;
    if (!root_group_grows(index)) {
        return;
    }
    if (LevelRoot_Extend(Scene_LevelsVfs(), index, data, size, why, sizeof why) != MOTECH_OK) {
        G_Fatal("%s", why);
    }
    if (*data != read) {
        root->root_extended |= 1u << (unsigned)index;
    }
}

/**
 * Reads one root section, adds the pack arenas to it and maps it.
 * @param root The root set, which takes the bytes.
 * @param index Root section index with a name.
 */
static void root_read(CacheSectionSet *root, int index) {
    char path[96];
    void *data = NULL;
    size_t size = 0;
    if (snprintf(path, sizeof path, "data/world/%s.bin", k_rootNames[index]) < 0) {
        G_Fatal("the path of root world section %d did not format", index);
    }
    const int status = motech_vfs_read(Scene_LevelsVfs(), path, &data, &size);
    if (status != MOTECH_OK) {
        G_Fatal("required root world section %d (%s) did not read from %s: status %d", index, k_rootNames[index], path, status);
    }
    root->root_extended &= ~(1u << (unsigned)index);
    root_extend(root, index, &data, &size);
    root->root_data[index] = data;
    root->size[index] = (uint32_t)size;
    root->base[index] = region_add(data, (uint32_t)size, k_rootNames[index]);
}

/**
 * Releases the bytes of a root section.
 * @param data The bytes.
 * @param extended True when the pack arenas made them longer, which allocated them anew.
 */
static void root_free(void *data, bool extended) {
    if (extended) {
        free(data);
    } else {
        motech_vfs_free(data);
    }
}

/**
 * Opens the root world sections the first time and gives the set afterwards.
 * @return The root set. A missing required section stops the run with its name.
 */
const CacheSectionSet *Cache_RootSections(void) {
    if (s_root != NULL) {
        return s_root;
    }
    CacheSectionSet *root = calloc(1, sizeof *root);
    if (root == NULL) {
        G_Fatal("no memory for the root world section set");
    }
    s_rootArenaEnd = LevelRoot_End();
    for (int i = 0; i < ROOT_SECTION_COUNT; i++) {
        if (k_rootNames[i] != NULL) {
            root_read(root, i);
        }
    }
    root->count = ROOT_SECTION_COUNT;
    s_root = root;
    return s_root;
}

/**
 * Builds the root sections that hold a row for each pack arena again, after a live refresh added arenas. The state the
 * game wrote into the bit sets is kept. The caller takes the new addresses before the next level loads.
 * @return True when the sections were built again, false when they are not open or no arena was added.
 */
bool Cache_RefreshRootSections(void) {
    static const int k_grown[] = {1, 5, 6, 7, 8};
    if (s_root == NULL || LevelRoot_End() == s_rootArenaEnd) {
        return false;
    }
    Cache_WaitForResourceLoads();
    s_rootArenaEnd = LevelRoot_End();
    for (size_t n = 0; n < sizeof k_grown / sizeof k_grown[0]; n++) {
        const int i = k_grown[n];
        void *old = s_root->root_data[i];
        const uint32_t old_size = s_root->size[i];
        const uint32_t old_base = s_root->base[i];
        const bool extended = (s_root->root_extended & (1u << (unsigned)i)) != 0;
        root_read(s_root, i);
        LevelRoot_CarryBits(i, old, old_size, s_root->root_data[i], s_root->size[i]);
        region_remove(old_base);
        root_free(old, extended);
    }
    return true;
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
 * Maps one section of a level.
 * @param set The level set.
 * @param index Level section index.
 * @param bytes Section bytes.
 * @param size Section size.
 */
static void level_map(CacheSectionSet *set, int index, const uint8_t *bytes, size_t size) {
    set->size[index] = (uint32_t)size;
    set->base[index] = region_add(bytes, (uint32_t)size, k_levelNames[index]);
}

/**
 * Opens a cartridge level through Pack_LevelOpen on the Sys_Jobs pool and maps its sections.
 * @param set The level set, its id stated.
 */
static void level_open_cartridge(CacheSectionSet *set) {
    Sys_Jobs *pool = Com_ThreadsJobs();
    Sys_JobFence fence = {0};
    LevelOpenJob job = {.vfs = Scene_LevelsVfs(), .id = set->id, .out = &set->level};
    if (pool == NULL) {
        G_Fatal("level %u cannot open: the job pool is not running", (unsigned)set->id);
    }
    Sys_JobsSubmitOrRun(pool, level_open_job, &job, &fence);
    Sys_JobsWait(pool, &fence);
    if (job.status != MOTECH_OK) {
        G_Fatal("Pack_LevelOpen of level %u failed with status %d", (unsigned)set->id, job.status);
    }
    for (int i = 0; i < LEVEL_SECTION_COUNT; i++) {
        const uint8_t *bytes = NULL;
        size_t size = 0;
        const int status = Pack_LevelSection(&set->level, k_levelNames[i], &bytes, &size);
        if (status != MOTECH_OK) {
            G_Fatal("required level %u section %d (%s) failed with status %d", (unsigned)set->id, i, k_levelNames[i], status);
        }
        level_map(set, i, bytes, size);
    }
}

/**
 * Builds a pack arena and maps its sections.
 * @param set The level set, its id stated.
 */
static void level_open_arena(CacheSectionSet *set) {
    char why[256] = "";
    if (Level_Open(Scene_LevelsVfs(), set->id, &set->arena, why, sizeof why) != MOTECH_OK) {
        G_Fatal("%s", why);
    }
    for (int i = 0; i < LEVEL_SECTION_COUNT; i++) {
        const LevelBytes *section = Level_Section(set->arena, i);
        level_map(set, i, section->data, section->size);
    }
}

/**
 * Opens one level or pack arena, maps its sections and sets the arena in play.
 * @param id Level id.
 * @return The level set. A missing level stops the run.
 */
CacheSectionSet *Cache_LevelOpen(uint32_t id) {
    CacheSectionSet *set;
    int slot = -1;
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
    if (id >= PACK_LEVEL_FIRST) {
        level_open_arena(set);
    } else {
        level_open_cartridge(set);
    }
    Level_SetInPlay(set->arena);
    set->count = LEVEL_SECTION_COUNT;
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
    if (set->arena != NULL) {
        LevelDraw_Release();
        Level_Close(set->arena);
    } else {
        Pack_LevelClose(&set->level);
    }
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
                root_free(s_root->root_data[i], (s_root->root_extended & (1u << (unsigned)i)) != 0);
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
        const char *world_label = set->is_level ? "level" : "root world";
        const char *space = name != NULL ? " " : "";
        G_Fatal("%s section %d%s%s is not in the pack", world_label, index, space, name != NULL ? name : "");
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
 * @return The cache node handle. A request that yields no node stops the run.
 */
void **Cache_RequestSection(const CacheSectionSet *set, s32 index, void *world, void *decoder, const void *tag) {
    const u32 key = (u32)Cache_SectionKey(set, index);
    const u32 size = (u32)Cache_SectionSize(set, index);
    void **node = (void **)Cache_RequestResource(0, key, key, size, REQUEST_MODE_SECTION, (uintptr_t)world, decoder, tag, 1);
    if (node == NULL) {
        const char *world_label = set->is_level ? "level" : "root world";
        G_Fatal("%s section %d (%s) at %#x of %u bytes did not load", world_label, (int)index,
                set->is_level ? Cache_LevelSectionName(index) : Cache_RootSectionName(index), (unsigned)key, (unsigned)size);
    }
    return node;
}

/**
 * Copies bytes and zero fills the rest of the destination.
 * @param destination Buffer of capacity bytes.
 * @param capacity Size of destination.
 * @param data The bytes.
 * @param size Their count.
 * @return Bytes copied.
 */
static s32 copy_section(void *destination, s32 capacity, const void *data, size_t size) {
    const s32 copied = size < (size_t)capacity ? (s32)size : capacity;
    memcpy(destination, data, (size_t)copied);
    memset((uint8_t *)destination + copied, 0, (size_t)(capacity - copied));
    return copied;
}

/**
 * Reads one section of any level straight from the pack. A pack arena has its title for section 8 and no other.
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
    if (capacity < 0) {
        G_Fatal("level section %d was given a buffer of %d bytes", index, capacity);
    }
    if (id >= PACK_LEVEL_FIRST) {
        const Pack_Arena *arena = Pack_ArenaByLevel(id);
        if (arena == NULL || index != LEVEL_NAME_SECTION) {
            G_Fatal("level %u section %d (%s) cannot be read: only the title of a pack arena can", (unsigned)id, index, name);
        }
        return copy_section(destination, capacity, arena->title, strlen(arena->title));
    }
    if (snprintf(path, sizeof path, "levels/%04u/%s.bin", (unsigned)id, name) < 0) {
        G_Fatal("the path of level %u section %d did not format", (unsigned)id, index);
    }
    status = motech_vfs_read(Scene_LevelsVfs(), path, &data, &size);
    if (status != MOTECH_OK) {
        G_Fatal("reading %s failed with status %d", path, status);
    }
    copied = copy_section(destination, capacity, data, size);
    motech_vfs_free(data);
    return copied;
}
