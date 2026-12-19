/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_FRAME_RING_H
#define SYS_FRAME_RING_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The frames in flight of a render target that has no swapchain. A window's swapchain makes the frame loop wait, an
 * offscreen target does not, so each submit keeps its fence here and the next frame waits for the oldest one before it
 * starts. At most SYS_FRAME_RING_SLOTS frames are queued, so a target that cycles every frame holds at most that many
 * old textures. A frame with no fence of its own (its fence belongs to a capture) leaves its slot empty. */
enum { SYS_FRAME_RING_SLOTS = 2 };

typedef struct {
    void *slot[SYS_FRAME_RING_SLOTS];
    uint32_t next;
} SysFrameRing;

typedef struct {
    bool (*wait)(void *context, void *fence);
    void (*release)(void *context, void *fence);
    void *context;
} SysFrameRingOps;

/* Before a frame: waits for the frame that used this slot last, then frees its fence. False when the wait failed. */
static inline bool sys_frame_ring_begin(SysFrameRing *ring, const SysFrameRingOps *ops) {
    void *fence = ring->slot[ring->next];
    ring->slot[ring->next] = NULL;
    if (!fence)
        return true;
    const bool ok = ops->wait(ops->context, fence);
    ops->release(ops->context, fence);
    return ok;
}

/* After the submit: keeps the frame's fence (NULL for none) in the slot and moves on. */
static inline void sys_frame_ring_end(SysFrameRing *ring, void *fence) {
    ring->slot[ring->next] = fence;
    ring->next = (ring->next + 1u) % SYS_FRAME_RING_SLOTS;
}

/* Frees every fence still held. */
static inline void sys_frame_ring_clear(SysFrameRing *ring, const SysFrameRingOps *ops) {
    for (uint32_t i = 0; i < SYS_FRAME_RING_SLOTS; ++i) {
        if (ring->slot[i])
            ops->release(ops->context, ring->slot[i]);
        ring->slot[i] = NULL;
    }
    ring->next = 0;
}

#endif
