#ifndef SCENE_LEVEL_SECTIONS_H
#define SCENE_LEVEL_SECTIONS_H
/**
 * @module Pack backed sections of the root world data and of one open level.
 *
 * Every section the game reads by index lives in the imported pack: the root world sections as data/world/<name>.bin
 * and the level sections inside levels/NNNN, which Pack_LevelOpen reads on the Sys_Jobs pool. A pack arena, from id
 * PACK_LEVEL_FIRST up, has its sections built by Level_Open in the same forms. Each section is mapped
 * into one flat resource address space. The resource cache keys and reads by an address in that space, so a section
 * that holds a pack directory keeps working: the offsets inside it add to the section base. Closing a level drops its
 * mapping and its address range is never reused, so a stale cache node can never answer for a later level.
 */
#include <stddef.h>
#include <stdint.h>

#include "assets/pack_level.h"
#include "motech/pack.h"
#include "TYPES.H"

enum {
    /** Most sections a set holds: the root world has 24 and a level 13. */
    CACHE_SECTION_MAX = 24
};

/**
 * The sections of the root world data or of one level.
 * The count comes first so the game reads it as the directory count: 24 for the root world and 13 for a level.
 * Every named section is required. Root sections 20 and 22 are retired and have no name.
 */
typedef struct CacheSectionSet {
    s32 count;
    uint32_t base[CACHE_SECTION_MAX];
    uint32_t size[CACHE_SECTION_MAX];
    int is_level;
    uint32_t id;
    Pack_Level level;
    void *root_data[CACHE_SECTION_MAX];
    /** Root sections that took rows of pack arenas: their bytes come from malloc and not from the pack layer. */
    uint32_t root_extended;
    /** The pack arena of a level set from id PACK_LEVEL_FIRST up, null for a cartridge level. */
    struct Level *arena;
} CacheSectionSet;

/**
 * Binds the section layer to the mounted pack. Called once at startup before any level or world section is read.
 * @param vfs The mounted virtual file system, which must outlive the binding.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null vfs.
 */
int Scene_LevelsBind(MoTechVfs *vfs);

/**
 * Releases the root sections and every open level and clears the binding.
 */
void Scene_LevelsUnbind(void);

/**
 * Gives the bound virtual file system.
 * @return The vfs. An unbound layer stops the run.
 */
MoTechVfs *Scene_LevelsVfs(void);

/**
 * Opens the root world sections the first time and gives the set afterwards.
 * @return The root set. A missing required section stops the run with its name.
 */
const CacheSectionSet *Cache_RootSections(void);

/**
 * Builds the root sections that hold a row for each pack arena again, after a live refresh added arenas. The state the
 * game wrote into the bit sets is kept. The caller takes the new addresses before the next level loads.
 * @return True when the sections were built again, false when they are not open or no arena was added.
 */
bool Cache_RefreshRootSections(void);

/**
 * Opens one level through Pack_LevelOpen on the Sys_Jobs pool, or a pack arena through Level_Open, and maps its
 * sections. It sets the arena in play: the pack arena, or none for a cartridge level.
 * @param id Level id, the number of its levels/NNNN directory, or that of a pack arena.
 * @return The level set, owned by the cache until Cache_LevelClose. A missing level stops the run.
 */
CacheSectionSet *Cache_LevelOpen(uint32_t id);

/**
 * Waits for the loads that read the level, then closes it and drops its mapping.
 * @param set A set from Cache_LevelOpen. Null does nothing.
 */
void Cache_LevelClose(CacheSectionSet *set);

/**
 * Gives the resource address of a section.
 * @param set A root or level set.
 * @param index Section index in the pack schema numbering.
 * @return The base address. An absent section stops the run with the section name.
 */
[[nodiscard]] s32 Cache_SectionKey(const CacheSectionSet *set, s32 index);

/**
 * Gives the byte size of a section.
 * @param set A root or level set.
 * @param index Section index in the pack schema numbering.
 * @return The size. An absent section stops the run with the section name.
 */
[[nodiscard]] s32 Cache_SectionSize(const CacheSectionSet *set, s32 index);

/**
 * Requests one section of a set through the resource cache on the caller.
 * @param set A root or level set.
 * @param index Section index in the pack schema numbering.
 * @param world Owner passed to the decoder.
 * @param decoder Decoder of the section, or null for raw bytes.
 * @param tag Spare tag passed to the request.
 * @return The cache node handle. A request that yields no node stops the run.
 */
[[nodiscard]] void **Cache_RequestSection(const CacheSectionSet *set, s32 index, void *world, void *decoder, const void *tag);

/**
 * Reads one section of any level straight from the pack without opening the level geometry.
 * Used for the level name, which the menus read for levels that are not loaded. A pack arena answers section 8 with
 * its title and stops the run for any other section.
 * @param id Level id.
 * @param index Section index in the level numbering.
 * @param destination Buffer that receives up to capacity bytes.
 * @param capacity Size of destination.
 * @return Bytes copied. A missing section stops the run with its name.
 */
s32 Cache_LevelSectionCopy(uint32_t id, s32 index, void *destination, s32 capacity);

/**
 * Gives the schema name of a root world section.
 * @param index Root section index 0 to 23.
 * @return The name used in data/world/<name>.bin, or null for an index outside the table.
 */
const char *Cache_RootSectionName(s32 index);

/**
 * Gives the schema name of a level section.
 * @param index Level section index 0 to 12.
 * @return The name used in levels/NNNN/<name>.bin, or null for an index outside the table.
 */
const char *Cache_LevelSectionName(s32 index);

/**
 * Finds the bytes behind a resource address.
 * @param source Address in the resource space.
 * @param bytes Bytes wanted from the address.
 * @param destination Receives the bytes. Up to 16 bytes past the section end read as zero, the slack the
 * word counted requests round up to.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND when no mapped section holds the address.
 */
int Cache_SourceRead(uint32_t source, uint32_t bytes, void *destination);

#endif
