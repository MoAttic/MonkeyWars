/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile inputs of the sky, the water and floor surface under a camera, the camera shake axes, the
 * screen helpers of a camera and the camera motion of a player, at odd tick rates. */
#include <float.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SCENE_EFFECT_POOL.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/WORLD.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "TYPES.H"
#include "qcommon/com_rng.h"
#include "test_check.h"

extern void List_InitializeIntrusive(IntrusiveList *list, s32 prevOffset, s32 nextOffset);
extern void List_PrependIntrusive(void *list, void *node);
extern void *Sky_AllocateEffectNode(Scene *scene);
extern void Sky_ReleaseEffectNode(Scene *scene, void *effectNode);
extern void Sky_UpdateSceneEffects(Scene *scene, GameplayCamera *host);
extern void Sky_DrawDepthSortedSceneEffects(Scene *scene, GameplayCamera *view);
extern void Gsky_SetPlayerViewInputs(GameplayCamera *camera, s32 bobSuppression, f32 flare1,
                                     f32 flare2, f32 flare3, f32 flare4, f32 floorSampleX,
                                     f32 floorSampleY, f32 floorSampleZ, f32 floorHeightOffset,
                                     Shared_Quad floorSampleData, void *floorPolygon, f32 zoomBlend,
                                     f32 zoomFov);
extern void Gsky_UpdateFloorSurface(void *camera);
extern void Gsky_GetFloorSurfaceShake(void *camera, CVector3 *out);
extern void Gsky_ProjectToScreen(void *view, void *point, f32 *screenX, f32 *screenY);
extern f32 Gsky_GetDistanceTo(void *camera, CVector3 *target);
extern void Gsky_GetMaskedEffectColor(GameplayCamera *camera, s8 *red, s8 *green, s8 *blue);
extern void Gsky_StartFade(GameplayCamera *camera, s32 mode, s32 start, s32 end, s32 step, s32 r,
                           s32 g, s32 b);
extern void Gsky_ResetHeadBob(GameplayCamera *camera);
extern void Gsky_StartScaledShake(GameplayCamera *camera, f32 a, f32 b, f32 c, f32 scale, s32 value,
                                  CVector3 pos);
extern u32 Weapon_UpdateShakeAxis(CShakeAxis *axis);
extern void Player_EaseOwnerHeightEffect(SharedPlayer *player, f32 frameStep);
extern void Player_UpdateWeaponSwayAndBob(SharedPlayer *player, LevelActor *camera, f32 frameStep);
extern void Player_UpdateViewAngles(SharedPlayer *player, LevelActor *body, void *tuning, f32 frameStep);
extern float g_frameElapsedTime;
extern s32 g_defaultCameraSurfaceType;
extern s32 g_hudReferenceViewportWidth;
extern s32 g_hudReferenceViewportHeight;

#define COUNT(a) (sizeof(a) / sizeof *(a))

static const int k_rates[] = {1, 37, 984};

/* The floor under the camera: its record, its height and the point the camera hangs at. */
static union {
    Shared_ReactionFlags reaction;
    Shared_Surface surface;
    unsigned char bytes[SCENE_MODEL_RECORD_STRIDE];
} record;
static const void *record_found;
static f32 floor_height;
static CVector3 anchor;
static u16 polygon;

const Shared_Surface *Scene_GetModelRecordByIndexPointer(const Shared_World *world,
                                                         const u16 *modelIndex) {
    (void)world;
    (void)modelIndex;
    return record_found;
}
f32 Region_GetPolygonHeight(void *node, f32 x, f32 z) {
    (void)node;
    (void)x;
    (void)z;
    return floor_height;
}
void Gsky_GetObjectPositionAt260(CVector3 *out, void *object) {
    (void)object;
    *out = anchor;
}
void Textload_LocateTextureResource(s32 *texture, s32 section) {
    texture[0] = section;
    texture[1] = 0;
}
s32 Cinema_IsSequenceInWindow(void) {
    return 0;
}

/* The layer count is the width of a record mask, the pool holds four nodes. */
enum { LAYERS = 16, NODES = 4 };
static CROMSkyLayer layers[LAYERS];
static Scene scene;

static void reset_scene(int layer_count, u16 mask) {
    memset(&scene, 0, sizeof scene);
    memset(&record, 0, sizeof record);
    memset(&g_world, 0, sizeof g_world);
    List_InitializeIntrusive(&scene.freeObjects, offsetof(struct SkyLayerRuntimeView, prev),
                             offsetof(struct SkyLayerRuntimeView, next));
    List_InitializeIntrusive(&scene.active, offsetof(struct SkyLayerRuntimeView, prev),
                             offsetof(struct SkyLayerRuntimeView, next));
    for (int i = 0; i < NODES; i++)
        List_PrependIntrusive(&scene.freeObjects, &scene.entries[i]);
    for (int i = 0; i < LAYERS; i++)
        layers[i] = (CROMSkyLayer){
            .texture = (s16)(i + 1), .throttleRate = 1.0f, .phaseRate = 1.0f, .baseSpeed = 5.0f};
    g_world.resources.skyLayerEntries = layers;
    g_world.resources.skyLayerCount = layer_count;
    record.reaction.mask = mask;
    record_found = &record;
    floor_height = 0.0f;
}

static GameplayCamera host(void) {
    GameplayCamera camera;
    memset(&camera, 0, sizeof camera);
    camera.floorPoly = &polygon;
    return camera;
}

static struct SkyLayerRuntimeView *first_layer(void) {
    return scene.active.head;
}

static void test_sky_pool(void) {
    reset_scene(0, 0);
    void *taken[NODES];
    for (int i = 0; i < NODES; i++)
        taken[i] = Sky_AllocateEffectNode(&scene);
    Test_Check(scene.active.count == NODES && Sky_AllocateEffectNode(&scene) == NULL,
               "a full pool gives no node");
    Sky_ReleaseEffectNode(&scene, taken[2]);
    Test_Check(scene.active.count == NODES - 1 && Sky_AllocateEffectNode(&scene) == taken[2],
               "a released node returns");
}

static void test_sky_counts(void) {
    GameplayCamera camera = host();
    g_frameElapsedTime = 1.0f / 37.0f;
    reset_scene(0, 0xFFFF);
    Sky_UpdateSceneEffects(&scene, &camera);
    Test_Check(scene.active.count == 0 && scene.effectMask == 0,
               "a level of no layers spawns none");
    Sky_DrawDepthSortedSceneEffects(&scene, &camera);

    reset_scene(LAYERS, 0xFFFF);
    for (int i = 0; i < 100; i++)
        Sky_UpdateSceneEffects(&scene, &camera);
    Test_Check(scene.active.count == NODES && scene.freeObjects.count == 0 &&
                   scene.effectMask == 0x000F,
               "more layers than nodes spawns the first that fit, once");
    camera.monochrome = 1;
    Sky_DrawDepthSortedSceneEffects(&scene, &camera);

    reset_scene(LAYERS, 0xFFFF);
    for (int i = 0; i < LAYERS; i++)
        layers[i].texture = 0;
    Sky_UpdateSceneEffects(&scene, &camera);
    Test_Check(scene.active.count == 0, "a layer without a texture is not spawned");

    reset_scene(1, 1);
    g_world.frozen = 1;
    Sky_UpdateSceneEffects(&scene, &camera);
    g_world.frozen = 0;
    camera.floorPoly = NULL;
    Sky_UpdateSceneEffects(&scene, &camera);
    camera.floorPoly = &polygon;
    record_found = NULL;
    Sky_UpdateSceneEffects(&scene, &camera);
    Test_Check(scene.active.count == 0, "a frozen world, no floor and no record spawn nothing");
}

static void test_sky_fade_at_tick_rates(void) {
    for (size_t r = 0; r < COUNT(k_rates); r++) {
        const int rate = k_rates[r];
        GameplayCamera camera = host();
        g_frameElapsedTime = 1.0f / (float)rate;
        reset_scene(1, 1);
        for (int i = 0; i < rate + 2; i++)
            Sky_UpdateSceneEffects(&scene, &camera);
        Test_Check(scene.active.count == 1 && first_layer()->throttle == 1.0f,
                   "a layer is full after one unit of game time");
        /* The layer's bit goes, another bit keeps the record updating the sky. */
        record.reaction.mask = 2;
        for (int i = 0; i < rate + 3; i++)
            Sky_UpdateSceneEffects(&scene, &camera);
        Test_Check(scene.active.count == 0 && scene.freeObjects.count == NODES &&
                       scene.effectMask == 0,
                   "a layer that faded out goes back to the pool");
    }
    GameplayCamera camera = host();
    g_frameElapsedTime = 1.0f;
    reset_scene(1, 1);
    layers[0].throttleRate = INFINITY;
    layers[0].spinRate = 20000.0f;
    Sky_UpdateSceneEffects(&scene, &camera);
    Test_Check(first_layer()->throttle == 1.0f, "an endless fade rate is clamped to full");
    Test_Check(first_layer()->offsetS <= 20480.0f * 1.5f &&
                   first_layer()->offsetT <= 20480.0f * 2.0f,
               "one long tick wraps the scroll once");
    record.reaction.mask = 2;
    Sky_UpdateSceneEffects(&scene, &camera);
    Test_Check(first_layer()->throttle == 0.0f, "an endless fade out is clamped to nothing");
}

static f32 layer_depth(f32 eye, s32 bob_suppressed, u16 descriptor_flags) {
    GameplayCamera camera = host();
    reset_scene(1, 1);
    layers[0].flags = descriptor_flags;
    layers[0].hostScale = 2.0f;
    record.reaction.flags = 1;
    record.reaction.height = 100.0f;
    floor_height = 7.0f;
    anchor = (CVector3){0.0f, eye, 0.0f};
    camera.position.y = 3.0f;
    camera.bobSuppressed = bob_suppressed;
    Sky_UpdateSceneEffects(&scene, &camera);
    Test_Check(scene.active.count == 1, "the water record spawns its layer");
    return first_layer()->depth;
}

static void test_water_boundary(void) {
    g_frameElapsedTime = 1.0f / 984.0f;
    Test_Check(layer_depth(100.0f, 0, 0) == 5.0f, "an eye on the water line is above it");
    Test_Check(layer_depth(101.0f, 0, 0) == 5.0f, "an eye above the water keeps the layer height");
    const f32 under = nextafterf(100.0f, 0.0f);
    Test_Check(fabsf(layer_depth(under, 0, 0) - 105.0f) < 0.001f,
               "just under the line the layer meets the surface");
    Test_Check(layer_depth(90.0f, 0, 0) == 100.0f,
               "near the surface the layer sits half way to the eye");
    Test_Check(fabsf(layer_depth(-1000.0f, 0, 0) - (5.0f + 100.0f - 20.48f)) < 0.001f,
               "deep water caps the offset");
    Test_Check(layer_depth(NAN, 0, 0) == 5.0f, "an eye that is no number is not under water");
    Test_Check(layer_depth(90.0f, 1, 0) == 5.0f, "a suppressed bob ignores the water");
    Test_Check(layer_depth(101.0f, 0, 1) == 11.0f,
               "above water a following layer scales the eye height");
    Test_Check(layer_depth(101.0f, 0, 2) == 12.0f,
               "above water a grounded layer stands on the floor");
}

static void test_floor_surface(void) {
    static Node75 node = {.mask = 0x1234};
    const struct {
        f32 above;
        bool named;
    } cases[] = {
        {0.0f, false},  {51.0f, false},  {52.0f, true}, {112.0f, true},    {113.0f, false},
        {1e30f, false}, {-80.0f, false}, {NAN, false},  {INFINITY, false},
    };
    g_defaultCameraSurfaceType = 0x77;
    floor_height = 10.0f;
    for (size_t i = 0; i < COUNT(cases); i++) {
        const s32 want = cases[i].named ? 0x1234 : 0x77;
        GameplayCamera camera = host();
        Gsky_SetPlayerViewInputs(&camera, 0, 0, 0, 0, 0, 0.0f, 10.0f + cases[i].above, 0.0f, 0.0f,
                                 (Shared_Quad){0}, &node, 0.0f, 0.0f);
        Test_Check(camera.floorSurface == want, "the surface is named only inside its height band");
        camera.floorSurface = 0;
        Gsky_UpdateFloorSurface(&camera);
        Test_Check(camera.floorSurface == want, "the update names the same surface");
    }
    const struct {
        f32 blend;
        s32 want;
    } zooms[] = {{FLT_TRUE_MIN, 0x77}, {INFINITY, 0x77}, {-1.0f, 0x1234}, {NAN, 0x1234}};
    for (size_t i = 0; i < COUNT(zooms); i++) {
        GameplayCamera camera = host();
        Gsky_SetPlayerViewInputs(&camera, 0, 0, 0, 0, 0, 0.0f, 90.0f, 0.0f, 0.0f, (Shared_Quad){0},
                                 &node, zooms[i].blend, 0.0f);
        Test_Check(camera.floorSurface == zooms[i].want, "any positive zoom drops the surface");
    }
    GameplayCamera camera = host();
    Gsky_SetPlayerViewInputs(&camera, 0, 0, 0, 0, 0, 0.0f, 90.0f, 0.0f, 0.0f, (Shared_Quad){0},
                             NULL, 0.0f, 0.0f);
    Test_Check(camera.floorSurface == 0x77, "no floor keeps the default surface");
}

static void test_floor_shake(void) {
    g_frameElapsedTime = 0.5f; /* one authored frame a call */
    GameplayCamera camera = host();
    CVector3 out = {9, 9, 9};
    record_found = NULL;
    camera.shakeHorizontal = 0.5f;
    Gsky_GetFloorSurfaceShake(&camera, &out);
    Test_Check(out.x == 0.0f && out.y == 0.0f && out.z == 0.0f && camera.shakeHorizontal == 0.5f,
               "no record gives no shake");
    memset(&record, 0, sizeof record);
    record.surface.flags = 0x10000;
    record_found = &record;
    camera.shakeHorizontal = 0.0f;
    for (int i = 0; i < 984; i++)
        Gsky_GetFloorSurfaceShake(&camera, &out);
    Test_Check(fabsf(camera.shakeHorizontal - 0.5f) < 1e-4f &&
                   fabsf(camera.shakeVertical - 0.25f) < 1e-4f,
               "a shaking floor settles on its amplitude");
    Test_Check(fabsf(out.x) <= 0.01f && out.y >= 0.0f && out.y <= 2.6f && fabsf(out.z) <= 0.01f,
               "the offset stays inside the amplitude");
    record.surface.flags = 0;
    for (int i = 0; i < 984; i++)
        Gsky_GetFloorSurfaceShake(&camera, &out);
    Test_Check(camera.shakeHorizontal >= 0.0f && camera.shakeHorizontal < 1e-6f &&
                   camera.shakeVertical < 1e-6f,
               "a still floor lets the shake die");
}

static void test_shake_axes_at_tick_rates(void) {
    for (size_t r = 0; r < COUNT(k_rates); r++) {
        g_frameElapsedTime = 1.0f / (float)k_rates[r];
        /* The value decays by the square of the step, so the bound grows with the square of the
         * rate. */
        const int limit = 2 * k_rates[r] * k_rates[r] + 100;
        for (int mode = 0; mode <= 1; mode++) {
            CShakeAxis axis = {.mode = mode, .value = 4.0f};
            u32 done = 0;
            for (int i = 0; i < limit && !done; i++)
                done = Weapon_UpdateShakeAxis(&axis);
            Test_Check(done && axis.m_Amp == 0.0f && isfinite(axis.m_Angle),
                       "a shake ends at every tick rate");
        }
        CShakeAxis quiet = {.mode = 1};
        Test_Check(Weapon_UpdateShakeAxis(&quiet) == 1, "an axis of no amplitude is already done");
    }
}

static void test_screen_helpers(void) {
    static const s32 sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
    GameplayCamera camera = host();
    camera.viewProjection[0] = camera.viewProjection[5] = camera.viewProjection[10] =
        camera.viewProjection[15] = 1.0f;
    for (size_t i = 0; i < COUNT(sizes); i++) {
        CVector3 centre = {0}, corner = {1.0f, 1.0f, 0.0f};
        f32 x, y;
        g_hudReferenceViewportWidth = sizes[i][0];
        g_hudReferenceViewportHeight = sizes[i][1];
        Gsky_ProjectToScreen(&camera, &centre, &x, &y);
        const f32 half_width = (f32)sizes[i][0] * 0.5f;
        const f32 half_height = (f32)sizes[i][1] * 0.5f;
        Test_Check(x == half_width && y == half_height,
                   "the centre projects to the middle");
        Gsky_ProjectToScreen(&camera, &corner, &x, &y);
        Test_Check(x == 2.0f * half_width && y == 0.0f,
                   "the far corner projects to the top right");
    }
    CVector3 target = {3.0f, 4.0f, 0.0f};
    Test_Check(Gsky_GetDistanceTo(&camera, &target) == 5.0f, "the distance is euclidean");
    target = (CVector3){FLT_TRUE_MIN, 0, 0};
    Test_Check(Gsky_GetDistanceTo(&camera, &target) == 0.0f, "a subnormal distance rounds to none");
    target = (CVector3){INFINITY, 0, 0};
    Test_Check(isinf(Gsky_GetDistanceTo(&camera, &target)), "an endless target is endlessly far");
    target = (CVector3){NAN, 0, 0};
    Test_Check(isnan(Gsky_GetDistanceTo(&camera, &target)),
               "a target that is no number has no distance");

    s8 r, g, b;
    camera.color[0] = 255;
    camera.color[1] = 7;
    camera.color[2] = 8;
    g_gameSettings.flags = 0;
    Gsky_GetMaskedEffectColor(&camera, &r, &g, &b);
    Test_Check((u8)r == 0xF8 && g == 0 && b == 8, "the colour keeps its top five bits");
    g_gameSettings.flags = 0x4000;
    Gsky_GetMaskedEffectColor(&camera, &r, &g, &b);
    Test_Check(r == 0 && g == 0 && b == 0, "the black setting clears the colour");
    g_gameSettings.flags = 0;

    Gsky_StartFade(NULL, 1, 2, 3, 4, 5, 6, 7);
    Gsky_ResetHeadBob(NULL);
    Gsky_StartScaledShake(NULL, NAN, NAN, NAN, NAN, -1, target);
}

static void test_player_camera(void) {
    static SharedPlayer player;
    static LevelActor body;
    for (size_t r = 0; r < COUNT(k_rates); r++) {
        g_frameElapsedTime = 1.0f / (float)k_rates[r];
        memset(&player, 0, sizeof player);
        for (int i = 0; i < 20 * k_rates[r]; i++)
            Player_EaseOwnerHeightEffect(&player, g_frameElapsedTime);
        Test_Check(player.weaponOffset.y > 82.0f && player.weaponOffset.y <= 82.945f,
                   "the eye eases up to its height without passing it");
        player.bobSpeed = INFINITY;
        player.bobStrength = INFINITY;
        body.yaw = 1.0f;
        Player_UpdateWeaponSwayAndBob(&player, &body, g_frameElapsedTime);
        Test_Check(player.bobSpeed <= 21.0f && player.bobStrength <= 0.1f,
                   "an endless bob is clamped");
        for (int i = 0; i < 200 * k_rates[r]; i++)
            Player_UpdateWeaponSwayAndBob(&player, &body, g_frameElapsedTime);
        Test_Check(player.bobSpeed == 0.0f && player.bobStrength == 0.0f &&
                       isfinite(player.weaponOffset.x) && isfinite(player.weaponOffset.y) &&
                       isfinite(player.weaponOffset.z),
                   "a bob dies away and leaves a finite offset");
    }
    memset(&player, 0, sizeof player);
    player.jumpCooldown = 1.0f;
    player.bobSpeed = 100.0f;
    Player_UpdateWeaponSwayAndBob(&player, &body, g_frameElapsedTime);
    Player_UpdateViewAngles(&player, &body, NULL, g_frameElapsedTime);
    Test_Check(player.bobSpeed == 100.0f && player.pitch == 0.0f,
               "a cooling jump leaves the camera alone");
    player.jumpCooldown = 0.0f;
    player.locked = 1;
    Player_UpdateViewAngles(&player, &body, NULL, g_frameElapsedTime);
    Test_Check(player.pitch == 0.0f, "a locked player does not look");
}

int main(void) {
    /* The floor shake draws from the shared generator, which refuses a draw before its seed. */
    Com_RngReseed(1);
    test_sky_pool();
    test_sky_counts();
    test_sky_fade_at_tick_rates();
    test_water_boundary();
    test_floor_surface();
    test_floor_shake();
    test_shake_axes_at_tick_rates();
    test_screen_helpers();
    test_player_camera();
    puts("edges_sky: 9 cases ok");
    return 0;
}
