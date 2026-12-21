/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_FRAMEQUEUE_H
#define R_FRAMEQUEUE_H
#include "renderer/r_public.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The handoff between the fixed tick simulation (the producer) and the render and present thread (the consumer).
 *
 * A frame crosses as an immutable packet: R_FramePacketCapture deep copies a command list, every pass, mesh array,
 * draw state and light set it points at, into storage the packet owns. Once published, nothing the producer does to
 * its own arrays reaches the packet, and the consumer only ever sees it const. A packet keeps its storage between
 * frames, so a steady frame allocates nothing.
 *
 * The queue holds two or three packets (double or triple buffering) under one of two policies:
 *   MAILBOX  the producer never waits. A new frame replaces the oldest frame not yet presented, and the consumer
 *            always takes the newest. This is the live game: present shows the latest simulation state.
 *   FIFO     every published frame is presented, in order. The producer waits for a free packet. This is capture
 *            and replay: no frame may be dropped.
 * With two packets the producer writes one while the consumer reads the other. The third lets the producer finish a
 * frame while the consumer still holds the last one, so MAILBOX never drops a frame the consumer could have shown.
 *
 * r_smp turns the consumer thread on. With r_smp 0 the same queue runs on one thread: the frame loop publishes and
 * then reads its own packet, so both modes share every line of the handoff. */

#define R_CVAR_SMP "r_smp"
#define R_SMP_DEFAULT "0"

enum { R_FRAMEQUEUE_DOUBLE = 2, R_FRAMEQUEUE_TRIPLE = 3, R_FRAMEQUEUE_FOREVER = UINT32_MAX };

typedef enum { R_FRAMEQUEUE_MAILBOX, R_FRAMEQUEUE_FIFO } R_FrameQueuePolicy;

/* Texture texels are resource images, immutable until the next Sys_SetRenderResources (r_public.h). BORROW keeps
 * their pointers, COPY copies the bytes into the packet too, for a frame that draws texels it rewrites. */
typedef enum { R_TEXELS_BORROW, R_TEXELS_COPY } R_TexelCapture;

typedef struct {
    uint64_t sequence; /* publish order, from 1; set by R_FrameQueuePublish */
    uint64_t tick;     /* the simulation tick the frame shows */
    double alpha;      /* [0, 1): the interpolation fraction the frame was built at */
    uint64_t built_ns; /* when the producer built it, on the producer's clock */
    R_CommandList list; /* every pointer in it points into storage or at borrowed texels; never R_Free it */
    unsigned char *storage;
    size_t storage_capacity, storage_used;
    void *scratch; /* the capture's copy map, kept for the next capture */
    size_t scratch_capacity;
} R_FramePacket;

/* Deep copies source into the packet. False, with the packet's list empty, for a NULL source, a size that overflows
 * or no memory. */
bool R_FramePacketCapture(R_FramePacket *packet, const R_CommandList *source, R_TexelCapture texels);
/* Releases a packet's storage and zeroes it. */
void R_FramePacketFree(R_FramePacket *packet);

typedef struct R_FrameQueue R_FrameQueue;

typedef struct {
    uint64_t published;      /* frames the producer published */
    uint64_t presented;      /* frames the consumer finished */
    uint64_t dropped;        /* MAILBOX frames replaced before the consumer took them */
    uint64_t producer_waits; /* FIFO writes that waited for a free packet */
} R_FrameQueueStats;

/* depth is R_FRAMEQUEUE_DOUBLE or R_FRAMEQUEUE_TRIPLE. NULL for another depth or no memory. */
R_FrameQueue *R_FrameQueueCreate(unsigned depth, R_FrameQueuePolicy policy);
/* Frees the queue and every packet's storage. No thread may hold a packet. NULL is a no-op. */
void R_FrameQueueDestroy(R_FrameQueue *queue);
unsigned R_FrameQueueDepth(const R_FrameQueue *queue);
R_FrameQueuePolicy R_FrameQueuePolicyOf(const R_FrameQueue *queue);

/* Producer: takes a packet to fill. MAILBOX never waits. FIFO waits for a free packet. NULL once the queue is closed. */
R_FramePacket *R_FrameQueueBeginWrite(R_FrameQueue *queue);
/* Producer: hands the filled packet to the consumer and stamps its sequence. */
void R_FrameQueuePublish(R_FrameQueue *queue, R_FramePacket *packet);
/* Producer: gives back a packet it took and will not publish (a frame it failed to build). */
void R_FrameQueueCancelWrite(R_FrameQueue *queue, R_FramePacket *packet);

/* Consumer: takes the next frame, waiting at most milliseconds (0: never, R_FRAMEQUEUE_FOREVER: until one comes or
 * the queue closes). MAILBOX takes the newest and drops older ones, FIFO the oldest. NULL when none came. */
const R_FramePacket *R_FrameQueueBeginRead(R_FrameQueue *queue, uint32_t milliseconds);
/* Consumer: gives back the frame it presented. */
void R_FrameQueueEndRead(R_FrameQueue *queue, const R_FramePacket *packet);

/* Wakes both sides for good: writes answer NULL, reads drain what was published and then answer NULL. */
void R_FrameQueueClose(R_FrameQueue *queue);
R_FrameQueueStats R_FrameQueueGetStats(R_FrameQueue *queue);
#endif
