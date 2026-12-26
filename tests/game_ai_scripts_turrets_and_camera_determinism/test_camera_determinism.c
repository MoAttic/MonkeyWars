/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The camera gives the same bits on every run: the view cells and lens of any surface, the shake of
 * an emitter, a floor and a weapon, the screen projection, and the sky layers that tick and draw.
 * The real units run. The level, the pack textures and the draw calls are fakes. */
#include "ANIM/ANIMATION_FRAME.H"
#include "CAMERA/CAMERA_LENS.H"
#include "CAMERA/CAMERA_VIEW.H"
#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/FRUSTUM.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/S1.H"
#include "COMMON/STATERECAT10.H"
#include "COMMON/WORLD.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "assets/pack_texture.h"
#include "determinism.h"
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "qcommon/com_surface.h"
#include "renderer/r_draw.h"
#include "renderer/r_model.h"

extern void Sky_UpdateSceneEffects(Scene *scene, GameplayCamera *host);
extern void Sky_DrawDepthSortedSceneEffects(Scene *scene, GameplayCamera *view);
extern void Gsky_StartScaledShake(GameplayCamera *camera, f32 a, f32 b, f32 c, f32 scale, s32 value,
                                  CVector3 position);
extern void Gsky_GetFloorSurfaceShake(void *camera, CVector3 *out);
extern void Gsky_ProjectToScreen(void *view, void *point, f32 *x, f32 *y);
extern u32 Weapon_UpdateShakeAxis(CShakeAxis *state);
extern float g_frameElapsedTime;
extern s32 g_hudReferenceViewportWidth;
extern s32 g_hudReferenceViewportHeight;

enum {
    VIEWS = 4,
    TICKS = 24,
    LAYERS = 3,
    FAN_VERTICES = 12,
    TEXTURE = 9,
    HANDLE = 7,
    SHAKE_FLOOR = 0x10000
};

static struct Shared_ReactionFlags floor_record;
static CameraViewState solved;
static CROMSkyLayer descriptors[LAYERS];
static u8 frame[4] = {2, 1, 4, 4};
static s32 pack_entries;
static void *loaded = &pack_entries;
static uint8_t pixels[4];
static Digest *recording;
static int draws;

const Shared_Surface *Scene_GetModelRecordByIndexPointer(const Shared_World *world,
                                                         const u16 *index) {
    (void)world;
    (void)index;
    return (const Shared_Surface *)&floor_record;
}
f32 Region_GetPolygonHeight(void *node, f32 x, f32 z) {
    (void)node;
    return 0.01f * x - 0.02f * z;
}
void Textload_LocateTextureResource(s32 *texture, s32 index) {
    texture[0] = index;
    texture[1] = 0;
}
s32 **Textload_RequestTextureVariation(s32 *texture, s32 variation) {
    (void)texture;
    (void)variation;
    return (s32 **)&loaded;
}
void Textload_ReadTextureAnimationInfo(void *resource, Shared_AnimInfo *info) {
    (void)resource;
    *info = (Shared_AnimInfo){.count = 1, .frame = frame};
}
void Cache_UnlockResource(void *heap, struct CacheResourceNode *resource) {
    (void)heap;
    (void)resource;
}
void *GetPackSection(void *table, s32 index) {
    (void)index;
    return table;
}
int Camera_PlayerOf(const void *camera) {
    (void)camera;
    return 0;
}
const CameraViewState *Camera_ViewState(int player) {
    (void)player;
    return &solved;
}
MoTechVfs *Scene_LevelsVfs(void) {
    return nullptr;
}
int Pack_TextureLoad(MoTechVfs *vfs, uint64_t frame_key, uint64_t palette_key, Pack_Image *out) {
    (void)vfs;
    (void)frame_key;
    (void)palette_key;
    *out = (Pack_Image){1, 1, pixels};
    return MOTECH_OK;
}
void Pack_ImageFree(Pack_Image *image) {
    (void)image;
}
R_TextureHandle R_RegisterTexture(uint32_t width, uint32_t height, const uint8_t *rgba8) {
    (void)width;
    (void)height;
    (void)rgba8;
    return HANDLE;
}
int R_SkyDraw(const R_Vertex *fan, uint32_t count, R_TextureHandle texture,
              const R_ModelState *state) {
    Test_Check(count <= FAN_VERTICES && texture == HANDLE, "a sky fan stays within four triangles");
    Digest_S32(recording, (int32_t)count);
    Digest_Bytes(recording, fan, count * sizeof *fan);
    Digest_Bytes(recording, &state->scissor.width, sizeof state->scissor.width);
    Digest_Bytes(recording, &state->scissor.height, sizeof state->scissor.height);
    ++draws;
    return MOTECH_OK;
}

static void digest_matrix(Digest *digest, const float matrix[16]) {
    Digest_Bytes(digest, matrix, 16 * sizeof matrix[0]);
}

/** The cells of one to four views on the surface, and the lens, cull and matrices of each. */
static void lens(const DetConfig *config, Digest *digest) {
    Camera_SetFov(0);
    Camera_SetCullPane(0.0f, 0.0f, 0.0f);
    Test_Check(Camera_SetPlayerFov(1, 30 + config->width % 90) == 0,
               "a seat takes a field of view");

    for (int views = 1; views <= VIEWS; ++views) {
        const Com_SurfaceDivision spec = {.width = (float)config->width,
                                          .height = (float)config->height,
                                          .ideal_cell_aspect = 4.0f / 3.0f,
                                          .prefer_columns = true,
                                          .count = views};
        Com_ViewRect rects[VIEWS];
        Test_Check(Com_SurfaceDivide(&spec, NULL, rects) == COM_SURFACE_OK,
                   "a surface of any size divides");
        for (int view = 0; view < views; ++view) {
            const Com_ViewRect *rect = &rects[view];
            const float aspect = rect->width / rect->height;
            Digest_F32(digest, rect->left);
            Digest_F32(digest, rect->top);
            Digest_F32(digest, rect->width);
            Digest_F32(digest, rect->height);

            float fovy = 60.0f;
            Digest_S32(digest, Camera_GameplayFovy(view, (float)view * 0.25f, 20.0f, &fovy));
            float vertical = 0.7f;
            float horizontal = 0.9f;
            const float rendered = Camera_ApplyFov(fovy, 0.7f, &vertical, &horizontal);
            float half_x = 10.0f;
            float half_y = 10.0f;
            Camera_SetCullPane(rect->width, rect->height, 4.0f / 3.0f);
            Digest_S32(digest, Camera_CullExtents(4096.0f, rendered, aspect, &half_x, &half_y));
            Digest_F32(digest, rendered);
            Digest_F32(digest, vertical);
            Digest_F32(digest, horizontal);
            Digest_F32(digest, half_x);
            Digest_F32(digest, half_y);

            float projection[16];
            float look[16];
            uint16_t norm = 0;
            const float time = (float)view / (float)config->hz;
            Camera_Perspective(projection, &norm, rendered, aspect, 1.0f,
                               (float)(config->width + 2), 1.0f);
            Camera_LookAt(look, 100.0f * time, 50.0f, -200.0f, 0.0f, 0.0f, (float)config->height,
                          0.0f, 1.0f, 0.0f);
            digest_matrix(digest, projection);
            digest_matrix(digest, look);
            Digest_S32(digest, norm);
            Digest_S32(digest, (int32_t)Game_F32ToU32(rect->width * (float)config->hz));
        }
    }
    Camera_SetFov(0);
    Camera_SetCullPane(0.0f, 0.0f, 0.0f);
}

/** An emitter shake, a floor shake from the seeded stream, a weapon shake and the projection of a
 * point, by the tick. */
static void shake(const DetConfig *config, Digest *digest) {
    static GameplayCamera camera;
    CShakeAxis axis = {.mode = 1, .value = 4.0f};
    float projection[16];

    memset(&camera, 0, sizeof camera);
    memset(&floor_record, 0, sizeof floor_record);
    floor_record.flags = SHAKE_FLOOR;
    Com_RngReseed((uint64_t)config->width * 31u + (uint64_t)config->height);
    g_frameElapsedTime = Det_FrameTime(config);
    g_hudReferenceViewportWidth = config->width;
    g_hudReferenceViewportHeight = config->height;

    Gsky_StartScaledShake(&camera, 1.0f, 2.0f, 3.0f, (float)config->width / (float)config->hz,
                          config->height, (CVector3){1.0f, 2.0f, 3.0f});
    Digest_F32(digest, camera.shake.position.x);
    Digest_F32(digest, camera.shake.scale);
    Digest_F32(digest, camera.shake.firstRate);
    Digest_F32(digest, camera.shake.secondRate);
    Digest_F32(digest, camera.shake.thirdRate);
    Digest_S32(digest, camera.shake.firstValue);

    Camera_Perspective(projection, nullptr, 60.0f, (float)config->width / (float)config->height,
                       1.0f, 4096.0f, 1.0f);
    memcpy(camera.viewProjection, projection, sizeof projection);

    for (int tick = 0; tick < TICKS; ++tick) {
        CVector3 offset = {0};
        CVector3 point = {(float)tick, 2.0f, -10.0f - (float)tick};
        float x = 0.0f;
        float y = 0.0f;
        Gsky_GetFloorSurfaceShake(&camera, &offset);
        Digest_Bytes(digest, &offset, sizeof offset);
        Digest_S32(digest, (int32_t)Weapon_UpdateShakeAxis(&axis));
        Digest_F32(digest, axis.value);
        Digest_F32(digest, axis.m_LastShake);
        Digest_F32(digest, axis.m_Amp);
        Digest_F32(digest, axis.m_Angle);
        Gsky_ProjectToScreen(&camera, &point, &x, &y);
        Digest_F32(digest, x);
        Digest_F32(digest, y);
    }
}

/** Three sky layers spawn, fade, scroll and draw from a camera that climbs through them. */
static void sky(const DetConfig *config, Digest *digest) {
    static Scene scene;
    static GameplayCamera view;

    memset(&scene, 0, sizeof scene);
    memset(&view, 0, sizeof view);
    memset(&floor_record, 0, sizeof floor_record);
    memset(&g_world, 0, sizeof g_world);
    floor_record.mask = (1u << (unsigned)LAYERS) - 1u;
    for (int i = 0; i < LAYERS; ++i)
        descriptors[i] = (CROMSkyLayer){.texture = TEXTURE,
                                        .spinRate = 0.5f * (float)(i + 1),
                                        .textureScale = 1.0f,
                                        .phaseRate = 0.01f,
                                        .baseSpeed = 30.0f * (float)(i + 1),
                                        .throttleRate = 0.05f,
                                        .alpha = 255};
    g_world.resources.skyLayerEntries = descriptors;
    g_world.resources.skyLayerCount = LAYERS;
    List_InitializeIntrusive(&scene.freeObjects, 0, sizeof(void *));
    List_InitializeIntrusive(&scene.active, 0, sizeof(void *));
    for (int i = 0; i < LAYERS; ++i)
        List_AppendIntrusive(&scene.freeObjects, &scene.entries[i]);

    view.position = (CVector3){500.0f, 10.0f, 500.0f};
    view.floorPoly = &pack_entries;
    view.floorSampleX = (float)config->width;
    view.floorSampleZ = (float)config->height;
    static const float corner[5][3] = {
        {0, 0, 0}, {-100, 10, -100}, {100, 10, -100}, {-100, 10, 100}, {100, 10, 100}};
    for (int i = 0; i < 5; ++i)
        view.corners[i] = (CVector3){corner[i][0], corner[i][1], corner[i][2]};
    for (int i = 0; i < 6; ++i)
        view.clipPlanes[i] = (CQuatern){1.0f, 0.0f, 0.0f, 1000.0f};
    solved =
        (CameraViewState){.scissor = {0, 0, config->width, config->height, true}, .valid = true};

    g_frameElapsedTime = Det_FrameTime(config);
    recording = digest;
    draws = 0;
    for (int tick = 0; tick < TICKS; ++tick) {
        view.position.y = 10.0f + 5.0f * (float)tick;
        Sky_UpdateSceneEffects(&scene, &view);
        Sky_DrawDepthSortedSceneEffects(&scene, &view);
    }
    Test_Check(draws > 0, "the sky layers draw");
    for (int i = 0; i < LAYERS; ++i) {
        const struct SkyLayerRuntimeView *layer = &scene.entries[i];
        Digest_F32(digest, layer->offsetS);
        Digest_F32(digest, layer->offsetT);
        Digest_F32(digest, layer->throttle);
        Digest_F32(digest, layer->phase);
        Digest_F32(digest, layer->depth);
    }
}

int main(void) {
    Det_Check("lens", lens, DET_SIZES);
    Det_Check("shake", shake, DET_CONFIGS / 2);
    Det_Check("sky", sky, DET_CONFIGS / 2);
    (void)puts("game_determinism_camera: ok");
    return 0;
}
