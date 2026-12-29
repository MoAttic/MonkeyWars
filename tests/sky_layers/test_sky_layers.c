/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The sky layers of a view are drawn through the camera record: its height sorts them, its far corners span the fan, its
 * third clip plane cuts the fan and its monochrome flag hides them. A cartridge sky frame is read from the pack under the
 * content keys the importer files it by. The real sky, plane, sort, frame key and texture cache units run over a texture
 * pack built here, the pack files and the draws are recorded here. */
#include "ANIM/ANIMATION_FRAME.H"
#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/FRUSTUM.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "CAMERA/CAMERA_VIEW.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "TEXTURE/TEXTURE_KEY.H"
#include "assets/pack_sky.h"
#include "assets/pack_texture.h"
#include "level/level_build.h"
#include "motech/status.h"
#include "renderer/r_draw.h"
#include "renderer/r_interp.h"
#include "renderer/r_model.h"
#include "test_check.h"
#include "test_matrix.h"
#include <string.h>

extern void Sky_DrawDepthSortedSceneEffects(Scene *scene, GameplayCamera *view);

enum { SEAT = 2, LAYERS = 2, FAN_VERTICES = 12, SKY_TEXTURE = 9, HANDLE = 7 };
enum { SKY_FRAMES = 2, TEXEL_BYTES = 64, PALETTE_BYTES = 32, PACK_BYTES = 512 };

float g_planeParallelSegmentFraction = -1.0f;

/* A fan seen from below: the centre lies under the mean of the four corners. */
static GameplayCamera view = {
    .position = {500.0f, 50.0f, 500.0f},
    .corners = {{0.0f, 0.0f, 0.0f}, {-100.0f, 10.0f, -100.0f}, {100.0f, 10.0f, -100.0f},
                {-100.0f, 10.0f, 100.0f}, {100.0f, 10.0f, 100.0f}},
};
static CameraViewState solved ={.scissor = {8, 16, 32, 64, true}, .valid = true};
static CROMSkyLayer descriptor = {.texture = SKY_TEXTURE, .textureScale = 1.0f, .alpha = 255};
static struct SkyLayerRuntimeView low, high;
static Scene scene;
static u8 frame[4] = {2, 1, 4, 4};
static void *loaded;
static uint8_t pixels[4];

static const struct SkyLayerRuntimeView *drawn[LAYERS];
static R_TextureHandle drawn_textures[LAYERS];
static R_Vertex fans[LAYERS][FAN_VERTICES];
static int draws, locks, pictures_read;

/* A pack in memory: a count, an offset for each section and the sections. */
typedef struct TestPack {
    _Alignas(16) u8 bytes[PACK_BYTES];
    size_t used;
} TestPack;

/* A cartridge sky texture of two frames and the keys the importer files each frame under. */
typedef struct TestTexture {
    TestPack pack;
    uint64_t frame_keys[SKY_FRAMES];
    uint64_t palette_key;
} TestTexture;

static TestTexture direct, paletted;
static const TestTexture *shown;

static void pack_begin(TestPack *pack, s32 sections)
{
    *pack = (TestPack){.used = ((size_t)sections + 1u) * sizeof(s32)};
    memcpy(pack->bytes, &sections, sizeof sections);
}

static void *pack_section(TestPack *pack, s32 index, size_t size)
{
    pack->used = (pack->used + 15u) & ~(size_t)15u;
    Test_Check(pack->used + size <= PACK_BYTES, "the pack of the test has room");
    const s32 offset = (s32)pack->used;
    memcpy(pack->bytes + ((size_t)index + 1u) * sizeof(s32), &offset, sizeof offset);
    pack->used += size;
    return pack->bytes + offset;
}

/* Builds the sections a texture resource has: its info, its frames and its palettes. */
static void build_texture(TestTexture *texture, u8 format, u8 fill)
{
    const u8 info[4] = {format, 1, 2, 2};
    const size_t frame_bytes = Texture_FrameBytes(info);
    TestPack frames, palettes;
    Test_Check(frame_bytes <= TEXEL_BYTES, "a frame of the test fits");
    pack_begin(&texture->pack, 3);
    memcpy(pack_section(&texture->pack, 0, sizeof info), info, sizeof info);
    pack_begin(&frames, SKY_FRAMES);
    for (s32 f = 0; f < SKY_FRAMES; ++f) {
        u8 *texels = pack_section(&frames, f, TEXEL_BYTES);
        memset(texels, fill + f, TEXEL_BYTES);
        texture->frame_keys[f] = Texture_FrameKey(info, texels, frame_bytes);
    }
    memcpy(pack_section(&texture->pack, 1, frames.used), frames.bytes, frames.used);
    pack_begin(&palettes, 1);
    u8 *colours = pack_section(&palettes, 0, PALETTE_BYTES);
    memset(colours, fill + SKY_FRAMES, PALETTE_BYTES);
    texture->palette_key = Texture_FormatPaletted(format) ? Texture_PaletteKey(colours, PALETTE_BYTES) : 0;
    memcpy(pack_section(&texture->pack, 2, palettes.used), palettes.bytes, palettes.used);
}

static void show(TestTexture *texture)
{
    shown = texture;
    loaded = texture->pack.bytes;
}

s32 **Textload_RequestTextureVariation(s32 *texture, s32 variation, s32 palette)
{
    (void)texture; (void)variation; (void)palette;
    ++locks;
    return (s32 **)&loaded;
}

void Textload_ReadTextureAnimationInfo(void *resource, Shared_AnimInfo *info)
{
    Test_Check(resource == (void *)&loaded, "the frames read are those of the requested texture");
    *info = (Shared_AnimInfo){.count = SKY_FRAMES, .frame = frame};
}

void Cache_UnlockResource(void *heap, struct CacheResourceNode *resource)
{
    (void)heap;
    Test_Check((void *)resource == (void *)&loaded, "the texture that was requested is unlocked");
    --locks;
}

void *GetPackSection(void *table, s32 index)
{
    const s32 *words = table;
    Test_Check(index >= 0 && index < words[0], "a section of the pack");
    return (u8 *)table + words[1 + index];
}

void *GetSizedPackSection(void *table, s32 index, s32 *size)
{
    const s32 *words = table;
    *size = index + 1 < words[0] ? words[2 + index] - words[1 + index] : 0;
    return GetPackSection(table, index);
}

int Camera_PlayerOf(const void *camera)
{
    Test_Check(camera == &view, "the player is asked for the camera that draws");
    return SEAT;
}

const CameraViewState *Camera_ViewState(int player)
{
    Test_Check(player == SEAT, "the view state is that of the player of the camera");
    return &solved;
}

MoTechVfs *Scene_LevelsVfs(void)
{
    return nullptr;
}

MoTechVfs *Geometry_ModelsVfs(void)
{
    return nullptr;
}

/* The pack holds the frames under their content keys only, so a name made of the texture number finds no file. */
int Pack_TextureLoad(MoTechVfs *vfs, uint64_t frame_key, uint64_t palette_key, Pack_Image *out)
{
    (void)vfs;
    for (int f = 0; f < SKY_FRAMES; ++f) {
        if (frame_key == shown->frame_keys[f] && palette_key == shown->palette_key) {
            pixels[0] = (uint8_t)f;
            ++pictures_read;
            *out = (Pack_Image){1, 1, pixels};
            return MOTECH_OK;
        }
    }
    return MOTECH_ERR_NOT_FOUND;
}

uint64_t R_RegistryEpoch(void)
{
    return 1;
}

void Pack_ImageFree(Pack_Image *image)
{
    Test_Check(image->rgba == pixels, "the loaded image is released");
}

R_TextureHandle R_RegisterTexture(uint32_t width, uint32_t height, const uint8_t *rgba8)
{
    (void)width; (void)height;
    return HANDLE + rgba8[0]; /* one handle for each frame of the pack */
}

int R_SkyDraw(const R_Vertex *fan, uint32_t count, R_TextureHandle texture, const R_ModelState *state)
{
    Test_Check(draws < LAYERS && count == FAN_VERTICES, "each layer draws its four triangles once");
    Test_Check(state->scissor.enabled && state->scissor.x == solved.scissor.x && state->scissor.y == solved.scissor.y &&
                   state->scissor.width == solved.scissor.width && state->scissor.height == solved.scissor.height,
               "a layer draws with the solved view");
    drawn_textures[draws] = texture;
    drawn[draws] = (const struct SkyLayerRuntimeView *)(uintptr_t)state->owner;
    for (int i = 0; i < FAN_VERTICES; i++) fans[draws][i] = fan[i];
    ++draws;
    return MOTECH_OK;
}

/* No pack arena is in play, so the clouds of one are neither read nor drawn. */
const Level *Level_InPlay(void)
{
    return nullptr;
}

const Pack_Arena *Level_ArenaOf(const Level *level)
{
    (void)level;
    Test_Check(false, "no arena is asked for without a level in play");
    return nullptr;
}

int Pack_SkyLoad(MoTechVfs *vfs, const char *directory, Pack_Sky *out, char *why, size_t capacity)
{
    (void)vfs; (void)directory; (void)out; (void)why; (void)capacity;
    Test_Check(false, "no pack sky is read without a level in play");
    return MOTECH_ERR_NOT_FOUND;
}

int Pack_ImageLoad(MoTechVfs *vfs, const char *path, Pack_Image *out)
{
    (void)vfs; (void)path; (void)out;
    Test_Check(false, "no cloud picture is loaded without a level in play");
    return MOTECH_ERR_NOT_FOUND;
}

R_MaterialSpec R_MaterialDefault(R_TextureHandle texture)
{
    Test_Check(false, "no cloud material is made without a level in play");
    return (R_MaterialSpec){.texture = texture};
}

R_MaterialHandle R_RegisterMaterial(const R_MaterialSpec *def)
{
    (void)def;
    Test_Check(false, "no cloud material is registered without a level in play");
    return R_MATERIAL_NONE;
}

int R_RibbonDraw(const R_Vertex *vertices, uint32_t count, R_MaterialHandle material, const R_ModelState *state)
{
    (void)vertices; (void)count; (void)material; (void)state;
    Test_Check(false, "no cloud layer is drawn without a level in play");
    return MOTECH_OK;
}

bool R_InterpGlobalStep(uint64_t owner, float step[3])
{
    (void)owner; (void)step;
    Test_Check(false, "no cloud glides without a level in play");
    return false;
}

_Noreturn void G_Fatal(const char *format, ...)
{
    (void)fprintf(stderr, "FAIL: the sky stopped the run: %s\n", format);
    exit(EXIT_FAILURE);
}

static void draw(void)
{
    draws = 0;
    Sky_DrawDepthSortedSceneEffects(&scene, &view);
    Test_Check(locks == 0, "every requested texture is unlocked");
}

static bool vertex_at(int layer, int vertex, float x, float y, float z)
{
    const float *position = fans[layer][vertex].position;
    return position[0] == x && position[1] == y && position[2] == z;
}

int main(void)
{
    low = (struct SkyLayerRuntimeView){
        .next = &high, .descriptor = &descriptor, .throttle = 1.0f, .textureScale = 1.0f, .opacity = 1.0f, .depth = 20.0f};
    high = low;
    high.next = nullptr;
    high.depth = 80.0f;
    high.phase = 1.0f; /* the upper layer shows the second frame */
    scene.active.head = &low;
    scene.active.count = LAYERS;
    build_texture(&direct, 2, 10);
    build_texture(&paletted, 0, 40);

    TestTexture *const textures[] = {&direct, &paletted};
    for (size_t t = 0; t < sizeof textures / sizeof textures[0]; ++t) {
        show(textures[t]);
        const int before = pictures_read;
        draw();
        Test_Check(draws == LAYERS && drawn_textures[0] == HANDLE + 1 && drawn_textures[1] == HANDLE,
                   "each layer draws the frame it shows, found under its content keys");
        draw();
        Test_Check(pictures_read == before + SKY_FRAMES, "a frame is read from the pack once");
    }
    show(&direct);

    /* The five other planes would cut the fan at 10, were one of them read. */
    for (int i = 0; i < 6; i++) view.clipPlanes[i] = (CQuatern){1.0f, 0.0f, 0.0f, 10.0f};
    view.clipPlanes[2].w = 1000.0f;
    draw();
    Test_Check(draws == LAYERS && drawn[0] == &high && drawn[1] == &low, "the layer above the camera draws first");
    Test_Check(vertex_at(0, 0, 0.0f, 80.0f, 0.0f) && vertex_at(1, 0, 0.0f, 20.0f, 0.0f),
               "a fan lies at the height of its layer");
    Test_Check(vertex_at(0, 1, -100.0f, 80.0f, -100.0f) && vertex_at(0, 2, -100.0f, 80.0f, 100.0f) &&
                   vertex_at(0, 7, 100.0f, 80.0f, 100.0f) && vertex_at(0, 8, 100.0f, 80.0f, -100.0f),
               "a fan spans the far corners of the camera");

    view.clipPlanes[2].w = 50.0f;
    draw();
    Test_Check(draws == LAYERS && vertex_at(0, 1, -100.0f, 80.0f, -100.0f) && vertex_at(0, 7, 50.0f, 80.0f, 50.0f) &&
                   vertex_at(0, 8, 50.0f, 80.0f, -50.0f),
               "the third clip plane of the camera cuts the fan");

    view.position.y = 90.0f;
    draw();
    Test_Check(draws == LAYERS, "layers below the camera are drawn");

    /* Every layer takes the scissor of the view as solved, over a whole target and over its lower right part. */
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
        const unsigned w = test_matrix_sizes[s].width, h = test_matrix_sizes[s].height;
        solved.scissor = (R_Scissor){0, 0, w, h, true};
        draw();
        Test_Check(draws == LAYERS, "both layers draw over a whole target");
        solved.scissor = (R_Scissor){(int32_t)(w / 2u), (int32_t)(h / 2u), w - w / 2u, h - h / 2u, true};
        draw();
        Test_Check(draws == LAYERS, "both layers draw over a part of a target");
    }

    view.monochrome = 1;
    draw();
    Test_Check(draws == 0, "a monochrome view draws no sky layer");
    puts("sky_layers: ok");
    return 0;
}
