/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The mode page accepts a press on the model of the mode, so the room it is given has to hold the model as it is drawn and may not
 * change as it turns. The model is drawn at every turn by the real unit, which hands the renderer its matrix and its projection. Each
 * corner of the model goes through both and has to land in the room.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/PREVIEW/PREVIEW.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/PREVIEW_STAGE.H"
#include "assets/pack_model.h"
#include "motech/status.h"
#include "renderer/r_model.h"
#include "ui/preview_bay.h"

#include "../test_check.h"

R_ModelState g_selectPreviewState;
PreviewBay g_selectPreviewBay;
GameSession g_gameSession;
Shared_World g_world;
s32 g_hudReferenceViewportWidth = 320;
s32 g_hudReferenceViewportHeight = 240;
extern s32 g_gameLoopFrameCount;

/** A lopsided model: long on one side of its axis, with its up along z as the cartridge has it. */
static R_Vertex s_corner[] = {{.position = {700.0f, 100.0f, -500.0f}}, {.position = {-200.0f, -300.0f, 650.0f}},
                              {.position = {100.0f, 250.0f, 100.0f}}, {.position = {-150.0f, 50.0f, -620.0f}}};
enum { CORNERS = sizeof s_corner / sizeof s_corner[0], MODEL = 7, TURNS = 72, TARGET_W = 1920, TARGET_H = 1080 };
static const Pack_Model s_model = {.vertices = s_corner, .vertex_count = CORNERS};
static bool s_absent;         /* the model is not loaded yet */
static float s_projection[16]; /* the camera of the last draw */
static float s_matrix[16];     /* the matrix of the last draw */
static int s_draws;
static const void *s_light; /* the light of the last draw */

_Noreturn void G_Fatal(const char *format, ...) {
    (void)format;
    Test_Check(false, "the preview does not stop the game");
    abort();
}

const Pack_Model *Geometry_DirectModel(s32 model);
const Pack_Model *Geometry_DirectModel(s32 model) {
    Test_Check(model == MODEL + 1000, "the model the item names is asked for");
    return s_absent ? nullptr : &s_model;
}

s32 Scene_GetIndexedModelResource(void *world, s32 model);
s32 Scene_GetIndexedModelResource(void *world, s32 model) {
    (void)world;
    return model + 1000;
}

int R_ViewSet(int player, const float projection[16], const float modelview[16]) {
    (void)player;
    (void)modelview;
    memcpy(s_projection, projection, sizeof s_projection);
    return MOTECH_OK;
}

void Graphu64_ConvertMatrixToFixed(const float *matrix, void *out);
void Graphu64_ConvertMatrixToFixed(const float *matrix, void *out) {
    (void)out;
    memcpy(s_matrix, matrix, sizeof s_matrix);
}

void Geometry_QueueDirectModel(s32 model, void *matrix, void *lights, s32 textures, s32 variation);
void Geometry_QueueDirectModel(s32 model, void *matrix, void *lights, s32 textures, s32 variation) {
    (void)model;
    (void)matrix;
    s_light = lights;
    (void)textures;
    (void)variation;
    ++s_draws;
}

struct LitModel;
void Geometry_QueueKey(uint32_t key, const void *matrix, int segment, const void *lights, struct LitModel *lit, int32_t variation,
                       bool level, uint64_t caster, uint32_t bake);
void Geometry_QueueKey(uint32_t key, const void *matrix, int segment, const void *lights, struct LitModel *lit, int32_t variation,
                       bool level, uint64_t caster, uint32_t bake) {
    (void)key;
    (void)matrix;
    (void)segment;
    (void)lights;
    (void)lit;
    (void)variation;
    (void)level;
    (void)caster;
    (void)bake;
    Test_Check(false, "no pack model is drawn here");
}

void Combine_ConfigurePrimitiveRenderFlags(s32 flags);
void Combine_ConfigurePrimitiveRenderFlags(s32 flags) {
    (void)flags;
}
void Geometry_InitializeModelRenderState(void);
void Geometry_InitializeModelRenderState(void) {}
void Geometry_BeginModelBatch(void);
void Geometry_BeginModelBatch(void) {}
void Geometry_FlushModelBatch(void);
void Geometry_FlushModelBatch(void) {}
void Geometry_PreviewOwner(const void *owner);
void Geometry_PreviewOwner(const void *owner) {
    (void)owner;
}

/** Sets a camera at the origin that looks down the negative z axis. */
static void set_camera(GameplayCamera *view) {
    static constexpr float LENS = 2.4f;
    memset(view, 0, sizeof *view);
    float *orient = view->viewOrient, *projection = view->viewProjection;
    orient[0] = orient[5] = orient[10] = orient[15] = 1.0f;
    projection[0] = LENS * 0.75f;
    projection[5] = LENS;
    projection[10] = projection[11] = -1.0f;
    projection[14] = -2.0f;
    view->viewWidth = 320.0f;
    view->viewHeight = 240.0f;
}

/** Multiplies a point by a matrix in column major order. */
static void through(const float m[16], const float in[4], float out[4]) {
    for (int i = 0; i < 4; i++) {
        out[i] = m[i] * in[0] + m[4 + i] * in[1] + m[8 + i] * in[2] + m[12 + i] * in[3];
    }
}

/** Checks the room of a model on one page. */
static void check_page(MwuiRect page, float lean) {
    static MenuModelItem item;
    item = (MenuModelItem){.scale = {0.018f, 0.018f, 0.018f}, .position = {0.0f, 13.0f, -50.0f}, .rotation = {lean, 20.0f, 0.0f},
                           .speed = {0.0f, 5.0f, 0.0f}, .model = MODEL};
    Test_Check(PreviewBay_OpenPage((MoTechViewportSize){TARGET_W, TARGET_H}, page, &g_selectPreviewBay) == MOTECH_OK, "the page opens");
    g_gameLoopFrameCount = 0;
    MwuiRect room, seen = {INFINITY, INFINITY, -INFINITY, -INFINITY};
    Test_Check(Preview_MenuModelBound(&item, &room), "a model on a page has a room");
    for (int turn = 0; turn < TURNS; turn++) {
        g_gameLoopFrameCount = turn;
        g_selectPreviewState = (R_ModelState){.preview = true};
        Preview_DrawMenuModelItem(&item);
        g_selectPreviewState = (R_ModelState){0};
        MwuiRect again;
        Test_Check(Preview_MenuModelBound(&item, &again) && memcmp(&again, &room, sizeof room) == 0, "the room stands still as the model turns");
        for (int i = 0; i < CORNERS; i++) {
            const float *at = s_corner[i].position;
            float world[4], clip[4];
            through(s_matrix, (const float[4]){at[0], at[1], at[2], 1.0f}, world);
            through(s_projection, world, clip);
            const float x = 0.5f + 0.5f * clip[0] / clip[3], y = 0.5f - 0.5f * clip[1] / clip[3];
            Test_Check(clip[3] > 0.0f && x >= room.x0 - 1e-5f && x <= room.x1 + 1e-5f && y >= room.y0 - 1e-5f && y <= room.y1 + 1e-5f,
                       "every corner is drawn in the room");
            seen = (MwuiRect){fminf(seen.x0, x), fminf(seen.y0, y), fmaxf(seen.x1, x), fmaxf(seen.y1, y)};
        }
    }
    Test_Check(room.x1 - room.x0 < 1.1f * (seen.x1 - seen.x0) && room.y1 - room.y0 < 1.35f * (seen.y1 - seen.y0),
               "and the room lies close around the model");
}

/**
 * Checks the size of a model against its corners as they are drawn: the width it sweeps about its axis, its height and its middle. It
 * grows with the scale of the item, and the place and the turn of the item change nothing.
 */
static void check_size(float scale, float y, float yaw) {
    MenuModelItem item = {.scale = {scale, scale, scale}, .position = {0.0f, y, -100.0f}, .rotation = {0.0f, yaw, 0.0f},
                          .speed = {0.0f, 5.0f, 0.0f}, .model = MODEL};
    float radius = 0.0f, low = INFINITY, high = -INFINITY, width = 0.0f, height = 0.0f,
          middle = 0.0f;
    g_gameLoopFrameCount = 11;
    Preview_DrawMenuModelItem(&item);
    for (int i = 0; i < CORNERS; i++) {
        float at[4];
        through(s_matrix, (const float[4]){s_corner[i].position[0], s_corner[i].position[1], s_corner[i].position[2], 1.0f}, at);
        radius = fmaxf(radius, hypotf(at[0], at[2] + 100.0f));
        low = fminf(low, at[1]);
        high = fmaxf(high, at[1]);
    }
    const float slack = 1e-3f * fmaxf(2.0f * radius, high - low);
    Test_Check(Preview_MenuModelSize(&item, &width, &height, &middle), "a model that is there has a size");
    Test_Check(fabsf(width - 2.0f * radius) < slack, "its width is the one it sweeps");
    Test_Check(fabsf(height - (high - low)) < slack, "and its height is its own");
    Test_Check(fabsf(middle - (0.5f * (low + high) - y)) < slack, "its middle is told from its origin");
}

/** Draws an item as a model and as the attack of a body, which differ in the light alone. */
static void check_lights(void) {
    static MenuModelItem item;
    item = (MenuModelItem){.scale = {0.3f, 0.3f, 0.3f}, .position = {0.0f, 0.0f, -100.0f}, .speed = {0.0f, 5.0f, 0.0f}, .model = MODEL};
    Preview_DrawMenuModelItem(&item);
    Test_Check(s_light == Preview_StageLight(), "a model has the light of every preview");
    float matrix[16];
    memcpy(matrix, s_matrix, sizeof matrix);
    const int draws = s_draws;
    Preview_DrawMenuAttackItem(&item);
    Test_Check(s_draws == draws + 1 && memcmp(matrix, s_matrix, sizeof matrix) == 0, "the attack of a body stands where a model does");
    Test_Check(s_light == Preview_AttackLight() && s_light != Preview_StageLight(), "under the light of an attack");
}

int main(void) {
    set_camera(&g_gameSession.players->rendering);
    static const MwuiRect pages[] = {{240, 0, 1680, 1080}, {600, 200, 1100, 575}, {-300, -200, 900, 700}};
    for (size_t i = 0; i < sizeof pages / sizeof pages[0]; i++) {
        check_page(pages[i], 0.0f);
        check_page(pages[i], 25.0f);
    }
    Test_Check(s_draws == TURNS * 2 * (int)(sizeof pages / sizeof pages[0]), "each turn is drawn");
    check_lights();

    static const float scales[] = {0.0035f, 0.1f, 0.3f};
    for (size_t i = 0; i < sizeof scales / sizeof scales[0]; i++) {
        check_size(scales[i], 28.0f, 0.0f);
        check_size(scales[i], -18.0f, 45.0f);
    }

    float width = 5.0f, height = 7.0f, middle = 6.0f;
    MwuiRect kept = {1.0f, 2.0f, 3.0f, 4.0f};
    MenuModelItem item = {.scale = {1.0f, 1.0f, 1.0f}, .position = {0.0f, 0.0f, -50.0f}, .model = -1};
    Test_Check(!Preview_MenuModelBound(&item, &kept), "an item with no model has no room");
    Test_Check(!Preview_MenuModelSize(&item, &width, &height, &middle), "and no size");
    item.model = MODEL;
    s_absent = true;
    Test_Check(!Preview_MenuModelBound(&item, &kept), "nor has a model that is not loaded");
    Test_Check(!Preview_MenuModelSize(&item, &width, &height, &middle), "which has no size either");
    s_absent = false;
    item.speed.x = 1.0f;
    Test_Check(!Preview_MenuModelBound(&item, &kept), "nor one that tips over");
    Test_Check(!Preview_MenuModelSize(&item, &width, &height, &middle) && width == 5.0f && height == 7.0f && middle == 6.0f, "whose size is left alone");
    Test_Check(kept.x0 == 1.0f && kept.y1 == 4.0f, "and a refusal leaves the box alone");
    return 0;
}
