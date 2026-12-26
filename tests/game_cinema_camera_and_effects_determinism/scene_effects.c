/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Rumble sources that decay and are recycled, the session screen fade, the camera tint and fog
 * blend, the fade and flash starters and the screen message queue with its expiry. */
#include "../test_text.h"
#include "CAMERA/CAMERA.H"
#include "CAMERA/FADE_AND_COLOR_BLEND_VIEWS.H"
#include "COMMON/ACTORRECAT5E0.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/SCREEN_SUBSTITUTION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/WORLD.H"
#include "RENDER/ACTOR_LIST_AND_RANDOM_CURVE.H"
#include "RENDER/RUMBLE.H"
#include "SYSTEM/LIST.H"
#include "TYPES.H"
#include "determinism.h"
#include <stddef.h>
#include <stdio.h>

extern void Rumble_InitPoolNodes(void *pool, void *nodes, s32 count);
extern RumbleEffectNode *Rumble_AllocatePoolNode(RumbleNodePoolView *pool, Clip *key,
                                                 CVector3 position, f32 value0, f32 value1,
                                                 RumbleEffectNode **owner);
extern void Rumble_RecycleFinishedEffectNodes(void *pool);
extern void Rumble_FreeAllPoolNodes(void *pool);
u32 g_gameLoopFrameCount;

extern void UpdateFadeTransition(GameSession *session);
extern void DrawSessionFade(struct GameSession *session);
extern void Gsky_StartFade(GameplayCamera *camera, s32 mode, s32 start, s32 end, s32 step, s32 red,
                           s32 green, s32 blue);
extern void Gsky_StartFadeModeOne(struct GameplayCamera *camera);
extern int Gsky_StartFadeModeTwo(struct GameplayCamera *camera);
extern void Gsky_ResetFadeState(void *camera);
extern f32 Rumble_GetSpatialEffectLevel(RumbleNodePoolView *pool, CVector3 position);

float g_sessionFadeAlphaScale = 255.0f;
float k_cameraFadeResetValue[2] = {1.0f, 0.0f};
ScalarFloatView g_controllerEffectTimeAdvanceScale = {1.0f};
ScalarFloatView g_controllerEffectTimeRetreatScale = {1.0f};
ScalarFloatView g_controllerEffectRandomRangeScale = {1.0f / 255.0f};
char *g_screenMessageSubstitutionReplacement;
ScreenMessageSubstitutionSource g_screenMessageSubstitutionSource;

float g_cameraMessageResolutionScale = 0.6f, g_cameraMessageHorizontalOffsetScale = 0.5f;
float g_cameraMessageDropScale = 18.0f, g_cameraMessageVerticalOffsetScale = 0.8f;
float g_cameraMessageLargeTextScale = 0.8f, g_cameraMessageSmallTextScale = 0.5f;
float g_cameraMessageDefaultScale = 0.6f, g_cameraMessageFadeInAngleScale = 0.006159986f;
float g_cameraMessageFullAlpha = 1.0f, g_cameraMessageFadeOutAngleScale = 0.012319972f;
float g_cameraMessageFadeOutPhase = 1.0f, g_cameraMessageFadeOutAmplitude = 0.33333334f;
float g_cameraMessageLineOffsetScale = 9.0f;
s32 g_frontendCurrentVideoModeIndex;

static SampledCurve s_envelope;
static RandomCurve s_flicker;
static ColorBlendRecord s_blend[2];

void *Scene_GetEffectCurveRecord(Shared_World *world, s32 index) {
    (void)world;
    return index == 0 ? (void *)&s_envelope : (void *)&s_flicker;
}

void OnScreen_LoadTextTileModeTwo(void) {}

void Onscrn_DrawTextF(void *text, f32 x, f32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX,
                      f32 scaleY) {
    const f32 at[4] = {x, y, scaleX, scaleY};
    const s32 style[3] = {alpha, centred, shadow};
    digest_bytes(g_seamDigest, text, strcspn(text, "\n"));
    DIGEST(g_seamDigest, at);
    DIGEST(g_seamDigest, style);
    g_seamCalls++;
}

void DrawColorRectangle(void *unused, s8 *color, s32 left, s32 top, s32 right, s32 bottom) {
    (void)unused;
    const s32 rect[4] = {left, top, right, bottom};
    digest_bytes(g_seamDigest, color, 4);
    DIGEST(g_seamDigest, rect);
    g_seamCalls++;
}

enum { NODES = 4, SOURCES = 6, MESSAGES = 8 };

static RumbleNodePoolView s_pool;
static RumbleEffectNode s_nodes[NODES];
static Shared_MenuContext s_sequence;

static void rumble(Run run, uint64_t *hash) {
    for (int i = 0; i < 16; i++)
        s_envelope.samples[i] = (unsigned char)(255 - i * (run.variant ? 11 : 16));
    s_envelope.type = 0;
    s_envelope.length = 1.0f;
    s_flicker = (RandomCurve){.type = 1, .period = 0.1f, .minimum = 64, .maximum = 255};
    memset(&s_pool, run.poison, sizeof s_pool);
    memset(s_nodes, run.poison, sizeof s_nodes);
    Rumble_InitPoolNodes(&s_pool, s_nodes, NODES);

    Clip decaying = {.mode = 0, .frames = 0};
    Clip flickering = {.mode = 1, .frames = 0};
    RumbleEffectNode *owner[SOURCES] = {0};
    int allocated = 0;
    for (int i = 0; i < SOURCES; i++) {
        const CVector3 at = {(float)i * 30.0f, 0.0f, 0.0f};
        allocated += Rumble_AllocatePoolNode(&s_pool, i % 2 != 0 ? &flickering : &decaying, at,
                                             400.0f, 0.3f, &owner[i]) != nullptr;
    }
    Test_Check(allocated == NODES && !owner[NODES], "a full pool refuses the next impulse");

    const CVector3 listener = {10.0f, 5.0f, 0.0f};
    float peak = 0.0f;
    for (int tick = 0; tick < run.hz * 2; tick++) {
        const float level = Rumble_GetSpatialEffectLevel(&s_pool, listener);
        Test_Check(level >= 0.0f && level <= 1.0f, "the level stays in range");
        peak = level > peak ? level : peak;
        digest_float(hash, level);
        Rumble_RecycleFinishedEffectNodes(&s_pool);
        digest_int(hash, s_pool.active.count);
        for (int i = 0; i < SOURCES; i++)
            digest_int(hash, owner[i] != nullptr);
    }
    Test_Check(peak > 0.0f, "the sources are felt");
    Rumble_FreeAllPoolNodes(&s_pool);
    Test_Check(s_pool.active.count == 0 && s_pool.free.count == NODES,
               "every node returns to the pool");
}

static void session_fade(Run run, uint64_t *hash) {
    GameSession *session = &g_gameSession;
    session->phase = 2;
    session->timer = 1.0f;
    session->fastFade = (u8)run.variant;
    session->mode = 13;
    int frames = 0;
    while (session->phase != 0 && frames < run.hz * 60) {
        g_frameElapsedTime = UNITS_PER_SECOND / (float)run.hz;
        UpdateFadeTransition(session);
        DrawSessionFade(session);
        digest_float(hash, session->timer);
        digest_int(hash, session->phase);
        digest_int(hash, session->mode);
        frames++;
    }
    Test_Check(session->phase == 0 && session->mode == 20 && session->previousMode == 13,
               "the screen fades out, changes mode and fades back");
}

static void camera_tint(Run run, uint64_t *hash) {
    static GameplayCamera camera;
    static PackTable sections;
    static struct {
        unsigned char header[8];
        ColorBlendRecord record;
    } fallback;
    memset(&camera, run.poison, sizeof camera);
    memset(s_blend, 0, sizeof s_blend);
    for (int i = 0; i < 2; i++) {
        ColorBlendRecord *record = &s_blend[i];
        for (int c = 0; c < 4; c++) {
            record->color[c] = (u8)(40 + i * 90 + c * 10 + run.variant);
            record->heldColor[c] = (u8)(200 - c);
        }
        record->n = 100u + (u32)i * 700u;
        record->a = 1000.0f + (float)i * 500.0f;
        record->b = 60.0f + (float)i * 5.0f;
        record->period = 1.0f;
    }
    fallback.record = s_blend[1];
    sections = (PackTable){.count = 1, .item = {&fallback}};
    g_world.modelSections = &sections;
    g_world.mode = 1;
    g_gameSession.menu[0].m_ActiveList.head = nullptr;
    camera.floorPoly = nullptr;
    camera.lastKey = -1;
    camera.blendTime = 0.0f;
    memset(camera.color, 0, sizeof camera.color);
    memset(camera.secondaryColor, 0, sizeof camera.secondaryColor);
    camera.fogNear = camera.previousFogNear = 0;
    camera.farPlane = camera.previousFarPlane = 500.0f;
    camera.verticalFieldOfView = camera.previousFieldOfView = 45.0f;
    camera.zoomBlend = run.variant ? 0.5f : 0.0f;
    g_frameElapsedTime = UNITS_PER_SECOND / (float)run.hz;
    for (int frame = 0; frame < run.hz; frame++) {
        g_gameLoopFrameCount = frame + 1;
        Camera_BlendEnvironmentColors(&camera);
        DIGEST(hash, camera.color);
        digest_int(hash, camera.fogNear);
        digest_float(hash, camera.farPlane);
        digest_float(hash, camera.verticalFieldOfView);
        digest_float(hash, camera.blendTime);
        Camera_AnimateViewColorsAndLight(&camera);
        DIGEST(hash, camera.color);
        DIGEST(hash, camera.secondaryColor);
        DIGEST(hash, g_playerModelLighting[0].ambient);
        DIGEST(hash, g_playerModelLighting[0].diffuse);
        DIGEST(hash, g_playerModelLighting[0].direction);
        camera.blendTime = (float)frame / (float)run.hz;
    }

    Gsky_StartFade(&camera, 1 + run.variant, 0, 255, 8, 0x80, 0xFF, 3);
    digest_int(hash, camera.fadeMode);
    digest_int(hash, camera.fadeStart);
    digest_int(hash, camera.fadeEnd);
    digest_int(hash, camera.fadeStep);
    digest_int(hash, camera.fadeState);
    digest_int(hash, camera.fadeRed);
    digest_int(hash, camera.fadeGreen);
    digest_int(hash, camera.fadeBlue);
    digest_int(hash, camera.fadeCounter);
    digest_int(hash, camera.fadeEnabled);
    Gsky_ResetFadeState(&camera);
    digest_int(hash, camera.fadeParameterMode);
    digest_float(hash, camera.fadeScalarOne);
    Gsky_StartFadeModeOne(&camera);
    digest_int(hash, camera.fadeParameterMode);
    Test_Check(Gsky_StartFadeModeTwo(&camera) == 2 && camera.fadeParameterState == 0,
               "the flash restarts");
    digest_int(hash, camera.fadeParameterMode);
}

uint64_t scene_effects(Run run) {
    uint64_t hash = UINT64_C(0xCBF29CE484222325);
    g_seamDigest = &hash;
    memset(&s_sequence, run.poison, sizeof s_sequence);
    s_sequence.active = 0;
    g_cinemaSequenceState = &s_sequence;
    g_gameSettings.counters.transitionActive = 0;
    rumble(run, &hash);
    session_fade(run, &hash);
    camera_tint(run, &hash);
    return hash;
}

uint64_t scene_messages(Run run) {
    uint64_t hash = UINT64_C(0xCBF29CE484222325);
    static CCameraText texts[MESSAGES];
    static GameplayCamera camera;
    static char first[64], second[64];
    struct ScreenMessageOwner *owner = &g_gameSession.players[0];
    g_seamDigest = &hash;
    memset(texts, run.poison, sizeof texts);
    memset(&camera, run.poison, sizeof camera);
    memset(&s_sequence, run.poison, sizeof s_sequence);
    s_sequence.active = 0;
    g_cinemaSequenceState = &s_sequence;
    Test_Text(first, sizeof first, "FRAG %d\nDOUBLE KILL\n\nLAST LINE", run.variant);
    Test_Text(second, sizeof second, "PICKED UP ARMOUR %d", run.variant);
    List_InitializeIntrusive(&owner->activeMessages, offsetof(CCameraText, prev),
                             offsetof(CCameraText, next));
    List_InitializeIntrusive(&camera.objects, offsetof(CCameraText, prev),
                             offsetof(CCameraText, next));
    for (int i = 0; i < MESSAGES; i++)
        List_AppendIntrusive(&owner->activeMessages, &texts[i]);
    camera.viewLeft = 0.0f;
    camera.viewTop = 0.0f;
    camera.viewWidth = 320.0f + (float)run.variant * 99.0f;
    camera.viewHeight = 240.0f;
    g_frameElapsedTime = UNITS_PER_SECOND / (float)run.hz;

    Camera_PostScreenMessage(owner, &camera, (u8 *)first);
    Test_Check(camera.objects.count == 3, "each line that holds text takes one message");

    /* The first draw retires on the display time of each line. */
    int frames = 0;
    while (camera.objects.count != 0 && frames < run.hz * 60) {
        Camera_DrawAndAdvanceMessages(owner, &camera);
        for (CCameraText *text = camera.objects.head; text; text = text->next) {
            digest_int(&hash, text->kind);
            digest_int(&hash, text->m_nAlpha);
            digest_float(&hash, text->alpha);
        }
        frames++;
    }
    Test_Check(camera.objects.count == 0 && owner->activeMessages.count == MESSAGES,
               "every message expires");
    digest_int(&hash, frames);

    /* A message posted over a running sequence waits until the earlier one has faded out. */
    Camera_PostScreenMessage(owner, &camera, (u8 *)first);
    s_sequence.active = 1;
    Camera_PostScreenMessage(owner, &camera, (u8 *)second);
    s_sequence.active = 0;
    Test_Check(camera.objects.count == 4, "the queued message joins the list");
    for (int frame = 0; frame < run.hz * 3; frame++) {
        Camera_UpdateScreenMessages(owner, &camera);
        digest_int(&hash, camera.objects.count);
        for (CCameraText *text = camera.objects.head; text; text = text->next) {
            digest_int(&hash, text->kind);
            digest_int(&hash, text->m_nAlpha);
            digest_float(&hash, text->m_ModeTime);
            digest_float(&hash, text->y);
        }
    }
    Test_Check(camera.objects.count == 1 && ((CCameraText *)camera.objects.head)->kind == 3,
               "the older lines go and the waiting one is shown");
    return hash;
}
