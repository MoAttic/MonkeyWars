/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The dress of an arena, from the record of a placed prop to the rendered pass. One wall model serves every arena. The
 * record names the texture variation its arena wears, and the placement mirrors the model, which turns its face normals. */
#include "COMMON/MANAGER.H"
#include "COMMON/PROPGEOMETRY.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "assets/pack_model.h"
#include "assets/tests/pack_fixture.h"
#include "qcommon/com_rng.h"
#include "qcommon/com_threads.h"
#include "renderer/r_lights.h"
#include "renderer/r_model.h"
#include "renderer/r_plugin.h"
#include "test_check.h"

extern void Graphu64_ConvertMatrixToFixed(void *, void *);
extern void SwapMatrixUpForward(void *);
extern void Geometry_BeginModelBatch(void);
extern void Geometry_FlushModelBatch(void);
extern void Statinst_DrawModel(PlacedProp *);
extern u32 g_gameLoopFrameCount;
extern char g_resourceRecencyList[];
extern void List_InitializeIntrusive(void *, s32, s32);
extern void List_PrependIntrusive(void *, void *);

enum { WALL_KEY = 0x1234, WALL_MODEL = 3, TARGET = 64, IMAGES = 10, FRAME_TICKS = 2 };

/** A wall of ten images, with one face toward +z and no shade term. */
static const char wall_json[] =
    "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":44}],"
    "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}],"
    "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
    "{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}],"
    "\"images\":[{\"uri\":\"textures/world/0.png\"}],\"textures\":[{\"source\":0}],"
    "\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}},\"doubleSided\":true,"
    "\"extras\":{\"blend_mode\":0,\"prim\":[137,50,50,255],\"env\":[255,255,255,0],\"frame_ticks\":2,\"variations\":["
    "\"textures/world/0.png\",\"textures/world/1.png\",\"textures/world/2.png\",\"textures/world/3.png\","
    "\"textures/world/4.png\",\"textures/world/5.png\",\"textures/world/6.png\",\"textures/world/7.png\","
    "\"textures/world/8.png\",\"textures/world/9.png\"]}}],"
    "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":0,"
    "\"extras\":{\"bone\":0,\"flags\":2}}]}]}";

static uint32_t size_w, size_h;
static bool fake_size_set(uint32_t w, uint32_t h) { size_w = w, size_h = h; return true; }
static bool fake_size(uint32_t *w, uint32_t *h) { *w = size_w, *h = size_h; return true; }
static bool fake_resources(const R_Mesh *resources, size_t keep) { (void)resources, (void)keep; return true; }
static bool fake_render(const R_CommandList *commands) { return R_Validate(commands); }
static bool fake_present(void) { return true; }
static bool fake_capture(unsigned char **rgb, uint32_t *w, uint32_t *h) { (void)rgb, (void)w, (void)h; return false; }
static void fake_capture_free(unsigned char *rgb) { (void)rgb; }

static int image_loads;

/** Gives image n a single texel whose red is n. */
static int image_load(void *user, const char *path, Pack_Image *out)
{
    (void)user;
    ++image_loads;
    uint8_t *const rgba = malloc(4);
    if (!rgba)
        abort();
    *out = (Pack_Image){.width = 1, .height = 1, .rgba = rgba};
    memset(out->rgba, 255, 4);
    out->rgba[0] = (uint8_t)(path[strlen("textures/world/")] - '0');
    return MOTECH_OK;
}

static void image_release(void *user, Pack_Image *image)
{
    (void)user;
    free(image->rgba);
}

static uint8_t block[GEOMETRY_MODEL_BLOCK_BYTES];
static struct CMemEntry resource = {.resource = block}; /* the cache entry of the wall model */
static StaticModelAnimationDescriptor record;
static PlacedProp prop;

/** Draws the prop once. Gives the number of the image it wears and the world z of the normal its face is lit by. */
static int draw(int variation, float *normal_z)
{
    record.variation = (s8)variation;
    prop.model = &record;
    prop.loadedResource = &resource;
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK, "a frame opens");
    Geometry_BeginModelBatch();
    Statinst_DrawModel(&prop);
    Geometry_FlushModelBatch();
    R_FramePacket packet = {0};
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK && packet.list.pass_count == 1, "the prop is one pass");
    const R_Pass *pass = &packet.list.passes[0];
    const uint32_t texture = pass->mesh.materials[0].texture_index;
    Test_Check(texture < pass->mesh.texture_count, "the wall has an image");
    Test_Check(pass->lit && pass->mesh.normals, "the light of the frame reaches the wall");
    const float *n = pass->mesh.normals[0];
    *normal_z = pass->model[2] * n[0] + pass->model[6] * n[1] + pass->model[10] * n[2];
    const int worn = pass->mesh.textures[texture].rgba8[0];
    R_FramePacketFree(&packet);
    return worn;
}

int main(void)
{
    char root[64];
    fx_tree(root, sizeof root);
    static uint8_t file[4096];
    uint8_t bin[44] = {0};
    const float corners[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    const uint16_t indices[3] = {0, 1, 2};
    memcpy(bin, corners, sizeof corners);
    memcpy(bin + 36, indices, sizeof indices);
    fx_write(root, "base", "models/0003.glb", file, fx_glb(file, wall_json, bin, sizeof bin));
    MoTechVfs *vfs = fx_mount(root, nullptr);

    const R_HostSys sys = {.present = fake_present, .capture_to_memory = fake_capture, .free_capture = fake_capture_free,
                           .render_target_size = fake_size, .update_resources = fake_resources, .render = fake_render,
                           .set_render_size = fake_size_set};
    Com_RngReseed(7);
    Test_Check(R_PluginBind(&sys, false) == MOTECH_OK, "the fake platform binds");
    Test_Check(R_ModelBindImages(&(R_ModelImageSource){.load = image_load, .release = image_release, .user = nullptr}) == MOTECH_OK, "images bind");
    Test_Check(Com_ThreadsStart(&(Com_ThreadingSettings){.worker_threads = 0}), "the job pool starts");
    Geometry_ModelsBind(vfs);
    Geometry_ModelKeyRegister(WALL_KEY, WALL_MODEL);
    Geometry_ModelLoad(WALL_KEY);
    Test_Check(image_loads == IMAGES, "loading a model reads every image it can wear");
    Geometry_ModelBlockWrite(block, WALL_KEY);
    /* a draw moves the entry it locks to the head of the recency list */
    List_InitializeIntrusive(g_resourceRecencyList, offsetof(struct CMemEntry, next), offsetof(struct CMemEntry, key));
    List_PrependIntrusive(g_resourceRecencyList, &resource);

    float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}, upright[16], z;
    memcpy(upright, identity, sizeof upright);
    Test_Check(R_ViewSet(0, identity, identity) == MOTECH_OK, "a view is set");
    R_LightsReset();
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_LightsBeginFrame();
    R_LightsAdd(0.0f, 0.0f, 10.0f, 100.0f, 1.0f, 0.2f, 0.1f, 1.0f, R_LIGHT_LAVA);
    R_LightsCommitFrame();

    /* the variation most props of each arena name in the cartridge (the pack export test reads the same from a ROM) */
    static const struct {
        int variation;
        const char *arena;
    } arenas[] = {{8, "Proving Grounds wears image 8"}, {3, "Prey wears image 3"}, {3, "Tempered wears image 3"},
                  {8, "Hopeless wears image 8"}};
    Graphu64_ConvertMatrixToFixed(identity, prop.transform);
    for (size_t i = 0; i < sizeof arenas / sizeof *arenas; ++i)
        Test_Check(draw(arenas[i].variation, &z) == arenas[i].variation, arenas[i].arena);
    Test_Check(z > 0.99f, "a face that is placed as modelled is lit from the side it faces");
    Test_Check(draw(28, &z) == 8 && draw(10, &z) == 0, "a variation past the images starts over");
    Test_Check(draw(INT8_MAX, &z) == INT8_MAX % IMAGES, "the largest variation a record holds starts over too");
    g_gameLoopFrameCount = 7 * FRAME_TICKS;
    Test_Check(draw(R_VARIATION_CYCLE, &z) == 7, "variation -1 steps through the images by the game clock");
    int still = 0, timed = 0;
    for (g_gameLoopFrameCount = 0; g_gameLoopFrameCount < 60; ++g_gameLoopFrameCount) {
        still += draw(3, &z) == 3;
        timed += draw(R_VARIATION_CYCLE, &z) == (int)(g_gameLoopFrameCount / FRAME_TICKS) % IMAGES;
    }
    Test_Check(still == 60, "a wall that names its image keeps it at every game frame");
    Test_Check(timed == 60, "each image of a cycle shows for the game frames its material names");
    g_gameLoopFrameCount = (256 + 4) * FRAME_TICKS;
    const int flicker = draw(GEOMETRY_VARIATION_FLICKER, &z);
    Test_Check(flicker >= 0 && flicker < IMAGES, "variation -2 begins a step with a random image");
    ++g_gameLoopFrameCount;
    Test_Check(draw(GEOMETRY_VARIATION_FLICKER, &z) == 4 && draw(R_VARIATION_CYCLE, &z) == 260 % IMAGES,
               "variation -2 counts its steps in one byte");

    /* every level prop is placed by a matrix with two axes swapped: here y and z, so the face looks along y */
    SwapMatrixUpForward(upright);
    float mirrored[16];
    memcpy(mirrored, upright, sizeof mirrored);
    Graphu64_ConvertMatrixToFixed(mirrored, prop.transform);
    Test_Check(draw(3, &z) == 3 && z > -0.01f && z < 0.01f, "a swapped wall lies flat and keeps its image");
    for (int i = 0; i < 16; ++i) mirrored[i] = identity[i];
    mirrored[0] = -1.0f;
    Graphu64_ConvertMatrixToFixed(mirrored, prop.transform);
    Test_Check(draw(3, &z) == 3 && z < -0.99f, "a mirrored placement turns the face normal with the winding");

    Test_Check(image_loads == IMAGES, "no draw reads an image");
    Geometry_ModelsRelease();
    R_ModelShutdown();
    R_PluginShutdown();
    Com_ThreadsShutdown();
    motech_vfs_destroy(vfs);
    fx_drop(root);
    return 0;
}
