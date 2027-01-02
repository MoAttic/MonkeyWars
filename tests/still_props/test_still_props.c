/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The still props of a level from the placed record to the recorded pass. A view that finds a prop unchanged asks for neither its
 * look nor its light again, so each picture here is compared with the one a world built afresh gives at the same moment. */
#include "CAMERA/CAMERA_VIEW.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/WORLD.H"
#include "ENGINE/CACHE/CACHE/CACHE_INITIALIZERESOURCECACHE.H"
#include "ENGINE/INSTANCE/STATINST/STATINST_DRAWGEOMETRYVARIANT.H"
#include "LIGHTING/LIT_MODEL.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "UTIL/HEAP.H"
#include "assets/pack_model.h"
#include "renderer/r_model.h"
#include "renderer/r_plugin.h"
#include "renderer/r_world.h"
#include "test_check.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

enum { TARGET = 64, PARTS = 2, CORNERS = 3, PROPS = 3, HEAP_BYTES = 8 * 1024 * 1024, KEY = GEOMETRY_PACK_KEY };

extern void Graphu64_ConvertMatrixToFixed(void *, void *);
extern struct CacheResourceBlockView *Cache_AllocateResource(s32, s32, u32, const void *);
extern void Scene_DrawCachedOpaqueGeometry(Shared_World *scene, void *camera);
extern u32 g_gameLoopFrameCount;
extern int g_geometryViewEffect;
extern f32 g_staticObjectOpaqueAlpha;
extern Shared_ParticleLighting g_playerModelLighting[];

static uint32_t size_w, size_h;
static bool fake_size_set(uint32_t w, uint32_t h) { size_w = w, size_h = h; return true; }
static bool fake_size(uint32_t *w, uint32_t *h) { *w = size_w, *h = size_h; return true; }
static bool fake_resources(const R_Mesh *resources, size_t keep) { (void)resources, (void)keep; return true; }
static bool fake_render(const R_CommandList *commands) { return R_Validate(commands); }
static bool fake_present(void) { return true; }
static bool fake_capture(unsigned char **rgb, uint32_t *w, uint32_t *h) { (void)rgb, (void)w, (void)h; return false; }
static void fake_capture_free(unsigned char *rgb) { (void)rgb; }

/* The camera seam: one view over the whole target. */
const CameraViewState *wrapped_view(void) __asm__("__wrap_Camera_ActiveViewState");
const CameraViewState *wrapped_view(void)
{
    static const CameraViewState whole = {.viewport = {0, 0, TARGET, TARGET, 0.0f, 1.0f, true}, .valid = true};
    return &whole;
}

static PlacedProp props[PROPS];
static StaticModelAnimationDescriptor descriptor;
static GameplayCamera camera;
static s32 sector[8] = {3, 16, 16, 16}; /* three sections, and the light volumes count none */
static void *sector_at = sector;
static struct {
    s32 words[4];
    void *list[PROPS + 1];
} cached; /* the props stand in section 1 */

static void *need(size_t count, size_t size)
{
    void *room = calloc(count, size);
    Test_Check(room != nullptr, "memory of the test");
    return room;
}

/* A model of two parts: the first is lit by the game for each corner, the second by the light of the level. A third hangs on
 * two bones, which the static world refuses, so it is left out of every picture. */
static void model_make(void)
{
    Pack_Model m = {.vertex_count = (PARTS + 1) * CORNERS, .index_count = (PARTS + 1) * CORNERS, .part_count = PARTS + 1,
                    .material_count = PARTS + 1, .bone_count = 2, .lit_count = CORNERS};
    m.vertices = need(m.vertex_count, sizeof *m.vertices);
    m.normals = need(m.vertex_count, sizeof *m.normals);
    m.baked = need(m.vertex_count, sizeof *m.baked);
    m.lit_slots = need(m.vertex_count, sizeof *m.lit_slots);
    m.vertex_bones = need(m.vertex_count, sizeof *m.vertex_bones);
    m.indices = need(m.index_count, sizeof *m.indices);
    m.parts = need(PARTS + 1, sizeof *m.parts);
    m.materials = need(PARTS + 1, sizeof *m.materials);
    for (uint32_t v = 0; v < m.vertex_count; ++v) {
        m.vertices[v] = (R_Vertex){.position = {v % CORNERS == 1, v % CORNERS == 2, 0}, .color = {1, 1, 1, 1}};
        m.normals[v][2] = 1.0f;
        m.baked[v][0] = 90.0f;
        m.lit_slots[v] = v < CORNERS ? v : PACK_LIT_NONE;
        m.indices[v] = (uint16_t)v;
    }
    m.vertex_bones[m.vertex_count - 1] = 1;
    for (uint32_t p = 0; p <= PARTS; ++p) {
        m.parts[p] = (Pack_ModelPart){.first_index = p * CORNERS, .index_count = CORNERS, .material = p};
        memset(m.materials[p].prim, 200, sizeof m.materials[p].prim);
    }
    m.parts[0].flags = PACK_PART_CPU_LIT;
    Geometry_ModelAdopt(KEY, R_ModelRegister(&m), &m);
}

static void props_place(void)
{
    for (int i = 0; i < PROPS; ++i) {
        PlacedProp *p = &props[i];
        float at[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, (float)i * 10.0f, 0, 0, 1};
        Graphu64_ConvertMatrixToFixed(at, p->transform);
        void **block = (void **)Cache_AllocateResource(0, GEOMETRY_MODEL_BLOCK_BYTES, 1, "still prop");
        Test_Check(block != nullptr, "a block of the cache");
        Geometry_ModelBlockWrite(*block, KEY);
        p->loadedResource = block;
        p->model = &descriptor;
        p->resource = &sector_at;
        p->key = (i + 1) * 1024;
        p->min = (CVector3){at[12], 0, 0};
        p->max = (CVector3){at[12] + 1.0f, 1.0f, 1.0f};
        cached.list[i] = p;
    }
    cached.words[0] = 2;
    cached.words[1] = cached.words[2] = (s32)offsetof(typeof(cached), list);
    g_world.geometryHandle = (void *)&cached;
    g_world.geometryCache = &cached;
    g_world.sceneIndexData = sector;
}

typedef struct Picture {
    uint64_t digest;
    size_t indices;
} Picture;

static uint64_t mix(uint64_t digest, const void *data, size_t bytes)
{
    const unsigned char *at = data;
    for (size_t i = 0; i < bytes; ++i)
        digest = (digest ^ at[i]) * 1099511628211u;
    return digest;
}

/* Draws the level once and sums up what the passes show: the corners, their colours and the draw state. */
static Picture draw(void)
{
    static float projection[16], modelview[16];
    R_MatrixIdentity(projection);
    R_MatrixIdentity(modelview);
    projection[0] = projection[5] = projection[10] = 0.001f;
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK, "a frame opens");
    Test_Check(R_ViewSet(0, projection, modelview) == MOTECH_OK, "a view is set");
    Scene_DrawCachedOpaqueGeometry(&g_world, &camera);
    R_FramePacket packet = {0};
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK, "the frame ends");
    Picture out = {.digest = 14695981039346656037u};
    for (size_t i = 0; i < packet.list.pass_count; ++i) {
        const R_Pass *pass = &packet.list.passes[i];
        const R_WorldData *mesh = R_WorldMeshFind(pass->mesh.world_mesh);
        Test_Check(mesh != nullptr, "a still prop draws from the kept mesh");
        out.digest = mix(out.digest, &pass->draw_states[0], sizeof pass->draw_states[0]);
        for (size_t k = 0; k < pass->mesh.index_count; ++k) {
            const R_Vertex *corner = &mesh->vertices[mesh->indices[pass->mesh.first_index + k]];
            out.digest = mix(out.digest, corner->position, sizeof corner->position);
            out.digest = mix(out.digest, corner->color, sizeof corner->color);
        }
        out.indices += pass->mesh.index_count;
    }
    R_FramePacketFree(&packet);
    return out;
}

/* Draws the level as it goes on and then from a world built afresh at the same moment. */
static Picture draw_true(const char *what)
{
    const Picture kept = draw();
    R_WorldForget();
    const Picture fresh = draw();
    Test_Check(kept.digest == fresh.digest && kept.indices == fresh.indices, what);
    return kept;
}

static void camera_reach(float right)
{
    camera.clipBounds[0] = (CVector3){-100.0f, -100.0f, -100.0f};
    camera.clipBounds[1] = (CVector3){right, 100.0f, 100.0f};
}

int main(void)
{
    static _Alignas(16) char arena[HEAP_BYTES];
    Heap_InitializeArena(&g_runtimeHeap, arena, HEAP_BYTES);
    Cache_InitializeResourceCache(0, 0);
    const R_HostSys sys = {.present = fake_present, .capture_to_memory = fake_capture, .free_capture = fake_capture_free,
                           .render_target_size = fake_size, .update_resources = fake_resources, .render = fake_render,
                           .set_render_size = fake_size_set};
    Test_Check(R_PluginBind(&sys, false) == MOTECH_OK, "the fake platform binds");
    g_staticObjectOpaqueAlpha = 255.0f;
    model_make();
    props_place();
    camera_reach(100.0f);

    const Picture first = draw();
    Test_Check(first.indices == (size_t)PROPS * PARTS * CORNERS, "every prop shows");
    ++g_gameLoopFrameCount;
    Test_Check(draw_true("an unchanged level").digest == first.digest, "the next frame shows the same level");

    camera_reach(5.0f);
    Test_Check(draw_true("a narrow view").indices == (size_t)PARTS * CORNERS, "a view hides the props outside it");
    (void)draw();
    camera_reach(100.0f);
    Test_Check(draw().digest == first.digest, "and a wide one shows them as before");

    g_geometryViewEffect = 1;
    Test_Check(draw_true("the monochrome view").digest != first.digest, "the monochrome view changes every prop");
    g_geometryViewEffect = 0;
    Test_Check(draw_true("the plain view").digest == first.digest, "and leaves no trace");

    g_playerModelLighting[0].ambient[0] ^= 0x40;
    Test_Check(draw_true("another level light").digest != first.digest, "the light of the level reaches the props");
    g_playerModelLighting[0].ambient[0] ^= 0x40;
    Test_Check(draw().digest == first.digest, "and goes again");

    /* A light that flickers moves the colours of one prop on even frames. */
    LitModel *light = Statinst_RequestLight(&props[1], (void **)props[1].loadedResource);
    Test_Check(light != nullptr && light->count == CORNERS, "the prop has its light");
    light->animated = true;
    LitModel_Pulse(light)[0] = 0x40;
    size_t moved = 0;
    uint64_t last = first.digest;
    for (int frame = 0; frame < 16; ++frame) {
        ++g_gameLoopFrameCount;
        const Picture now = draw_true("a flicker");
        moved += now.digest != last;
        last = now.digest;
    }
    Test_Check(moved > 2, "a flickering light is seen");

    Geometry_ModelsRelease();
    R_ModelShutdown();
    R_PluginShutdown();
    return 0;
}
