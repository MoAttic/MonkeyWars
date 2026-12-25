/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A cutscene from start to end: clock, state changes, viewport holds, keyframe camera that follows
 * its target, letterbox bands and the message block. */
#include "CINEMA/CINEMA.H"
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "TYPES.H"
#include "determinism.h"
#include <stddef.h>
#include <stdio.h>

extern void Track_UpdateTrackCamera(GameplayCamera *camera);
extern void Track_DrawLetterboxBands(void);
extern void CCinema_DrawMessages(void);
extern void Cinema_AddMessage(const char *goal);
extern f32 Cinema_GetSequenceResponse(void);
extern s32 Cinema_IsSequenceIdle(void);
extern unsigned int Cinema_GetPlaybackPauseState(void);

float g_cinemaTimeScale = 1.0f, g_cinemaTrackScalarScale = 2.0f;
float k_cinemaFadeRequestValue_de = 1.0f, k_cinemaInactiveResponse_de = 0.0f,
      k_cinemaResponseThreshold_de = 0.5f;
float g_trackSplineOutputBounds[2] = {1.0f, 0.25f};
float g_trackSmoothInterpolationConstants[2] = {3.0f, 1.0f};
float g_trackCameraScaleAndYawOffset[2] = {10.24f, 3.14159265f};
float g_cinemaHighResolutionMessageScale = 1.0f, g_cinemaLowResolutionMessageScale = 0.8f;
float g_cinemaFirstMessageScale = 1.0f, g_cinemaFollowingMessageScale = 0.75f;
struct FontStyle g_tutorialStatusBars;
void *g_cinemaSequenceState;

static int s_entered, s_started, s_closed;

void CCinema_EnterSequenceScene(void) {
    s_entered++;
}
void Cache_ReleaseResource(void *heap, void *resource) {
    (void)heap;
    (void)resource;
}
void OnScreen_SetupTextRendering(void) {}

void OnScreen_SetTextScale(f32 x, f32 y) {
    digest_float(g_seamDigest, x);
    digest_float(g_seamDigest, y);
}

void Onscrn_DrawText(void *text, s32 x, s32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX,
                     f32 scaleY) {
    digest_bytes(g_seamDigest, text, strlen(text));
    const s32 at[5] = {x, y, alpha, centred, shadow};
    const f32 scale[2] = {scaleX, scaleY};
    DIGEST(g_seamDigest, at);
    DIGEST(g_seamDigest, scale);
    g_seamCalls++;
}

static void on_start(void) {
    s_started++;
}
static void on_close(void) {
    s_closed++;
}

enum { NODES = 4, KEYS = 3 };

typedef struct {
    s32 nodeSize, count;
    SplineNode nodes[NODES];
} SplineBlob;

static SplineBlob s_eye, s_aim;
static s32 s_clipFlags[2];
static struct {
    s32 nodeSize, count;
    f32 pairs[KEYS][2];
} s_scalar;
static PackTable s_resource, s_clips, s_clip;
static Shared_MenuContext s_record;
static LevelActor s_target;
static GameplayCamera s_camera;

static void build_resource(Run run) {
    for (int i = 0; i < NODES; i++) {
        const float w = (float)i;
        const float lift = run.variant ? 3.0f : 1.0f;
        s_eye.nodes[i] = (SplineNode){.p = {w * 4.0f, lift + w, -8.0f},
                                      .d2p = {0.0f, 0.1f * w, 0.0f},
                                      .s = w * 5.0f,
                                      .w = w,
                                      .d2s = 0.0f};
        s_aim.nodes[i] = (SplineNode){.p = {w * 2.0f, 1.0f, w * 3.0f},
                                      .d2p = {0.1f, 0.0f, 0.0f},
                                      .s = w * 4.0f,
                                      .w = w,
                                      .d2s = 0.0f};
    }
    s_eye.nodeSize = s_aim.nodeSize = (s32)sizeof(SplineNode);
    s_eye.count = s_aim.count = NODES;
    s_clipFlags[0] = s_clipFlags[1] = 0;
    s_scalar.nodeSize = 8;
    s_scalar.count = KEYS;
    for (int i = 0; i < KEYS; i++) {
        s_scalar.pairs[i][0] = (float)(i + 1) * (run.variant ? 0.3f : 0.2f);
        s_scalar.pairs[i][1] = (float)i * 1.5f;
    }
    s_clip = (PackTable){.count = 3, .item = {&s_eye, &s_aim, s_clipFlags}};
    s_clips = (PackTable){.count = 1, .item = {&s_clip}};
    s_resource = (PackTable){.count = 4, .item = {&s_clips, nullptr, nullptr, &s_scalar}};
}

static void build_record(Run run) {
    memset(&s_record, run.poison, sizeof s_record);
    memset(&s_target, run.poison, sizeof s_target);
    memset(&s_camera, run.poison, sizeof s_camera);
    s_target.position0 = (CVector3){100.0f, 20.0f, -40.0f};
    s_target.yaw = run.variant ? 1.0f : 0.25f;
    s_record.owner = nullptr;
    s_record.resource = &s_resource;
    s_record.onClose = (void *)on_close;
    s_record.callback10 = (void *)on_start;
    s_record.target = &s_target;
    s_record.time = 0.0f;
    s_record.time20 = 0.0f;
    s_record.start = 0.5f;
    s_record.end = 3.0f;
    s_record.clipEnd = 3.5f;
    s_record.active = 1;
    s_record.state3C = 0;
    s_record.sequenceStarted = 1;
    s_record.initialized44 = 0;
    s_record.closed = 0;
    s_record.fadeRequested = 0;
    s_record.sequenceEndRequested = 1;
    s_record.spec.flags = 1;
    s_record.spec.aspectRatio = run.variant ? 2.35f : 1.85f;
    s_record.spec.scaleA0 = 1.5f;
    s_record.spec.settings[0] = 7;
    s_record.spec.settings[1] = 9;
    s_record.resourceDC = -1;
    s_record.response = 0.0f;
    memset(s_record.loopBounds, 0, sizeof s_record.loopBounds);
    s_record.messageCount = 0;
    g_cinemaSequenceState = &s_record;
    g_transientPlayerList = 0;
    g_gameSession.players[0].active.head = &s_camera;
}

static void digest_record(uint64_t *hash) {
    digest_float(hash, s_record.time);
    digest_float(hash, s_record.time20);
    digest_int(hash, s_record.active);
    digest_int(hash, s_record.state3C);
    digest_int(hash, s_record.fadeRequested);
    DIGEST(hash, s_record.loopBounds);
    digest_int(hash, Cinema_IsSequenceInWindow());
    digest_int(hash, Cinema_HasSequenceEnded());
    digest_int(hash, Cinema_IsSequenceFlagTwoSet());
}

uint64_t scene_cinema(Run run) {
    static const int sizes[][2] = {
        {20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}, {284, 222}};
    uint64_t hash = UINT64_C(0xCBF29CE484222325);
    g_seamDigest = &hash;
    s_entered = s_started = s_closed = 0;
    build_resource(run);
    build_record(run);
    g_frameElapsedTime = UNITS_PER_SECOND / (float)run.hz;

    Cinema_InitializeSequenceOnce(1);
    Cinema_InitializeSequenceOnce(1);
    Test_Check(s_started == 1, "the start callback runs once");
    Cinema_ResetViewport();
    Cinema_SetViewport(320, 180, 12, 34);
    Cinema_SuspendViewport();
    Cinema_SuspendViewport();
    Cinema_SetViewport(200, 100, 5, 6);
    digest_record(&hash);
    Cinema_ResumeViewport();
    Cinema_ResumeViewport();
    Test_Check(s_record.loopBounds[1] == 200 && s_record.loopBounds[2] == 100,
               "the last hold restores what was asked for while hidden");
    digest_float(&hash, s_camera.viewWidth);
    digest_float(&hash, s_camera.viewHeight);
    Cinema_RequestSequenceFade();
    digest_float(&hash, s_record.fade);
    digest_int(&hash, Cinema_GetActiveSettingZero());
    digest_int(&hash, Cinema_GetActiveSettingOne());
    digest_float(&hash, Cinema_GetScaledSequenceValue());

    int frames = 0, posed = 0, banded = 0;
    while (!Cinema_GetPlaybackPauseState() && frames < run.hz * 4) {
        Cinema_AdvanceSequenceTime();
        const int inWindow = Cinema_IsSequenceInWindow();
        Track_UpdateTrackCamera(&s_camera);
        if (inWindow) {
            posed++;
            digest_float(&hash, s_camera.floorSampleX);
            digest_float(&hash, s_camera.floorSampleY);
            digest_float(&hash, s_camera.floorSampleZ);
            digest_float(&hash, s_camera.lensFlareInputOne);
            digest_float(&hash, s_camera.lensFlareInputTwo);
            digest_float(&hash, Cinema_GetSequenceResponse());
        }
        const int size = frames % (int)(sizeof sizes / sizeof sizes[0]);
        g_hudReferenceViewportWidth = sizes[size][0];
        g_hudReferenceViewportHeight = sizes[size][1];
        const int before = g_seamCalls;
        Track_DrawLetterboxBands();
        banded += g_seamCalls - before >= 4;
        digest_record(&hash);
        frames++;
    }
    Test_Check(Cinema_GetPlaybackPauseState() == 1 && s_record.time == s_record.clipEnd,
               "the sequence holds on its last frame");
    Test_Check(s_entered > 0 && posed > 0 && banded > 0,
               "the scene, the camera and the bands all ran");
    Cinema_AdvanceSequenceTime();
    digest_record(&hash);

    static const char *const lines[] = {"ARENA", "DEATHMATCH",
                                        "A very long goal line that must be cut to fit its slot",
                                        "TEN MINUTES"};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
        g_hudReferenceViewportWidth = sizes[s][0];
        g_hudReferenceViewportHeight = sizes[s][1];
        Cinema_ClearMessageCount();
        for (int i = 0; i < 3 + run.variant; i++)
            Cinema_AddMessage(lines[i]);
        const int before = g_seamCalls;
        CCinema_DrawMessages();
        Test_Check(g_seamCalls - before == 3 + run.variant, "every message is drawn once");
    }
    Test_Check(strlen(s_record.messages[2]) == sizeof s_record.messages[2] - 1,
               "a long message is cut to its slot");

    Cinema_EndSequence();
    Test_Check(!Cinema_IsSequenceActive() && s_closed == 1, "the sequence ends and closes once");
    digest_int(&hash, Cinema_IsSequenceIdle());
    digest_record(&hash);
    digest_int(&hash, frames);
    return hash;
}
