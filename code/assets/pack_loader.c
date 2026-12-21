/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "pack_loader.h"
#include "pack_cart.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t read32(const uint8_t *p, Pack_PackOrder order)
{
    if (order == PACK_PACK_BIG_ENDIAN)
        return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
    uint32_t v;
    memcpy(&v, p, sizeof v);
    return v;
}

/* ---- Directory ---- */
Pack_PackDirectory *pack_pack_directory_decode(const uint8_t *bytes, size_t headerLen, size_t extent, Pack_PackOrder order)
{
    if (!bytes || headerLen < 8 || extent < headerLen || extent > UINT32_MAX) return NULL;
    const uint32_t count = read32(bytes, order);
    if (count > PACK_PACK_MAX_SECTIONS) return NULL;
    const size_t headerSize = ((size_t)count + 2) * 4;
    if (headerSize > headerLen) return NULL;
    uint32_t previous = (uint32_t)headerSize;
    for (uint32_t i = 0; i <= count; i++) {
        const uint32_t at = read32(bytes + 4 + (size_t)i * 4, order);
        if (at < previous || at > extent) return NULL;
        previous = at;
    }
    Pack_PackDirectory *directory = malloc(sizeof *directory + (size_t)count * sizeof directory->offset[0]);
    if (!directory) return NULL;
    directory->count = count;
    directory->headerSize = (uint32_t)headerSize;
    for (uint32_t i = 0; i <= count; i++) directory->offset[i] = read32(bytes + 4 + (size_t)i * 4, order);
    directory->total = directory->offset[count];
    return directory;
}

void pack_pack_directory_free(Pack_PackDirectory *directory)
{
    free(directory);
}

bool pack_pack_directory_section(const Pack_PackDirectory *directory, uint32_t index, Pack_PackSpan *span)
{
    if (!directory || !span || index >= directory->count) return false;
    span->offset = directory->offset[index];
    span->size = directory->offset[index + 1] - directory->offset[index];
    return true;
}

/* ---- One entry ---- */
bool pack_pack_table_offset(const uint8_t *table, size_t avail, Pack_PackOrder order, int32_t index, uint32_t *offset)
{
    if (!table || !offset || index < 0 || (uint64_t)avail < ((uint64_t)index + 2) * 4) return false;
    const uint32_t at = read32(table + ((size_t)index + 1) * 4, order);
    if (at > PACK_PACK_MAX_EXTENT) return false;
    *offset = at;
    return true;
}

bool pack_pack_table_span(const uint8_t *table, size_t avail, Pack_PackOrder order, int32_t index, Pack_PackSpan *span)
{
    uint32_t at, next;
    if (!span || index == INT32_MAX || !pack_pack_table_offset(table, avail, order, index, &at) ||
        !pack_pack_table_offset(table, avail, order, index + 1, &next) || next < at)
        return false;
    span->offset = at;
    span->size = next - at;
    return true;
}

/* ---- RNC ---- */
bool pack_pack_rnc_info(const uint8_t *bytes, size_t len, Pack_PackRncInfo *info)
{
    if (!bytes || !info || len < 18 || bytes[0] != 'R' || bytes[1] != 'N' || bytes[2] != 'C' ||
        (bytes[3] != 1 && bytes[3] != 2))
        return false;
    const uint32_t unpacked = read32(bytes + 4, PACK_PACK_BIG_ENDIAN);
    const uint32_t packed = read32(bytes + 8, PACK_PACK_BIG_ENDIAN);
    if (unpacked > PACK_PACK_MAX_UNPACKED || packed > len - 18 || (packed == 0 && unpacked != 0)) return false;
    info->method = bytes[3];
    info->unpackedSize = unpacked;
    info->packedSize = packed;
    return true;
}

uint8_t *pack_pack_rnc_unpack(const uint8_t *bytes, size_t len, Pack_PackRncInfo *info)
{
    Pack_PackRncInfo local;
    if (!pack_pack_rnc_info(bytes, len, &local)) return NULL;
    uint8_t *out = malloc(local.unpackedSize ? local.unpackedSize : 1);
    if (!out) return NULL;
    if (Pack_RncUnpack(bytes, len, out, local.unpackedSize) != MOTECH_OK) {
        free(out);
        return NULL;
    }
    if (info) *info = local;
    return out;
}

void pack_pack_free_bytes(uint8_t *bytes)
{
    free(bytes);
}

/* ---- Level and navigation assets ---- */
struct Pack_LevelAsset {
    uint32_t refs;
    Pack_PackOrder order;
    Pack_PackDirectory *directory;
    uint8_t *data; /* the pack's total bytes, owned */
};

static bool scene_section_known(uint32_t section)
{
    switch (section) {
    case PACK_SCENE_SECTION_INFO:
    case PACK_SCENE_SECTION_COLLISION:
    case PACK_SCENE_SECTION_LEVEL_PATHS:
    case PACK_SCENE_SECTION_ANIMATED:
    case PACK_SCENE_SECTION_SKY:
    case PACK_SCENE_SECTION_LINKS:
    case PACK_SCENE_SECTION_NAV_POINTS:
    case PACK_SCENE_SECTION_NAV_LINKS:
    case PACK_SCENE_SECTION_NAV_VISION:
        return true;
    default:
        return false;
    }
}

Pack_LevelAsset *pack_level_asset_decode(const uint8_t *pack, size_t size, Pack_PackOrder order)
{
    if (!pack) return NULL;
    Pack_PackDirectory *directory = pack_pack_directory_decode(pack, size, size, order);
    if (!directory) return NULL;
    /* The directory's total must be the buffer: a level pack is loaded whole. */
    if (directory->count < PACK_SCENE_SECTION_COUNT || directory->total != size) {
        pack_pack_directory_free(directory);
        return NULL;
    }
    Pack_LevelAsset *asset = calloc(1, sizeof *asset);
    uint8_t *data = size ? malloc(size) : NULL;
    if (!asset || !data) {
        free(asset);
        free(data);
        pack_pack_directory_free(directory);
        return NULL;
    }
    memcpy(data, pack, size);
    asset->refs = 1;
    asset->order = order;
    asset->directory = directory;
    asset->data = data;
    return asset;
}

void pack_level_asset_retain(Pack_LevelAsset *asset)
{
    if (asset) asset->refs++;
}

void pack_level_asset_release(Pack_LevelAsset *asset)
{
    if (!asset || asset->refs == 0 || --asset->refs) return;
    pack_pack_directory_free(asset->directory);
    free(asset->data);
    free(asset);
}

const Pack_PackDirectory *pack_level_asset_directory(const Pack_LevelAsset *asset)
{
    return asset ? asset->directory : NULL;
}

const uint8_t *pack_level_asset_section(const Pack_LevelAsset *asset, uint32_t section, uint32_t *size)
{
    Pack_PackSpan span;
    if (!asset || !scene_section_known(section) || !pack_pack_directory_section(asset->directory, section, &span))
        return NULL;
    if (size) *size = span.size;
    return asset->data + span.offset;
}

struct Pack_NavGraphAsset {
    Pack_LevelAsset *level; /* one reference held */
};

Pack_NavGraphAsset *pack_nav_graph_decode(Pack_LevelAsset *level)
{
    if (!level || !level->directory) return NULL;
    Pack_NavGraphAsset *graph = malloc(sizeof *graph);
    if (!graph) return NULL;
    graph->level = level;
    pack_level_asset_retain(graph->level);
    return graph;
}

void pack_nav_graph_release(Pack_NavGraphAsset *graph)
{
    if (!graph) return;
    pack_level_asset_release(graph->level);
    free(graph);
}

const uint8_t *pack_nav_graph_section(const Pack_NavGraphAsset *graph, uint32_t section, uint32_t *size)
{
    if (!graph || section < PACK_SCENE_SECTION_NAV_POINTS || section > PACK_SCENE_SECTION_NAV_VISION) return NULL;
    return pack_level_asset_section(graph->level, section, size);
}

/* ---- Actor model asset ---- */
struct Pack_ActorModelAsset {
    uint32_t refs;
    Pack_PackDirectory *directory;
    uint8_t *data;
    uint32_t volumes;
};

Pack_ActorModelAsset *pack_actor_model_decode(const uint8_t *pack, size_t size, Pack_PackOrder order)
{
    if (!pack) return NULL;
    Pack_PackDirectory *directory = pack_pack_directory_decode(pack, size, size, order);
    if (!directory) return NULL;
    Pack_PackSpan span;
    uint32_t volumes = 0;
    bool ok = directory->count >= 3 && directory->total == size && pack_pack_directory_section(directory, 2, &span) &&
              span.size >= 8 && (span.offset & 3u) == 0;
    if (ok) {
        const uint32_t stride = read32(pack + span.offset, order);
        volumes = read32(pack + span.offset + 4, order);
        ok = volumes <= (1u << 20) && (volumes == 0 || stride != 0) &&
             (uint64_t)stride * volumes + 8 <= span.size;
    }
    Pack_ActorModelAsset *asset = ok ? calloc(1, sizeof *asset) : NULL;
    uint8_t *data = asset ? malloc(size) : NULL;
    if (!data) {
        free(asset);
        pack_pack_directory_free(directory);
        return NULL;
    }
    memcpy(data, pack, size);
    asset->refs = 1;
    asset->directory = directory;
    asset->data = data;
    asset->volumes = volumes;
    return asset;
}

void pack_actor_model_retain(Pack_ActorModelAsset *asset)
{
    if (asset) asset->refs++;
}

void pack_actor_model_release(Pack_ActorModelAsset *asset)
{
    if (!asset || asset->refs == 0 || --asset->refs) return;
    pack_pack_directory_free(asset->directory);
    free(asset->data);
    free(asset);
}

const Pack_PackDirectory *pack_actor_model_directory(const Pack_ActorModelAsset *asset)
{
    return asset ? asset->directory : NULL;
}

const uint8_t *pack_actor_model_section(const Pack_ActorModelAsset *asset, uint32_t section, uint32_t *size)
{
    Pack_PackSpan span;
    if (!asset || !pack_pack_directory_section(asset->directory, section, &span)) return NULL;
    if (size) *size = span.size;
    return asset->data + span.offset;
}

uint32_t pack_actor_model_volumes(const Pack_ActorModelAsset *asset)
{
    return asset ? asset->volumes : 0;
}

/* ---- Cache ---- */
typedef struct {
    uint32_t key;
    uint32_t refs;
    size_t size;
    uint8_t *data;
} CacheBlob;

struct Pack_PackCache {
    size_t budget, bytes;
    CacheBlob *blobs;
    size_t count, capacity;
};

Pack_PackCache *pack_pack_cache_create(size_t budgetBytes)
{
    Pack_PackCache *cache = calloc(1, sizeof *cache);
    if (cache) cache->budget = budgetBytes;
    return cache;
}

void pack_pack_cache_destroy(Pack_PackCache *cache)
{
    if (!cache) return;
    for (size_t i = 0; i < cache->count; i++) free(cache->blobs[i].data);
    free(cache->blobs);
    free(cache);
}

static CacheBlob *cache_find(const Pack_PackCache *cache, uint32_t key)
{
    for (size_t i = 0; i < cache->count; i++)
        if (cache->blobs[i].key == key) return &cache->blobs[i];
    return NULL;
}

uint8_t *pack_pack_cache_acquire(Pack_PackCache *cache, uint32_t key, size_t size, bool *created)
{
    if (!cache || size == 0) return NULL;
    if (created) *created = false;
    CacheBlob *held = cache_find(cache, key);
    if (held) {
        if (held->size != size || held->refs == UINT32_MAX) return NULL;
        held->refs++;
        return held->data;
    }
    if (size > cache->budget - cache->bytes) return NULL; /* bytes never exceeds budget */
    if (cache->count == cache->capacity) {
        const size_t grown = cache->capacity ? cache->capacity * 2 : 16;
        if (grown > SIZE_MAX / sizeof *cache->blobs) return NULL;
        CacheBlob *blobs = realloc(cache->blobs, grown * sizeof *blobs);
        if (!blobs) return NULL;
        cache->blobs = blobs;
        cache->capacity = grown;
    }
    uint8_t *data = calloc(1, size);
    if (!data) return NULL;
    cache->blobs[cache->count++] = (CacheBlob){key, 1, size, data};
    cache->bytes += size;
    if (created) *created = true;
    return data;
}

bool pack_pack_cache_release(Pack_PackCache *cache, uint32_t key)
{
    CacheBlob *blob = cache ? cache_find(cache, key) : NULL;
    if (!blob || blob->refs == 0) return false;
    if (--blob->refs) return true;
    free(blob->data);
    cache->bytes -= blob->size;
    *blob = cache->blobs[--cache->count];
    return true;
}

size_t pack_pack_cache_bytes(const Pack_PackCache *cache)
{
    return cache ? cache->bytes : 0;
}

size_t pack_pack_cache_blobs(const Pack_PackCache *cache)
{
    return cache ? cache->count : 0;
}
