/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edges of the camera lens, projection, fade, shake, lens flare and effect pool helpers of the game library, over odd,
 * huge, empty and negative view sizes. */
#include "CAMERA/CAMERA_LENS.H"
#include "CAMERA/CAMERA_VIEW.H"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/OBJRECAT18V6.H"
#include "RENDER/NATIVE_EFFECT.H"
#include "LISTS/LISTS.H"
#include "SYSTEM/LIST.H"
#include "qcommon/com_seat.h"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "SYSTEM/FX_SPAWNIMPACTMARK.H"

extern void Gsky_StartFade(GameplayCamera *camera, s32 mode, s32 start, s32 end, s32 step, s32 red, s32 green,
                           s32 blue);
extern void Gsky_ResetFadeState(void *camera);
extern void Gsky_StartFadeModeOne(GameplayCamera *camera);
extern int Gsky_StartFadeModeTwo(GameplayCamera *camera);
extern void Gsky_SetDamageEffect(GameplayCamera *camera, signed char mode, signed char delay);
extern void Gsky_StartScaledShake(GameplayCamera *camera, f32 a, f32 b, f32 c, f32 scale, s32 value, CVector3 pos);
extern void Gsky_ProjectToScreen(void *view, void *point, f32 *screenX, f32 *screenY);
extern void Sky_DrawLensFlare(const GameplayCamera *camera, f32 x, f32 y, f32 intensity, s32 special, s32 unused);
extern void Camera_AccumulateDistanceScaledShake(CShake *shake, CVector3 position, CVector3 *out);
extern const float *Camera_HudProjection(const void *camera, int index);
extern void Hud_InitializeWorldActorPools(RibbonWorld *world);
extern void *Fx_AllocateRibbonVertices(void *vertexPool, s32 vertexCount);
extern void Fx_ResetRibbonVertexPool(void *object);
extern void *Fx_AllocateRibbonSegment(RibbonWorld *world, void *ribbon);
extern void Fx_DrawBoundedParticleQuads(RibbonWorld *world);
extern s32 g_particleQuadDisplayListState;
extern void GraphU64_PackFixedMatrix(f32 *matrix, void *packed);
extern Box g_cameraVolumeBounds;
extern u32 g_lightingBufferIndex;
extern s32 g_hudReferenceViewportWidth;
extern s32 g_hudReferenceViewportHeight;

enum { VERTICES = 300, MARKS = 100, SURFACES = 10 };

static int s_quads;
static int s_marks;
static int s_flares;

/* The effect draws and the flare sprite are counted, not rendered. */
void Effect_Begin(void) {}
void Effect_SetBlend(R_BlendMode blend) { (void)blend; }
void Effect_SetMix(R_ColorMix mix) { (void)mix; }
void Effect_SetPrim(unsigned int r, unsigned int g, unsigned int b, unsigned int a) { (void)r, (void)g, (void)b, (void)a; }
void Effect_SetIntensity(const uint8_t *texels, uint32_t width, uint32_t height) { (void)texels, (void)width, (void)height; }
void Effect_SetUvScale(unsigned int s, unsigned int t) { (void)s, (void)t; }
void Effect_SetModelview(const void *matrix) { (void)matrix; }
int Effect_DrawTriangles(const void *records, uint32_t count, const uint16_t *indices, uint32_t index_count) {
    (void)records, (void)count, (void)indices, (void)index_count;
    s_marks++;
    return 0;
}
int Effect_DrawQuad(const void *records) {
    (void)records;
    s_quads++;
    return 0;
}
void OnScreen_DrawFlareSpriteNative(s32 resource, s16 x, s16 y, f32 scaleX, f32 scaleY, const u8 env[4]) {
    (void)resource, (void)x, (void)y, (void)env;
    Test_Check(isfinite(scaleX) && isfinite(scaleY) && scaleX > 0.0f && scaleY > 0.0f, "a flare has a finite size");
    s_flares++;
}

static const struct {
    int width, height;
} sizes[] = {{1337, 777}, {419, 1999}, {20000, 10984}};

static bool near(float value, float expected)
{
    return fabsf(value - expected) <= 1e-4f * fmaxf(1.0f, fabsf(expected));
}

/* The cull factors a pane leaves behind, read as the growth of unit half extents with no frustum of their own. */
static void cull_factors(float *x, float *y)
{
    *x = *y = 1.0f;
    (void)Camera_CullExtents(1000.0f, 0.0f, 1.0f, x, y);
}

static void check_cull(void)
{
    float x, y;
    const float projection = 4.0f / 3.0f;

    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
        const float ratio = ((float)sizes[i].width / (float)sizes[i].height) / projection;
        Camera_SetCullPane((float)sizes[i].width, (float)sizes[i].height, projection);
        cull_factors(&x, &y);
        Test_Check(near(x, ratio > 1.0f ? ratio : 1.0f) && near(y, ratio > 1.0f ? 1.0f : 1.0f / ratio),
                   "a pane widens or heightens the cull, never both");
    }

    static const float degenerate[][3] = {{0, 777, 1}, {1337, 0, 1}, {-1337, 777, 1}, {1337, -777, 1},
                                          {1337, 777, 0}, {1337, 777, -1}, {NAN, 777, 1}};
    for (size_t i = 0; i < sizeof degenerate / sizeof degenerate[0]; i++) {
        Camera_SetCullPane(20000.0f, 10.0f, 1.0f);
        Camera_SetCullPane(degenerate[i][0], degenerate[i][1], degenerate[i][2]);
        cull_factors(&x, &y);
        Test_Check(x == 1.0f && y == 1.0f, "a pane with no shape is neutral");
    }
    Camera_SetCullPane(FLT_MAX, FLT_MAX, 1.0f);
    cull_factors(&x, &y);
    Test_Check(x == 1.0f && y == 1.0f, "the largest square pane is square");
    Camera_SetCullPane(FLT_MAX, 1.0f, 1.0f);
    cull_factors(&x, &y);
    Test_Check(x == FLT_MAX && y == 1.0f, "the widest pane stays finite");
    Camera_SetCullWidening(-5.0f);
    Camera_SetCullHeightening(NAN);
    cull_factors(&x, &y);
    Test_Check(x == 1.0f && y == 1.0f, "a factor never shrinks the cull");

    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
        const float aspect = (float)sizes[i].width / (float)sizes[i].height;
        x = y = 0.0f;
        Test_Check(Camera_CullExtents(1000.0f, 90.0f, aspect, &x, &y) == 1 && near(y, 1000.0f) &&
                       near(x, 1000.0f * aspect),
                   "a right angle reaches the far distance");
        Test_Check(Camera_CullExtents(1000.0f, 90.0f, aspect, &x, &y) == 0, "a second pass changes nothing");
    }
    static const float no_frustum[] = {0.0f, -1.0f, 180.0f, 360.0f, NAN};
    for (size_t i = 0; i < sizeof no_frustum / sizeof no_frustum[0]; i++) {
        x = 2.0f;
        y = 3.0f;
        Test_Check(Camera_CullExtents(1000.0f, no_frustum[i], 1.0f, &x, &y) == 0 && x == 2.0f && y == 3.0f,
                   "an angle outside the half turn adds nothing");
    }
}

static void check_fov(void)
{
    float fovy = -1.0f;

    Camera_SetFov(0);
    Test_Check(Camera_SetPlayerFov(-1, 90) == COM_SEAT_ERR_RANGE &&
                   Camera_SetPlayerFov(COM_SEAT_MAX, 90) == COM_SEAT_ERR_RANGE,
               "a seat outside the contract is refused");
    Test_Check(Camera_SetPlayerFov(0, -1) == COM_SEAT_ERR_INVALID &&
                   Camera_SetPlayerFov(0, 180) == COM_SEAT_ERR_INVALID,
               "an angle outside 0 to 179 is refused");
    Test_Check(Camera_GameplayFovy(0, 1.0f, 10.0f, &fovy) == 0 && fovy == -1.0f, "the scene default writes nothing");
    Test_Check(Camera_SetPlayerFov(3, 179) == COM_SEAT_OK && Camera_GameplayFovy(3, 0.0f, 10.0f, &fovy) == 1 &&
                   fovy == 179.0f,
               "the widest angle");
    Test_Check(Camera_GameplayFovy(3, 1.0f, -FLT_MAX / 2, &fovy) == 1 && fovy == 1.0f, "a zoom clamps at one degree");
    Test_Check(Camera_GameplayFovy(3, 1.0f, FLT_MAX / 2, &fovy) == 1 && fovy == 179.0f, "a zoom clamps at 179");
    Test_Check(Camera_GameplayFovy(-1, 0.0f, 10.0f, &fovy) == 0 &&
                   Camera_GameplayFovy(COM_SEAT_MAX, 0.0f, 10.0f, &fovy) == 0,
               "a seat outside the contract has no custom angle");
    Camera_SetFov(0);

    float vertical = 1.0f, horizontal = 2.0f;
    Test_Check(Camera_ApplyFov(75.0f, 0.0f, &vertical, &horizontal) == 75.0f && vertical == 1.0f && horizontal == 2.0f,
               "a scene with no slope keeps its cull");
    Test_Check(Camera_ApplyFov(75.0f, -1.0f, &vertical, &horizontal) == 75.0f && vertical == 1.0f,
               "a negative slope too");
}

static void check_matrices(void)
{
    float mf[16];
    uint16_t norm;

    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
        const float aspect = (float)sizes[i].width / (float)sizes[i].height;
        Camera_Perspective(mf, &norm, 90.0f, aspect, 10.0f, 10000.0f, 1.0f);
        Test_Check(near(mf[5], 1.0f) && near(mf[0], 1.0f / aspect) && mf[11] == -1.0f && mf[15] == 0.0f,
                   "a perspective follows its aspect");
        Test_Check(norm == 13, "the norm word of the far plane");
    }
    Camera_Perspective(mf, &norm, 90.0f, 1.0f, 0.5f, 1.5f, 1.0f);
    Test_Check(norm == 0xFFFF, "planes summing to two saturate the norm word");
    Camera_Perspective(mf, &norm, 90.0f, 1.0f, 1.0f, 1e30f, 1.0f);
    Test_Check(norm == 1, "the norm word never reaches zero");
    Camera_Perspective(mf, nullptr, 90.0f, 1.0f, 1.0f, 10.0f, 0.0f);
    for (int i = 0; i < 16; i++)
        Test_Check(mf[i] == 0.0f, "a zero scale empties the matrix");

    Camera_LookAt(mf, 1e6f, 0.0f, 0.0f, -1e6f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
    for (int i = 0; i < 16; i++)
        Test_Check(isfinite(mf[i]), "a far eye gives a finite view");
    Test_Check(near(mf[2], 1.0f) && near(mf[5], 1.0f) && near(mf[14], -1e6f), "and looks down its own axis");

    Test_Check(Game_F32ToU32(0.0f) == 0 && Game_F32ToU32(-0.0f) == 0 && Game_F32ToU32(0.999f) == 0 &&
                   Game_F32ToU32(-0.999f) == 0 && Game_F32ToU32(1.0f) == 1,
               "a fraction truncates to zero");
    Test_Check(Game_F32ToU32(4294967040.0f) == 4294967040U && Game_F32ToU32(4294967296.0f) == UINT32_MAX &&
                   Game_F32ToU32(FLT_MAX) == UINT32_MAX && Game_F32ToU32(INFINITY) == UINT32_MAX,
               "the top saturates");
    Test_Check(Game_F32ToU32(-1.0f) == UINT32_MAX && Game_F32ToU32(-FLT_MAX) == 0x80000000U &&
                   Game_F32ToU32(-INFINITY) == 0x80000000U && Game_F32ToU32(NAN) == 0x7FFFFFFFU,
               "negatives wrap and then saturate");
}

static void check_fades_and_shake(void)
{
    static GameplayCamera camera;

    Gsky_StartFade(&camera, 128, 255, 128, 256, 255, 128, 257);
    Test_Check(camera.fadeMode == (s8)-128 && camera.fadeStart == (s8)-1 && camera.fadeEnd == (s8)-128 &&
                   camera.fadeStep == 0 && camera.fadeRed == (s8)-1 && camera.fadeGreen == (s8)-128 &&
                   camera.fadeBlue == 1 && camera.fadeState == 0 && camera.fadeCounter == 0 && camera.fadeEnabled == 1,
               "a fade narrows its words to bytes");
    Gsky_StartFade(nullptr, 1, 1, 1, 1, 1, 1, 1);

    Gsky_StartFadeModeOne(&camera);
    Test_Check(camera.fadeParameterMode == 1 && camera.fadeParameterState == 0, "fade mode one");
    camera.fadeParameterState = INT32_MAX;
    Test_Check(Gsky_StartFadeModeTwo(&camera) == 2 && camera.fadeParameterMode == 2 && camera.fadeParameterState == 0,
               "fade mode two");
    camera.fadeParameterOne = camera.fadeParameterTwo = camera.fadeParameterThree = camera.fadeParameterFour = -1;
    Gsky_ResetFadeState(&camera);
    Test_Check(camera.fadeParameterMode == 0 && camera.fadeParameterState == 0 && camera.fadeParameterOne == 0 &&
                   camera.fadeParameterTwo == 0 && camera.fadeParameterThree == 0 && camera.fadeParameterFour == 0 &&
                   camera.fadeScalarOne == 1.0f && camera.fadeScalarTwo == 1.0f,
               "a reset fade");

    Gsky_SetDamageEffect(&camera, SCHAR_MIN, SCHAR_MAX);
    Test_Check(camera.mode548 == SCHAR_MIN && camera.mode549 == SCHAR_MAX, "a damage effect keeps its bytes");
    Gsky_SetDamageEffect(nullptr, 1, 1);

    const CVector3 at = {1.0f, -2.0f, 3.0f};
    Gsky_StartScaledShake(&camera, 10.0f, -20.0f, 0.0f, 1e30f, INT32_MIN, at);
    Test_Check(near(camera.shake.firstRate, 1.0f) && near(camera.shake.secondRate, -2.0f) &&
                   camera.shake.thirdRate == 0.0f && camera.shake.scale == 1e30f &&
                   camera.shake.firstValue == INT32_MIN && camera.shake.thirdValue == INT32_MIN &&
                   camera.shake.position.z == 3.0f,
               "a scaled shake takes a tenth of its rates");
    Gsky_StartScaledShake(nullptr, 1, 1, 1, 1, 1, at);

    static CShake shake;
    shake.m_Radius = 100.0f;
    shake.x.mode = shake.y.mode = shake.z.mode = 1;
    shake.x.m_Angle = 90.0f;
    shake.x.m_Amp = 2.0f;
    const CVector3 centre = {0, 0, 0}, rim = {100.0f, 0, 0}, far_away = {0, 0, 1e18f};
    CVector3 out = {5.0f, 6.0f, 7.0f};
    Camera_AccumulateDistanceScaledShake(&shake, rim, &out);
    Camera_AccumulateDistanceScaledShake(&shake, far_away, &out);
    shake.m_Radius = 0.0f;
    Camera_AccumulateDistanceScaledShake(&shake, centre, &out);
    shake.m_Radius = -1.0f;
    Camera_AccumulateDistanceScaledShake(&shake, centre, &out);
    Test_Check(out.x == 5.0f && out.y == 6.0f && out.z == 7.0f, "at or past the radius nothing shakes");
    shake.m_Radius = 100.0f;
    Camera_AccumulateDistanceScaledShake(&shake, centre, &out);
    Test_Check(near(out.x, 7.0f) && out.y == 6.0f && out.z == 7.0f, "the centre shakes by the whole amplitude");

    Test_Check(Camera_ViewState(-1) == nullptr && Camera_ViewState(COM_SEAT_MAX) == nullptr &&
                   Camera_ViewState(INT_MIN) == nullptr && Camera_ViewState(INT_MAX) == nullptr,
               "no view state outside the seats");
    Test_Check(Camera_HudProjection(&camera, -1) == nullptr && Camera_HudProjection(&camera, 3) == nullptr &&
                   Camera_HudProjection(&camera, 0) == nullptr && Camera_HudProjection(nullptr, 0) == nullptr,
               "no HUD projection was built");
}

static void check_projection(void)
{
    static GameplayCamera camera;
    const s32 width = g_hudReferenceViewportWidth, height = g_hudReferenceViewportHeight;

    camera.viewProjection[0] = camera.viewProjection[5] = camera.viewProjection[10] = camera.viewProjection[15] = 1.0f;
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
        g_hudReferenceViewportWidth = sizes[i].width;
        g_hudReferenceViewportHeight = sizes[i].height;
        const float right = (float)sizes[i].width, bottom = (float)sizes[i].height;
        CVector3 top_left = {-1.0f, 1.0f, 0.0f}, bottom_right = {1.0f, -1.0f, 0.0f};
        float x, y;
        Gsky_ProjectToScreen(&camera, &top_left, &x, &y);
        Test_Check(x == 0.0f && y == 0.0f, "the upper left corner of clip space");
        Gsky_ProjectToScreen(&camera, &bottom_right, &x, &y);
        Test_Check(x == right && y == bottom, "the lower right corner is the whole size");
    }
    g_hudReferenceViewportWidth = 0;
    g_hudReferenceViewportHeight = 0;
    CVector3 point = {1e18f, -1e18f, 0.0f};
    float x = 1.0f, y = 1.0f;
    Gsky_ProjectToScreen(&camera, &point, &x, &y);
    Test_Check(x == 0.0f && y == 0.0f, "an empty view projects to its origin");
    g_hudReferenceViewportWidth = width;
    g_hudReferenceViewportHeight = height;
}

static int flares(const GameplayCamera *camera, float x, float y, float intensity, int special)
{
    s_flares = 0;
    Sky_DrawLensFlare(camera, x, y, intensity, special, 0);
    return s_flares;
}

static void check_lens_flare(void)
{
    static GameplayCamera camera;
    const s32 width = g_hudReferenceViewportWidth, height = g_hudReferenceViewportHeight;

    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
        g_hudReferenceViewportWidth = sizes[i].width;
        g_hudReferenceViewportHeight = sizes[i].height;
        const int half_width = sizes[i].width / 2, half_height = sizes[i].height / 2;
        const float cx = (float)half_width, cy = (float)half_height;
        for (int special = 0; special <= 1; special++) {
            const int near_centre = flares(&camera, cx + 1.0f, cy, 1.0f, special);
            Test_Check(near_centre == 7, "a source beside the centre draws every sprite");
            Test_Check(flares(&camera, 1e9f, 1e9f, 1.0f, special) == 0, "a source far outside draws none");
            Test_Check(flares(&camera, -1e30f, 1e30f, 1.0f, special) == 0, "a source at a finite extreme draws none");
            const int corner = flares(&camera, 0.0f, 0.0f, 1.0f, special);
            Test_Check(corner >= 0 && corner <= 7, "never more than seven sprites");
        }
        Test_Check(flares(&camera, cx + 1.0f, cy, 0.0f, 0) == 0, "no intensity draws nothing");
        camera.monochrome = 1;
        Test_Check(flares(&camera, cx + 1.0f, cy, 1.0f, 0) == 0, "a grey view draws no flare");
        camera.monochrome = 0;
    }
    g_hudReferenceViewportWidth = width;
    g_hudReferenceViewportHeight = height;
}

static RibbonWorld world;

static void check_ribbon_pools(void)
{
    for (u32 buffer = 0; buffer < 2; buffer++) {
        g_lightingBufferIndex = buffer;
        Fx_ResetRibbonVertexPool(&world.vertexPool);
        Test_Check(Fx_AllocateRibbonVertices(&world.vertexPool, INT32_MAX) == nullptr &&
                       Fx_AllocateRibbonVertices(&world.vertexPool, INT32_MIN) == nullptr,
                   "an extreme row is refused");
        Vtx *first = world.vertexPool.vertices[buffer];
        Test_Check(Fx_AllocateRibbonVertices(&world.vertexPool, 0) == first && world.vertexPool.remaining == VERTICES,
                   "an empty row takes nothing");
        Test_Check(Fx_AllocateRibbonVertices(&world.vertexPool, VERTICES) == first && world.vertexPool.remaining == 0,
                   "one row fills this frame's buffer");
        Test_Check(Fx_AllocateRibbonVertices(&world.vertexPool, 0) == first + VERTICES &&
                       Fx_AllocateRibbonVertices(&world.vertexPool, 1) == nullptr,
                   "a full buffer holds only nothing");
    }
    g_lightingBufferIndex = 0;

    static RibbonWorld empty;
    static struct ItemMenuRenderNode ribbon;
    Test_Check(Fx_AllocateRibbonSegment(&empty, &ribbon) == nullptr && Fx_AllocateRibbonSegment(&empty, nullptr) == nullptr,
               "an empty segment pool gives nothing");
}

/* A floor through the middle of the box asked for, that looks up. */
static bool floor_ground(const float low[3], const float high[3], MoTechLevelMesh *out) {
    static MoTechVec3 corners[4];
    static uint32_t indices[6] = {0, 1, 2, 0, 2, 3};
    static uint16_t surfaces[2];
    const float y = 0.5f * (low[1] + high[1]);
    corners[0] = motech_vec3(low[0], y, low[2]);
    corners[1] = motech_vec3(low[0], y, high[2]);
    corners[2] = motech_vec3(high[0], y, high[2]);
    corners[3] = motech_vec3(high[0], y, low[2]);
    *out = (MoTechLevelMesh){corners, indices, surfaces, 4, 2};
    return true;
}

static const float ink[4] = {0.0f, 0.0f, 0.0f, 0.8f};

/* Lays a mark on the floor at a place. */
static void place_mark(float x, float y, float z)
{
    g_particleQuadDisplayListState = 0;
    Test_Check(Fx_SpawnImpactMark(&world, (CVector3){x, y, z}, (CVector3){0.0f, 1.0f, 0.0f}, R_DECAL_BULLET, ink),
               "a mark");
}

static void check_particle_bounds(void)
{
    Fx_DrawBoundedParticleQuads(nullptr);
    memset(&world, 0, sizeof world);
    Hud_InitializeWorldActorPools(&world);
    R_Decals_Reset(floor_ground);
    s_marks = 0;
    Fx_DrawBoundedParticleQuads(&world);
    Test_Check(s_marks == 0 && world.recordList.count == MARKS, "an empty effect world draws nothing");

    g_cameraVolumeBounds.min = (CVector3){-64.0f, -32.0f, -16.0f};
    g_cameraVolumeBounds.max = (CVector3){64.0f, 32.0f, 16.0f};
    place_mark(-64.0f, -32.0f, -16.0f);
    place_mark(0.0f, 0.0f, 0.0f);
    place_mark(63.5f, 31.5f, 15.5f);
    place_mark(64.0f, 0.0f, 0.0f);
    place_mark(0.0f, 32.0f, 0.0f);
    place_mark(0.0f, 0.0f, 16.0f);
    place_mark(-64.5f, 0.0f, 0.0f);
    place_mark(0.0f, -32.5f, 0.0f);
    place_mark(0.0f, 0.0f, -16.5f);
    Fx_DrawBoundedParticleQuads(&world);
    Test_Check(s_marks == 3, "the lower bound is inside the volume and the upper bound outside");

    s_marks = 0;
    g_cameraVolumeBounds.min = (CVector3){-128.0f, -64.0f, -32.0f};
    g_cameraVolumeBounds.max = (CVector3){128.0f, 64.0f, 32.0f};
    Fx_DrawBoundedParticleQuads(&world);
    Test_Check(s_marks == 9, "a mark out of view comes back with it");
}

/**
 * Runs the camera and effect edge checks.
 *
 * @return 0 when every check holds.
 */
int main(void)
{
    check_cull();
    check_fov();
    check_matrices();
    check_fades_and_shake();
    check_projection();
    check_lens_flare();
    check_ribbon_pools();
    check_particle_bounds();
    puts("fx_and_camera_edges: ok");
    return 0;
}
