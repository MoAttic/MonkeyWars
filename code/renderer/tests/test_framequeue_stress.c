/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_framequeue.h"
#include "sys/sys_thread.h"
#include "test_check.h"
#include <stdlib.h>

/* A producer thread captures frames from arrays it rewrites at once after each publish, and a consumer thread checks
 * every frame it takes: the sequence rises, and every byte still matches the tick the frame was built for. Any packet
 * that still pointed into the producer, or any slot both sides held, shows up as a torn frame. FIFO must present every
 * frame, MAILBOX must account for every frame as presented or dropped. */

enum { FRAMES = 20000, VERTICES = 64, PASSES = 4 };

typedef struct {
    R_FrameQueue *queue;
    uint64_t presented, torn, order;
} Consumer;

static float value_for(uint64_t tick, int vertex) {
    return (float)(tick % 100000) + (float)vertex * 0.25f;
}

static int produce(void *context) {
    R_FrameQueue *queue = context;
    static R_Vertex vertices[VERTICES];
    static uint32_t indices[VERTICES];
    static R_Pass passes[PASSES];
    for (int i = 0; i < VERTICES; ++i)
        indices[i] = (uint32_t)i;
    for (uint64_t tick = 1; tick <= FRAMES; ++tick) {
        for (int i = 0; i < VERTICES; ++i)
            vertices[i].position[0] = value_for(tick, i);
        for (int p = 0; p < PASSES; ++p) {
            passes[p].mesh = (R_Mesh){.vertices = vertices, .vertex_count = VERTICES, .indices = indices,
                                      .index_count = VERTICES};
            passes[p].has_mesh = true;
            passes[p].clear_depth = (float)tick;
        }
        const R_CommandList list = {.passes = passes, .pass_count = PASSES, .pass_capacity = PASSES};
        R_FramePacket *packet = R_FrameQueueBeginWrite(queue);
        if (!packet)
            return 1;
        packet->tick = tick;
        if (!R_FramePacketCapture(packet, &list, R_TEXELS_BORROW))
            return 1;
        R_FrameQueuePublish(queue, packet);
        /* Poison the source at once: a packet that still borrows it tears. */
        for (int i = 0; i < VERTICES; ++i)
            vertices[i].position[0] = -1;
    }
    R_FrameQueueClose(queue);
    return 0;
}

static int consume(void *context) {
    Consumer *consumer = context;
    uint64_t last = 0;
    const R_FramePacket *packet;
    while ((packet = R_FrameQueueBeginRead(consumer->queue, R_FRAMEQUEUE_FOREVER)) != NULL) {
        if (packet->sequence <= last)
            consumer->order++;
        last = packet->sequence;
        for (size_t p = 0; p < packet->list.pass_count; ++p) {
            const R_Pass *pass = &packet->list.passes[p];
            if (pass->clear_depth != (float)packet->tick || pass->mesh.vertex_count != VERTICES)
                consumer->torn++;
            for (int i = 0; i < VERTICES; ++i)
                if (pass->mesh.vertices[i].position[0] != value_for(packet->tick, i))
                    consumer->torn++;
        }
        consumer->presented++;
        R_FrameQueueEndRead(consumer->queue, packet);
    }
    return 0;
}

static void run(unsigned depth, R_FrameQueuePolicy policy) {
    R_FrameQueue *queue = R_FrameQueueCreate(depth, policy);
    Test_Check(queue != NULL, "queue");
    Consumer consumer = {queue, 0, 0, 0};
    Sys_Thread *reader = Sys_ThreadStart("present", consume, &consumer);
    Sys_Thread *writer = Sys_ThreadStart("sim", produce, queue);
    Test_Check(reader && writer, "threads");
    Test_Check(Sys_ThreadJoin(writer) == 0, "producer built every frame");
    (void)Sys_ThreadJoin(reader);
    const R_FrameQueueStats stats = R_FrameQueueGetStats(queue);
    Test_Check(consumer.torn == 0, "no frame tore");
    Test_Check(consumer.order == 0, "sequences only rise");
    Test_Check(stats.published == FRAMES && stats.presented == consumer.presented, "counters match the consumer");
    if (policy == R_FRAMEQUEUE_FIFO)
        Test_Check(stats.presented == FRAMES && stats.dropped == 0, "fifo presents every frame");
    else
        Test_Check(stats.presented + stats.dropped == FRAMES, "mailbox accounts for every frame");
    R_FrameQueueDestroy(queue);
}

int main(void) {
    static const unsigned depths[] = {0, 1, 4, ~0U};
    for (size_t i = 0; i < sizeof depths / sizeof depths[0]; ++i)
        Test_Check(R_FrameQueueCreate(depths[i], R_FRAMEQUEUE_FIFO) == NULL, "an unsupported depth is refused");
    run(R_FRAMEQUEUE_DOUBLE, R_FRAMEQUEUE_MAILBOX);
    run(R_FRAMEQUEUE_TRIPLE, R_FRAMEQUEUE_MAILBOX);
    run(R_FRAMEQUEUE_DOUBLE, R_FRAMEQUEUE_FIFO);
    run(R_FRAMEQUEUE_TRIPLE, R_FRAMEQUEUE_FIFO);
    return EXIT_SUCCESS;
}
