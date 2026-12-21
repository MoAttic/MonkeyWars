/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Native pack decoder, Phase 2 slice 2B (b7r3QBOShKWO). The level, sector, collision, navigation and actor resources the
 * game reads through SetN64_GetDirectoryEntry, SetN64_LocatePackSection and SetN64_GetPackSection are packs: a table of
 * 32-bit words {count N, offset of section 0 .. N-1, total size} with every offset counted from the first word of the pack,
 * followed by the sections. This header decodes such a table once into a host-order native descriptor on the native heap.
 * Every count, offset and size is checked against the enclosing buffer before a field is written. A malformed input
 * returns NULL or 0 with nothing allocated and nothing leaked. The descriptors own no guest memory, so a scene built from
 * them is not bound by the 4 or 8 MiB RDRAM arena. Where the pack came from decides its byte order: the cartridge holds
 * big-endian words, the PI layer leaves host-order words in guest RDRAM. */
#ifndef PACK_PACK_LOADER_H
#define PACK_PACK_LOADER_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum { PACK_PACK_BIG_ENDIAN = 0, PACK_PACK_HOST_ORDER = 1 } Pack_PackOrder;

/* A section as a byte range counted from the first word of the pack. */
typedef struct {
    uint32_t offset;
    uint32_t size;
} Pack_PackSpan;

typedef struct Pack_PackDirectory {
    uint32_t count;      /* sections; section i spans offset[i] .. offset[i+1] */
    uint32_t headerSize; /* bytes of the table, (count + 2) words */
    uint32_t total;      /* the pack's byte size, offset[count] */
    uint32_t offset[1];  /* count + 1 entries, non-decreasing, the first at least headerSize */
} Pack_PackDirectory;

/* Upper bounds the decoder accepts. A count over the limit is an impossible count whatever the buffer holds. */
#define PACK_PACK_MAX_SECTIONS 65536u
#define PACK_PACK_MAX_UNPACKED (64u << 20)

/* Decodes the table at the start of bytes (headerLen readable bytes). extent is the byte size of the whole pack where the
 * sections are not yet loaded (an offset past headerLen is fine up to extent); pass headerLen when the sections follow in
 * the same buffer. Returns NULL when the table does not fit headerLen, the count is over PACK_PACK_MAX_SECTIONS, an offset
 * is not word aligned, lies inside the table, runs backwards or passes extent, or the total differs from the last
 * offset's bound (total must not exceed extent). */
Pack_PackDirectory *pack_pack_directory_decode(const uint8_t *bytes, size_t headerLen, size_t extent, Pack_PackOrder order);
void pack_pack_directory_free(Pack_PackDirectory *directory);
/* Section index as a span; false for an index at or past the count. */
bool pack_pack_directory_section(const Pack_PackDirectory *directory, uint32_t index, Pack_PackSpan *span);

/* ---- One entry of a table, without decoding the rest ---- */
/* The game asks for one section of a pack at a time, often many times a frame, so these read two words and allocate
 * nothing. table has avail readable bytes. The offset of section index is word index + 1; the next word is the start of the
 * next section, or the pack's total after the last. Both must be readable, non-decreasing (span) and under
 * PACK_PACK_MAX_EXTENT. index is never negative. */
#define PACK_PACK_MAX_EXTENT (256u << 20)
bool pack_pack_table_offset(const uint8_t *table, size_t avail, Pack_PackOrder order, int32_t index, uint32_t *offset);
bool pack_pack_table_span(const uint8_t *table, size_t avail, Pack_PackOrder order, int32_t index, Pack_PackSpan *span);
/* The same for a table in guest RDRAM (host-order words): avail is what is left of the arena after table. A failure is a
 * named boot stop "pack-table" (the diagnostic hook may let the run go on): the outputs are then zero and false returns. */
bool pack_pack_ram_offset(const void *table, int32_t index, uint32_t *offset);
bool pack_pack_ram_span(const void *table, int32_t index, Pack_PackSpan *span);
/* span as two words, the form game code declares (code/game/include/PORT/PACK_TABLE.H). */
bool pack_pack_ram_span_words(const void *table, int32_t index, uint32_t *offset, uint32_t *size);
/* The host address of section index of a table in guest RDRAM, checked to lie inside RDRAM; NULL after a stop. */
void *pack_pack_ram_section(const void *table, int32_t index);
/* The size of section index with no stop: 0 when either word is outside RDRAM or the pair runs backwards. */
int32_t pack_pack_ram_section_size(const void *table, int32_t index);
/* Section index of a pack table in guest memory as a record block {stride, count, count * stride bytes} (a sector model's light
 * volumes). *records is the first record. A section that is unreadable, outside its region, shorter than 8 bytes, unaligned,
 * with more than PACK_PACK_MAX_RECORDS records, or whose count * stride + 8 passes its size is a named stop (false with
 * count 0 only from a run-on diagnostic boot). */
#define PACK_PACK_MAX_RECORDS (1u << 20)
bool pack_pack_ram_records(const void *table, int32_t index, uint32_t *count, uint32_t *stride, void **records);
/* The pack's total byte size, the word after its last section offset; false after a stop. */
bool pack_pack_ram_total(const void *table, uint32_t *total);

/* ---- RNC streams ---- */
typedef struct {
    uint8_t method;        /* 1 or 2 */
    uint32_t unpackedSize; /* the header's, at most PACK_PACK_MAX_UNPACKED */
    uint32_t packedSize;   /* the header's, 18 + packedSize inside the stream's bytes */
} Pack_PackRncInfo;
/* Validates the big-endian header of one stream at bytes (len readable): the magic, the method, both sizes against len and
 * against PACK_PACK_MAX_UNPACKED. It does not touch the packed bytes. */
bool pack_pack_rnc_info(const uint8_t *bytes, size_t len, Pack_PackRncInfo *info);
/* Unpacks the stream to a new native buffer of info.unpackedSize bytes. NULL (nothing allocated) for a bad header, a CRC
 * mismatch or a corrupt stream. Free with pack_pack_free_bytes. */
uint8_t *pack_pack_rnc_unpack(const uint8_t *bytes, size_t len, Pack_PackRncInfo *info);
void pack_pack_free_bytes(uint8_t *bytes);

/* ---- Level, navigation and actor model assets ---- */
/* The scene pack's section numbers, as Scene_LoadLevelResources requests them. */
enum {
    PACK_SCENE_SECTION_INFO = 0,
    PACK_SCENE_SECTION_COLLISION = 1,
    PACK_SCENE_SECTION_LEVEL_PATHS = 2,
    PACK_SCENE_SECTION_ANIMATED = 3,
    PACK_SCENE_SECTION_SKY = 6,
    PACK_SCENE_SECTION_LINKS = 7,
    PACK_SCENE_SECTION_NAV_POINTS = 9,
    PACK_SCENE_SECTION_NAV_LINKS = 10,
    PACK_SCENE_SECTION_NAV_VISION = 11,
    PACK_SCENE_SECTION_COUNT = 12
};
typedef struct Pack_LevelAsset Pack_LevelAsset;
typedef struct Pack_NavGraphAsset Pack_NavGraphAsset;
typedef struct Pack_ActorModelAsset Pack_ActorModelAsset;

/* A scene pack of at least PACK_SCENE_SECTION_COUNT sections whose level sections (info, collision, level paths, animated
 * instances, sky layers, links) and navigation sections (points, links, vision) all lie inside the pack. The asset keeps its
 * own copy of pack's bytes (size = the pack's total); nothing refers to the caller's buffer afterwards. */
Pack_LevelAsset *pack_level_asset_decode(const uint8_t *pack, size_t size, Pack_PackOrder order);
void pack_level_asset_retain(Pack_LevelAsset *asset);
void pack_level_asset_release(Pack_LevelAsset *asset);
const Pack_PackDirectory *pack_level_asset_directory(const Pack_LevelAsset *asset);
/* The bytes of one scene section inside the asset's own copy, and its size; NULL for a section that is not requested. */
const uint8_t *pack_level_asset_section(const Pack_LevelAsset *asset, uint32_t section, uint32_t *size);
/* The navigation graph of the level: points, links and vision sections. Same rules and lifetime as the level asset. */
Pack_NavGraphAsset *pack_nav_graph_decode(Pack_LevelAsset *level); /* holds one reference of level */
void pack_nav_graph_release(Pack_NavGraphAsset *graph);
const uint8_t *pack_nav_graph_section(const Pack_NavGraphAsset *graph, uint32_t section, uint32_t *size);

/* An actor or world sector model pack: at least 3 sections, section 2 a record block {stride, count, count * stride bytes}
 * (the sector's light volumes). Every count, stride and offset is checked. size is the pack's total byte size. */
Pack_ActorModelAsset *pack_actor_model_decode(const uint8_t *pack, size_t size, Pack_PackOrder order);
void pack_actor_model_retain(Pack_ActorModelAsset *asset);
void pack_actor_model_release(Pack_ActorModelAsset *asset);
const Pack_PackDirectory *pack_actor_model_directory(const Pack_ActorModelAsset *asset);
const uint8_t *pack_actor_model_section(const Pack_ActorModelAsset *asset, uint32_t section, uint32_t *size);
uint32_t pack_actor_model_volumes(const Pack_ActorModelAsset *asset);

/* ---- The resource cache ---- */
/* Refcounted native blobs keyed by the pack's ROM offset. A budget in bytes bounds the sum of live blobs; there is no
 * guest arena in it, so a scene may hold more than the 8 MiB RDRAM. */
typedef struct Pack_PackCache Pack_PackCache;
Pack_PackCache *pack_pack_cache_create(size_t budgetBytes);
void pack_pack_cache_destroy(Pack_PackCache *cache); /* frees every blob still held; returns after the last release */
/* A blob of size bytes for key with one reference held by the caller; NULL when over the budget or out of memory. A key
 * already held returns that blob with one more reference (size must match, else NULL). *created says whether the bytes are
 * new and still to be filled by the caller. */
uint8_t *pack_pack_cache_acquire(Pack_PackCache *cache, uint32_t key, size_t size, bool *created);
/* Drops one reference; the blob is freed at zero. False for a key not held. */
bool pack_pack_cache_release(Pack_PackCache *cache, uint32_t key);
size_t pack_pack_cache_bytes(const Pack_PackCache *cache);
size_t pack_pack_cache_blobs(const Pack_PackCache *cache);
#endif
