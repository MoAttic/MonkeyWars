/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "pack_loader.h"
#include "../debug/n64c_diag.h"
#include "../core/n64c_memory.h"
#include "../core/n64c_rnc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t read32(const uint8_t *p, N64cPackOrder order)
{
    if (order == N64C_PACK_BIG_ENDIAN)
        return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
    uint32_t v;
    memcpy(&v, p, sizeof v);
    return v;
}

/* ---- Directory ---- */
N64cPackDirectory *n64c_pack_directory_decode(const uint8_t *bytes, size_t headerLen, size_t extent, N64cPackOrder order)
{
    if (!bytes || headerLen < 8 || extent < headerLen || extent > UINT32_MAX) return NULL;
    const uint32_t count = read32(bytes, order);
    if (count > N64C_PACK_MAX_SECTIONS) return NULL;
    const size_t headerSize = ((size_t)count + 2) * 4;
    if (headerSize > headerLen) return NULL;
    uint32_t previous = (uint32_t)headerSize;
    for (uint32_t i = 0; i <= count; i++) {
        const uint32_t at = read32(bytes + 4 + (size_t)i * 4, order);
        if (at < previous || at > extent) return NULL;
        previous = at;
    }
    N64cPackDirectory *directory = malloc(sizeof *directory + (size_t)count * sizeof directory->offset[0]);
    if (!directory) return NULL;
    directory->count = count;
    directory->headerSize = (uint32_t)headerSize;
    for (uint32_t i = 0; i <= count; i++) directory->offset[i] = read32(bytes + 4 + (size_t)i * 4, order);
    directory->total = directory->offset[count];
    return directory;
}

void n64c_pack_directory_free(N64cPackDirectory *directory)
{
    free(directory);
}

bool n64c_pack_directory_section(const N64cPackDirectory *directory, uint32_t index, N64cPackSpan *span)
{
    if (!directory || !span || index >= directory->count) return false;
    span->offset = directory->offset[index];
    span->size = directory->offset[index + 1] - directory->offset[index];
    return true;
}

/* ---- One entry ---- */
bool n64c_pack_table_offset(const uint8_t *table, size_t avail, N64cPackOrder order, int32_t index, uint32_t *offset)
{
    if (!table || !offset || index < 0 || (uint64_t)avail < ((uint64_t)index + 2) * 4) return false;
    const uint32_t at = read32(table + ((size_t)index + 1) * 4, order);
    if (at > N64C_PACK_MAX_EXTENT) return false;
    *offset = at;
    return true;
}

bool n64c_pack_table_span(const uint8_t *table, size_t avail, N64cPackOrder order, int32_t index, N64cPackSpan *span)
{
    uint32_t at, next;
    if (!span || index == INT32_MAX || !n64c_pack_table_offset(table, avail, order, index, &at) ||
        !n64c_pack_table_offset(table, avail, order, index + 1, &next) || next < at)
        return false;
    span->offset = at;
    span->size = next - at;
    return true;
}

static void pack_stop(const char *what)
{
    char subject[48];
    snprintf(subject, sizeof subject, "pack-%s", what);
    if (n64c_diag_stop && n64c_diag_stop(subject, 1)) return; /* run-on: recorded, the caller gets zeros */
    fprintf(stderr, "boot-missing: %s\n", subject);
    fflush(stderr);
    _Exit(78);
}

/* Bytes readable from host to the end of the region n64c_memory_region names for it: guest RDRAM, or the guest virtual
 * window (the game's own tables, which the game reads at their guest addresses). 0 for any other address. */
static size_t ram_avail(const void *host)
{
    N64cRegion region;
    return n64c_memory_region(host, &region);
}

bool n64c_pack_ram_offset(const void *table, int32_t index, uint32_t *offset)
{
    if (n64c_pack_table_offset(table, ram_avail(table), N64C_PACK_HOST_ORDER, index, offset)) return true;
    if (offset) *offset = 0;
    pack_stop("table");
    return false;
}

bool n64c_pack_ram_span(const void *table, int32_t index, N64cPackSpan *span)
{
    if (n64c_pack_table_span(table, ram_avail(table), N64C_PACK_HOST_ORDER, index, span)) return true;
    if (span) *span = (N64cPackSpan){0, 0};
    pack_stop("table");
    return false;
}

int32_t n64c_pack_ram_section_size(const void *table, int32_t index)
{
    N64cPackSpan span;
    if (!n64c_pack_table_span(table, ram_avail(table), N64C_PACK_HOST_ORDER, index, &span) || span.size > INT32_MAX)
        return 0;
    return (int32_t)span.size;
}

bool n64c_pack_ram_span_words(const void *table, int32_t index, uint32_t *offset, uint32_t *size)
{
    N64cPackSpan span;
    const bool ok = n64c_pack_ram_span(table, index, &span);
    if (offset) *offset = span.offset;
    if (size) *size = span.size;
    return ok;
}

void *n64c_pack_ram_section(const void *table, int32_t index)
{
    uint32_t offset;
    if (!n64c_pack_ram_offset(table, index, &offset)) return NULL;
    uint8_t *section = (uint8_t *)table + offset; /* table is inside a region, so the sum stays within it + 256 MiB */
    if (offset <= ram_avail(table)) return section;
    pack_stop("section");
    return NULL;
}

bool n64c_pack_ram_records(const void *table, int32_t index, uint32_t *count, uint32_t *stride, void **records)
{
    N64cPackSpan span;
    const size_t avail = ram_avail(table);
    *count = 0;
    *stride = 0;
    *records = NULL;
    if (!n64c_pack_table_span(table, avail, N64C_PACK_HOST_ORDER, index, &span) || span.size < 8 || (span.offset & 3u) ||
        span.offset > avail || span.size > avail - span.offset) {
        pack_stop("records");
        return false;
    }
    const uint8_t *block = (const uint8_t *)table + span.offset;
    const uint32_t n = read32(block + 4, N64C_PACK_HOST_ORDER), width = read32(block, N64C_PACK_HOST_ORDER);
    if (n > N64C_PACK_MAX_RECORDS || (n != 0 && (width == 0 || (uint64_t)width * n + 8 > span.size))) {
        pack_stop("records");
        return false;
    }
    *count = n;
    *stride = width;
    *records = (void *)(uintptr_t)(block + 8);
    return true;
}

bool n64c_pack_ram_total(const void *table, uint32_t *total)
{
    if (!table || !total || ram_avail(table) < 4) {
        if (total) *total = 0;
        pack_stop("table");
        return false;
    }
    const uint32_t count = read32(table, N64C_PACK_HOST_ORDER);
    if (count > N64C_PACK_MAX_SECTIONS) {
        *total = 0;
        pack_stop("count");
        return false;
    }
    return n64c_pack_ram_offset(table, (int32_t)count, total);
}

/* ---- RNC ---- */
bool n64c_pack_rnc_info(const uint8_t *bytes, size_t len, N64cPackRncInfo *info)
{
    if (!bytes || !info || len < 18 || bytes[0] != 'R' || bytes[1] != 'N' || bytes[2] != 'C' ||
        (bytes[3] != 1 && bytes[3] != 2))
        return false;
    const uint32_t unpacked = read32(bytes + 4, N64C_PACK_BIG_ENDIAN);
    const uint32_t packed = read32(bytes + 8, N64C_PACK_BIG_ENDIAN);
    if (unpacked > N64C_PACK_MAX_UNPACKED || packed > len - 18 || (packed == 0 && unpacked != 0)) return false;
    info->method = bytes[3];
    info->unpackedSize = unpacked;
    info->packedSize = packed;
    return true;
}

uint8_t *n64c_pack_rnc_unpack(const uint8_t *bytes, size_t len, N64cPackRncInfo *info)
{
    N64cPackRncInfo local;
    if (!n64c_pack_rnc_info(bytes, len, &local)) return NULL;
    uint8_t *out = malloc(local.unpackedSize ? local.unpackedSize : 1);
    if (!out) return NULL;
    if (!n64c_rnc_unpack_checked(bytes, len, out, local.unpackedSize)) {
        free(out);
        return NULL;
    }
    if (info) *info = local;
    return out;
}

void n64c_pack_free_bytes(uint8_t *bytes)
{
    free(bytes);
}

/* ---- Level and navigation assets ---- */
struct N64cLevelAsset {
    uint32_t refs;
    N64cPackOrder order;
    N64cPackDirectory *directory;
    uint8_t *data; /* the pack's total bytes, owned */
};

static bool scene_section_known(uint32_t section)
{
    switch (section) {
    case N64C_SCENE_SECTION_INFO:
    case N64C_SCENE_SECTION_COLLISION:
    case N64C_SCENE_SECTION_LEVEL_PATHS:
    case N64C_SCENE_SECTION_ANIMATED:
    case N64C_SCENE_SECTION_SKY:
    case N64C_SCENE_SECTION_LINKS:
    case N64C_SCENE_SECTION_NAV_POINTS:
    case N64C_SCENE_SECTION_NAV_LINKS:
    case N64C_SCENE_SECTION_NAV_VISION:
        return true;
    default:
        return false;
    }
}

N64cLevelAsset *n64c_level_asset_decode(const uint8_t *pack, size_t size, N64cPackOrder order)
{
    if (!pack) return NULL;
    N64cPackDirectory *directory = n64c_pack_directory_decode(pack, size, size, order);
    if (!directory) return NULL;
    /* The directory's total must be the buffer: a level pack is loaded whole. */
    if (directory->count < N64C_SCENE_SECTION_COUNT || directory->total != size) {
        n64c_pack_directory_free(directory);
        return NULL;
    }
    N64cLevelAsset *asset = calloc(1, sizeof *asset);
    uint8_t *data = size ? malloc(size) : NULL;
    if (!asset || !data) {
        free(asset);
        free(data);
        n64c_pack_directory_free(directory);
        return NULL;
    }
    memcpy(data, pack, size);
    asset->refs = 1;
    asset->order = order;
    asset->directory = directory;
    asset->data = data;
    return asset;
}

void n64c_level_asset_retain(N64cLevelAsset *asset)
{
    if (asset) asset->refs++;
}

void n64c_level_asset_release(N64cLevelAsset *asset)
{
    if (!asset || asset->refs == 0 || --asset->refs) return;
    n64c_pack_directory_free(asset->directory);
    free(asset->data);
    free(asset);
}

const N64cPackDirectory *n64c_level_asset_directory(const N64cLevelAsset *asset)
{
    return asset ? asset->directory : NULL;
}

const uint8_t *n64c_level_asset_section(const N64cLevelAsset *asset, uint32_t section, uint32_t *size)
{
    N64cPackSpan span;
    if (!asset || !scene_section_known(section) || !n64c_pack_directory_section(asset->directory, section, &span))
        return NULL;
    if (size) *size = span.size;
    return asset->data + span.offset;
}

struct N64cNavGraphAsset {
    N64cLevelAsset *level; /* one reference held */
};

N64cNavGraphAsset *n64c_nav_graph_decode(N64cLevelAsset *level)
{
    if (!level || !level->directory) return NULL;
    N64cNavGraphAsset *graph = malloc(sizeof *graph);
    if (!graph) return NULL;
    graph->level = level;
    n64c_level_asset_retain(graph->level);
    return graph;
}

void n64c_nav_graph_release(N64cNavGraphAsset *graph)
{
    if (!graph) return;
    n64c_level_asset_release(graph->level);
    free(graph);
}

const uint8_t *n64c_nav_graph_section(const N64cNavGraphAsset *graph, uint32_t section, uint32_t *size)
{
    if (!graph || section < N64C_SCENE_SECTION_NAV_POINTS || section > N64C_SCENE_SECTION_NAV_VISION) return NULL;
    return n64c_level_asset_section(graph->level, section, size);
}

/* ---- Actor model asset ---- */
struct N64cActorModelAsset {
    uint32_t refs;
    N64cPackDirectory *directory;
    uint8_t *data;
    uint32_t volumes;
};

N64cActorModelAsset *n64c_actor_model_decode(const uint8_t *pack, size_t size, N64cPackOrder order)
{
    if (!pack) return NULL;
    N64cPackDirectory *directory = n64c_pack_directory_decode(pack, size, size, order);
    if (!directory) return NULL;
    N64cPackSpan span;
    uint32_t volumes = 0;
    bool ok = directory->count >= 3 && directory->total == size && n64c_pack_directory_section(directory, 2, &span) &&
              span.size >= 8 && (span.offset & 3u) == 0;
    if (ok) {
        const uint32_t stride = read32(pack + span.offset, order);
        volumes = read32(pack + span.offset + 4, order);
        ok = volumes <= (1u << 20) && (volumes == 0 || stride != 0) &&
             (uint64_t)stride * volumes + 8 <= span.size;
    }
    N64cActorModelAsset *asset = ok ? calloc(1, sizeof *asset) : NULL;
    uint8_t *data = asset ? malloc(size) : NULL;
    if (!data) {
        free(asset);
        n64c_pack_directory_free(directory);
        return NULL;
    }
    memcpy(data, pack, size);
    asset->refs = 1;
    asset->directory = directory;
    asset->data = data;
    asset->volumes = volumes;
    return asset;
}

void n64c_actor_model_retain(N64cActorModelAsset *asset)
{
    if (asset) asset->refs++;
}

void n64c_actor_model_release(N64cActorModelAsset *asset)
{
    if (!asset || asset->refs == 0 || --asset->refs) return;
    n64c_pack_directory_free(asset->directory);
    free(asset->data);
    free(asset);
}

const N64cPackDirectory *n64c_actor_model_directory(const N64cActorModelAsset *asset)
{
    return asset ? asset->directory : NULL;
}

const uint8_t *n64c_actor_model_section(const N64cActorModelAsset *asset, uint32_t section, uint32_t *size)
{
    N64cPackSpan span;
    if (!asset || !n64c_pack_directory_section(asset->directory, section, &span)) return NULL;
    if (size) *size = span.size;
    return asset->data + span.offset;
}

uint32_t n64c_actor_model_volumes(const N64cActorModelAsset *asset)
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

struct N64cPackCache {
    size_t budget, bytes;
    CacheBlob *blobs;
    size_t count, capacity;
};

N64cPackCache *n64c_pack_cache_create(size_t budgetBytes)
{
    N64cPackCache *cache = calloc(1, sizeof *cache);
    if (cache) cache->budget = budgetBytes;
    return cache;
}

void n64c_pack_cache_destroy(N64cPackCache *cache)
{
    if (!cache) return;
    for (size_t i = 0; i < cache->count; i++) free(cache->blobs[i].data);
    free(cache->blobs);
    free(cache);
}

static CacheBlob *cache_find(const N64cPackCache *cache, uint32_t key)
{
    for (size_t i = 0; i < cache->count; i++)
        if (cache->blobs[i].key == key) return &cache->blobs[i];
    return NULL;
}

uint8_t *n64c_pack_cache_acquire(N64cPackCache *cache, uint32_t key, size_t size, bool *created)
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

bool n64c_pack_cache_release(N64cPackCache *cache, uint32_t key)
{
    CacheBlob *blob = cache ? cache_find(cache, key) : NULL;
    if (!blob || blob->refs == 0) return false;
    if (--blob->refs) return true;
    free(blob->data);
    cache->bytes -= blob->size;
    *blob = cache->blobs[--cache->count];
    return true;
}

size_t n64c_pack_cache_bytes(const N64cPackCache *cache)
{
    return cache ? cache->bytes : 0;
}

size_t n64c_pack_cache_blobs(const N64cPackCache *cache)
{
    return cache ? cache->count : 0;
}
