/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The glue of a pack character over a fake rig: a two joint "scout" whose nose looks along +z, as pack models do. */
#include <math.h>
#include <stdarg.h>
#include <string.h>

#include "TYPES.H"
#include "CAMERA/CAMERA_LENS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/FIGHTER_FALLEN.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/PREVIEW_STAGE.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "WEAPONS/WEAPON_RACK.H"
#include "assets/pack_attack.h"
#include "assets/pack_cast.h"
#include "assets/pack_fighter.h"
#include "assets/pack_gibs.h"
#include "audio/s_events.h"
#include "fighter/fighter_pose.h"
#include "qcommon/com_seat.h"
#include "renderer/r_model.h"
#include "ui/preview_bay.h"
#include "fake_jobs.h"
#include "test_check.h"

enum { JOINTS = 2, DEATH_CUE = 70001 };

Shared_World g_world;
GameSession g_gameSession;
/* As in the game: the limits of a crouched player, then those of one who stands. */
struct Tuning g_playerGroundMovementParameters = {.speedLimit = 10.0f, .strafeLimitOrBoostDecay = 12.0f};
struct Tuning g_playerJumpMovementParameters = {.speedLimit = 20.0f, .strafeLimitOrBoostDecay = 25.0f};
float g_playerWalkingCrouchReleaseThreshold = 5.0f;
float k_playerSwimmingVerticalMotionScale = 1.5f; /* as in the game */
int g_fragTagModelId = 999;
uint32_t g_gameFrameCounter = 100;
uint32_t g_gameLoopFrameCount = 100;
double g_tickSeconds = 1.0 / 30.0;
WeaponRecord *g_weaponInfoByType[WEAPON_COUNT];

struct FighterRig {
    int unused;
};
struct FighterPose {
    MoTechPose joints[JOINTS];
};
static struct FighterRig s_rig;
static struct FighterPose s_pose;
static FighterInput s_input;
static float s_passed; /* the seconds of the last step of a pose */
static int s_sounds;
static CVector3 s_heard;
static const void *s_speaker; /* the player whose own sound it is */
enum { CAST = 40 }; /* more characters than looks are kept loaded */
static bool s_held[CAST];
static bool s_shown[CAST]; /* the models of the bays that are held */
enum { STAR = 7 };         /* the place in the cast of the one with a model for its bay */
static const uint32_t BAY_KEY = GEOMETRY_PACK_KEY + 0x100000u + PACK_CHARACTER_FIRST;
static Pack_Character s_cast[CAST];
static int s_broken = -1; /* the place in the cast of a character that does not load */
static int s_tries;       /* how often it was tried */

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    exit(EXIT_FAILURE);
}
int Fighter_Number(const struct Shared_PlayerSettingsRecord *record) {
    return PACK_CHARACTER_FIRST + record->look - 1;
}
const Pack_Character *Pack_CastByNumber(int number) {
    return number >= PACK_CHARACTER_FIRST && number < PACK_CHARACTER_FIRST + CAST ? &s_cast[number - PACK_CHARACTER_FIRST]
                                                                                  : NULL;
}
void Pack_CastHide(int number, const char *why) {
    Test_Check(number == PACK_CHARACTER_FIRST + s_broken && strcmp(why, "torn") == 0, "the broken one is hidden with the reason");
    s_cast[s_broken].hidden = true;
}
int Pack_FighterLoad(const MoTechVfs *vfs, const Pack_Character *character, Pack_Fighter *out, char *why, size_t capacity) {
    (void)vfs;
    if (s_broken >= 0 && character == &s_cast[s_broken]) {
        s_tries++;
        Test_Check(snprintf(why, capacity, "torn") > 0, "the reason fits");
        *out = (Pack_Fighter){0};
        return MOTECH_ERR_FORMAT;
    }
    static R_Vertex top = {.position = {0, 2.0432f, 0}}; /* a feather over the head */
    static R_Vertex crest = {.position = {0, 3.0f, 0}};
    *out = (Pack_Fighter){.joint_count = JOINTS, .model = {.bone_count = JOINTS, .vertices = &top, .vertex_count = 1}};
    if (character == &s_cast[STAR])
        out->preview_model = (Pack_Model){.bone_count = JOINTS, .vertices = &crest, .vertex_count = 1};
    return MOTECH_OK;
}
void Pack_FighterFree(Pack_Fighter *fighter) {
    *fighter = (Pack_Fighter){0};
}
MoTechVfs *Geometry_ModelsVfs(void) {
    return NULL;
}
static int s_models; /* models registered with the renderer and not given back */
R_ModelHandle R_ModelRegister(const Pack_Model *model) {
    Test_Check(model != NULL, "a model is registered");
    return (R_ModelHandle)++s_models;
}
void R_ModelRelease(R_ModelHandle model) {
    Test_Check(model != R_MODEL_INVALID, "a registered model is given back");
    s_models--;
}
/* Where a key is noted: among the models of the matches or among those of the bays. */
static bool *held_at(uint32_t key) {
    const bool bay = key >= BAY_KEY;
    const uint32_t place = key - (bay ? BAY_KEY : GEOMETRY_PACK_KEY + PACK_CHARACTER_FIRST);
    Test_Check(place < CAST && (!bay || place == STAR), "a key is that of a look, and only one look has a model for its bay");
    return bay ? &s_shown[place] : &s_held[place];
}
void Geometry_ModelAdopt(uint32_t key, R_ModelHandle handle, struct Pack_Model *model) {
    Test_Check(handle != R_MODEL_INVALID, "the worker registered the model");
    Test_Check(!*held_at(key) && model != NULL, "the look takes its own model key");
    *held_at(key) = true;
}
bool Geometry_ModelHeld(uint32_t key) {
    return *held_at(key);
}
void Geometry_ModelDrop(uint32_t key) {
    s_models -= *held_at(key);
    *held_at(key) = false;
}
void Geometry_ModelBlockWrite(void *pack, uint32_t key) {
    memcpy(pack, &key, sizeof key);
}
static int s_pieces; /* pieces of rigs built */
static int s_rigs;   /* rigs begun and not destroyed */
static int s_clips;  /* clips of the rig begun last */
static uint64_t s_clock, s_piece_ns; /* the time, and what one piece takes of it */
uint64_t Sys_Nanoseconds(void) {
    return s_clock;
}
int FighterRig_Begin(const MoTechAnimationApi *api, const Pack_Fighter *source, FighterRig **out, char *why, size_t capacity) {
    (void)api, (void)why, (void)capacity;
    Test_Check(s_jobs.run == NULL, "the plugin is the game thread's: no worker builds a rig");
    Test_Check(source->model.bone_count == JOINTS, "the rig begins before the renderer takes the model");
    *out = &s_rig;
    s_clock += s_piece_ns;
    s_pieces++;
    s_rigs++;
    s_clips = 0;
    return MOTECH_OK;
}
int FighterRig_AddClip(FighterRig *rig, Pack_ClipId id, char *why, size_t capacity) {
    (void)why, (void)capacity;
    Test_Check(rig == &s_rig && (int)id == s_clips, "clip after clip");
    s_clock += s_piece_ns;
    s_clips++;
    s_pieces++;
    return MOTECH_OK;
}
void FighterRig_Destroy(FighterRig *rig) {
    s_rigs -= rig != NULL;
}
int FighterPose_Create(const FighterRig *rig, FighterPose **out) {
    (void)rig;
    s_pose.joints[0] = (MoTechPose){{0, 0, 0}, {0, 0, 0, 1}};
    s_pose.joints[1] = (MoTechPose){{0, 1.8432f, 0.1f}, {0, 0, 0, 1}};
    *out = &s_pose;
    return MOTECH_OK;
}
void FighterPose_Destroy(FighterPose *pose) {
    (void)pose;
}
void FighterPose_Reset(FighterPose *pose) {
    (void)pose;
}
int FighterPose_Step(FighterPose *pose, const FighterInput *input, float seconds) {
    (void)pose;
    s_input = *input;
    s_passed = seconds;
    return MOTECH_OK;
}
const MoTechPose *FighterPose_Joints(const FighterPose *pose) {
    return pose->joints;
}
const MoTechPose *FighterPose_Before(const FighterPose *pose) {
    return pose->joints;
}
int FighterRig_Death(const FighterRig *rig, float seconds, MoTechPose *places, size_t joint_count) {
    (void)rig, (void)seconds;
    memset(places, 0, joint_count * sizeof *places);
    return MOTECH_OK;
}
void FighterRig_Skin(const FighterRig *rig, const MoTechPose *joints, float (*out)[16]) {
    (void)rig;
    for (int j = 0; j < JOINTS; ++j) {
        memset(out[j], 0, sizeof out[j]);
        out[j][0] = out[j][5] = out[j][10] = out[j][15] = 1.0f;
        memcpy(&out[j][12], &joints[j].position, sizeof joints[j].position);
    }
}
static float s_fist;
float FighterPose_Fist(const FighterPose *pose) {
    (void)pose;
    return s_fist;
}
static MoTechQuat s_aim = {0, 0, 0, 1};
void FighterRig_Tag(const FighterRig *rig, const MoTechPose *joints, Pack_TagId tag, MoTechPose *out) {
    (void)rig, (void)joints;
    *out = (MoTechPose){{0, 1.2f, 0}, {0, 0, 0, 1}}; /* the chest */
    if (tag == PACK_TAG_WEAPON)
        *out = (MoTechPose){{0.3f, 1.2f, 0.5f}, s_aim};
    if (tag == PACK_TAG_HEAD)
        out->position = (MoTechVec3){0, 1.8432f, 0.1f}; /* the nose, the second joint */
}
/* The bodies of the dead are elsewhere. This one counts what they are told. */
static int s_left, s_dropped;
void Fighter_FallenBind(const MoTechPhysicsApi *api) {
    (void)api;
}
void Fighter_FallenLeave(SharedPlayer *player) {
    (void)player;
    s_left++;
}
void Fighter_FallenDropLook(int number) {
    (void)number;
    s_dropped++;
}
uint32_t S_PackCue(const char *pack, S_CueOwner kind, const char *owner, const char *cue) {
    (void)pack, (void)kind, (void)owner;
    return strcmp(cue, "death") == 0 ? DEATH_CUE : 0;
}
uint32_t G_SoundShot(uint32_t cue, CVector3 position, intptr_t owner, const void *shooter) {
    (void)cue, (void)owner;
    s_sounds++;
    s_heard = position;
    s_speaker = shooter;
    return 1;
}
/* The fake record of a matrix is its sixteen floats. */
void GraphU64_PackFixedMatrix(float *source, void *record) {
    memcpy(record, source, 16 * sizeof *source);
}
void Graphu64_UnpackFixedMatrix(float *matrix, void *record) {
    memcpy(matrix, record, 16 * sizeof *matrix);
}

/* ---- the bay of the menu: the real lens, a camera that looks along -z and a renderer that keeps what it is given ---- */

int g_geometryFogEffectEnabled = 1;
R_ModelState g_selectPreviewState;
PreviewBay g_selectPreviewBay;

/** Opens a bay of the menu and shows a pack character in it, as the select pages do. */
static bool fit(float w, float h, MwuiRect cells, MwuiRect bay) {
    const MoTechViewportSize target = {(uint32_t)w, (uint32_t)h};
    return PreviewBay_Open(target, bay, cells, &g_selectPreviewBay) == MOTECH_OK &&
           PreviewBay_Show(&g_selectPreviewBay, &(PreviewSubject){.aside = 0.0f}) == MOTECH_OK;
}

static Shared_ParticleLighting s_light;
static const void *s_owner;
/* The panels of the cartridge, in cells of the menu grid. */
MenuScissorRect g_menuPlayerScissorRects[4] = {{18, 15, 52, 94}, {232, 15, 267, 94}, {18, 128, 52, 206}, {232, 128, 267, 206}};
CharacterRosterRow g_frontendKeyEntries[17];
static float s_view[16];
static const float (*s_drawn)[16];
static uint32_t s_drawn_key; /* of the model that the last bay drew */

s32 Fighter_RosterRow(s32 number) {
    return number;
}
void Fighter_Seat(Shared_PlayerSettingsRecord *record, int number) {
    record->character = (s8)number;
    record->look = 0;
}
static int s_named; /* how often a seat took the name of its character */
void Random_NameSeat(Shared_PlayerSettingsRecord *player) {
    Test_Check(player->look == 0 && player->character == FIGHTER_BODY_CHARACTER, "the base character is named, not the pack character");
    ++s_named;
}
void Graphu64_TransformPoint(void *matrix, void *inputPoint, void *transformedPoint) {
    (void)matrix; /* the camera of the menu looks along -z */
    memcpy(transformedPoint, inputPoint, sizeof(CVector3));
}
int R_ViewSet(int player, const float projection[16], const float modelview[16]) {
    (void)player, (void)modelview;
    memcpy(s_view, projection, sizeof s_view);
    return MOTECH_OK;
}
void Combine_ConfigurePrimitiveRenderFlags(s32 flags) {
    (void)flags;
}
void Geometry_InitializeModelRenderState(void) {
}
void Geometry_DrawModelResource(void **resource, void *matrix, s32 segment, void *lights, struct LitModel *lit, s32 variation) {
    (void)segment, (void)lit, (void)variation;
    memcpy(&s_drawn_key, ((const CacheResourceNode *)resource)->data, sizeof s_drawn_key);
    Test_Check(lights == &s_light, "a portrait takes the light of a bay");
    Test_Check(s_owner != NULL, "the poses of a portrait have an owner");
    s_drawn = matrix;
}
Shared_ParticleLighting *Preview_BayLight(void) {
    return &s_light;
}
void Geometry_PreviewOwner(const void *owner) {
    s_owner = owner;
}

/* A point of the drawn model in pixels of the target, with its distance from the camera in depth. */
static void pixel_of(const float *at, float width, float height, float *x, float *y, float *depth) {
    float clip[4];
    for (int k = 0; k < 4; k++)
        clip[k] = s_view[k] * at[0] + s_view[4 + k] * at[1] + s_view[8 + k] * at[2] + s_view[12 + k];
    *x = (clip[0] / clip[3] + 1.0f) * 0.5f * width;
    *y = (1.0f - clip[1] / clip[3]) * 0.5f * height;
    *depth = clip[3];
}

/* Draws the first character into every bay and checks that the bay shows it from its feather down to its chest. A fighter
 * placed by the scale of a cartridge portrait stood under its bay, which cut all of it away. */
static void check_bays(void) {
    static const float sizes[][2] = {{1920, 1080}, {1337, 777}, {419, 1999}, {20000, 10984}};
    static const float lenses[] = {CAMERA_MENU_FOVY, 75.0f}; /* a page with the lens of the menus and one without it */
    const float turns[4] = {160, 200, 160, 210};             /* as the roster table turns the base body */
    memcpy(g_frontendKeyEntries[FIGHTER_BODY_CHARACTER].rotationY, turns, sizeof turns);
    for (int i = 0; i < 4 * 2 * 4; i++) {
        const int seat = i % 4;
        const float w = sizes[i / 8][0], h = sizes[i / 8][1], lens = lenses[i / 4 % 2];
        const MenuScissorRect *panel = &g_menuPlayerScissorRects[seat];
        const MwuiRect cells = {(float)panel->left, (float)panel->top, (float)panel->right, (float)panel->bottom};
        const float cell = fminf(w / PREVIEW_GRID_COLUMNS, h / PREVIEW_GRID_ROWS);
        const MwuiRect bay = {cells.x0 * cell, cells.y0 * cell, cells.x1 * cell, cells.y1 * cell};
        GameplayCamera *view = &g_gameSession.players->rendering;
        view->fovY = lens;
        view->aspect = 4.0f / 3.0f;
        Camera_Perspective(view->viewProjection, NULL, lens, view->aspect, 16.0f, 7168.0f, 1.0f);
        view->viewProjection[0] = -view->viewProjection[0]; /* the game shows x mirrored */
        Test_Check(fit(w, h, cells, bay), "the bay has pixels");
        g_selectPreviewState.owner = (uint64_t)seat + 1;
        s_drawn = NULL;
        Fighter_DrawPortrait(PACK_CHARACTER_FIRST, seat, 0.0f);
        Test_Check(s_drawn != NULL && g_geometryFogEffectEnabled == 1, "the bay draws the fighter");
        const float *feet = &s_drawn[0][12], *nose = &s_drawn[1][12];
        float top[3], chest[3], waist[3], x, y, depth, feet_y, feet_depth;
        for (int k = 0; k < 3; k++) {
            top[k] = feet[k] + (nose[k] - feet[k]) * (2.0432f / 1.8432f);
            chest[k] = feet[k] + (nose[k] - feet[k]) * (1.2f / 1.6f);
            waist[k] = feet[k] + (nose[k] - feet[k]) * (0.9f / 1.6f);
        }
        pixel_of(nose, w, h, &x, &y, &depth);
        Test_Check(x > bay.x0 && x < bay.x1 && y > bay.y0 && y < 0.5f * (bay.y0 + bay.y1), "the head is in the upper half of its bay");
        Test_Check(fabsf(x - 0.5f * (bay.x0 + bay.x1)) < 0.05f * (bay.x1 - bay.x0), "and in the middle of its width");
        pixel_of(feet, w, h, &x, &feet_y, &feet_depth);
        Test_Check(feet_y > bay.y1 && depth < feet_depth, "the feet are under the bay, and the face looks out of it");
        pixel_of(top, w, h, &x, &y, &depth);
        Test_Check(y > bay.y0 && y < bay.y0 + 0.1f * (bay.y1 - bay.y0), "the feather has its room and no more");
        pixel_of(chest, w, h, &x, &y, &depth);
        Test_Check(y > 0.5f * (bay.y0 + bay.y1) && y < bay.y1, "the chest is in the lower half");
        pixel_of(waist, w, h, &x, &y, &depth);
        Test_Check(y > bay.y1, "the bay ends over the waist");
    }
}

/* What a pack adds to the crop of its character: a turn, a zoom that keeps the feather in its place, and a move. */
static void check_preview(void) {
    const float w = 1920, h = 1080, cell = h / PREVIEW_GRID_ROWS;
    const MenuScissorRect *panel = &g_menuPlayerScissorRects[0];
    const MwuiRect cells = {(float)panel->left, (float)panel->top, (float)panel->right, (float)panel->bottom};
    const MwuiRect bay = {cells.x0 * cell, cells.y0 * cell, cells.x1 * cell, cells.y1 * cell};
    GameplayCamera *view = &g_gameSession.players->rendering;
    view->fovY = CAMERA_MENU_FOVY;
    view->aspect = 4.0f / 3.0f;
    Camera_Perspective(view->viewProjection, NULL, view->fovY, view->aspect, 16.0f, 7168.0f, 1.0f);
    view->viewProjection[0] = -view->viewProjection[0];
    Test_Check(fit(w, h, cells, bay), "the bay has pixels");
    g_selectPreviewState.owner = 1;
    static const Pack_Preview shown[] = {
        {.zoom = 1}, {.zoom = 1.5f}, {.zoom = 1, .right = 0.25f, .up = 0.125f}, {.zoom = 1, .yaw = 30}};
    float nose_x[4], nose_y[4], top_y[4], face[4];
    for (int i = 0; i < 4; i++) {
        float x, y, depth, top[3], side[3];
        s_cast[0].preview = shown[i];
        Fighter_DrawPortrait(PACK_CHARACTER_FIRST, 0, 0.0f);
        const float *feet = &s_drawn[0][12], *nose = &s_drawn[1][12], *ahead = &s_drawn[0][8];
        for (int k = 0; k < 3; k++) {
            top[k] = feet[k] + s_drawn[0][4 + k] * 2.0432f + ahead[k] * 0.1f; /* over the nose */
            side[k] = nose[k] + ahead[k];                                 /* a metre before it */
        }
        pixel_of(nose, w, h, &nose_x[i], &nose_y[i], &depth);
        pixel_of(top, w, h, &x, &top_y[i], &depth);
        pixel_of(side, w, h, &face[i], &y, &depth);
        face[i] -= nose_x[i];
    }
    s_cast[0].preview = shown[0];
    /* The picture of the camera is 4:3 and as wide as the grid, so it is a little lower than the rows of the grid. */
    const float bay_w = bay.x1 - bay.x0;
    const float bay_h = (bay.y1 - bay.y0) * (0.75f * PREVIEW_GRID_COLUMNS / PREVIEW_GRID_ROWS);
    Test_Check(fabsf(top_y[1] - top_y[0]) < 1.0f && fabsf(nose_x[1] - nose_x[0]) < 1.0f, "a zoom keeps the top and the middle");
    Test_Check(fabsf((nose_y[1] - top_y[1]) / (nose_y[0] - top_y[0]) - 1.5f) < 0.02f, "and draws the fighter larger");
    Test_Check(fabsf(nose_x[2] - nose_x[0] - 0.25f * bay_w) < 1.0f, "a move to the right in shares of the width");
    Test_Check(fabsf(nose_y[0] - nose_y[2] - 0.125f * bay_h) < 1.0f, "and up in shares of the height");
    Test_Check(face[3] > face[0] && fabsf(nose_x[3] - nose_x[0]) < 1.0f, "a turn takes the face to the right, the head stays");
}

/* A look with a model of its own for the bays shows that there and the other one in a match. A look with one model shows it in both. */
static void check_shown(SharedPlayer *player) {
    static const int looks[] = {0, STAR};
    const u16 worn = player->record->look;
    float size[2];
    for (int i = 0; i < 2; i++) {
        const int number = PACK_CHARACTER_FIRST + looks[i];
        const uint32_t match = GEOMETRY_PACK_KEY + (uint32_t)number;
        FighterBody body;
        uint32_t key;
        Test_Check(Fighter_Ready(number) && s_shown[looks[i]] == (i == 1), "a look brings a model for its bay only where it has one");
        Fighter_DrawPortrait(number, 0, 0.0f);
        Test_Check(s_drawn_key == (i ? BAY_KEY + STAR : match), "the bay draws the preview model, or the one model there is");
        size[i] = s_drawn[0][5]; /* the height of a metre in the bay */
        Fighter_LeavePortrait(0);
        player->record->look = (u16)(looks[i] + 1);
        Fighter_Placed(player);
        Test_Check(Fighter_BodyOf(player, &body), "the look plays a match");
        memcpy(&key, ((const CacheResourceNode *)body.resource)->data, sizeof key);
        Test_Check(key == match, "a match draws the model of the matches");
    }
    Test_Check(size[1] < size[0], "the bay fits the crest of the preview model and not the lower crown of the other");
    /* A live reload releases every model. A look that lost only the one of its bay is read again too. */
    s_shown[STAR] = false;
    s_models--;
    Test_Check(Fighter_Ready(PACK_CHARACTER_FIRST + STAR) && s_shown[STAR], "the bay gets its model back");
    player->record->look = worn;
    Fighter_Placed(player);
}

static CVector3 on(const float m[16], float x, float y, float z) {
    return (CVector3){m[0] * x + m[4] * y + m[8] * z + m[12], m[1] * x + m[5] * y + m[9] * z + m[13],
                      m[2] * x + m[6] * y + m[10] * z + m[14]};
}

static bool close_to(CVector3 at, float x, float y, float z) {
    return fabsf(at.x - x) < 0.05f && fabsf(at.y - y) < 0.05f && fabsf(at.z - z) < 0.05f;
}

static bool same_record(const float a[16], const float b[16]) {
    for (int i = 0; i < 16; ++i) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

/* Each attack counts once with the class and the time that its weapon declares for the mode. */
static void check_attacks(SharedPlayer *player) {
    static WeaponRecord blade = {.attacks = {{PACK_ATTACK_SWING, 0.6f}, {PACK_ATTACK_STAB, 0.9f}}}, gun;
    FighterBody body;
    WeaponRecord *const before = g_weaponInfoByType[player->selectedWeapon];
    const uint32_t shots = s_input.shots;
    g_weaponInfoByType[player->selectedWeapon] = &blade;
    Fighter_Fired(player, 1);
    Test_Check(Fighter_BodyOf(player, &body) && s_input.shots == shots + 1, "an attack counts once");
    Test_Check(s_input.attack == PACK_ATTACK_SWING && s_input.attack_seconds == 0.6f, "the first mode swings");
    Fighter_Fired(player, 2);
    Test_Check(Fighter_BodyOf(player, &body) && s_input.shots == shots + 2 && s_input.attack == PACK_ATTACK_STAB &&
                   s_input.attack_seconds == 0.9f,
               "the second mode stabs");
    Test_Check(Fighter_BodyOf(player, &body) && s_input.shots == shots + 2, "and no frame counts it again");
    g_weaponInfoByType[player->selectedWeapon] = &gun;
    Fighter_Fired(player, 1);
    Test_Check(Fighter_BodyOf(player, &body) && s_input.attack == PACK_ATTACK_SHOT, "a gun kicks");
    g_weaponInfoByType[player->selectedWeapon] = before;
}

/* The gun lies in the hand of the look, whatever the arms of the base body do. */
static void check_gun(SharedPlayer *player, float base[22][16]) {
    FighterBody body;
    Test_Check(Fighter_BodyOf(player, &body), "a pack character has a gun");
    const float (*gun)[16] = body.gun;
    Test_Check(close_to(on(gun[0], -12, 0, 72), 70, 320, 250), "the grip of the gun lies at the weapon tag");
    Test_Check(same_record(gun[0], gun[21]), "every gun record is the same");
    Test_Check(close_to(on(gun[0], -12, 0, -28), 70, 320, 50), "the barrel runs along the way of the tag, at the size of the bone");
    Test_Check(close_to(on(gun[0], -12, -10, 72), 70, 340, 250), "and the gun stands upright");
    /* A flash of the base gun, 2 to the unit: 100 before its grip and 10 over it. */
    const CVector3 flash = on(base[16], -12, -10, -28);
    const CVector3 moved = Fighter_GunPlace(&player->actor, 16, flash);
    Test_Check(close_to(moved, 70, 340, 50), "a flash of the base gun comes out of the barrel in the hand");
    s_fist = 1.0f;
    Test_Check(Fighter_BodyOf(player, &body), "a weapon strikes");
    Test_Check(close_to(on(((const float (*)[16])body.gun)[0], -12, 0, -28), 70, 320 + 200 * sinf(0.78539816f), 250 - 200 * cosf(0.78539816f)),
               "a blade that swings leans up in the fist");
    s_fist = 0.0f;
    const CVector3 other = Fighter_GunPlace(&player->actor, 9, flash);
    Test_Check(close_to(other, flash.x, flash.y, flash.z), "no other bone moves");
}

static bool stands_at(const float *matrix, float x, float y, float z) {
    return fabsf(matrix[12] - x) < 0.01f && fabsf(matrix[13] - y) < 0.01f && fabsf(matrix[14] - z) < 0.01f;
}

/* The looks held loaded now. */
static int looks_held(void) {
    int held = 0;
    for (int i = 0; i < CAST; i++)
        held += s_held[i];
    return held;
}

/* The question mark walks through a cast larger than the looks kept, one fighter in each frame. No frame waits, the looks keep
 * their bound, a few of them come in anew and every fighter gets his turn. */
static bool goes(SharedPlayer *player, float along, float side) {
    FighterBody body;
    Test_Check(Fighter_BodyOf(player, &body), "a pack character has a body");
    return fabsf(s_input.along - along) < 0.001f && fabsf(s_input.side - side) < 0.001f;
}
/* 20 units of speed are 3 metres a second: 15 units of time in a second and 100 of length in a metre. */
static void check_speed(SharedPlayer *player) {
    const SharedPlayer kept = *player;
    player->movementRate = 1.0f;
    player->crouch = 0.0f;
    player->movementSpeed = 20.0f, player->sideSpeed = 0.0f;
    Test_Check(goes(player, 3.0f, 0.0f), "a run at the limit of a standing player goes at its whole speed");
    player->movementRate = 0.5f;
    Test_Check(goes(player, 1.5f, 0.0f), "a slower player steps slower");
    player->movementRate = 1.0f;
    player->movementSpeed = 0.0f, player->sideSpeed = 25.0f;
    Test_Check(goes(player, 0.0f, 3.75f), "a strafe has a limit of its own");
    player->movementSpeed = 15.0f, player->sideSpeed = -20.0f;
    Test_Check(goes(player, 2.25f, -3.0f), "both speeds together may reach the limit of the greater one");
    player->movementSpeed = 20.0f, player->sideSpeed = -20.0f;
    Test_Check(goes(player, 2.1213f, -2.1213f), "and no more than it");
    player->crouch = 6.0f;
    player->movementSpeed = -8.0f, player->sideSpeed = -8.0f;
    Test_Check(goes(player, -1.0607f, -1.0607f), "a crouched player has lower limits");
    /* The game moves a player with a side speed above 0 along (sin(yaw - pi/2), cos(yaw - pi/2)). The right hand of the body, its +x,
     * has to lie on that side, or the legs step to the left while the body goes to the right. */
    player->crouch = 0.0f;
    player->movementSpeed = 0.0f, player->sideSpeed = 20.0f;
    FighterBody body;
    Test_Check(Fighter_BodyOf(player, &body), "a pack character strafes");
    const float(*world)[16] = body.body;
    const float yaw = player->actor.yaw - 1.5707964f;
    const float right = world[0][0] * sinf(yaw) + world[0][2] * cosf(yaw);
    Test_Check(right > 0.0f && s_input.side > 0.0f, "a side speed above 0 goes to the right of the body");
    *player = kept;
}
/* Each action state a fighter moves in, with the motion bits that the collision leaves with it, asks for its own clips. The
 * bit 0x2000 is the face of water and not a ladder. */
static void check_states(SharedPlayer *player) {
    enum { FLOOR = 1, WALL = 0x100, FACE_OF_WATER = 0x2004, UNDER_WATER = 0x1000 };
    static const struct {
        s16 state;
        s32 motion;
        bool climbs, swims;
        const char *what;
    } states[] = {{2, FLOOR, false, false, "one who stands"},
                  {3, FLOOR, false, false, "one who walks"},
                  {5, 0, false, false, "one who jumps"},
                  {6, 0, false, false, "one who falls"},
                  {7, 0, false, false, "one who leaps"},
                  {8, 0, false, false, "one who lands from a leap"},
                  {9, FACE_OF_WATER, false, true, "one who treads water"},
                  {10, FACE_OF_WATER, false, true, "one who swims on top"},
                  {11, UNDER_WATER, false, true, "one who waits under water"},
                  {12, UNDER_WATER, false, true, "one who dives"},
                  {13, 0, false, true, "one who floats"},
                  {14, 0, false, true, "one who floats along"},
                  {15, WALL, true, false, "one on a ladder"},
                  {38, 0, false, false, "one who is held in the air"},
                  {38, UNDER_WATER, false, true, "one who is held under water"}};
    const SharedPlayer kept = *player;
    FighterBody body;
    for (size_t i = 0; i < sizeof states / sizeof states[0]; i++) {
        player->actionState = states[i].state;
        player->actor.motionState = states[i].motion;
        Test_Check(Fighter_BodyOf(player, &body), states[i].what);
        Test_Check(s_input.climbing == states[i].climbs && s_input.swimming == states[i].swims, states[i].what);
    }
    *player = kept;
}
/* On a ladder ahead is up. The pace of the walk slows no one there, but a step to the side goes by it. */
static void check_ladder(SharedPlayer *player) {
    const SharedPlayer kept = *player;
    player->actionState = 15;
    player->movementRate = 0.5f;
    player->movementSpeed = 20.48f, player->sideSpeed = 0.0f;
    Test_Check(goes(player, 4.608f, 0.0f), "a climb at full speed");
    player->movementSpeed = -20.48f;
    Test_Check(goes(player, -4.608f, 0.0f), "goes down as fast");
    player->movementSpeed = 0.0f, player->sideSpeed = 20.48f;
    Test_Check(goes(player, 0.0f, 1.536f), "and along the wall at the pace of the player");
    *player = kept;
}
/* A body moves at the pace of its player, so the feet stay with the steps that are heard. */
static void check_pace(SharedPlayer *player) {
    static const struct {
        uint32_t flags;
        float pace;
    } paces[] = {{0, 1.0f}, {PLAYER_FX_SLOWMO, 0.25f}, {PLAYER_FX_HASTE, 4.0f / 3.0f}};
    FighterBody body;
    for (size_t i = 0; i < sizeof paces / sizeof paces[0]; i++) {
        player->fxFlags = paces[i].flags;
        g_gameFrameCounter++;
        Test_Check(Fighter_BodyOf(player, &body), "a pack character has a body at any pace");
        Test_Check(fabsf(s_passed - paces[i].pace * (float)g_tickSeconds) < 1e-6f, "its pose passes the time of its player");
    }
    player->fxFlags = 0;
}
static void check_wheel(void) {
    enum { FRAMES = 3000, KEPT = 28, REST = 30 };
    bool seen[CAST] = {false};
    s_jobs.waited = 0;
    for (int frame = 0; frame < 3 * CAST; frame++) { /* the first laps fill the kept ones */
        g_gameLoopFrameCount++;
        (void)Fighter_WheelReady(PACK_CHARACTER_FIRST + frame % CAST);
        FakeJobs_Run();
    }
    Test_Check(looks_held() == KEPT, "as many looks as are kept come in one after another");
    s_jobs.started = 0;
    for (int frame = 0; frame < FRAMES; frame++) {
        const int at = frame * 7 % CAST;
        g_gameLoopFrameCount++;
        seen[at] = Fighter_WheelReady(PACK_CHARACTER_FIRST + at) || seen[at];
        FakeJobs_Run();
        Test_Check(looks_held() <= KEPT, "never more");
    }
    Test_Check(s_jobs.waited == 0, "no frame waits");
    Test_Check(s_jobs.started > 0 && s_jobs.started <= FRAMES / REST + 1, "a full wheel seldom reads a look");
    for (int i = 0; i < CAST; i++)
        Test_Check(seen[i] || s_cast[i].hidden, "every fighter has his turn");
}

/* The question mark gives every fighter a turn from every starting state. A state is a walk as the game draws one: its first
 * place and a step that shares no factor with the count of the cast. */
static void check_wheel_from_every_start(const MoTechAnimationApi *animation, const MoTechPhysicsApi *physics) {
    enum { FRAMES = 1500 }; /* a load for each fighter, one in 30 frames, and one lap more */
    static const int steps[] = {1, 3, 7, 9, 11, 13, 17, 19, 21, 23, 27, 29, 31, 33, 37, 39};
    const int states = CAST * (int)(sizeof steps / sizeof steps[0]);
    int skipping = 0;
    for (int state = 0; state < states; state++) {
        const int first = state % CAST, step = steps[state / CAST];
        Fighter_Shutdown();
        Fighter_Bind(animation, physics);
        bool seen[CAST] = {false};
        g_gameLoopFrameCount += 100; /* past the rest of the run before */
        for (int frame = 0; frame < FRAMES; frame++) {
            const int at = (first + frame * step) % CAST;
            g_gameLoopFrameCount++;
            seen[at] = Fighter_WheelReady(PACK_CHARACTER_FIRST + at) || seen[at];
            FakeJobs_Run();
        }
        bool skips = false;
        for (int i = 0; i < CAST; i++)
            skips = skips || (!seen[i] && !s_cast[i].hidden);
        skipping += skips;
    }
    if (skipping != 0)
        (void)fprintf(stderr, "the wheel skips a fighter from %d of %d starting states\n", skipping, states);
    Test_Check(skipping == 0, "every fighter has his turn from every starting state");
}

/* A look a worker still reads when the packs are mounted again is let go of with all it made. */
static void check_reload(void) {
    int missing = 0;
    Fighter_DropReading();
    while (s_held[missing] || s_cast[missing].hidden)
        missing++;
    const int models = s_models;
    g_gameLoopFrameCount += 100;
    Test_Check(!Fighter_WheelReady(PACK_CHARACTER_FIRST + missing) && s_jobs.run != NULL, "a worker reads a look");
    Fighter_DropReading();
    Test_Check(s_models == models && !s_held[missing] && s_jobs.run == NULL, "it is let go of");
    Fighter_DropReading();
    Test_Check(Fighter_Ready(PACK_CHARACTER_FIRST + missing), "and is read again when it is asked for");
}

int main(void) {
    static float base[22][16];
    static SharedPlayer player;
    static Shared_PlayerSettingsRecord record;
    FighterBody body;
    static const MoTechAnimationApi animation;
    static const MoTechPhysicsApi physics;
    base[16][0] = base[16][5] = base[16][10] = 2.0f;
    base[16][12] = 10, base[16][13] = 20, base[16][14] = 30;
    player.record = &record;
    player.health = 100;
    player.actor.position0 = (CVector3){100, 200, 300};
    player.actor.animationMatrices = base;
    player.movementSpeed = 5.0f;
    player.sideSpeed = 20.0f;
    for (int i = 0; i < CAST; i++)
        s_cast[i].preview.zoom = 1.0f; /* as the reader of the packs leaves it */
    Fighter_Bind(&animation, &physics);

    Test_Check(!Fighter_BodyOf(&player, &body), "a base character has no look");
    Test_Check(!Fighter_PlayCue(&player, "death") && s_sounds == 0, "a base character keeps the sounds of the game");

    record.look = 1;
    player.actor.type = 999;
    Test_Check(!Fighter_BodyOf(&player, &body), "the frag tag body is drawn as the game draws it");
    Test_Check(!Fighter_PlayCue(&player, "death") && s_sounds == 0, "the frag tag body keeps the sounds of the game");
    player.actor.type = 0;
    Fighter_Placed(&player);
    g_gameFrameCounter++;
    Test_Check(Fighter_BodyOf(&player, &body), "a pack character has a body");
    const float (*records)[16] = body.body;
    Test_Check(stands_at(records[0], 100, 200, 300), "the feet stand at position0");
    Test_Check(stands_at(records[1], 100, 384.32f, 290), "at yaw 0 the nose points to -z, 100 units in a metre");
    Test_Check(fabsf(records[1][13] - records[0][13] - 184.32f) < 0.01f, "1.8432 metres stand as tall as a base character");
    check_speed(&player);
    check_states(&player);
    check_ladder(&player);
    check_pace(&player);

    check_gun(&player, base);
    /* A quarter turn of the bone about y, as the arms of the base body swing it. */
    base[16][0] = base[16][10] = 0.0f;
    base[16][2] = -2.0f, base[16][8] = 2.0f;
    check_gun(&player, base);
    s_aim = (MoTechQuat){-sinf(0.25f), 0, 0, cosf(0.25f)}; /* the hand aims half a radian up */
    Test_Check(Fighter_BodyOf(&player, &body), "a pack character aims");
    Test_Check(close_to(on(((const float (*)[16])body.gun)[0], -12, 0, -28), 70, 320 + 200 * sinf(0.5f), 250 - 200 * cosf(0.5f)),
               "the gun aims with the hand");
    s_aim = (MoTechQuat){0, 0, 0, 1};

    Test_Check(Fighter_PlayCue(&player, "pain") && s_sounds == 0, "a cue the pack lacks is silent");
    Test_Check(!Fighter_PlayContact(&player, "splash") && s_sounds == 0, "a splash the pack lacks is that of the arena");
    Test_Check(Fighter_PlayCue(&player, "death") && s_sounds == 1 && fabsf(s_heard.y - 320) < 0.01f, "a cue at the chest");
    Test_Check(s_speaker == &player, "a cue is the player's own sound, centered for the seat that listens from it");
    Test_Check(Fighter_PlayContact(&player, "death") && s_sounds == 2, "a sound of the look takes the place of the other");
    player.weapon.behavior.state = 8;
    Test_Check(Fighter_Shoots(&player), "a gun that fires shoots");
    player.weapon.behavior.state = 0;
    Test_Check(!Fighter_Shoots(&player), "a gun at rest does not");

    check_attacks(&player);
    player.health = 60;
    g_gameFrameCounter++;
    Fighter_BodyOf(&player, &body);
    Test_Check(s_input.hurts == 1 && !s_input.dead, "lost health is a hurt");
    player.onGround = 1;
    g_gameFrameCounter++;
    Fighter_BodyOf(&player, &body);
    Test_Check(s_input.grounded, "a fighter on the ground stands");
    player.onGround = 0;
    Fighter_BodyOf(&player, &body);
    player.onGround = 1;
    player.health = 0;
    g_gameFrameCounter++;
    Fighter_BodyOf(&player, &body);
    Test_Check(s_input.dead, "a dead fighter plays its death");
    FighterDeath death;
    Test_Check(Fighter_DeathOf(&player, (CVector3){0, 200, 300}, &death), "a pack character can leave a body");
    Test_Check(fabsf(death.current[0].position.x - 1) < 0.001f && fabsf(death.previous[0].position.x) < 0.001f &&
                   fabsf(death.current[1].position.y - 3.8432f) < 0.001f,
               "it starts in world metres, with the way it went in the last frame");
    float skinned[JOINTS][16];
    Fighter_LookRecords(&death, death.current, (uint32_t (*)[16])skinned);
    Test_Check(stands_at(skinned[0], 100, 200, 300), "its records are in world units");
    Test_Check(!Fighter_ComesApart(&player), "a pack character without a gib sheet never comes apart");
    const GibSheet *sheet = &(GibSheet){0};
    Test_Check(Fighter_LookSheet(&player, &sheet) && sheet == NULL, "its look has no sheet");
    const u16 worn = record.look;
    record.look = 0;
    Test_Check(!Fighter_LookSheet(&player, &sheet), "a base character wears no look");
    Test_Check(Fighter_ComesApart(&player), "a base character does");
    record.look = worn;
    const int left = s_left;
    Fighter_Placed(&player);
    Test_Check(s_left == left + 1, "a player who comes back leaves the body behind");

    /* One seat goes through the whole cast, as a player who flicks through it. */
    player.health = 100;
    player.roundResetWordB = 0;
    for (int look = 2; look <= CAST; look++) {
        record.look = (u16)look;
        Fighter_Placed(&player);
    }
    int held = 0;
    for (int i = 0; i < CAST; i++)
        held += s_held[i];
    Test_Check(s_held[CAST - 1], "the look that is worn stays loaded");
    Test_Check(!s_held[1], "a look left long ago is dropped");
    Test_Check(held <= 28, "the loaded looks have a bound");

    /* A bay loads a look only once it rests on it, and shows a loaded one at once. */
    const int near = PACK_CHARACTER_FIRST + 1, far = PACK_CHARACTER_FIRST + 2;
    Test_Check(Fighter_PortraitReady(PACK_CHARACTER_FIRST + CAST - 1, 0), "a loaded look is ready at once");
    for (int pass = 0; pass < 20; pass++) {
        g_gameLoopFrameCount += 5;
        Test_Check(!Fighter_PortraitReady(pass % 2 ? near : far, 0), "a bay that moves on is not ready");
    }
    Test_Check(!s_held[1] && !s_held[2], "and loads nothing on the way");
    Test_Check(!Fighter_PortraitReady(far, 0), "the rest starts with the character");
    g_gameLoopFrameCount += 9;
    Test_Check(!Fighter_PortraitReady(far, 0) && !Fighter_PortraitReady(far, 1) && !s_held[2], "nine frames are too few");
    g_gameLoopFrameCount += 1;
    s_jobs.started = s_jobs.waited = 0;
    for (int frame = 0; frame < 50; frame++) {
        g_gameLoopFrameCount += 1;
        Test_Check(!Fighter_PortraitReady(far, 0) && !s_held[2], "the frames go on while a worker reads the look");
    }
    Test_Check(s_jobs.started == 1 && s_jobs.waited == 0, "which is asked for once, and nobody waits for it");
    FakeJobs_Run();
    s_pieces = 0;
    s_piece_ns = 3000000; /* a slow machine */
    for (int piece = 1; piece <= PACK_CLIP_COUNT; piece++) {
        g_gameLoopFrameCount += 1;
        Test_Check(!Fighter_PortraitReady(far, 0) && !Fighter_PortraitReady(far, 0) && s_pieces == piece,
                   "each frame builds one piece of the rig, however often it is asked");
    }
    s_piece_ns = 100000; /* a fast one builds a rig in one frame, as the question mark shows below */
    g_gameLoopFrameCount += 1;
    Test_Check(Fighter_PortraitReady(far, 0) && s_held[2] && s_clips == PACK_CLIP_COUNT, "then the bay has it, rigged whole");
    Test_Check(Fighter_PortraitReady(far, 1) && s_jobs.started == 1, "and it is ready for the other bays too");
    Fighter_LeavePortrait(0);
    Test_Check(Fighter_PortraitReady(far, 0), "a bay with no pose may be left, and the look stays loaded");

    /* A pack that is turned off hides a look that is loaded, and it comes back with no load. */
    s_cast[2].hidden = true;
    Test_Check(!Fighter_Ready(far) && !Fighter_PortraitReady(far, 0) && !Fighter_WheelReady(far), "a hidden look is not ready");
    s_cast[2].hidden = false;
    Test_Check(Fighter_Ready(far) && s_jobs.started == 1, "it is ready again at once");

    /* A character that does not load is hidden once, and its player keeps the base body. */
    s_broken = 5;
    Test_Check(!Fighter_Ready(PACK_CHARACTER_FIRST + s_broken) && s_cast[s_broken].hidden, "a broken look is not ready");
    g_gameLoopFrameCount += 20;
    Test_Check(!Fighter_PortraitReady(PACK_CHARACTER_FIRST + s_broken, 0), "a hidden character has no portrait");
    record.look = (u16)(s_broken + 1);
    Test_Check(!Fighter_BodyOf(&player, &body) && record.look == 0 && record.character == FIGHTER_BODY_CHARACTER && s_named == 1,
               "a player with a broken look is the base character, by its name too");
    record.look = (u16)(s_broken + 1);
    Fighter_Placed(&player);
    Test_Check(record.look == 0 && s_tries == 1, "a hidden character is not read again");
    Test_Check(Fighter_Ready(near), "a good look is ready");
    check_bays();
    check_preview();
    check_shown(&player); /* before the wheel, which has to give every turn whatever looks are loaded when it starts */
    check_wheel();
    check_reload();
    check_wheel_from_every_start(&animation, &physics);
    Fighter_Shutdown();
    Test_Check(s_models == 0 && s_rigs == 0, "and gives every model back to the renderer and every rig to the plugin");
    for (int i = 0; i < CAST; i++)
        Test_Check(!s_held[i] && !s_shown[i], "shutdown releases every model");
    return 0;
}
