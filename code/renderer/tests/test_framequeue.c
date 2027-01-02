/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_framequeue.h"
#include "test_check.h"
#include <string.h>

/* The immutable packet: a deep copy that shares what the source shares, borrows or copies texels on request, keeps no
 * pointer into the producer and reuses its storage. The queue: double and triple depth under MAILBOX and FIFO, the
 * drop and wait counters, cancel and close. */

typedef struct {
    R_Vertex vertices[3];
    uint32_t indices[3];
    uint8_t texels[2 * 2 * 4];
    R_Texture textures[1];
    R_Material materials[1];
    R_Batch batches[1];
    float normals[3][3];
    R_DrawState draw_states[2];
    MoTechLightRow lights[3];
    MoTechShadowTile tiles[1];
    R_LightSet light_set;
    R_Pass passes[3];
    R_CommandList list;
} Scene;

static void build_scene(Scene *scene, float seed) {
    memset(scene, 0, sizeof *scene);
    for (int i = 0; i < 3; ++i) {
        scene->vertices[i] = (R_Vertex){{seed + (float)i, 1, 2}, {1, 1, 1, 1}, {0, 0}};
        scene->indices[i] = (uint32_t)i;
        scene->normals[i][2] = 1;
    }
    for (int i = 0; i < 16; ++i)
        scene->texels[i] = (uint8_t)(i * 7);
    scene->textures[0] = (R_Texture){2, 2, scene->texels, 0};
    scene->materials[0] = (R_Material){.texture_index = 0};
    scene->batches[0] = (R_Batch){0, 3, 0, 0};
    scene->draw_states[0].depth_test = true;
    scene->draw_states[1].blend_mode = R_BLEND_ALPHA;
    scene->lights[0].radiance[0] = seed;
    scene->lights[1].radiance[0] = seed + 1;
    scene->lights[2].radiance[0] = seed + 2; /* the row of a preview, behind the lights */
    scene->tiles[0].caster = 3;
    scene->light_set = (R_LightSet){.lights = scene->lights,
                                    .light_count = 2,
                                    .world_light_count = 1,
                                    .preview_count = 1,
                                    .tiles = scene->tiles,
                                    .tile_count = 1,
                                    .atlas_side = 64};
    const R_Mesh mesh = {.vertices = scene->vertices,
                         .vertex_count = 3,
                         .indices = scene->indices,
                         .index_count = 3,
                         .textures = scene->textures,
                         .texture_count = 1,
                         .materials = scene->materials,
                         .material_count = 1,
                         .batches = scene->batches,
                         .batch_count = 1,
                         .normals = (const float (*)[3])scene->normals};
    for (int p = 0; p < 2; ++p) {
        scene->passes[p].mesh = mesh;
        scene->passes[p].has_mesh = true;
        scene->passes[p].draw_states = scene->draw_states;
        scene->passes[p].draw_state_count = 2;
        scene->passes[p].lights = &scene->light_set;
        scene->passes[p].lit = true;
    }
    /* A pass without a mesh whose stale mesh pointer must not survive the copy. */
    scene->passes[2].mesh.vertices = scene->vertices;
    scene->passes[2].mesh.vertex_count = 3;
    scene->list.clear[0] = seed;
    scene->list.passes = scene->passes;
    scene->list.pass_count = 3;
    scene->list.pass_capacity = 3;
}

static bool inside(const R_FramePacket *packet, const void *pointer) {
    const unsigned char *p = pointer;
    return p >= packet->storage && p < packet->storage + packet->storage_used;
}

static void check_capture(void) {
    static Scene scene;
    build_scene(&scene, 10);
    R_FramePacket packet = {0};
    Test_Check(!R_FramePacketCapture(&packet, NULL, R_TEXELS_BORROW), "a NULL list is refused");
    Test_Check(R_FramePacketCapture(&packet, &scene.list, R_TEXELS_BORROW), "capture");
    const R_CommandList *list = &packet.list;
    Test_Check(list->pass_count == 3 && list->clear[0] == 10, "header copied");
    Test_Check(inside(&packet, list->passes) && list->passes != scene.passes, "passes live in the packet");
    const R_Pass *a = &list->passes[0];
    const R_Pass *b = &list->passes[1], *c = &list->passes[2];
    Test_Check(inside(&packet, a->mesh.vertices) && inside(&packet, a->mesh.indices) &&
                   inside(&packet, a->mesh.textures) && inside(&packet, a->mesh.materials) &&
                   inside(&packet, a->mesh.batches) && inside(&packet, a->mesh.normals),
               "every mesh array lives in the packet");
    Test_Check(a->mesh.vertices == b->mesh.vertices && a->draw_states == b->draw_states && a->lights == b->lights,
               "shared arrays are copied once");
    Test_Check(inside(&packet, a->lights) && inside(&packet, a->lights->lights) &&
                   inside(&packet, a->lights->tiles) && a->lights->tiles[0].caster == 3 && a->lights->light_count == 2,
               "light sets are rewritten");
    Test_Check(a->mesh.textures[0].rgba8 == scene.texels, "BORROW keeps the resource texels");
    Test_Check(c->mesh.vertices == NULL && c->mesh.vertex_count == 0 && !c->has_mesh,
               "a pass without a mesh keeps no producer pointer");
    Test_Check(a->mesh.vertices[2].position[0] == 12 && a->lights->lights[1].radiance[0] == 11 &&
                   a->lights->lights[2].radiance[0] == 12 &&
                   a->draw_states[1].blend_mode == R_BLEND_ALPHA && a->mesh.normals[1][2] == 1,
               "values copied");
    static MoTechLightRow rows[3 + R_OUTLINE_ROWS];
    memcpy(rows, scene.lights, 3 * sizeof *rows);
    rows[2 + R_OUTLINE_ROWS].radiance[0] = 8;
    scene.light_set.lights = rows;
    scene.light_set.outline_count = 1;
    Test_Check(R_FramePacketCapture(&packet, &scene.list, R_TEXELS_BORROW) &&
                   packet.list.passes[0].lights->lights[2 + R_OUTLINE_ROWS].radiance[0] == 8,
               "the outlines behind the rows are copied too");
    build_scene(&scene, 10);
    Test_Check(R_FramePacketCapture(&packet, &scene.list, R_TEXELS_BORROW), "capture again");
    a = &packet.list.passes[0];

    unsigned char *storage = packet.storage;
    build_scene(&scene, 50);
    Test_Check(a->mesh.vertices[2].position[0] == 12 && a->lights->lights[0].radiance[0] == 10 &&
                   packet.list.clear[0] == 10,
               "the producer rewriting its arrays never reaches the packet");

    Test_Check(R_FramePacketCapture(&packet, &scene.list, R_TEXELS_COPY), "capture with texels");
    Test_Check(packet.storage != storage || packet.storage_capacity >= packet.storage_used, "storage valid");
    const R_Texture *texture = &packet.list.passes[0].mesh.textures[0];
    Test_Check(inside(&packet, texture->rgba8) && texture->rgba8 != scene.texels &&
                   memcmp(texture->rgba8, scene.texels, sizeof scene.texels) == 0,
               "COPY copies the texels");
    storage = packet.storage;
    build_scene(&scene, 60);
    Test_Check(R_FramePacketCapture(&packet, &scene.list, R_TEXELS_COPY) && packet.storage == storage,
               "a steady frame reuses its storage");
    Test_Check(packet.list.passes[0].mesh.vertices[0].position[0] == 60, "recapture copies the new frame");
    R_FramePacketFree(&packet);
    Test_Check(packet.storage == NULL && packet.list.passes == NULL, "free zeroes the packet");

    R_CommandList empty = {0};
    Test_Check(R_FramePacketCapture(&packet, &empty, R_TEXELS_BORROW) && packet.list.pass_count == 0 &&
                   packet.list.passes == NULL,
               "an empty list captures");
    R_FramePacketFree(&packet);
}

static void check_mailbox(void) {
    Test_Check(R_FrameQueueCreate(1, R_FRAMEQUEUE_MAILBOX) == NULL && R_FrameQueueCreate(4, R_FRAMEQUEUE_FIFO) == NULL,
               "only double or triple depth");
    R_FrameQueue *queue = R_FrameQueueCreate(R_FRAMEQUEUE_TRIPLE, R_FRAMEQUEUE_MAILBOX);
    Test_Check(queue && R_FrameQueueDepth(queue) == 3 && R_FrameQueuePolicyOf(queue) == R_FRAMEQUEUE_MAILBOX,
               "triple mailbox");
    Test_Check(R_FrameQueueBeginRead(queue, 0) == NULL, "nothing to read yet");
    Test_Check(R_FrameQueueBeginRead(queue, 1) == NULL, "a timed read with nothing published times out");
    for (uint64_t tick = 1; tick <= 4; ++tick) {
        R_FramePacket *packet = R_FrameQueueBeginWrite(queue);
        Test_Check(packet != NULL, "mailbox write never waits");
        packet->tick = tick;
        R_FrameQueuePublish(queue, packet);
        Test_Check(packet->sequence == tick, "publish stamps the sequence");
    }
    R_FrameQueueStats stats = R_FrameQueueGetStats(queue);
    Test_Check(stats.published == 4 && stats.dropped == 1, "the fourth frame replaced the oldest");
    const R_FramePacket *read = R_FrameQueueBeginRead(queue, 0);
    Test_Check(read && read->tick == 4, "the consumer takes the newest frame");
    stats = R_FrameQueueGetStats(queue);
    Test_Check(stats.dropped == 3, "older frames drop when the newest is taken");
    /* The consumer holds one packet: the producer keeps going on the other two. */
    for (uint64_t tick = 5; tick <= 7; ++tick) {
        R_FramePacket *packet = R_FrameQueueBeginWrite(queue);
        Test_Check(packet && packet != read, "the producer never takes the packet being read");
        packet->tick = tick;
        R_FrameQueuePublish(queue, packet);
    }
    R_FrameQueueEndRead(queue, read);
    read = R_FrameQueueBeginRead(queue, 0);
    Test_Check(read && read->tick == 7, "newest again");
    R_FrameQueueEndRead(queue, read);
    R_FramePacket *cancelled = R_FrameQueueBeginWrite(queue);
    R_FrameQueueCancelWrite(queue, cancelled);
    Test_Check(R_FrameQueueBeginRead(queue, 0) == NULL, "a cancelled write publishes nothing");
    stats = R_FrameQueueGetStats(queue);
    Test_Check(stats.presented == 2 && stats.published == 7 && stats.producer_waits == 0, "mailbox counters");
    R_FrameQueueDestroy(queue);
    R_FrameQueueDestroy(NULL);

    queue = R_FrameQueueCreate(R_FRAMEQUEUE_DOUBLE, R_FRAMEQUEUE_MAILBOX);
    R_FramePacket *first = R_FrameQueueBeginWrite(queue);
    first->tick = 1;
    R_FrameQueuePublish(queue, first);
    read = R_FrameQueueBeginRead(queue, 0);
    R_FramePacket *second = R_FrameQueueBeginWrite(queue);
    Test_Check(second && second != read, "double mailbox writes the other packet");
    second->tick = 2;
    R_FrameQueuePublish(queue, second);
    R_FramePacket *third = R_FrameQueueBeginWrite(queue);
    Test_Check(third == second, "double mailbox replaces the unread frame while one is held");
    R_FrameQueueCancelWrite(queue, third);
    R_FrameQueueEndRead(queue, read);
    R_FrameQueueDestroy(queue);
}

static void check_fifo(void) {
    R_FrameQueue *queue = R_FrameQueueCreate(R_FRAMEQUEUE_DOUBLE, R_FRAMEQUEUE_FIFO);
    Test_Check(queue != NULL, "double fifo");
    for (uint64_t tick = 1; tick <= 2; ++tick) {
        R_FramePacket *packet = R_FrameQueueBeginWrite(queue);
        packet->tick = tick;
        R_FrameQueuePublish(queue, packet);
    }
    const R_FramePacket *read = R_FrameQueueBeginRead(queue, 0);
    Test_Check(read && read->tick == 1, "fifo takes the oldest frame");
    R_FrameQueueEndRead(queue, read);
    read = R_FrameQueueBeginRead(queue, 0);
    Test_Check(read && read->tick == 2, "fifo presents every frame in order");
    R_FrameQueueEndRead(queue, read);
    R_FrameQueueStats stats = R_FrameQueueGetStats(queue);
    Test_Check(stats.dropped == 0 && stats.presented == 2, "fifo drops nothing");

    R_FramePacket *packet = R_FrameQueueBeginWrite(queue);
    packet->tick = 3;
    R_FrameQueuePublish(queue, packet);
    R_FrameQueueClose(queue);
    Test_Check(R_FrameQueueBeginWrite(queue) == NULL, "a closed queue refuses writes");
    read = R_FrameQueueBeginRead(queue, R_FRAMEQUEUE_FOREVER);
    Test_Check(read && read->tick == 3, "a closed queue drains what was published");
    R_FrameQueueEndRead(queue, read);
    Test_Check(R_FrameQueueBeginRead(queue, R_FRAMEQUEUE_FOREVER) == NULL, "then reads end");
    R_FrameQueueDestroy(queue);
}

static void check_refusals(void) {
    R_FrameQueuePolicy policy;
    const int unknown = 2; /* stored by bytes, as a caller's garbage would be */
    memcpy(&policy, &unknown, sizeof policy);
    Test_Check(R_FrameQueueCreate(R_FRAMEQUEUE_DOUBLE, policy) == NULL, "an unknown policy");
    Test_Check(R_FrameQueueDepth(NULL) == 0 && R_FrameQueuePolicyOf(NULL) == R_FRAMEQUEUE_MAILBOX &&
                   R_FrameQueueBeginWrite(NULL) == NULL && R_FrameQueueBeginRead(NULL, 0) == NULL &&
                   R_FrameQueueGetStats(NULL).published == 0,
               "a NULL queue gives nothing");
    R_FrameQueue *queue = R_FrameQueueCreate(R_FRAMEQUEUE_DOUBLE, R_FRAMEQUEUE_FIFO);
    Test_Check(queue != NULL, "queue");
    R_FrameQueuePublish(queue, NULL);
    R_FrameQueueCancelWrite(queue, NULL);
    R_FrameQueueEndRead(queue, NULL);
    R_FrameQueuePublish(NULL, NULL);
    R_FrameQueueClose(NULL);
    Test_Check(R_FrameQueueGetStats(queue).published == 0 && R_FrameQueueGetStats(queue).presented == 0,
               "a NULL packet counts nothing");
    R_FrameQueueDestroy(queue);

    static Scene scene;
    build_scene(&scene, 1);
    R_FramePacket packet = {0};
    Test_Check(!R_FramePacketCapture(NULL, &scene.list, R_TEXELS_BORROW), "a NULL packet is refused");
    R_FramePacketFree(NULL);
    /* Texture counts that wrap the block bound are refused before any texture is read. */
    const size_t counts[] = {SIZE_MAX, SIZE_MAX - 3, SIZE_MAX / 4};
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; ++i) {
        scene.passes[0].mesh.texture_count = counts[i];
        Test_Check(!R_FramePacketCapture(&packet, &scene.list, R_TEXELS_COPY) && packet.list.pass_count == 0,
                   "an overflowing texture count is refused");
    }
    scene.passes[0].mesh.texture_count = 1;
    /* The stale fields of a pass without a mesh are never read. */
    scene.passes[2].mesh.textures = scene.textures;
    scene.passes[2].mesh.texture_count = SIZE_MAX;
    Test_Check(R_FramePacketCapture(&packet, &scene.list, R_TEXELS_COPY), "stale mesh fields are ignored");
    R_FramePacketFree(&packet);
}

/* A 984 Hz producer against a 37 Hz consumer, stepped on one thread in the order their clocks fire: MAILBOX always shows
 * the newest frame, and every frame is either shown or dropped. */
static void check_rates(void) {
    enum { PRODUCE_HZ = 984, CONSUME_HZ = 37 };
    R_FrameQueue *queue = R_FrameQueueCreate(R_FRAMEQUEUE_TRIPLE, R_FRAMEQUEUE_MAILBOX);
    Test_Check(queue != NULL, "queue");
    uint64_t made = 0, shown = 0;
    for (uint64_t consume = 1; consume <= CONSUME_HZ; ++consume) {
        while (made < consume * PRODUCE_HZ / CONSUME_HZ) {
            R_FramePacket *packet = R_FrameQueueBeginWrite(queue);
            Test_Check(packet != NULL, "mailbox write never waits");
            packet->tick = ++made;
            R_FrameQueuePublish(queue, packet);
        }
        const R_FramePacket *read = R_FrameQueueBeginRead(queue, 0);
        Test_Check(read && read->tick == made, "the newest frame is shown");
        R_FrameQueueEndRead(queue, read);
        ++shown;
    }
    const R_FrameQueueStats stats = R_FrameQueueGetStats(queue);
    Test_Check(made == PRODUCE_HZ && stats.published == PRODUCE_HZ && stats.presented == shown &&
                   stats.dropped == PRODUCE_HZ - shown && stats.producer_waits == 0,
               "one second of frames is accounted for");
    R_FrameQueueDestroy(queue);
}

int main(void) {
    check_capture();
    check_mailbox();
    check_fifo();
    check_refusals();
    check_rates();
    return 0;
}
