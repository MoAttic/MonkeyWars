/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edges of the menu model previews: odd window sizes, missing models and reference sizes, outside
 * table counts and the pose step at odd tick rates. The real preview units run. The model draw, the
 * resources and the view are faked. */
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/SCENERECAT10C0.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "motech/status.h"
#include "renderer/r_model.h"
#include "test_check.h"
#include "motech/viewport.h"
#include "ui/preview_bay.h"
#include "RENDER/GEOMETRY_DRAWPARTS.H"

#include <math.h>
#include <limits.h>
#include <string.h>


extern void Preview_DrawMenuModelItem(MenuModelItem *item);
extern s32 Frontend_InitModelPreviewTransform(StateFrontendInitModelPreviewTransform *preview,
                                              s32 modelId, CVector3 first, CVector3 second);
extern void Frontend_SetPreviewRotation(MenuModelItem *object, CVector3 vector);
extern CVector3 Frontend_GetPreviewRotation(MenuModelItem *object);
extern void Frontend_SetPreviewRotationSpeed(MenuModelItem *object, CVector3 vector);
extern CVector3 Frontend_GetPreviewRotationSpeed(MenuModelItem *object);

GameSession g_gameSession;
Shared_World g_world;
R_ModelState g_selectPreviewState;
PreviewBay g_selectPreviewBay;
s32 g_hudReferenceViewportWidth;
s32 g_hudReferenceViewportHeight;
s32 g_geometryFogEffectEnabled;
s32 g_lightingBufferIndex;
s32 g_gameLoopFrameCount;
u32 g_gameFrameCounter;
int g_defaultCameraSurfaceType;
float g_frameElapsedTime;
float g_menuModelPreviewPitchSpeedScale = 1.0f;
float g_menuModelPreviewYawSpeedScale = 1.0f;
float g_menuModelPreviewRollAndRotationScales[4] = {1.0f, 1.0f, 1.0f, 1.0f};

static CVector3 drawn_scale;
static float view_scale_x;
static float stepped;
static int draws, queued, updates, pitches, render_flags;
static PreviewActorDefinition found_definition;
static const PreviewActorDefinition *find_result;

_Noreturn void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "%s\n", format);
    exit(EXIT_FAILURE);
}

int R_ViewSet(int player, const float projection[16], const float modelview[16]) {
    (void)modelview;
    Test_Check(player >= 0 && player < 4, "a preview draws in a player view");
    view_scale_x = projection[0];
    return MOTECH_OK;
}

void Combine_ConfigurePrimitiveRenderFlags(s32 flags) {
    (void)flags;
}
void Geometry_InitializeModelRenderState(void) {}
void Geometry_BeginModelBatch(void) {}
void Geometry_PreviewOwner(const void *owner);
void Geometry_PreviewOwner(const void *owner) {
    (void)owner;
}
void Geometry_FlushModelBatch(void) {}
int Cache_GetResourceActivityState(void) {
    return 0;
}
void Cache_SetResourceActivityState(unsigned int state) {
    (void)state;
}

void Graphu64_TransformPoint(void *matrix, void *input, void *output) {
    (void)matrix;
    memcpy(output, input, sizeof(CVector3));
}

void Graphu64_BuildTranslationMatrix(void *matrix, f32 x, f32 y, f32 z) {
    (void)matrix;
    (void)x;
    (void)y;
    (void)z;
}

void PitchMatrixLocal(void *matrix, f32 angle) {
    (void)matrix;
    (void)angle;
    ++pitches;
}

void YawMatrixLocal(void *matrix, f32 angle) {
    (void)matrix, (void)angle;
}
void RollMatrixLocal(void *matrix, f32 angle) {
    (void)matrix, (void)angle;
}

void ScaleMatrixLocal(void *matrix, f32 x, f32 y, f32 z) {
    (void)matrix;
    drawn_scale = (CVector3){x, y, z};
}

void SwapMatrixUpForward(void *matrix) {
    (void)matrix;
}
void Graphu64_ConvertMatrixToFixed(void *matrix, void *fixed) {
    (void)matrix, (void)fixed;
}
s32 Scene_GetIndexedModelResource(void *world, s32 model) {
    return (void)world, model;
}

/** No case here draws a pack model. */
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

void Geometry_QueueDirectModel(s32 model, void *matrices, void *lighting, s32 mode, s32 flags) {
    (void)model;
    (void)matrices;
    Test_Check(((const Shared_ParticleLighting *)lighting)->direction[1] > 0, "a page model is lit from above");
    (void)mode;
    (void)flags;
    ++queued;
}

s32 Gobjinst_RotatePoseMatrixBuffers(void *actor) {
    return (void)actor, 0;
}

s32 Gobjinst_UpdateActorRootDisplacement(void *actor, f32 frameStep) {
    (void)actor;
    stepped = frameStep;
    ++updates;
    return 0;
}

s32 Gobjinst_DrawVisibleCachedActor(void *actor, void *view) {
    (void)actor;
    (void)view;
    ++draws;
    return 0;
}

void *Scene_FindActorDefinition(void *world, s32 id, s32 kind) {
    (void)world;
    (void)id;
    (void)kind;
    return (void *)find_result;
}

void Gobjinst_InitializeActor(void *actor, s32 a, s32 b, s32 c, void *definition, s32 d, void *e,
                              f32 yaw, CVector3 at, s32 f, CVector3 position, CVector3 extra) {
    (void)actor, (void)a, (void)b, (void)c, (void)definition, (void)d, (void)e, (void)yaw;
    (void)at, (void)f, (void)position, (void)extra;
}

void Gobjinst_DispatchActorTypeUpdate(char *actor) {
    (void)actor;
}

/* The resources of the bust search: object i of the bank has the definition of character i. */
enum { OBJECTS = 4, BUST_ID = 50 };
static struct {
    u8 prefix[28];
    u16 definitionIndex;
} object_header;
static void *resource_box = &object_header;
static s32 requested, loads, loaded_index, unlocks;

s32 GetDirectoryEntry(void *directory, s32 bank, s32 index) {
    (void)directory;
    (void)bank;
    requested = index;
    return index;
}

void *Cache_RequestResource(s32 unused, u32 key, u32 source, u32 size, u32 mode, uintptr_t owner,
                            void *tag, const char *spare, u32 direct) {
    (void)unused, (void)key, (void)source, (void)size, (void)mode, (void)owner, (void)tag,
        (void)spare, (void)direct;
    return (void *)&resource_box;
}

s32 LocatePackSection(void *data, s32 offset, s32 section, s32 *size) {
    (void)data;
    (void)section;
    *size = (s32)sizeof object_header;
    return offset;
}

void *GetPackSection(void *data, s32 section) {
    (void)section;
    object_header.definitionIndex = (u16)requested;
    return data;
}

void *Scene_GetActorDefinition(void *world, int index) {
    static ActorDefinitionHeader definition;
    (void)world;
    definition.kind = 9;
    definition.character = (s16)index;
    return &definition;
}

void Cache_UnlockResource(void *unused, void *resource) {
    (void)unused;
    (void)resource;
    ++unlocks;
}

void Gobjinst_LoadModel(void *actor, void *directory, s32 bank, s32 extra) {
    (void)actor;
    (void)directory;
    (void)bank;
    (void)extra;
    loaded_index = requested;
    ++loads;
}

s32 Model_SetPreviewModel(void *preview, s32 model) {
    ((StateFrontendInitModelPreviewTransform *)preview)->modelId = model;
    return 0;
}

void Model_SetPreviewRenderFlags(struct MenuModelItem *item, s32 flags) {
    (void)item;
    render_flags = flags;
}

static void set_view(float width, float height) {
    GameplayCamera *view = &g_gameSession.players->rendering;

    view->viewWidth = width;
    view->viewHeight = height;
    view->viewProjection[0] = 1.0f;
    view->viewProjection[15] = 1.0f;
}

static const float sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
static ModelPreview preview;

static void check_missing_model(void) {
    const CVector3 one = {1.0f, 1.0f, 1.0f};

    set_view(320.0f, 240.0f);
    g_hudReferenceViewportWidth = 320;
    g_hudReferenceViewportHeight = 240;
    find_result = nullptr;
    preview.modelLoaded = 77;
    Test_Check(Preview_InitModelPreview(&preview, -1, INT_MIN, INT_MAX, 0, one, one, 1.0f, 0) ==
                       nullptr &&
                   preview.modelLoaded == 0,
               "an unknown model loads nothing");
    find_result = &found_definition;
    static const s32 bad[] = {0, -1, INT_MIN};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        g_hudReferenceViewportWidth = bad[i];
        g_hudReferenceViewportHeight = 240;
        Test_Check(Preview_InitModelPreview(&preview, 1, 0, 0, 0, one, one, 1.0f, 0) == nullptr,
                   "no reference width");
        g_hudReferenceViewportWidth = 320;
        g_hudReferenceViewportHeight = bad[i];
        Test_Check(Preview_InitModelPreview(&preview, 1, 0, 0, 0, one, one, 1.0f, 0) == nullptr,
                   "no reference height");
    }
    g_geometryFogEffectEnabled = 5;
    draws = 0;
    Preview_DrawModelPreview(&preview);
    Test_Check(draws == 0 && g_geometryFogEffectEnabled == 5, "an unloaded preview draws nothing");
}

static union {
    struct SceneModelIdTable table;
    unsigned char bytes[sizeof(struct SceneModelIdTable) + OBJECTS * sizeof(u16)];
} objects;

/** Names every object of the bank a bust. */
static void name_objects(void) {
    objects.table.count = OBJECTS;
    for (int i = 0; i < OBJECTS; ++i) {
        objects.table.entries[i] = BUST_ID;
    }
    g_world.modelIds = (void *)&objects;
}

/** Asks for the bust of a character by a model id. */
static bool find_bust(s32 id, s32 character) {
    const CVector3 one = {1.0f, 1.0f, 1.0f};
    loads = unlocks = 0;
    return Preview_InitModelPreview(&preview, 9, character, id, 0, one, one, 1.0f, 0) != nullptr;
}

/* Every bust has one model id, so its definition finds the one of a character, and no other one stands in for it. */
static void check_bust_search(void) {
    set_view(320.0f, 240.0f);
    g_hudReferenceViewportWidth = 320;
    g_hudReferenceViewportHeight = 240;
    find_result = &found_definition;
    static const s32 counts[] = {0, -1, INT_MIN};
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; ++i) {
        objects.table.count = counts[i];
        Test_Check(!find_bust(BUST_ID, 0) && loads == 0 && preview.modelLoaded == 0, "an empty bank has no bust");
    }
    objects.table.count = OBJECTS;
    Test_Check(!find_bust(INT_MAX, 0) && loads == 0 && unlocks == 0, "an unknown id asks for no resource");
    Test_Check(!find_bust(BUST_ID, OBJECTS) && loads == 0 && unlocks == OBJECTS * 2 && preview.modelLoaded == 0,
               "a character without a bust shows nobody and holds no resource");
    Test_Check(find_bust(BUST_ID, 2) && loads == 1 && loaded_index == 2 && unlocks == 6, "the search stops at the first match");
    Test_Check(preview.sub190.modelIndex == 2 && preview.sub190.type == BUST_ID, "and binds it");
}

static void check_window_sizes(void) {
    const CVector3 position = {2.0f, 4.0f, 8.0f};
    const CVector3 facing = {0.0f, 0.0f, 1.0f};

    g_hudReferenceViewportWidth = 320;
    g_hudReferenceViewportHeight = 240;
    find_result = &found_definition;
    found_definition =
        (PreviewActorDefinition){.kind = 11, .gate = 4, .flags = -1, .boundsA = 1, .boundsB = 2};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        const float w = sizes[i][0], h = sizes[i][1];
        set_view(w, h);
        const PreviewActorDefinition *copy =
            Preview_InitModelPreview(&preview, 9, 2, BUST_ID, 4, position, facing, 90.0f, -45);
        Test_Check(copy == &preview.copy4 && preview.modelLoaded == 1 && preview.actorKind == 9,
                   "the model loads");
        Test_Check(copy->kind == 0 && copy->gate == 0 && copy->flags == 0 && copy->boundsA == 0 &&
                       copy->boundsB == 0 && copy->presetFloat == 10240.0f,
                   "the copy is made inert: of kind 0, which the big head and stick cheats scale no bone of");
        Test_Check(preview.sub190.scale.x == position.x * (w / 320.0f) &&
                       preview.sub190.scale.y == position.y * (h / 240.0f) &&
                       preview.sub190.scale.z == position.z * (w / 320.0f),
                   "the scale follows the window");
        Test_Check(preview.angleDegrees == 90.0f && preview.pitchDegrees == -45,
                   "the angles round trip");
    }
}

/* The menu runs with no elapsed time, so the preview steps its own pose by the game ticks, never
 * more than four. */
static void check_tick_rates(void) {
    static const s32 hz[] = {1, 37, 984};

    g_hudReferenceViewportWidth = 320;
    g_hudReferenceViewportHeight = 240;
    set_view(419.0f, 1999.0f);
    preview.modelLoaded = 1;
    preview.pitchDegrees = 10;
    g_frameElapsedTime = 0.0f;
    for (size_t i = 0; i < sizeof hz / sizeof hz[0]; ++i) {
        g_geometryFogEffectEnabled = 1;
        g_gameFrameCounter += 100000;
        updates = draws = pitches = 0;
        Preview_DrawModelPreview(&preview);
        Test_Check(stepped >= 0.0f && stepped <= 4.0f, "a long gap is capped");
        /* one second of game ticks seen at this draw rate */
        for (s32 frame = 1; frame <= hz[i]; ++frame) {
            const u32 before = g_gameFrameCounter;
            g_gameFrameCounter += 984 / hz[i];
            Preview_DrawModelPreview(&preview);
            const s32 ticks = (s32)(g_gameFrameCounter - before);
            Test_Check(stepped == (float)(ticks > 4 ? 4 : ticks),
                       "the step is the ticks passed, at most four");
        }
        Preview_DrawModelPreview(&preview);
        Test_Check(stepped == 0.0f, "a second draw inside one tick does not advance");
        Test_Check(updates == hz[i] + 2 && draws == updates && pitches == updates,
                   "every draw poses and pitches");
        Test_Check(g_frameElapsedTime == 0.0f && g_geometryFogEffectEnabled == 1,
                   "the game state is put back");
    }
}

static void check_menu_item(void) {
    static MenuModelItem item;

    item = (MenuModelItem){.scale = {1.0f, 2.0f, 3.0f},
                           .speed = {1.0f, 1.0f, 1.0f},
                           .rotation = {1.0f, 1.0f, 1.0f},
                           .model = -1};
    g_hudReferenceViewportWidth = 320;
    g_hudReferenceViewportHeight = 240;
    g_geometryFogEffectEnabled = 9;
    queued = 0;
    Preview_DrawMenuModelItem(&item);
    Test_Check(queued == 0 && g_geometryFogEffectEnabled == 9,
               "an item with no model draws nothing");
    item.model = 4;
    g_hudReferenceViewportHeight = 0;
    Preview_DrawMenuModelItem(&item);
    g_hudReferenceViewportHeight = 240;
    g_hudReferenceViewportWidth = -320;
    Preview_DrawMenuModelItem(&item);
    Test_Check(queued == 0 && g_geometryFogEffectEnabled == 9, "no reference size draws nothing");

    g_hudReferenceViewportWidth = 320;
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        const float w = sizes[i][0], h = sizes[i][1];
        set_view(w, h);
        g_lightingBufferIndex = (s32)(i % 2);
        g_selectPreviewState.preview = i % 2 != 0;
        g_selectPreviewBay.fit = (MoTechSubViewportFit){.scale_x = 0.5f, .scale_y = 0.5f};
        Preview_DrawMenuModelItem(&item);
        Test_Check(queued == (int)i + 1, "the item draws");
        Test_Check(drawn_scale.x == w / 320.0f && drawn_scale.y == 2.0f * (h / 240.0f) &&
                       drawn_scale.z == 3.0f * (w / 320.0f),
                   "the scale follows the window");
        Test_Check(view_scale_x == (i % 2 != 0 ? 0.5f : 1.0f),
                   "a page model is fitted to its page");
        Test_Check(g_geometryFogEffectEnabled == 9, "the fog switch is put back");
    }

    /* The heads over the chains keep their size when the camera falls back from the lens of the menus to that of a player. */
    GameplayCamera *view = &g_gameSession.players->rendering;
    const float fovs[] = {43.8f, 74.4f};
    float shown[2] = {0};
    g_selectPreviewState.preview = true;
    view->aspect = 4.0f / 3.0f;
    for (int i = 0; i < 2; ++i) {
        view->fovY = fovs[i];
        view->viewProjection[0] = 1.0f / (tanf(fovs[i] * 0.0087266463f) * view->aspect);
        Preview_DrawMenuModelItem(&item);
        shown[i] = view_scale_x;
    }
    Test_Check(shown[0] > 0.0f && fabsf(shown[0] - shown[1]) < 0.005f * shown[0], "a page model keeps its size under any lens");
    view->fovY = view->aspect = 0.0f;
    g_selectPreviewState.preview = false;
}

/* Compares two three word vectors by their bits, so a negative zero differs from zero. */
static bool same_bits(const void *left, const void *right) {
    u32 a[3], b[3];

    memcpy(a, left, sizeof a);
    memcpy(b, right, sizeof b);
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
}

static void check_vectors(void) {
    static MenuModelItem item;
    static StateFrontendInitModelPreviewTransform state;
    const CVector3 a = {-0.0f, 1e38f, -1e38f};
    const CVector3 b = {3.0f, 4.0f, 5.0f};

    Frontend_SetPreviewRotation(&item, a);
    Frontend_SetPreviewRotationSpeed(&item, b);
    const CVector3 rotation = Frontend_GetPreviewRotation(&item);
    const CVector3 speed = Frontend_GetPreviewRotationSpeed(&item);
    Test_Check(same_bits(&rotation, &a) && same_bits(&speed, &b), "the vectors round trip");

    memset(&state, 0xff, sizeof state);
    render_flags = 1;
    Test_Check(Frontend_InitModelPreviewTransform(&state, INT_MIN, a, b) == INT_MIN &&
                   render_flags == 0,
               "the start returns the model id");
    Test_Check(same_bits(&state.first, &a) && same_bits(&state.second, &b),
               "both vectors are stored bit for bit");
    Test_Check(state.rotationXBits == 0 && state.rotationYBits == 0 && state.rotationZBits == 0 &&
                   state.rotationSpeedXBits == 0 && state.rotationSpeedYBits == 0 &&
                   state.rotationSpeedZBits == 0,
               "the turn starts at rest");
}

int main(void) {
    name_objects();
    check_missing_model();
    check_bust_search();
    check_window_sizes();
    check_tick_rates();
    check_menu_item();
    check_vectors();
    return 0;
}
