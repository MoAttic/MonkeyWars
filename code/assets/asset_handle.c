/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "asset_handle.h"
#include <stdlib.h>

typedef struct {
    void *owner;
    void (*release)(void *owner);
    const uint8_t *base;
    uint32_t size;
    uint8_t kind; /* 0 for a free slot */
    uint8_t gen;  /* 1..255 */
} Slot;

struct N64cAssetTable {
    uint32_t capacity;
    uint32_t live;
    uint32_t next; /* where the free slot search starts */
    Slot slots[1];
};

static uint8_t next_gen(uint8_t gen)
{
    return (uint8_t)(gen == 255u ? 1u : gen + 1u);
}

N64cAssetTable *native_asset_table_create(uint32_t capacity)
{
    if (capacity < 1u || capacity > NATIVE_ASSET_HANDLE_MAX_SLOTS) return NULL;
    N64cAssetTable *table = calloc(1, sizeof *table + (size_t)(capacity - 1u) * sizeof(Slot));
    if (!table) return NULL;
    table->capacity = capacity;
    for (uint32_t i = 0; i < capacity; i++) table->slots[i].gen = 1u;
    return table;
}

/* Releases the live bindings, all of them or all but the audio objects, which live with the audio context and not with a scene. */
static uint32_t release_slots(N64cAssetTable *table, bool with_audio)
{
    uint32_t released = 0;
    if (!table) return 0;
    for (uint32_t i = 0; i < table->capacity; i++) {
        Slot *slot = &table->slots[i];
        if (slot->kind && (with_audio || slot->kind != N64C_ASSET_AUDIO)) {
            void *owner = slot->owner;
            void (*release)(void *) = slot->release;
            slot->kind = 0;
            slot->owner = NULL;
            slot->release = NULL;
            slot->base = NULL;
            slot->size = 0;
            slot->gen = next_gen(slot->gen);
            table->live--;
            release(owner);
            released++;
        }
    }
    return released;
}

uint32_t native_asset_table_flush(N64cAssetTable *table)
{
    return release_slots(table, false);
}

void native_asset_table_destroy(N64cAssetTable *table)
{
    if (!table) return;
    release_slots(table, true);
    free(table);
}

uint32_t n64c_asset_handle_bind(N64cAssetTable *table, NativeAssetKind kind, void *owner, void (*release)(void *owner),
                                const uint8_t *base, uint32_t size)
{
    if (!table || !release || !base || !size) return 0;
    if (kind != NATIVE_ASSET_LEVEL && kind != NATIVE_ASSET_NAV && kind != NATIVE_ASSET_ACTOR && kind != N64C_ASSET_AUDIO)
        return 0;
    if (table->live >= table->capacity) return 0;
    for (uint32_t n = 0; n < table->capacity; n++) {
        uint32_t i = (table->next + n) % table->capacity;
        Slot *slot = &table->slots[i];
        if (slot->kind) continue;
        slot->owner = owner;
        slot->release = release;
        slot->base = base;
        slot->size = size;
        slot->kind = (uint8_t)kind;
        table->live++;
        table->next = (i + 1u) % table->capacity;
        return NATIVE_ASSET_HANDLE_TAG | ((uint32_t)slot->gen << 16) | (i + 1u);
    }
    return 0;
}

bool n64c_asset_handle_is_word(uint32_t word)
{
    return (word & NATIVE_ASSET_HANDLE_TAG_MASK) == NATIVE_ASSET_HANDLE_TAG;
}

static const Slot *find(const N64cAssetTable *table, uint32_t word)
{
    if (!table || !n64c_asset_handle_is_word(word)) return NULL;
    uint32_t index = word & 0xFFFFu;
    uint32_t gen = (word >> 16) & 0xFFu;
    if (index < 1u || index > table->capacity) return NULL;
    const Slot *slot = &table->slots[index - 1u];
    if (!slot->kind || slot->gen != gen) return NULL;
    return slot;
}

const uint8_t *native_asset_handle_view(const N64cAssetTable *table, uint32_t word, NativeAssetKind kind, uint32_t *size)
{
    const Slot *slot = find(table, word);
    if (size) *size = 0;
    if (!slot || (kind && slot->kind != (uint8_t)kind)) return NULL;
    if (size) *size = slot->size;
    return slot->base;
}

const uint8_t *native_asset_handle_at(const N64cAssetTable *table, uint32_t word, uint32_t offset, uint32_t bytes)
{
    const Slot *slot = find(table, word);
    if (!slot || offset > slot->size || bytes > slot->size - offset) return NULL;
    return slot->base + offset;
}

void *native_asset_handle_owner(const N64cAssetTable *table, uint32_t word)
{
    const Slot *slot = find(table, word);
    return slot ? slot->owner : NULL;
}

bool n64c_asset_handle_unbind(N64cAssetTable *table, uint32_t word)
{
    if (!find(table, word)) return false;
    Slot *slot = &table->slots[(word & 0xFFFFu) - 1u];
    void *owner = slot->owner;
    void (*release)(void *) = slot->release;
    slot->kind = 0;
    slot->owner = NULL;
    slot->release = NULL;
    slot->base = NULL;
    slot->size = 0;
    slot->gen = next_gen(slot->gen);
    table->live--;
    release(owner);
    return true;
}

uint32_t native_asset_table_live(const N64cAssetTable *table)
{
    return table ? table->live : 0;
}

static N64cAssetTable *g_table;

bool n64c_assets_open(uint32_t capacity)
{
    if (g_table) return true;
    g_table = native_asset_table_create(capacity);
    return g_table != NULL;
}

void native_assets_close(void)
{
    N64cAssetTable *table = g_table;
    g_table = NULL;
    native_asset_table_destroy(table);
}

N64cAssetTable *n64c_assets_global(void)
{
    return g_table;
}

void *native_assets_resolve(uint32_t word)
{
    return (void *)(uintptr_t)native_asset_handle_view(g_table, word, (NativeAssetKind)0, NULL);
}
