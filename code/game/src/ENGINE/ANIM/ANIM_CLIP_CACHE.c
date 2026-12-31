/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Keeps one decoded animation clip per resource cache node and reads the section tables of resource packs.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "PORT/ANIM_CLIP.H"
#include "qcommon/com_hash.h"

enum {
    CLIP_SLOTS = 4096,
    CLIP_BUCKETS = 1024,
    PACK_MAX_SECTIONS = 64,
    CLIP_MIN_SECTIONS = 6,
    OBJECT_MIN_SECTIONS = 1, /* the info pack of an object has far fewer sections than a clip */
    CLIP_LOG_LIMIT = 16
};

typedef struct {
    const void *node;
    const void *pack;
    uint32_t total;
    uint32_t fingerprint;
    int16_t next;
    uint8_t used;
    Pack_AnimClip *clip;
} ClipSlot;

static ClipSlot g_slots[CLIP_SLOTS];
static int16_t g_buckets[CLIP_BUCKETS];
static int g_ready;
static unsigned g_logged;

/** Prepares the bucket heads on first use. */
static void clip_ready(void) {
    if (!g_ready) {
        for (int i = 0; i < CLIP_BUCKETS; i++) {
            g_buckets[i] = -1;
        }
        g_ready = 1;
    }
}

/**
 * Hashes a node address into a bucket.
 * @param node Resource cache node.
 * @return Bucket number.
 */
static unsigned clip_bucket(const void *node) {
    return (unsigned)((((uintptr_t)node >> 3U) * 2654435761U) >> 8U) % CLIP_BUCKETS;
}

/**
 * Reads one host order word of a pack.
 * @param base Start of the pack.
 * @param index Word number.
 * @return The word.
 */
static uint32_t pack_word(const void *base, size_t index) {
    uint32_t v;
    memcpy(&v, (const uint8_t *)base + index * 4u, sizeof v);
    return v;
}

/**
 * Reads the extent a pack states for itself.
 * @param pack Start of the pack.
 * @param minSections The fewest sections a pack of this kind has.
 * @return The pack size in bytes, or 0 when the section table is not a pack of this kind.
 */
static uint32_t pack_extent(const void *pack, uint32_t minSections) {
    if (pack == NULL || ((uintptr_t)pack & 3u) != 0) {
        return 0;
    }
    const uint32_t n = pack_word(pack, 0);
    if (n < minSections || n > PACK_MAX_SECTIONS) {
        return 0;
    }
    const uint32_t total = pack_word(pack, 1u + n);
    return total < (n + 2u) * 4u ? 0u : total;
}

/**
 * Fingerprints the bytes of a pack so a block reloaded at the same address with other bytes decodes again.
 * @param host Start of the pack.
 * @param total Pack size in bytes.
 * @return The fingerprint.
 */
static uint32_t pack_fingerprint(const uint8_t *host, uint32_t total) {
    uint32_t h = COM_FNV32_OFFSET ^ total;
    const uint32_t head = total < 256u ? total : 256u;
    const uint32_t tail = total < 64u ? total : 64u;
    h = Com_Fnv32Bytes(h, host, head);
    h = Com_Fnv32Bytes(h, host + (total - tail), tail);
    for (uint32_t i = 1; i < 128u && total >= 4u; i++) {
        const uint32_t at = (uint32_t)(((uint64_t)total * i / 128u) & ~3u);
        if (at + 4u <= total) {
            h = Com_Fnv32(h, pack_word(host, at / 4u));
        }
    }
    return h;
}

/**
 * Finds the slot of a node.
 * @param node Resource cache node.
 * @return Slot index or -1.
 */
static int clip_find(const void *node) {
    for (int16_t i = g_buckets[clip_bucket(node)]; i >= 0; i = g_slots[i].next) {
        if (g_slots[i].node == node) {
            return i;
        }
    }
    return -1;
}

/**
 * Frees one slot and its clip.
 * @param index Slot index.
 */
static void clip_drop_slot(int index) {
    ClipSlot *s = &g_slots[index];
    int16_t *link = &g_buckets[clip_bucket(s->node)];
    while (*link >= 0 && *link != index) {
        link = &g_slots[*link].next;
    }
    if (*link >= 0) {
        *link = s->next;
    }
    pack_anim_clip_free(s->clip);
    memset(s, 0, sizeof *s);
}

const Pack_AnimClip *Anim_ClipForResource(const void *node, const void *pack) {
    clip_ready();
    /* A clip is dropped by its node, so a clip of no node could never be freed. */
    if (node == NULL) {
        return NULL;
    }
    const uint32_t total = pack_extent(pack, CLIP_MIN_SECTIONS);
    const uint32_t fingerprint = total != 0 ? pack_fingerprint(pack, total) : 0u;
    const int found = clip_find(node);
    if (found >= 0) {
        const ClipSlot *s = &g_slots[found];
        if (s->pack == pack && s->total == total && s->fingerprint == fingerprint) {
            return s->clip;
        }
        clip_drop_slot(found);
    }
    if (total == 0) {
        return NULL;
    }
    int slot = -1;
    for (int i = 0; i < CLIP_SLOTS; i++) {
        if (!g_slots[i].used) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        (void)fprintf(stderr, "anim: clip table full, node %p not decoded\n", node);
        abort();
    }
    Pack_AnimStatus status = PACK_ANIM_OK;
    Pack_AnimClip *clip = pack_anim_clip_decode(pack, total, PACK_ANIM_ORDER_HOST, &status);
    if (clip == NULL && g_logged++ < CLIP_LOG_LIMIT) {
        (void)fprintf(stderr, "anim: node %p pack %p (%u bytes) refused: %s\n", node, pack, total, pack_anim_status_name(status));
    }
    ClipSlot *s = &g_slots[slot];
    s->node = node;
    s->pack = pack;
    s->total = total;
    s->fingerprint = fingerprint;
    s->clip = clip;
    s->used = 1;
    const unsigned b = clip_bucket(node);
    s->next = g_buckets[b];
    g_buckets[b] = (int16_t)slot;
    return clip;
}

void Anim_ClipDropNode(const void *node) {
    if (!g_ready || node == NULL) {
        return;
    }
    const int found = clip_find(node);
    if (found >= 0) {
        clip_drop_slot(found);
    }
}

int Anim_ObjectInfoForResource(const void *pack, unsigned short info[2]) {
    Pack_AnimObjectInfo decoded;
    const uint32_t total = pack_extent(pack, OBJECT_MIN_SECTIONS);
    if (info == NULL || total == 0 || !pack_anim_object_info_decode(pack, total, PACK_ANIM_ORDER_HOST, &decoded)) {
        return 0;
    }
    info[0] = decoded.count;
    info[1] = decoded.angle;
    return 1;
}

int Anim_LocateSection(const void *pack, int bankKey, int index, int *key, int *size) {
    if (pack == NULL || ((uintptr_t)pack & 3u) != 0 || index < 0) {
        return 0;
    }
    if (key == NULL || size == NULL) {
        return 0;
    }
    const uint32_t n = pack_word(pack, 0);
    if (n == 0 || n > PACK_MAX_SECTIONS || (uint32_t)index >= n) {
        return 0;
    }
    const uint32_t begin = pack_word(pack, 1u + (uint32_t)index);
    const uint32_t end = pack_word(pack, 2u + (uint32_t)index);
    if (end < begin || begin > INT32_MAX || end > INT32_MAX) {
        return 0;
    }
    const int64_t sum = (int64_t)bankKey + (int64_t)begin;
    if (sum < INT32_MIN || sum > INT32_MAX) {
        return 0;
    }
    *key = (int)sum;
    *size = (int)(end - begin);
    return 1;
}
