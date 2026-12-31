/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_framequeue.h"
#include "qcommon/com_opaque.h"
#include "sys/sys_thread.h"
#include <stdlib.h>
#include <string.h>

/* Capture runs in two passes over the source. The first notes every distinct array once, keyed by its address, with
 * the largest size any reference needs, so passes that share a mesh, a texture table or a light set share one copy.
 * Offsets follow, each block aligned for any type. The second pass copies the blocks into storage and rewrites every
 * pointer of the copied list, passes and light sets to its block. Rewrites read the source, so a block reached from
 * many passes gets the same pointers each time. */

enum { BLOCK_ALIGN = 16 };
#define NO_BLOCK SIZE_MAX

typedef struct {
    const void *source;
    size_t bytes;
    size_t offset;
} Block;

typedef struct {
    Block *blocks;
    size_t count, bound;
    size_t *table; /* open addressing over blocks by source address, NO_BLOCK when empty */
    size_t mask;
} CopyMap;

/**
 * Multiplies two sizes.
 *
 * @param a A count.
 * @param b An element size.
 * @param out Receives the product.
 * @return False when the product overflows size_t.
 */
static bool size_mul(size_t a, size_t b, size_t *out) {
    if (b && a > SIZE_MAX / b)
        return false;
    *out = a * b;
    return true;
}

/**
 * Counts the arrays a mesh can reference.
 *
 * @param mesh The mesh.
 * @param texels How texture bytes are captured.
 * @return The most blocks the mesh adds.
 */
static size_t mesh_bound(const R_Mesh *mesh, R_TexelCapture texels) {
    return 6 + (texels == R_TEXELS_COPY && mesh->textures ? mesh->texture_count : 0);
}

/**
 * Hashes a source address into the map's table.
 *
 * @param map The map.
 * @param source The address.
 * @return The first table slot to probe.
 */
static size_t slot_of(const CopyMap *map, const void *source) {
    const uint64_t key = (uint64_t)(uintptr_t)source >> 4u;
    return (size_t)(key * UINT64_C(0x9E3779B97F4A7C15) >> 17u) & map->mask;
}

/**
 * Finds the block of a source address.
 *
 * @param map The map.
 * @param source The address.
 * @return The block's index, or NO_BLOCK.
 */
static size_t find_block(const CopyMap *map, const void *source) {
    for (size_t slot = slot_of(map, source);; slot = (slot + 1) & map->mask) {
        const size_t index = map->table[slot];
        if (index == NO_BLOCK || map->blocks[index].source == source)
            return index;
    }
}

/**
 * Notes an array the copy needs.
 *
 * @param map The map.
 * @param source The array, may be NULL.
 * @param count Its elements.
 * @param size One element's bytes.
 * @return False when its byte size overflows.
 */
static bool note(CopyMap *map, const void *source, size_t count, size_t size) {
    size_t bytes;
    if (!size_mul(count, size, &bytes))
        return false;
    if (!source || !bytes)
        return true;
    size_t slot = slot_of(map, source);
    for (;; slot = (slot + 1) & map->mask) {
        const size_t index = map->table[slot];
        if (index == NO_BLOCK)
            break;
        if (map->blocks[index].source == source) {
            if (map->blocks[index].bytes < bytes)
                map->blocks[index].bytes = bytes;
            return true;
        }
    }
    map->blocks[map->count] = (Block){source, bytes, 0};
    map->table[slot] = map->count++;
    return true;
}

/**
 * Gives the copy of a source array.
 *
 * @param map The map, its offsets assigned.
 * @param storage The packet's storage.
 * @param source The array, may be NULL.
 * @return The copy in storage, or NULL for an array the copy did not note (NULL or empty).
 */
static void *copy_of(const CopyMap *map, unsigned char *storage, const void *source) {
    if (!source)
        return NULL;
    const size_t index = find_block(map, source);
    return index == NO_BLOCK ? NULL : storage + map->blocks[index].offset;
}

/**
 * Notes every array of a mesh.
 *
 * @param map The map.
 * @param mesh The mesh.
 * @param texels How texture bytes are captured.
 * @return False when a size overflows.
 */
static bool note_mesh(CopyMap *map, const R_Mesh *mesh, R_TexelCapture texels) {
    const bool meshed = note(map, mesh->vertices, mesh->vertex_count, sizeof *mesh->vertices) &&
                        note(map, mesh->indices, mesh->index_count, sizeof *mesh->indices) &&
                        note(map, mesh->textures, mesh->texture_count, sizeof *mesh->textures);
    const bool surfaced = meshed && note(map, mesh->materials, mesh->material_count, sizeof *mesh->materials) &&
                          note(map, mesh->batches, mesh->batch_count, sizeof *mesh->batches);
    bool ok = surfaced && note(map, mesh->normals, mesh->normals ? mesh->vertex_count : 0, sizeof *mesh->normals);
    const bool copied = texels == R_TEXELS_COPY && mesh->textures;
    for (size_t i = 0; ok && copied && i < mesh->texture_count; ++i) {
        size_t texels_count;
        ok = size_mul(mesh->textures[i].width, mesh->textures[i].height, &texels_count) &&
             note(map, mesh->textures[i].rgba8, texels_count, 4);
    }
    return ok;
}

/**
 * Points a copied mesh at the copies of its arrays.
 *
 * @param map The map.
 * @param storage The packet's storage.
 * @param source The source mesh.
 * @param out The copied mesh.
 * @param texels How texture bytes are captured.
 */
static void rewrite_mesh(const CopyMap *map, unsigned char *storage, const R_Mesh *source, R_Mesh *out,
                         R_TexelCapture texels) {
    *out = *source;
    out->vertices = copy_of(map, storage, source->vertices);
    out->indices = copy_of(map, storage, source->indices);
    out->textures = copy_of(map, storage, source->textures);
    out->materials = copy_of(map, storage, source->materials);
    out->batches = copy_of(map, storage, source->batches);
    out->normals = copy_of(map, storage, source->normals);
    if (texels != R_TEXELS_COPY || !out->textures)
        return;
    R_Texture *textures = Com_Opaque(out->textures);
    for (size_t i = 0; i < source->texture_count; ++i)
        textures[i].rgba8 = copy_of(map, storage, source->textures[i].rgba8);
}

/**
 * Makes room for a capture's copy map.
 *
 * @param packet The packet that keeps the map between captures.
 * @param map Receives the map, its table empty.
 * @param bound The most blocks the capture can note.
 * @return False when the sizes overflow or memory ran out.
 */
static bool prepare_map(R_FramePacket *packet, CopyMap *map, size_t bound) {
    size_t slots = 16;
    while (slots < bound * 2) {
        if (slots > SIZE_MAX / 2)
            return false;
        slots *= 2;
    }
    size_t block_bytes, table_bytes;
    if (!size_mul(bound, sizeof(Block), &block_bytes) || !size_mul(slots, sizeof(size_t), &table_bytes) ||
        block_bytes > SIZE_MAX - table_bytes)
        return false;
    const size_t need = block_bytes + table_bytes;
    if (packet->scratch_capacity < need) {
        void *grown = malloc(need);
        if (!grown)
            return false;
        free(packet->scratch);
        packet->scratch = grown;
        packet->scratch_capacity = need;
    }
    map->table = packet->scratch;
    map->blocks = (Block *)(void *)((unsigned char *)packet->scratch + table_bytes);
    map->count = 0;
    map->bound = bound;
    map->mask = slots - 1;
    for (size_t i = 0; i < slots; ++i)
        map->table[i] = NO_BLOCK;
    return true;
}

/**
 * Counts the most blocks a list can note.
 *
 * @param source The list.
 * @param texels Whether texture bytes are copied or borrowed.
 * @param bound Receives the number.
 * @return False when it overflows.
 */
static bool capture_bound(const R_CommandList *source, R_TexelCapture texels, size_t *bound) {
    *bound = 1;
    for (size_t i = 0; i < source->pass_count; ++i) {
        /* A pass without a mesh keeps stale mesh fields, which are not read. */
        const size_t mesh = source->passes[i].has_mesh ? mesh_bound(&source->passes[i].mesh, texels) : 0;
        if (source->passes[i].has_mesh && mesh < 6)
            return false; /* the texture count wrapped the sum */
        /* Beside its mesh a pass has its states, its light set with the lights and the tiles, and its body light. */
        if (mesh > SIZE_MAX / 4 - 5 || *bound > SIZE_MAX / 4 - (mesh + 5))
            return false;
        *bound += mesh + 5;
    }
    return true;
}

/**
 * Notes every block one pass points at.
 *
 * @param map The map.
 * @param pass The pass.
 * @param texels Whether texture bytes are copied or borrowed.
 * @return False when a size overflows.
 */
static bool note_pass(CopyMap *map, const R_Pass *pass, R_TexelCapture texels) {
    if (pass->has_mesh && !note_mesh(map, &pass->mesh, texels))
        return false;
    if (!note(map, pass->draw_states, pass->draw_state_count, sizeof *pass->draw_states))
        return false;
    const R_LightSet *set = pass->lights;
    const size_t sets = set ? 1 : 0;
    const size_t body_lights = pass->body_light ? 1 : 0;
    if (!note(map, set, sets, sizeof *set) || !note(map, pass->body_light, body_lights, sizeof *pass->body_light))
        return false;
    if (!set)
        return true;
    return note(map, set->lights, R_LightRows(set), sizeof *set->lights) &&
           note(map, set->tiles, set->tile_count, sizeof *set->tiles);
}

/**
 * Gives every noted block its place in the storage and copies it there.
 *
 * @param packet The packet, whose storage grows when it has to.
 * @param map The noted blocks. Receives their places.
 * @return False when the sizes overflow or memory ran out.
 */
static bool store_blocks(R_FramePacket *packet, CopyMap *map) {
    size_t used = 0;
    for (size_t i = 0; i < map->count; ++i) {
        const size_t aligned = (used + BLOCK_ALIGN - 1) & ~(size_t)(BLOCK_ALIGN - 1);
        if (aligned < used || map->blocks[i].bytes > SIZE_MAX - aligned)
            return false;
        map->blocks[i].offset = aligned;
        used = aligned + map->blocks[i].bytes;
    }
    if (packet->storage_capacity < used) {
        unsigned char *grown = malloc(used);
        if (!grown)
            return false;
        free(packet->storage);
        packet->storage = grown;
        packet->storage_capacity = used;
    }
    for (size_t i = 0; i < map->count; ++i)
        memcpy(packet->storage + map->blocks[i].offset, map->blocks[i].source, map->blocks[i].bytes);
    packet->storage_used = used;
    return true;
}

/**
 * Points one copied pass at the copies of what the source pass points at.
 *
 * @param map The noted blocks.
 * @param storage Storage of the packet.
 * @param from The source pass.
 * @param to The copied pass.
 * @param texels Whether texture bytes are copied or borrowed.
 */
static void rewrite_pass(const CopyMap *map, unsigned char *storage, const R_Pass *from, R_Pass *to,
                         R_TexelCapture texels) {
    if (from->has_mesh)
        rewrite_mesh(map, storage, &from->mesh, &to->mesh, texels);
    else
        to->mesh = (R_Mesh){0}; /* a pass without a mesh keeps no pointer into the producer */
    to->draw_states = copy_of(map, storage, from->draw_states);
    to->lights = copy_of(map, storage, from->lights);
    to->body_light = copy_of(map, storage, from->body_light);
    if (to->lights) {
        R_LightSet *lights = Com_Opaque(to->lights);
        *lights = *from->lights;
        lights->lights = copy_of(map, storage, from->lights->lights);
        lights->tiles = copy_of(map, storage, from->lights->tiles);
    }
}

/**
 * Deep copies a command list into a packet.
 *
 * @param packet The packet; its storage and map are reused.
 * @param source The list.
 * @param texels Whether texture bytes are copied or borrowed.
 * @return False, with the packet's list empty, for a NULL packet or source, a size that overflows or no memory.
 */
bool R_FramePacketCapture(R_FramePacket *packet, const R_CommandList *source, R_TexelCapture texels) {
    if (!packet)
        return false;
    packet->list = (R_CommandList){0};
    packet->storage_used = 0;
    const bool unheld = source && source->pass_count && !source->passes;
    if (!source || unheld)
        return false;
    size_t bound = 0;
    CopyMap map;
    if (!capture_bound(source, texels, &bound) || !prepare_map(packet, &map, bound))
        return false;
    bool ok = note(&map, source->passes, source->pass_count, sizeof *source->passes);
    for (size_t i = 0; ok && i < source->pass_count; ++i)
        ok = note_pass(&map, &source->passes[i], texels);
    if (!ok || !store_blocks(packet, &map))
        return false;

    R_CommandList *list = &packet->list;
    memcpy(list->clear, source->clear, sizeof list->clear);
    list->retired_gbi_commands = source->retired_gbi_commands;
    list->world_width = source->world_width;
    list->world_height = source->world_height;
    list->clock_passed = source->clock_passed;
    list->passes = copy_of(&map, packet->storage, source->passes);
    list->pass_count = list->passes ? source->pass_count : 0;
    list->pass_capacity = list->pass_count;
    for (size_t i = 0; i < list->pass_count; ++i)
        rewrite_pass(&map, packet->storage, &source->passes[i], &list->passes[i], texels);
    return true;
}

/**
 * Releases a packet's storage.
 *
 * @param packet The packet, zeroed on return.
 */
void R_FramePacketFree(R_FramePacket *packet) {
    if (!packet)
        return;
    free(packet->storage);
    free(packet->scratch);
    *packet = (R_FramePacket){0};
}

typedef enum { SLOT_FREE, SLOT_WRITING, SLOT_READY, SLOT_READING } SlotState;

struct R_FrameQueue {
    Sys_Mutex *mutex;
    Sys_Cond *ready, *free;
    unsigned depth;
    R_FrameQueuePolicy policy;
    bool closed;
    R_FrameQueueStats stats;
    SlotState state[R_FRAMEQUEUE_TRIPLE];
    R_FramePacket packets[R_FRAMEQUEUE_TRIPLE];
};

/**
 * Starts a frame queue.
 *
 * @param depth R_FRAMEQUEUE_DOUBLE or R_FRAMEQUEUE_TRIPLE packets.
 * @param policy MAILBOX or FIFO.
 * @return The queue, or NULL for another depth, an unknown policy or no memory.
 */
R_FrameQueue *R_FrameQueueCreate(unsigned depth, R_FrameQueuePolicy policy) {
    const bool deep_enough = depth == R_FRAMEQUEUE_DOUBLE || depth == R_FRAMEQUEUE_TRIPLE;
    const bool known = policy == R_FRAMEQUEUE_MAILBOX || policy == R_FRAMEQUEUE_FIFO;
    if (!deep_enough || !known)
        return NULL;
    R_FrameQueue *queue = calloc(1, sizeof *queue);
    if (!queue)
        return NULL;
    queue->depth = depth;
    queue->policy = policy;
    queue->mutex = Sys_MutexCreate();
    queue->ready = Sys_CondCreate();
    queue->free = Sys_CondCreate();
    if (!queue->mutex || !queue->ready || !queue->free) {
        R_FrameQueueDestroy(queue);
        return NULL;
    }
    return queue;
}

/**
 * Frees a queue no thread uses.
 *
 * @param queue The queue, may be NULL.
 */
void R_FrameQueueDestroy(R_FrameQueue *queue) {
    if (!queue)
        return;
    for (unsigned i = 0; i < R_FRAMEQUEUE_TRIPLE; ++i)
        R_FramePacketFree(&queue->packets[i]);
    Sys_CondDestroy(queue->free);
    Sys_CondDestroy(queue->ready);
    Sys_MutexDestroy(queue->mutex);
    free(queue);
}

/**
 * Gives a queue's packet count.
 *
 * @param queue The queue.
 * @return 2 or 3, or 0 for a NULL queue.
 */
unsigned R_FrameQueueDepth(const R_FrameQueue *queue) {
    return queue ? queue->depth : 0;
}

/**
 * Gives a queue's policy.
 *
 * @param queue The queue.
 * @return MAILBOX or FIFO, MAILBOX for a NULL queue.
 */
R_FrameQueuePolicy R_FrameQueuePolicyOf(const R_FrameQueue *queue) {
    return queue ? queue->policy : R_FRAMEQUEUE_MAILBOX;
}

/**
 * Finds the ready packet with the lowest or highest sequence. The caller holds the mutex.
 *
 * @param queue The queue.
 * @param newest True for the highest sequence.
 * @return The packet's slot, or -1 when none is ready.
 */
static int ready_slot(const R_FrameQueue *queue, bool newest) {
    int found = -1;
    for (unsigned i = 0; i < R_FRAMEQUEUE_TRIPLE && i < queue->depth; ++i) {
        if (queue->state[i] != SLOT_READY)
            continue;
        if (found < 0 || (newest ? queue->packets[i].sequence > queue->packets[found].sequence
                                 : queue->packets[i].sequence < queue->packets[found].sequence))
            found = (int)i;
    }
    return found;
}

/**
 * Finds the slot of a packet the queue handed out.
 *
 * @param queue The queue.
 * @param packet The packet.
 * @return Its slot.
 */
static unsigned slot_of_packet(const R_FrameQueue *queue, const R_FramePacket *packet) {
    return (unsigned)(packet - queue->packets);
}

/**
 * Takes a packet for the producer to fill.
 *
 * @param queue The queue.
 * @return The packet, or NULL once the queue is closed or for a NULL queue.
 */
R_FramePacket *R_FrameQueueBeginWrite(R_FrameQueue *queue) {
    if (!queue)
        return NULL;
    Sys_MutexLock(queue->mutex);
    R_FramePacket *packet = NULL;
    bool waited = false;
    while (!queue->closed) {
        int slot = -1;
        for (unsigned i = 0; i < R_FRAMEQUEUE_TRIPLE && i < queue->depth && slot < 0; ++i)
            if (queue->state[i] == SLOT_FREE)
                slot = (int)i;
        if (slot < 0 && queue->policy == R_FRAMEQUEUE_MAILBOX) {
            slot = ready_slot(queue, false);
            if (slot >= 0)
                queue->stats.dropped++;
        }
        if (slot >= 0) {
            queue->state[slot] = SLOT_WRITING;
            packet = &queue->packets[slot];
            break;
        }
        if (!waited)
            queue->stats.producer_waits++;
        waited = true;
        Sys_CondWait(queue->free, queue->mutex);
    }
    Sys_MutexUnlock(queue->mutex);
    return packet;
}

/**
 * Hands a filled packet to the consumer.
 *
 * @param queue The queue.
 * @param packet The packet R_FrameQueueBeginWrite gave.
 */
void R_FrameQueuePublish(R_FrameQueue *queue, R_FramePacket *packet) {
    if (!queue || !packet)
        return;
    Sys_MutexLock(queue->mutex);
    const unsigned slot = slot_of_packet(queue, packet);
    packet->sequence = ++queue->stats.published;
    queue->state[slot] = SLOT_READY;
    Sys_CondSignal(queue->ready);
    Sys_MutexUnlock(queue->mutex);
}

/**
 * Gives back a packet the producer will not publish.
 *
 * @param queue The queue.
 * @param packet The packet R_FrameQueueBeginWrite gave.
 */
void R_FrameQueueCancelWrite(R_FrameQueue *queue, R_FramePacket *packet) {
    if (!queue || !packet)
        return;
    Sys_MutexLock(queue->mutex);
    queue->state[slot_of_packet(queue, packet)] = SLOT_FREE;
    Sys_CondSignal(queue->free);
    Sys_MutexUnlock(queue->mutex);
}

/**
 * Takes the next frame for the consumer.
 *
 * @param queue The queue.
 * @param milliseconds The longest wait: 0 never waits, R_FRAMEQUEUE_FOREVER waits until a frame or the close.
 * @return The frame, or NULL when none came in time or the queue closed with nothing left.
 */
const R_FramePacket *R_FrameQueueBeginRead(R_FrameQueue *queue, uint32_t milliseconds) {
    if (!queue)
        return NULL;
    const bool newest = queue->policy == R_FRAMEQUEUE_MAILBOX;
    Sys_MutexLock(queue->mutex);
    const R_FramePacket *packet = NULL;
    for (;;) {
        const int slot = ready_slot(queue, newest);
        if (slot >= 0) {
            for (unsigned i = 0; newest && i < R_FRAMEQUEUE_TRIPLE && i < queue->depth; ++i)
                if (queue->state[i] == SLOT_READY && (int)i != slot) {
                    queue->state[i] = SLOT_FREE;
                    queue->stats.dropped++;
                }
            queue->state[slot] = SLOT_READING;
            packet = &queue->packets[slot];
            Sys_CondSignal(queue->free);
            break;
        }
        if (queue->closed || !milliseconds)
            break;
        if (milliseconds == R_FRAMEQUEUE_FOREVER)
            Sys_CondWait(queue->ready, queue->mutex);
        else if (!Sys_CondWaitFor(queue->ready, queue->mutex, milliseconds))
            milliseconds = 0;
    }
    Sys_MutexUnlock(queue->mutex);
    return packet;
}

/**
 * Gives back a presented frame.
 *
 * @param queue The queue.
 * @param packet The frame R_FrameQueueBeginRead gave.
 */
void R_FrameQueueEndRead(R_FrameQueue *queue, const R_FramePacket *packet) {
    if (!queue || !packet)
        return;
    Sys_MutexLock(queue->mutex);
    queue->state[slot_of_packet(queue, packet)] = SLOT_FREE;
    queue->stats.presented++;
    Sys_CondSignal(queue->free);
    Sys_MutexUnlock(queue->mutex);
}

/**
 * Closes a queue and wakes both sides.
 *
 * @param queue The queue.
 */
void R_FrameQueueClose(R_FrameQueue *queue) {
    if (!queue)
        return;
    Sys_MutexLock(queue->mutex);
    queue->closed = true;
    Sys_CondBroadcast(queue->ready);
    Sys_CondBroadcast(queue->free);
    Sys_MutexUnlock(queue->mutex);
}

/**
 * Reads a queue's counters.
 *
 * @param queue The queue.
 * @return A copy of the counters.
 */
R_FrameQueueStats R_FrameQueueGetStats(R_FrameQueue *queue) {
    if (!queue)
        return (R_FrameQueueStats){0};
    Sys_MutexLock(queue->mutex);
    const R_FrameQueueStats stats = queue->stats;
    Sys_MutexUnlock(queue->mutex);
    return stats;
}
