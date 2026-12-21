/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "anim_clip_guest.h"

#if __SIZEOF_POINTER__ > 4
#include "../../shim/core/n64c_memory.h"

#include <stdio.h>
#include <string.h>

#define SLOTS 4096u
#define BUCKETS 1024u
#define PACK_MAX_SECTIONS 64u

typedef struct {
    uint32_t node;
    uint32_t base;
    uint32_t total;
    uint32_t fingerprint; /* pack_fingerprint of the bytes the clip was decoded from */
    uint16_t generation;
    int16_t next; /* next slot of the bucket, -1 ends */
    uint8_t used;
    uint8_t failed;
    NativeAnimClip *clip;
} Slot;

static Slot g_slots[SLOTS];
static int16_t g_buckets[BUCKETS];
static int g_ready;
static uint32_t g_count;
static uint32_t g_logged;

static void ready(void) {
    if (!g_ready) {
        for (uint32_t i = 0; i < BUCKETS; i++) {
            g_buckets[i] = -1;
        }
        g_ready = 1;
    }
}

static uint32_t bucket_of(uint32_t node) {
    return ((node >> 2) * 2654435761u >> 8) % BUCKETS;
}

static uint32_t guest_word(const void *host) {
    uint32_t v;
    memcpy(&v, host, sizeof v);
    return v;
}

/* The extent a pack states for itself, checked against RDRAM: its count, then the end offset. 0 when it is not a pack
 * inside RDRAM. */
static uint32_t pack_extent(uint32_t base, const uint8_t **host) {
    const uint8_t *head = n64c_guest_to_host(base, 8u);
    if (head == NULL || (base & 3u) != 0) {
        return 0;
    }
    uint32_t n = guest_word(head);
    if (n < 6u || n > PACK_MAX_SECTIONS) {
        return 0;
    }
    uint32_t table = (n + 2u) * 4u;
    const uint8_t *words = n64c_guest_to_host(base, table);
    if (words == NULL) {
        return 0;
    }
    uint32_t total = guest_word(words + 4u + (size_t)n * 4u);
    if (total < table || (*host = n64c_guest_to_host(base, total)) == NULL) {
        return 0;
    }
    return total;
}

/* A fingerprint of the bytes of a pack: the section table and the head of the data, the tail, and 128 words spread over
 * the whole pack. A block reloaded at the same address with the same size holds another animation (a cache evicts one
 * and loads the next into the hole), and the address and size alone cannot tell it from the one decoded. A few hundred
 * bytes per call, against the decode it saves. */
static uint32_t pack_fingerprint(const uint8_t *host, uint32_t total) {
    uint32_t h = 2166136261u ^ total;
    uint32_t head = total < 256u ? total : 256u;
    uint32_t tail = total < 64u ? total : 64u;
    for (uint32_t i = 0; i < head; i++) {
        h = (h ^ host[i]) * 16777619u;
    }
    for (uint32_t i = total - tail; i < total; i++) {
        h = (h ^ host[i]) * 16777619u;
    }
    for (uint32_t i = 1; i < 128u && total >= 4u; i++) {
        uint32_t at = (uint32_t)(((uint64_t)total * i / 128u) & ~3u);
        if (at + 4u <= total) {
            h = (h ^ guest_word(host + at)) * 16777619u;
        }
    }
    return h;
}

static void drop_slot(uint32_t index) {
    Slot *s = &g_slots[index];
    uint32_t b = bucket_of(s->node);
    int16_t *link = &g_buckets[b];
    while (*link >= 0 && (uint32_t)*link != index) {
        link = &g_slots[*link].next;
    }
    if (*link >= 0) {
        *link = s->next;
    }
    if (s->clip != NULL) {
        native_anim_clip_free(s->clip);
        g_count--;
    }
    s->clip = NULL;
    s->used = 0;
    s->failed = 0;
    s->generation++;
}

static int find(uint32_t node) {
    for (int16_t i = g_buckets[bucket_of(node)]; i >= 0; i = g_slots[i].next) {
        if (g_slots[i].node == node) {
            return i;
        }
    }
    return -1;
}

static uint32_t token_of(uint32_t index) {
    return ((uint32_t)g_slots[index].generation << 16) | (index + 1u);
}

uint32_t native_anim_clip_for_resource(uint32_t nodeWord, uint32_t packWord) {
    ready();
    const uint8_t *host = NULL;
    uint32_t total = pack_extent(packWord, &host);
    uint32_t fingerprint = total != 0 ? pack_fingerprint(host, total) : 0u;
    int index = find(nodeWord);
    if (index >= 0) {
        Slot *s = &g_slots[index];
        if (s->base == packWord && s->total == total && s->fingerprint == fingerprint) {
            return s->clip != NULL ? token_of((uint32_t)index) : 0u;
        }
        /* another block under the same node, or the same block holding other bytes (a refusal of the bytes it held
         * does not stand for the bytes it holds now): decode again */
        drop_slot((uint32_t)index);
    }
    if (total == 0) {
        return 0u;
    }
    uint32_t free_slot = SLOTS;
    for (uint32_t i = 0; i < SLOTS; i++) {
        if (!g_slots[i].used) {
            free_slot = i;
            break;
        }
    }
    if (free_slot == SLOTS) {
        if (g_logged++ < 8u) {
            fprintf(stderr, "n64c-anim: clip table full, node %08x not decoded\n", nodeWord);
        }
        return 0u;
    }
    NativeAnimStatus status = NATIVE_ANIM_OK;
    NativeAnimClip *clip = native_anim_clip_decode(host, total, NATIVE_ANIM_ORDER_HOST, &status);
    if (clip == NULL && g_logged++ < 16u) {
        fprintf(stderr, "n64c-anim: node %08x pack %08x (%u bytes) refused: %s\n", nodeWord, packWord, total,
                native_anim_status_name(status));
    }
    Slot *s = &g_slots[free_slot];
    s->node = nodeWord;
    s->base = packWord;
    s->total = total;
    s->fingerprint = fingerprint;
    s->clip = clip;
    s->failed = clip == NULL;
    s->used = 1;
    uint32_t b = bucket_of(nodeWord);
    s->next = g_buckets[b];
    g_buckets[b] = (int16_t)free_slot;
    if (clip != NULL) {
        g_count++;
    }
    return clip != NULL ? token_of(free_slot) : 0u;
}

const NativeAnimClip *native_anim_clip_resolve(uint32_t token) {
    uint32_t index = (token & 0xFFFFu);
    if (index == 0 || index > SLOTS) {
        return NULL;
    }
    const Slot *s = &g_slots[index - 1u];
    return (s->used && s->generation == (token >> 16)) ? s->clip : NULL;
}

int native_anim_token_bone(uint32_t token, uint32_t joint, int16_t *translation, int16_t *rotation) {
    const NativeAnimClip *clip = native_anim_clip_resolve(token);
    if (clip == NULL || joint >= clip->jointCount || translation == NULL || rotation == NULL) {
        return 0;
    }
    *translation = clip->bones[joint].translation;
    *rotation = clip->bones[joint].rotation;
    return 1;
}

const float *native_anim_token_initial_position(uint32_t token, uint32_t joint) {
    const NativeAnimClip *clip = native_anim_clip_resolve(token);
    return (clip != NULL && joint < clip->jointCount) ? clip->initial[joint].position : NULL;
}

const int16_t *native_anim_token_initial_rotation(uint32_t token, uint32_t joint) {
    const NativeAnimClip *clip = native_anim_clip_resolve(token);
    return (clip != NULL && joint < clip->jointCount) ? clip->initial[joint].rotation : NULL;
}

const float *native_anim_token_translation(uint32_t token, int channel, uint32_t frame) {
    return native_anim_clip_translation(native_anim_clip_resolve(token), channel, frame);
}

const float *native_anim_token_rotation(uint32_t token, int channel, uint32_t frame) {
    return native_anim_clip_rotation(native_anim_clip_resolve(token), channel, frame);
}

int native_anim_token_frames(uint32_t token, float framePosition, int32_t frameCount, int32_t loopStart, float *blend,
                           uint32_t frames[4]) {
    const NativeAnimPlayState state = {framePosition, frameCount, loopStart};
    NativeAnimFrames pick;
    if (blend == NULL || frames == NULL || !native_anim_frame_select(native_anim_clip_resolve(token), &state, &pick)) {
        return 0;
    }
    *blend = pick.blend;
    frames[0] = pick.rotationFirst;
    frames[1] = pick.rotationNext;
    frames[2] = pick.translationFirst;
    frames[3] = pick.translationNext;
    return 1;
}

void native_anim_clip_drop_node(uint32_t nodeWord) {
    if (!g_ready || nodeWord == 0) {
        return;
    }
    int index = find(nodeWord);
    if (index >= 0) {
        drop_slot((uint32_t)index);
    }
}

void native_anim_clip_drop_all(void) {
    if (!g_ready) {
        return;
    }
    for (uint32_t i = 0; i < SLOTS; i++) {
        if (g_slots[i].used) {
            drop_slot(i);
        }
    }
}

uint32_t native_anim_clip_count(void) {
    return g_count;
}

int native_anim_object_info_for_resource(uint32_t packWord, uint16_t info[2]) {
    const uint8_t *host = NULL;
    NativeAnimObjectInfo decoded;
    uint32_t total = pack_extent(packWord, &host);
    if (info == NULL || total == 0 || !native_anim_object_info_decode(host, total, NATIVE_ANIM_ORDER_HOST, &decoded)) {
        return 0;
    }
    info[0] = decoded.count;
    info[1] = decoded.angle;
    return 1;
}

int native_anim_locate_section(uint32_t packWord, int32_t bankKey, int32_t index, int32_t *key, int32_t *size) {
    const uint8_t *head = n64c_guest_to_host(packWord, 4u);
    if (head == NULL || (packWord & 3u) != 0 || index < 0 || key == NULL || size == NULL) {
        return 0;
    }
    uint32_t n = guest_word(head);
    if (n == 0 || n > PACK_MAX_SECTIONS || (uint32_t)index >= n) {
        return 0;
    }
    const uint8_t *words = n64c_guest_to_host(packWord, (n + 2u) * 4u);
    if (words == NULL) {
        return 0;
    }
    uint32_t begin = guest_word(words + 4u + (size_t)index * 4u);
    uint32_t end = guest_word(words + 8u + (size_t)index * 4u);
    if (end < begin || begin > INT32_MAX || end > INT32_MAX) {
        return 0;
    }
    int64_t sum = (int64_t)bankKey + (int64_t)begin;
    if (sum < INT32_MIN || sum > INT32_MAX) {
        return 0;
    }
    *key = (int32_t)sum;
    *size = (int32_t)(end - begin);
    return 1;
}
#endif
