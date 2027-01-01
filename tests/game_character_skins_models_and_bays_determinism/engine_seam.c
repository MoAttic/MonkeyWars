/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file engine_seam.c
 * @brief The renderer, the screens, the world, the heap and the profiles under the character units,
 * all faked.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/GAME_FAIL.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "assets/pack_model.h"
#include "engine_seam.h"
#include "motech/status.h"
#include "renderer/r_model.h"
#include "ui/preview_bay.h"
#include "ui/screens/match_heads.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/results_screens.h"
#include "ui/screens/select_state.h"
#include "ui/ui_screen.h"

SeamInput g_seam;
SeamPose g_seamPose[SEAM_PLAYERS];
int g_seamScreenTop;
int g_seamMode;
uint32_t g_seamUnlocked;

static uint64_t s_digest = 14695981039346656037ull;
static uint32_t s_random;
/** The roster model number the last preview asked the world for. */

/* FNV-1a over words of eight bytes, the last one padded with zeros: the frames mix megabytes. */
void Seam_Mix(const void *bytes, size_t size) {
    const unsigned char *at = bytes;
    while (size > 0) {
        const size_t take = size < sizeof(uint64_t) ? size : sizeof(uint64_t);
        uint64_t word = 0;
        memcpy(&word, at, take);
        s_digest = (s_digest ^ word) * 1099511628211ull;
        s_digest ^= s_digest >> 29u;
        at += take;
        size -= take;
    }
}

void Seam_MixInt(int64_t value) {
    Seam_Mix(&value, sizeof value);
}

void Seam_MixFloat(float value) {
    Seam_Mix(&value, sizeof value);
}

uint64_t Seam_Digest(void) {
    return s_digest;
}

/* ---- the statics the game units read
 * ----------------------------------------------------------------------------- */

int32_t g_hudReferenceViewportWidth;
int32_t g_hudReferenceViewportHeight;
float g_frameElapsedTime;

/** Names the objects of the world: one the previews never ask for, then the busts, which share an id. */
static void name_objects(void) {
    static union {
        struct SceneModelIdTable table;
        unsigned char bytes[sizeof(struct SceneModelIdTable) + SEAM_BUSTS * sizeof(u16)];
    } models;
    memset(&models, 0, sizeof models);
    models.table.count = SEAM_BUSTS;
    for (int i = 0; i < SEAM_BUSTS; i++) {
        models.table.entries[i] = i == 0 ? 76 : 75;
    }
    g_world.modelIds = (void *)&models.table;
}

void Seam_Start(const SeamInput *input) {
    g_seam = *input;
    s_digest = 14695981039346656037ull;
    s_random = input->seed;
    memset(g_seamPose, 0, sizeof g_seamPose);
    g_seamScreenTop = -1;
    g_seamMode = -1;
    g_seamUnlocked = UINT32_MAX;

    memset(&g_gameSettings, input->fill, sizeof g_gameSettings);
    memset(g_localPlayerProfiles, input->fill, sizeof g_localPlayerProfiles);
    memset(&g_gameSession, input->fill, sizeof g_gameSession);
    memset(&g_world, input->fill, sizeof g_world);
    memset(g_menuModelFillColor, input->fill, sizeof g_menuModelFillColor);
    g_menuModelFillEnabled = 0;
    g_characterSelectionMenu = nullptr;
    g_equipmentAndResultsScreen = nullptr;
    g_hudReferenceViewportWidth = 320;
    g_hudReferenceViewportHeight = 240;
    g_geometryFogEffectEnabled = 0;
    g_gameLoopFrameCount = 0;
    g_frameElapsedTime = 0.0f;
    g_lightingBufferIndex = 0;

    GameplayCamera *view = &g_gameSession.players->rendering;
    for (int i = 0; i < 16; i++) {
        const float diagonal = i % 5 == 0 ? 1.0f : 0.0f;
        view->viewOrient[i] = diagonal;
        view->viewProjection[i] = diagonal;
    }
    view->viewWidth = (float)input->width;
    view->viewHeight = (float)input->height;
    g_world.indexedDirectory = nullptr;
    g_world.indexedBank = 0;
    name_objects();
}

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    abort();
}

/* ---- the screens
 * -------------------------------------------------------------------------------------------------
 */

int UI_ScreenTop(int layer) {
    return layer == UI_LAYER_MENU ? g_seamScreenTop : -1;
}

/** No bay waits for a fighter: the matches of this test have no packs. */
UI_SelectState *UI_SelectStateGet(void) {
    static UI_SelectState state;
    return &state;
}

int UI_ScreenRefresh(int owner) {
    (void)fprintf(stderr, "page %d was built again with no bay that waits\n", owner);
    abort();
}

/** Four bays in fractions of the target, two above two. */
int UI_SelectViewportRect(int node_id, float target_w, float target_h, MwuiRect *out) {
    const int player = node_id - UI_SELECT_ID_CHARACTER_VIEW;
    const float x = target_w * (player % 2 ? 0.6537f : 0.1729f);
    const float y = target_h * (player / 2 ? 0.5815f : 0.0556f);
    *out = (MwuiRect){x, y, x + target_w * 0.1729f, y + target_h * 0.3704f};
    return MOTECH_OK;
}

/** Each fighter has its bay. */
bool UI_SelectSeatOnShow(int seat) {
    (void)seat;
    return true;
}

/** Every built frame here is one of the cartridge. */
bool Game_AuthoredFrameDue(void) {
    return true;
}

/** No case here seats a bot of a match, so no level is asked for. */
bool Join_PlaysTier(s32 id, s32 tier) {
    (void)id;
    (void)tier;
    return false;
}
int Join_SeatBot(s32, s32, s32, s32) {
    return MOTECH_ERR_INVALID;
}

/** The picture of the model of the mode: the whole target. */
int UI_MatchHeadPicture(float target_w, float target_h, MwuiRect *out) {
    *out = (MwuiRect){0.0f, 0.0f, target_w, target_h};
    return MOTECH_OK;
}

/** The picture of the head of the options: the whole target. */
int UI_MatchBayHeadPicture(float target_w, float target_h, MwuiRect *out) {
    return UI_MatchHeadPicture(target_w, target_h, out);
}

/** The picture of the emblem of a Gauntlet: the whole target. */
int UI_MatchEmblemPicture(float target_w, float target_h, MwuiRect *out) {
    return UI_MatchHeadPicture(target_w, target_h, out);
}

/** No emblem fades in here. */
float UI_MatchEmblemShare(void) {
    return 0.0f;
}

MoTechVfs *Geometry_ModelsVfs(void) {
    return nullptr;
}

bool Geometry_ModelHeld(uint32_t key) {
    (void)key;
    return false;
}

R_ModelHandle R_ModelRegister(const struct Pack_Model *model) {
    (void)model;
    return (R_ModelHandle){0};
}

void Geometry_ModelAdopt(uint32_t key, R_ModelHandle handle, struct Pack_Model *model) {
    (void)key;
    (void)handle;
    (void)model;
}

void Geometry_QueueKey(uint32_t key, const void *matrix, int segment, const void *lights, struct LitModel *lit,
                       int32_t variation, bool level, uint64_t caster, uint32_t bake) {
    (void)key;
    (void)matrix;
    (void)segment;
    (void)lights;
    (void)lit;
    (void)variation;
    (void)level;
    (void)caster;
    (void)bake;
}

/** The picture of the loadout items: the middle half of the target. */
MwuiCells UI_SelectBagCells(int item) {
    const int row = item / 3;
    return (MwuiCells){(float)(34 * (item - 3 * row)), (float)(34 * row), 34, 34};
}
int UI_SelectItemPicture(float target_w, float target_h, MwuiRect *out) {
    *out = (MwuiRect){target_w * 0.25f, target_h * 0.25f, target_w * 0.75f, target_h * 0.75f};
    return MOTECH_OK;
}

/** No trial has finished. */
const TrialOutcome *Achieve_TrialOutcome(void) {
    static const TrialOutcome none = {.reward = -1};
    return &none;
}

/** The picture of the trial reward, which no case here draws. */
int UI_ResultsModelPicture(float target_w, float target_h, MwuiRect *out) {
    *out = (MwuiRect){0.0f, 0.0f, target_w, target_h};
    return MOTECH_OK;
}

/** A console page over the whole target. */
MwuiRect mwui_square_box(MwuiRect page, const MwuiWiden *widen, MwuiCells cells, MwuiHold hold) {
    (void)widen;
    (void)cells;
    (void)hold;
    return page;
}

void Hud_TargetSize(uint32_t *width, uint32_t *height) {
    *width = g_seam.width;
    *height = g_seam.height;
}

void Hud_Fill(float x0, float y0, float x1, float y1, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    Seam_MixFloat(x0);
    Seam_MixFloat(y0);
    Seam_MixFloat(x1);
    Seam_MixFloat(y1);
    const uint8_t color[4] = {r, g, b, a};
    Seam_Mix(color, sizeof color);
}

void Hud_DepthClear(void) {
    Seam_MixInt('D');
}

void G_FrontendSetModeOne(int mode) {
    g_seamMode = mode;
}

s32 Selection_DestroyCharacterSelectionMenu(void);
s32 Selection_DestroyCharacterSelectionMenu(void) {
    g_characterSelectionMenu = nullptr;
    return 0;
}

/* No engine runs, so every option the character page reads is off. */
void *Sys_Engine(void);
void *Sys_Engine(void) {
    return nullptr;
}

void *motech_engine_cvars(void *engine);
void *motech_engine_cvars(void *engine) {
    (void)engine;
    return nullptr;
}

int Sys_CvarInt(const void *registry, const char *name, int *value);
int Sys_CvarInt(const void *registry, const char *name, int *value) {
    (void)registry;
    (void)name;
    *value = 0;
    return MOTECH_OK;
}

int UI_ScreenOpen(int owner) {
    g_seamScreenTop = owner;
    return MOTECH_OK;
}

int G_MenuOpenMatchOptions(void) {
    return MOTECH_OK;
}
void G_TeamsTake(const uint32_t *teams, uint32_t people, uint32_t count) {
    (void)teams;
    (void)people;
    (void)count;
}
int UI_ScreenClose(int owner) {
    (void)owner;
    g_seamScreenTop = -1;
    return MOTECH_OK;
}

/** The page is the whole target. */
MwuiRect mwui_page_box(MwuiRect page, MwuiCells cells) {
    const float cell_w = (page.x1 - page.x0) / (float)MWUI_PAGE_COLUMNS;
    const float cell_h = (page.y1 - page.y0) / (float)MWUI_PAGE_ROWS;
    return (MwuiRect){page.x0 + cells.x * cell_w, page.y0 + cells.y * cell_h,
                      page.x0 + (cells.x + cells.w) * cell_w,
                      page.y0 + (cells.y + cells.h) * cell_h};
}

MatchState *Match_StateGet(void) {
    static MatchState match;
    return &match;
}

/* ---- the profiles, the bits and the random stream
 * ---------------------------------------------------------------- */

s32 Player_TestAchievementFlag7(void *profile, s32 character);
s32 Player_TestAchievementFlag7(void *profile, s32 character) {
    (void)profile;
    return (s32)((g_seamUnlocked >> (unsigned)character) & 1u);
}

s32 Player_HasProfileUnlockFlag(u8 *profile, s32 index);
s32 Player_HasProfileUnlockFlag(u8 *profile, s32 index) {
    (void)profile;
    (void)index;
    return 0;
}

s32 Defs_TestBit(void *bits, s32 index);
s32 Defs_TestBit(void *bits, s32 index) {
    return (s32)(((unsigned)((const u8 *)bits)[index / 8] >> (unsigned)(index % 8)) & 1u);
}

void Defs_SetBitValue(u8 *bits, s32 index, s32 value);
void Defs_SetBitValue(u8 *bits, s32 index, s32 value) {
    const unsigned mask = 1u << (unsigned)(index % 8);
    bits[index / 8] =
        (u8)(value ? (unsigned)bits[index / 8] | mask : (unsigned)bits[index / 8] & ~mask);
}

s32 Graphu64_NextRandom(void);
s32 Graphu64_NextRandom(void) {
    s_random = s_random * 1664525u + 1013904223u;
    return (s32)(s_random >> 8u);
}

/* ---- the heap and the world
 * -------------------------------------------------------------------------------------- */

void *Cache_AllocateMemory(s32 size) {
    void *block = malloc((size_t)size);
    if (block == nullptr) {
        abort();
    }
    memset(block, g_seam.fill, (size_t)size);
    return block;
}

void Cache_FreeMemory(void *allocation) {
    free(allocation);
}

static s32 s_wanted; /* the bust asked for last */

void *Scene_FindActorDefinition(void *world, s32 kind, s32 character);
void *Scene_FindActorDefinition(void *world, s32 kind, s32 character) {
    /* A preview copies the whole definition, whose first part is the model with its weapons. */
    static union {
        PreviewActorDefinition whole;
        struct Model model;
    } definition;
    struct Model *model = &definition.model;
    (void)world;
    Seam_MixInt(kind);
    Seam_MixInt(character);
    if (kind == 9) { /* the bust of a character */
        memset(&definition, 0, sizeof definition);
        s_wanted = character;
        return &definition;
    }
    /* A playable character: eight weapon model ids that follow from its number. Numbers past 18 are
     * not in the world. */
    if (character < 0 || character > 18) {
        return nullptr;
    }
    memset(&definition, 0, sizeof definition);
    for (int slot = 0; slot < 8; slot++) {
        model->slots[slot] = slot % 4 == 3 ? 0 : 1219 + (character * 3 + slot * 5) % 22;
    }
    return model;
}

s32 Scene_FindModelIdIndex(struct Shared_World *world, s32 id);
s32 Scene_FindModelIdIndex(struct Shared_World *world, s32 id) {
    (void)world;
    return id % 89 + 1;
}

s32 GetDirectoryEntry(void *directory, s32 bank, s32 index);
s32 GetDirectoryEntry(void *directory, s32 bank, s32 index) {
    (void)directory;
    (void)bank;
    return index;
}

static s32 s_entry;

/* Only the key is read: the other arguments of the loader stay unnamed. */
void *Cache_RequestResource(s32, u32 key, u32, u32, u32, uintptr_t, void *, const char *, u32);
void *Cache_RequestResource(s32, u32 key, u32, u32, u32, uintptr_t, void *, const char *, u32) {
    static void *resource;
    static unsigned char bytes[64];
    s_entry = (s32)key;
    resource = bytes;
    return (void *)&resource;
}

s32 LocatePackSection(void *pack, s32 offset, s32 section, s32 *size);
s32 LocatePackSection(void *pack, s32 offset, s32 section, s32 *size) {
    (void)pack;
    (void)section;
    *size = 30;
    return offset;
}

void *GetPackSection(void *pack, s32 section);
void *GetPackSection(void *pack, s32 section) {
    static u16 header[15];
    (void)pack;
    (void)section;
    memset(header, 0, sizeof header);
    header[14] = (u16)s_entry;
    return header;
}

/** Of the objects of the busts only one is of the wanted character: object 1 + (number - 911) % 5. */
void *Scene_GetActorDefinition(void *world, s32 index);
void *Scene_GetActorDefinition(void *world, s32 index) {
    static ActorDefinitionHeader definition;
    (void)world;
    memset(&definition, 0, sizeof definition);
    definition.kind = 9;
    definition.character = (s16)(index == 1 + (s_wanted - 911) % (SEAM_BUSTS - 1) ? s_wanted : 0);
    return &definition;
}

void Cache_UnlockResource(void *cache, void *node);
void Cache_UnlockResource(void *cache, void *node) {
    (void)cache;
    (void)node;
}

s32 Scene_GetIndexedModelResource(void *world, s32 model);
s32 Scene_GetIndexedModelResource(void *world, s32 model) {
    (void)world;
    return model + 1000;
}

s32 Cache_GetResourceActivityState(void) {
    return 1;
}

void Cache_SetResourceActivityState(unsigned int state) {
    (void)state;
}

/* ---- the actors and the renderer
 * --------------------------------------------------------------------------------- */

void Gobjinst_LoadModel(void *actor, void *directory, s32 bank, s32 extra);
void Gobjinst_LoadModel(void *actor, void *directory, s32 bank, s32 extra) {
    (void)actor;
    (void)directory;
    (void)bank;
    Seam_MixInt(extra);
}

void Gobjinst_InitializeActor(void *actor, s32 model, s32 kind, s32 unused, void *info, s32 effect,
                              void *owner, f32 heading, CVector3 position, s32 flags,
                              CVector3 scale, CVector3 extra);
void Gobjinst_InitializeActor(void *actor, s32 model, s32 kind, s32 unused, void *info, s32 effect,
                              void *owner, f32 heading, CVector3 position, s32 flags,
                              CVector3 scale, CVector3 extra) {
    LevelActor *draw = actor;
    (void)unused;
    (void)info;
    (void)owner;
    (void)extra;
    draw->flags = 0;
    draw->currentTrack.blending = 1;
    draw->type = (u16)kind;
    draw->modelIndex = 0;
    memset(&draw->transform, 0, sizeof draw->transform);
    Seam_MixInt(model);
    Seam_MixInt(kind);
    Seam_MixInt(effect);
    Seam_MixInt(flags);
    Seam_MixFloat(heading);
    Seam_Mix(&position, sizeof position);
    Seam_Mix(&scale, sizeof scale);
}

void Gobjinst_DispatchActorTypeUpdate(char *actor);
void Gobjinst_DispatchActorTypeUpdate(char *actor) {
    (void)actor;
}

void Gobjinst_RotatePoseMatrixBuffers(void *actor);
void Gobjinst_RotatePoseMatrixBuffers(void *actor) {
    (void)actor;
}

/** The seat whose portrait is being drawn. */
static int drawn_seat(void) {
    extern R_ModelState g_selectPreviewState;
    const int seat = (int)g_selectPreviewState.owner - 1;
    if (seat < 0 || seat >= SEAM_PLAYERS) {
        abort();
    }
    return seat;
}

void Gobjinst_UpdateActorRootDisplacement(LevelActor *actor, f32 frameStep);
void Gobjinst_UpdateActorRootDisplacement(LevelActor *actor, f32 frameStep) {
    SeamPose *pose = &g_seamPose[drawn_seat()];
    pose->advanced += frameStep;
    pose->updates++;
    Seam_MixFloat(frameStep);
    Seam_MixInt(actor->flags);
}

/** The seam holds no points of a model, so every bust has one shape, on the line of its bay. */
bool Preview_Measure(ModelPreview *self, const PreviewBay *bay) {
    const f32 axis = 0.5f * (bay->panel.x0 + bay->panel.x1), panel = bay->panel.x1 - bay->panel.x0;
    Seam_MixFloat(axis);
    Seam_MixFloat(panel);
    self->shape = (PreviewShape){.top = 0.1f, .chin = 0.2f, .floor = 0.5f, .middle = axis, .width = 0.5f * panel,
                                  .left = axis - panel, .right = axis + panel};
    self->measured = true;
    return true;
}

void Gobjinst_DrawVisibleCachedActor(void *actor, void *view);
void Gobjinst_DrawVisibleCachedActor(void *actor, void *view) {
    const LevelActor *draw = actor;
    (void)view;
    g_seamPose[drawn_seat()].draws++;
    Seam_MixFloat(draw->yaw);
    Seam_MixInt(draw->type);
    Seam_MixInt(draw->modelIndex);
    Seam_Mix(&draw->position0, sizeof draw->position0);
    Seam_Mix(&draw->transform, sizeof draw->transform);
}

int R_ViewSet(int player, const float projection[16], const float modelview[16]) {
    Seam_MixInt(player);
    Seam_Mix(projection, 16 * sizeof projection[0]);
    Seam_Mix(modelview, 16 * sizeof modelview[0]);
    return MOTECH_OK;
}

void Combine_ConfigurePrimitiveRenderFlags(s32 flags);
void Combine_ConfigurePrimitiveRenderFlags(s32 flags) {
    Seam_MixInt(flags);
}

void Geometry_InitializeModelRenderState(void);
void Geometry_InitializeModelRenderState(void) {}

void Geometry_BeginModelBatch(void);
void Geometry_BeginModelBatch(void) {}

void Geometry_PreviewOwner(const void *owner);
void Geometry_PreviewOwner(const void *owner) {
    (void)owner;
}

void Geometry_FlushModelBatch(void);
void Geometry_FlushModelBatch(void) {}

void Geometry_QueueDirectModel(s32 model, void *matrix, void *lights, s32 textures, s32 variation);
void Geometry_QueueDirectModel(s32 model, void *matrix, void *lights, s32 textures, s32 variation) {
    (void)matrix;
    (void)lights;
    Seam_MixInt(model);
    Seam_MixInt(textures);
    Seam_MixInt(variation);
}

/** A model of two points. */
const struct Pack_Model *Geometry_DirectModel(s32 model);
const struct Pack_Model *Geometry_DirectModel(s32 model) {
    static R_Vertex corner[] = {{.position = {300.0f, -200.0f, 500.0f}}, {.position = {-100.0f, 400.0f, -600.0f}}};
    static const Pack_Model shape = {.vertices = corner, .vertex_count = sizeof corner / sizeof corner[0]};
    Seam_MixInt(model);
    return &shape;
}

void UI_SceneModelBound(int layer, const UI_ModelBound *model) {
    Seam_MixInt(layer);
    Seam_MixInt(model != nullptr ? model->id : 0);
    if (model != nullptr) {
        Seam_Mix(&model->box, sizeof model->box);
    }
}

void Graphu64_ConvertMatrixToFixed(const float *matrix, void *out);
void Graphu64_ConvertMatrixToFixed(const float *matrix, void *out) {
    (void)out;
    Seam_Mix(matrix, 16 * sizeof matrix[0]);
}
