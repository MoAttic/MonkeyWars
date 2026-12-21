/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "pack_loader.h"
#include "../debug/native_diag.h"
#include "../../shim/core/n64c_memory.h"
#include "../../shim/core/n64c_rnc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t read32(const uint8_t *p, NativePackOrder order)
{
    if (order == NATIVE_PACK_BIG_ENDIAN)
        return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
    uint32_t v;
    memcpy(&v, p, sizeof v);
    return v;
}

/* ---- Directory ---- */
NativePackDirectory *native_pack_directory_decode(const uint8_t *bytes, size_t headerLen, size_t extent, NativePackOrder order)
{
    if (!bytes || headerLen < 8 || extent < headerLen || extent > UINT32_MAX) return NULL;
    const uint32_t count = read32(bytes, order);
    if (count > NATIVE_PACK_MAX_SECTIONS) return NULL;
    const size_t headerSize = ((size_t)count + 2) * 4;
    if (headerSize > headerLen) return NULL;
    uint32_t previous = (uint32_t)headerSize;
    for (uint32_t i = 0; i <= count; i++) {
        const uint32_t at = read32(bytes + 4 + (size_t)i * 4, order);
        if (at < previous || at > extent) return NULL;
        previous = at;
    }
    NativePackDirectory *directory = malloc(sizeof *directory + (size_t)count * sizeof directory->offset[0]);
    if (!directory) return NULL;
    directory->count = count;
    directory->headerSize = (uint32_t)headerSize;
    for (uint32_t i = 0; i <= count; i++) directory->offset[i] = read32(bytes + 4 + (size_t)i * 4, order);
    directory->total = directory->offset[count];
    return directory;
}

void native_pack_directory_free(NativePackDirectory *directory)
{
    free(directory);
}

bool native_pack_directory_section(const NativePackDirectory *directory, uint32_t index, NativePackSpan *span)
{
    if (!directory || !span || index >= directory->count) return false;
    span->offset = directory->offset[index];
    span->size = directory->offset[index + 1] - directory->offset[index];
    return true;
}

/* ---- One entry ---- */
bool native_pack_table_offset(const uint8_t *table, size_t avail, NativePackOrder order, int32_t index, uint32_t *offset)
{
    if (!table || !offset || index < 0 || (uint64_t)avail < ((uint64_t)index + 2) * 4) return false;
    const uint32_t at = read32(table + ((size_t)index + 1) * 4, order);
    if (at > NATIVE_PACK_MAX_EXTENT) return false;
    *offset = at;
    return true;
}

bool native_pack_table_span(const uint8_t *table, size_t avail, NativePackOrder order, int32_t index, NativePackSpan *span)
{
    uint32_t at, next;
    if (!span || index == INT32_MAX || !native_pack_table_offset(table, avail, order, index, &at) ||
        !native_pack_table_offset(table, avail, order, index + 1, &next) || next < at)
        return false;
    span->offset = at;
    span->size = next - at;
    return true;
}

static void pack_stop(const char *what)
{
    char subject[48];
    snprintf(subject, sizeof subject, "pack-%s", what);
    if (native_diag_stop && native_diag_stop(subject, 1)) return; /* run-on: recorded, the caller gets zeros */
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

bool native_pack_ram_offset(const void *table, int32_t index, uint32_t *offset)
{
    if (native_pack_table_offset(table, ram_avail(table), NATIVE_PACK_HOST_ORDER, index, offset)) return true;
    if (offset) *offset = 0;
    pack_stop("table");
    return false;
}

bool native_pack_ram_span(const void *table, int32_t index, NativePackSpan *span)
{
    if (native_pack_table_span(table, ram_avail(table), NATIVE_PACK_HOST_ORDER, index, span)) return true;
    if (span) *span = (NativePackSpan){0, 0};
    pack_stop("table");
    return false;
}

int32_t native_pack_ram_section_size(const void *table, int32_t index)
{
    NativePackSpan span;
    if (!native_pack_table_span(table, ram_avail(table), NATIVE_PACK_HOST_ORDER, index, &span) || span.size > INT32_MAX)
        return 0;
    return (int32_t)span.size;
}

bool native_pack_ram_span_words(const void *table, int32_t index, uint32_t *offset, uint32_t *size)
{
    NativePackSpan span;
    const bool ok = native_pack_ram_span(table, index, &span);
    if (offset) *offset = span.offset;
    if (size) *size = span.size;
    return ok;
}

void *native_pack_ram_section(const void *table, int32_t index)
{
    uint32_t offset;
    if (!native_pack_ram_offset(table, index, &offset)) return NULL;
    uint8_t *section = (uint8_t *)table + offset; /* table is inside a region, so the sum stays within it + 256 MiB */
    if (offset <= ram_avail(table)) return section;
    pack_stop("section");
    return NULL;
}

bool native_pack_ram_records(const void *table, int32_t index, uint32_t *count, uint32_t *stride, void **records)
{
    NativePackSpan span;
    const size_t avail = ram_avail(table);
    *count = 0;
    *stride = 0;
    *records = NULL;
    if (!native_pack_table_span(table, avail, NATIVE_PACK_HOST_ORDER, index, &span) || span.size < 8 || (span.offset & 3u) ||
        span.offset > avail || span.size > avail - span.offset) {
        pack_stop("records");
        return false;
    }
    const uint8_t *block = (const uint8_t *)table + span.offset;
    const uint32_t n = read32(block + 4, NATIVE_PACK_HOST_ORDER), width = read32(block, NATIVE_PACK_HOST_ORDER);
    if (n > NATIVE_PACK_MAX_RECORDS || (n != 0 && (width == 0 || (uint64_t)width * n + 8 > span.size))) {
        pack_stop("records");
        return false;
    }
    *count = n;
    *stride = width;
    *records = (void *)(uintptr_t)(block + 8);
    return true;
}

bool native_pack_ram_total(const void *table, uint32_t *total)
{
    if (!table || !total || ram_avail(table) < 4) {
        if (total) *total = 0;
        pack_stop("table");
        return false;
    }
    const uint32_t count = read32(table, NATIVE_PACK_HOST_ORDER);
    if (count > NATIVE_PACK_MAX_SECTIONS) {
        *total = 0;
        pack_stop("count");
        return false;
    }
    return native_pack_ram_offset(table, (int32_t)count, total);
}

/* ---- RNC ---- */
bool native_pack_rnc_info(const uint8_t *bytes, size_t len, NativePackRncInfo *info)
{
    if (!bytes || !info || len < 18 || bytes[0] != 'R' || bytes[1] != 'N' || bytes[2] != 'C' ||
        (bytes[3] != 1 && bytes[3] != 2))
        return false;
    const uint32_t unpacked = read32(bytes + 4, NATIVE_PACK_BIG_ENDIAN);
    const uint32_t packed = read32(bytes + 8, NATIVE_PACK_BIG_ENDIAN);
    if (unpacked > NATIVE_PACK_MAX_UNPACKED || packed > len - 18 || (packed == 0 && unpacked != 0)) return false;
    info->method = bytes[3];
    info->unpackedSize = unpacked;
    info->packedSize = packed;
    return true;
}

uint8_t *native_pack_rnc_unpack(const uint8_t *bytes, size_t len, NativePackRncInfo *info)
{
    NativePackRncInfo local;
    if (!native_pack_rnc_info(bytes, len, &local)) return NULL;
    uint8_t *out = malloc(local.unpackedSize ? local.unpackedSize : 1);
    if (!out) return NULL;
    if (!n64c_rnc_unpack_checked(bytes, len, out, local.unpackedSize)) {
        free(out);
        return NULL;
    }
    if (info) *info = local;
    return out;
}

void native_pack_free_bytes(uint8_t *bytes)
{
    free(bytes);
}

/* ---- Level and navigation assets ---- */
struct NativeLevelAsset {
    uint32_t refs;
    NativePackOrder order;
    NativePackDirectory *directory;
    uint8_t *data; /* the pack's total bytes, owned */
};

static bool scene_section_known(uint32_t section)
{
    switch (section) {
    case NATIVE_SCENE_SECTION_INFO:
    case NATIVE_SCENE_SECTION_COLLISION:
    case NATIVE_SCENE_SECTION_LEVEL_PATHS:
    case NATIVE_SCENE_SECTION_ANIMATED:
    case NATIVE_SCENE_SECTION_SKY:
    case NATIVE_SCENE_SECTION_LINKS:
    case NATIVE_SCENE_SECTION_NAV_POINTS:
    case NATIVE_SCENE_SECTION_NAV_LINKS:
    case NATIVE_SCENE_SECTION_NAV_VISION:
        return true;
    default:
        return false;
    }
}

NativeLevelAsset *native_level_asset_decode(const uint8_t *pack, size_t size, NativePackOrder order)
{
    if (!pack) return NULL;
    NativePackDirectory *directory = native_pack_directory_decode(pack, size, size, order);
    if (!directory) return NULL;
    /* The directory's total must be the buffer: a level pack is loaded whole. */
    if (directory->count < NATIVE_SCENE_SECTION_COUNT || directory->total != size) {
        native_pack_directory_free(directory);
        return NULL;
    }
    NativeLevelAsset *asset = calloc(1, sizeof *asset);
    uint8_t *data = size ? malloc(size) : NULL;
    if (!asset || !data) {
        free(asset);
        free(data);
        native_pack_directory_free(directory);
        return NULL;
    }
    memcpy(data, pack, size);
    asset->refs = 1;
    asset->order = order;
    asset->directory = directory;
    asset->data = data;
    return asset;
}

void native_level_asset_retain(NativeLevelAsset *asset)
{
    if (asset) asset->refs++;
}

void native_level_asset_release(NativeLevelAsset *asset)
{
    if (!asset || asset->refs == 0 || --asset->refs) return;
    native_pack_directory_free(asset->directory);
    free(asset->data);
    free(asset);
}

const NativePackDirectory *native_level_asset_directory(const NativeLevelAsset *asset)
{
    return asset ? asset->directory : NULL;
}

const uint8_t *native_level_asset_section(const NativeLevelAsset *asset, uint32_t section, uint32_t *size)
{
    NativePackSpan span;
    if (!asset || !scene_section_known(section) || !native_pack_directory_section(asset->directory, section, &span))
        return NULL;
    if (size) *size = span.size;
    return asset->data + span.offset;
}

struct NativeNavGraphAsset {
    NativeLevelAsset *level; /* one reference held */
};

NativeNavGraphAsset *native_nav_graph_decode(NativeLevelAsset *level)
{
    if (!level || !level->directory) return NULL;
    NativeNavGraphAsset *graph = malloc(sizeof *graph);
    if (!graph) return NULL;
    graph->level = level;
    native_level_asset_retain(graph->level);
    return graph;
}

void native_nav_graph_release(NativeNavGraphAsset *graph)
{
    if (!graph) return;
    native_level_asset_release(graph->level);
    free(graph);
}

const uint8_t *native_nav_graph_section(const NativeNavGraphAsset *graph, uint32_t section, uint32_t *size)
{
    if (!graph || section < NATIVE_SCENE_SECTION_NAV_POINTS || section > NATIVE_SCENE_SECTION_NAV_VISION) return NULL;
    return native_level_asset_section(graph->level, section, size);
}

/* ---- Actor model asset ---- */
struct NativeActorModelAsset {
    uint32_t refs;
    NativePackDirectory *directory;
    uint8_t *data;
    uint32_t volumes;
};

NativeActorModelAsset *native_actor_model_decode(const uint8_t *pack, size_t size, NativePackOrder order)
{
    if (!pack) return NULL;
    NativePackDirectory *directory = native_pack_directory_decode(pack, size, size, order);
    if (!directory) return NULL;
    NativePackSpan span;
    uint32_t volumes = 0;
    bool ok = directory->count >= 3 && directory->total == size && native_pack_directory_section(directory, 2, &span) &&
              span.size >= 8 && (span.offset & 3u) == 0;
    if (ok) {
        const uint32_t stride = read32(pack + span.offset, order);
        volumes = read32(pack + span.offset + 4, order);
        ok = volumes <= (1u << 20) && (volumes == 0 || stride != 0) &&
             (uint64_t)stride * volumes + 8 <= span.size;
    }
    NativeActorModelAsset *asset = ok ? calloc(1, sizeof *asset) : NULL;
    uint8_t *data = asset ? malloc(size) : NULL;
    if (!data) {
        free(asset);
        native_pack_directory_free(directory);
        return NULL;
    }
    memcpy(data, pack, size);
    asset->refs = 1;
    asset->directory = directory;
    asset->data = data;
    asset->volumes = volumes;
    return asset;
}

void native_actor_model_retain(NativeActorModelAsset *asset)
{
    if (asset) asset->refs++;
}

void native_actor_model_release(NativeActorModelAsset *asset)
{
    if (!asset || asset->refs == 0 || --asset->refs) return;
    native_pack_directory_free(asset->directory);
    free(asset->data);
    free(asset);
}

const NativePackDirectory *native_actor_model_directory(const NativeActorModelAsset *asset)
{
    return asset ? asset->directory : NULL;
}

const uint8_t *native_actor_model_section(const NativeActorModelAsset *asset, uint32_t section, uint32_t *size)
{
    NativePackSpan span;
    if (!asset || !native_pack_directory_section(asset->directory, section, &span)) return NULL;
    if (size) *size = span.size;
    return asset->data + span.offset;
}

uint32_t native_actor_model_volumes(const NativeActorModelAsset *asset)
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

struct NativePackCache {
    size_t budget, bytes;
    CacheBlob *blobs;
    size_t count, capacity;
};

NativePackCache *native_pack_cache_create(size_t budgetBytes)
{
    NativePackCache *cache = calloc(1, sizeof *cache);
    if (cache) cache->budget = budgetBytes;
    return cache;
}

void native_pack_cache_destroy(NativePackCache *cache)
{
    if (!cache) return;
    for (size_t i = 0; i < cache->count; i++) free(cache->blobs[i].data);
    free(cache->blobs);
    free(cache);
}

static CacheBlob *cache_find(const NativePackCache *cache, uint32_t key)
{
    for (size_t i = 0; i < cache->count; i++)
        if (cache->blobs[i].key == key) return &cache->blobs[i];
    return NULL;
}

uint8_t *native_pack_cache_acquire(NativePackCache *cache, uint32_t key, size_t size, bool *created)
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

bool native_pack_cache_release(NativePackCache *cache, uint32_t key)
{
    CacheBlob *blob = cache ? cache_find(cache, key) : NULL;
    if (!blob || blob->refs == 0) return false;
    if (--blob->refs) return true;
    free(blob->data);
    cache->bytes -= blob->size;
    *blob = cache->blobs[--cache->count];
    return true;
}

size_t native_pack_cache_bytes(const NativePackCache *cache)
{
    return cache ? cache->bytes : 0;
}

size_t native_pack_cache_blobs(const NativePackCache *cache)
{
    return cache ? cache->count : 0;
}
