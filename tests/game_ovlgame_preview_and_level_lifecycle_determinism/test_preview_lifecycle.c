/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The menu previews from selection to teardown over the real units: a character and a map bay
 * through Preview_InitModelPreview and Preview_DrawModelPreview, a weapon through
 * Preview_DrawMenuModelItem, their idle timers and ready transitions. Every run starts over memory
 * filled with a byte of its own. */
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/MENU_SCREEN_SETUP.H"
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/SCENERECAT10C0.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "digest.h"
#include "preview_seam.h"
#include "renderer/r_model.h"
#include "ui/preview_bay.h"
#include "ui/preview_idle.h"
#include "ui/preview_ready.h"

extern void Preview_DrawMenuModelItem(MenuModelItem *item);
extern s32 g_hudReferenceViewportWidth, g_hudReferenceViewportHeight;
extern s32 g_geometryFogEffectEnabled, g_gameLoopFrameCount, g_lightingBufferIndex;
extern float g_frameElapsedTime;
extern uint32_t g_gameFrameCounter;

Shared_World g_world;
GameSession g_gameSession;
R_ModelState g_selectPreviewState;
PreviewBay g_selectPreviewBay;

enum {
    CHARACTERS = 3,
    MAP_KIND = 9,
    MAP_MODELS = 4,
    FRAMES = 24,
    CONFIRM_FRAME = 8,
    REOPEN_FRAME = 16
};

static Digest s_digest;
static float s_steps[FRAMES * 4];
static int s_stepCount;
static PreviewActorDefinition s_definition;
static ActorDefinitionHeader s_modelDefinitions[MAP_MODELS];
static struct {
    s32 unused, count;
    u16 entries[MAP_MODELS];
} s_modelIds = {0, MAP_MODELS, {40, 41, 42, 43}};

/* The previews keep their addresses over the runs, as the pages' records do: the idle clock knows
 * them by address. */
static ModelPreview s_subject[CHARACTERS + 1], s_scratch[PREVIEW_IDLE_SLOTS];

void Seam_NoteInt(int64_t value) {
    digest_int(&s_digest, value);
}

void Seam_NoteFloat(float value) {
    digest_float(&s_digest, value);
}

void Seam_NoteBytes(const void *bytes, size_t size) {
    digest_bytes(&s_digest, bytes, size);
}

void Test_NotePoseStep(float step) {
    Test_Check(s_stepCount < FRAMES * 4, "the step log holds every draw");
    s_steps[s_stepCount++] = step;
    digest_float(&s_digest, step);
}

/* What the engine's actor setup leaves for the draw to read. */
void Test_InitActor(void *actor) {
    LevelActor *draw = actor;

    draw->currentTrack.blending = 0;
    draw->flags = 0x40000;
    memset(draw->transform, 0, sizeof draw->transform);
}

void Test_NoteDrawnActor(const void *actor) {
    const LevelActor *draw = actor;

    digest_bytes(&s_digest, &draw->scale, sizeof draw->scale);
    digest_bytes(&s_digest, &draw->position0, sizeof draw->position0);
    digest_bytes(&s_digest, &draw->behavior.previousPosition,
                 sizeof draw->behavior.previousPosition);
    digest_float(&s_digest, draw->yaw);
    digest_int(&s_digest, draw->flags);
}

void *Test_FindActorDefinition(int32_t id, int32_t kind) {
    (void)kind;
    return id < 0 ? nullptr : &s_definition;
}

void *Test_GetModelDefinition(int index) {
    Test_Check(index >= 0 && index < MAP_MODELS, "a model info names a definition of the table");
    return &s_modelDefinitions[index];
}

void Test_SetItemModel(void *item, int32_t model) {
    ((MenuModelItem *)item)->model = model;
}

void Test_SetItemFlags(void *item, int32_t flags) {
    ((MenuModelItem *)item)->flags = flags;
}

static void reset_engine(const Case *input, unsigned char fill) {
    GameplayCamera *view = &g_gameSession.players->rendering;

    memset(&g_world, fill, sizeof g_world);
    memset(&g_gameSession, fill, sizeof g_gameSession);
    memset(&g_selectPreviewState, 0, sizeof g_selectPreviewState);
    g_selectPreviewBay.fit = (MoTechSubViewportFit){.scale_x = 1.0f, .scale_y = 1.0f};
    memset(view->viewOrient, 0, sizeof view->viewOrient);
    memset(view->viewProjection, 0, sizeof view->viewProjection);
    for (size_t i = 0; i < 4; i++) {
        view->viewOrient[i * 5u] = 1.0f;
        view->viewProjection[i * 5u] = 1.0f;
    }
    view->viewWidth = (f32)input->width * 0.5f;
    view->viewHeight = (f32)input->height;
    g_hudReferenceViewportWidth = input->width;
    g_hudReferenceViewportHeight = input->height;
    g_world.modelIds = &s_modelIds;
    g_world.indexedBank = 2;
    g_world.indexedDirectory = &s_modelIds;
    g_geometryFogEffectEnabled = 1;
    g_lightingBufferIndex = 0;
    g_frameElapsedTime = 0.0f;
}

/* Draws as many other previews as the idle clock tracks, so no run sees the ticks of the run before
 * it. */
static void forget_idle_clocks(void) {
    for (int i = 0; i < PREVIEW_IDLE_SLOTS; i++) {
        memset(&s_scratch[i], 0, sizeof s_scratch[i]);
        s_scratch[i].modelLoaded = 1;
        s_scratch[i].updatePose = 1;
        g_gameFrameCounter = 0;
        Preview_DrawModelPreview(&s_scratch[i]);
    }
}

static void digest_preview(const ModelPreview *preview) {
    digest_int(&s_digest, preview->actorKind);
    digest_bytes(&s_digest, &preview->copy4, sizeof preview->copy4);
    digest_int(&s_digest, preview->modelLoaded);
    digest_bytes(&s_digest, &preview->position, sizeof preview->position);
    digest_bytes(&s_digest, &preview->facing, sizeof preview->facing);
    digest_float(&s_digest, preview->angleDegrees);
    digest_int(&s_digest, preview->updatePose);
    digest_int(&s_digest, preview->pitchDegrees);
}

static void select_preview(ModelPreview *preview, s32 id, s32 kind, s32 model, const Case *input) {
    const CVector3 scale = {1.0f, 2.0f, 1.0f}, facing = {(f32)(input->width % 97), -3.0f, -100.0f};
    void *copy = Preview_InitModelPreview(preview, id, kind, model, 5, scale, facing,
                                          30.0f + (f32)input->rate, 10);

    Test_Check(copy == &preview->copy4 && preview->modelLoaded == 1 && preview->updatePose == 1,
               "a selection with a model loads it and animates it");
    Test_Check(preview->copy4.kind == 0 && preview->copy4.flags == 0 &&
                   preview->copy4.presetFloat == 10240.0f,
               "the copy of the definition is made ready for a menu");
    digest_preview(preview);
}

static void run_bust(ModelPreview *preview, const Case *input) {
    const int first = 1000 + input->index;

    for (int frame = 0; frame < FRAMES; frame++) {
        const int before = s_stepCount;

        if (frame == CONFIRM_FRAME) {
            Preview_SetPreviewTransformUpdate(preview, 0);
            preview->sub190.currentTrack.blending = 1;
        } else if (frame == REOPEN_FRAME) {
            Preview_SetPreviewTransformUpdate(preview, 1);
        }
        g_gameFrameCounter = first + frame * input->rate / 60;
        Preview_DrawModelPreview(preview);
        if (frame >= CONFIRM_FRAME && frame < REOPEN_FRAME) {
            Test_Check(s_stepCount == before, "a confirmed bust holds its pose");
            continue;
        }
        Test_Check(s_stepCount == before + 1, "an open bust advances its pose once a draw");
        Test_Check(s_steps[before] >= 0.0f && s_steps[before] <= PREVIEW_IDLE_STEP_MAX,
                   "a step stays inside its bounds");
        if (frame == 0) {
            Test_Check(s_steps[before] == 1.0f,
                       "a bust drawn for the first time advances one tick");
            Preview_DrawModelPreview(preview);
            Test_Check(s_steps[s_stepCount - 1] == 0.0f,
                       "a second draw inside a tick advances nothing");
        }
        Test_Check(g_frameElapsedTime == 0.0f, "the game keeps its own elapsed time");
        Test_Check(g_geometryFogEffectEnabled == 1, "the fog switch is put back");
    }
}

static void run_characters(const Case *input, unsigned char fill) {
    for (int i = 0; i < CHARACTERS; i++) {
        ModelPreview *preview = &s_subject[i];

        memset(preview, fill, sizeof *preview);
        g_selectPreviewState.preview = true;
        g_selectPreviewState.owner = i + 1;
        select_preview(preview, 3 + i, 1 + i, 20 + i, input);
        run_bust(preview, input);
    }
}

static void run_map(const Case *input, unsigned char fill) {
    ModelPreview *preview = &s_subject[CHARACTERS];
    const s32 row = input->index % MAP_MODELS, kind = 6;

    memset(preview, fill, sizeof *preview);
    memset(s_modelDefinitions, 0, sizeof s_modelDefinitions);
    s_modelDefinitions[row].character = (s16)kind;
    s_modelDefinitions[row].kind = MAP_KIND;
    g_selectPreviewState.preview = false;
    select_preview(preview, MAP_KIND, kind, 40 + row, input);
    Test_Check(preview->sub190.type == 40 + row && preview->sub190.modelIndex == row,
               "the map bay takes the model its table row names");
    Test_Check(Seam_Locks() == 0, "the selection releases every resource it locked");
    digest_int(&s_digest, preview->sub190.type);
    digest_int(&s_digest, preview->sub190.modelIndex);
    run_bust(preview, input);

    Preview_SelectPreviewModel(preview, 99, 0, kind);
    Test_Check(preview->sub190.type == 0xFFFF && Seam_Locks() == 0,
               "an id outside the table selects no model");

    /* The actor has loaded the first model of the id by then, which is somebody else. */
    s_modelDefinitions[row].character = (s16)(kind + 1);
    Test_Check(Preview_InitModelPreview(preview, MAP_KIND, kind, 40 + row, 0, preview->position,
                                        preview->facing, 0.0f, 0) == nullptr &&
                   preview->modelLoaded == 0,
               "a world without the bust of the character shows no other one");
    Test_Check(Preview_InitModelPreview(preview, -1, kind, 40, 0, preview->position,
                                        preview->facing, 0.0f, 0) == nullptr &&
                   preview->modelLoaded == 0,
               "a world without the model tears the preview down");
    const int before = s_stepCount;
    Preview_DrawModelPreview(preview);
    Test_Check(s_stepCount == before, "a preview with no model draws nothing");

    g_hudReferenceViewportWidth = 0;
    Test_Check(Preview_InitModelPreview(preview, 3, kind, 40, 0, preview->position, preview->facing,
                                        0.0f, 0) == nullptr &&
                   preview->modelLoaded == 0,
               "a view with no width places no model");
    g_hudReferenceViewportWidth = input->width;
}

static void run_weapon(const Case *input, unsigned char fill) {
    static MenuModelItem item;
    const MwuiRect panel = {20.0f, 30.0f, 140.0f, 180.0f};
    const MwuiRect bay = {0.0f, 0.0f, (f32)input->width * 0.5f, (f32)input->height * 0.5f};
    const CVector3 scale = {0.5f, 0.75f, 0.5f}, position = {4.0f, -8.0f, -100.0f},
                   speed = {1.0f, 2.0f, 3.0f}, turn = {10.0f, 20.0f, 30.0f};

    memset(&item, fill, sizeof item);
    Test_Check(PreviewBay_Open((MoTechViewportSize){(uint32_t)input->width, (uint32_t)input->height}, bay, panel,
                               &g_selectPreviewBay) == MOTECH_OK &&
                   PreviewBay_Show(&g_selectPreviewBay, &(PreviewSubject){.aside = 0.0f}) == MOTECH_OK,
               "the bay takes a fit");
    g_selectPreviewState.preview = true;
    g_selectPreviewState.owner = 1;
    for (int weapon = 1; weapon <= 3; weapon++) {
        Test_Check(
            Frontend_InitModelPreviewTransform((StateFrontendInitModelPreviewTransform *)&item,
                                               weapon, scale, position) == weapon,
            "a weapon selection keeps its model");
        Test_Check(item.speed.x == 0.0f && item.speed.y == 0.0f && item.rotation.z == 0.0f,
                   "a selection starts unturned");
        Frontend_SetPreviewRotationSpeed(&item, speed);
        Frontend_SetPreviewRotation(&item, turn);
        for (int frame = 0; frame < FRAMES; frame++) {
            g_lightingBufferIndex = frame % 2;
            g_gameFrameCounter = frame * input->rate / 60;
            Preview_DrawMenuModelItem(&item);
            digest_bytes(&s_digest, item.matrices + (size_t)g_lightingBufferIndex * 64u, 64);
        }
        Test_Check(g_geometryFogEffectEnabled == 1, "the weapon draw puts the fog switch back");
    }
    item.model = -1;
    const uint64_t before = s_digest.value;
    Preview_DrawMenuModelItem(&item);
    Test_Check(s_digest.value == before, "an empty slot queues nothing");
}

static void run_page_states(const Case *input) {
    int frames = 0;

    for (int state = 0; state <= 10; state++) {
        const int drawn = trial_preview_drawn(state);

        digest_int(&s_digest, drawn);
        digest_int(&s_digest, trial_preview_arena_due(state, frames));
        frames += drawn;
    }
    digest_int(&s_digest, frames);
    digest_int(&s_digest, input->index);
}

static uint64_t run(const Case *input, unsigned char fill) {
    s_digest = digest_start();
    reset_engine(input, fill);
    forget_idle_clocks();
    s_digest = digest_start();
    s_stepCount = 0;
    run_characters(input, fill);
    s_stepCount = 0;
    run_map(input, fill);
    run_weapon(input, fill);
    run_page_states(input);
    Test_Check(Seam_Locks() == 0, "a torn down page holds no resource");
    return s_digest.value;
}

int main(void) {
    memset(&s_definition, 0, sizeof s_definition);
    s_definition.characterWord = 12;
    digest_matrix(run, "preview_lifecycle");
    return 0;
}
