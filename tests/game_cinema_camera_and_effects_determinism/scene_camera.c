/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Split screen rectangles and merged bounds, shake and recoil decay, distance scaled shake and
 * viewport easing. */
#include "CAMERA/CAMERA.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/VIEWFLAGS.H"
#include "PORT/HUD_VIEW.H"
#include "SYSTEM/LIST.H"
#include "TYPES.H"
#include "determinism.h"
#include "motech/engine.h"
#include <math.h>
#include <stddef.h>
#include <stdio.h>

extern MoTechEngine *g_testEngine;
extern void Camera_UpdateViewportLayoutAndBounds(struct ScreenMessageOwner *state);
extern u32 Weapon_UpdateShakeAxis(CShakeAxis *state);

ViewFlags g_cameraRenderFlagState;
Box g_cameraClipBounds;
Box g_cameraVolumeBounds;
s32 g_defaultCameraSurfaceType;
float g_cameraFramingTransitionTimer;
int g_cameraShakeEffectList;

/* The projection pass is not what this scene measures. */
void Camera_UpdateViewProjectionAndEffects(GameplayCamera *camera) {
    (void)camera;
    g_seamCalls++;
}
int Control_IsSnapshotActive(void) {
    return 0;
}

enum { VIEWS = 4, SHAKES = 3 };

static GameplayCamera s_views[VIEWS];
static CShake s_shakes[SHAKES];
static Shared_MenuContext s_sequence;

static void digest_view(uint64_t *hash, const GameplayCamera *view) {
    digest_float(hash, view->viewLeft);
    digest_float(hash, view->viewTop);
    digest_float(hash, view->viewWidth);
    digest_float(hash, view->viewHeight);
}

static void digest_axis(uint64_t *hash, const CShakeAxis *axis) {
    digest_int(hash, axis->mode);
    digest_float(hash, axis->value);
    digest_float(hash, axis->m_LastShake);
    digest_float(hash, axis->m_Amp);
    /* The angle is set by the first step that finds no amplitude, which every axis here does. */
    digest_float(hash, axis->m_Angle);
}

static struct ScreenMessageOwner *build_owner(Run run, int views) {
    struct ScreenMessageOwner *state = &g_gameSession.players[0];
    memset(s_views, run.poison, sizeof s_views);
    g_gameSession.menu[0].m_ActiveList.head = nullptr;
    state->active.count = views;
    state->active.head = &s_views[0];
    state->word34 = 0;
    state->word38 = 0;
    List_InitializeIntrusive(&state->rendering.objects, 0, sizeof(void *));
    for (int i = 0; i < views; i++) {
        List_InitializeIntrusive(&s_views[i].objects, 0, sizeof(void *));
        s_views[i].next = i + 1 < views ? &s_views[i + 1] : nullptr;
        s_views[i].floorSurface = (s32)(1u << (unsigned)i);
        for (int b = 0; b < 2; b++) {
            const float side = b ? 1.0f : -1.0f;
            const float span = side * (float)(100 + i * 17 + run.variant * 5);
            s_views[i].clipBounds[b] = (CVector3){span, span * 2.0f, span * 3.0f};
            s_views[i].volumeBounds[b] = (CVector3){span * 4.0f, span * 5.0f, span * 6.0f};
        }
    }
    for (int b = 0; b < 2; b++) {
        state->rendering.clipBounds[b] = (CVector3){0.0f, 0.0f, 0.0f};
        state->rendering.volumeBounds[b] = (CVector3){0.0f, 0.0f, 0.0f};
    }
    List_InitializeIntrusive(&state->spareList, offsetof(CShake, m_pLast), offsetof(CShake, next));
    List_InitializeIntrusive(&state->entryList, offsetof(CShake, m_pLast), offsetof(CShake, next));
    return state;
}

static void split_views(Run run, uint64_t *hash) {
    static const int sizes[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
    Test_Check(motech_cvar_set(motech_engine_cvars(g_testEngine), "g_twoPlayerLayout",
                               run.variant ? "1" : "0") == MOTECH_OK,
               "the two player layout is set");
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
        g_hudReferenceViewportWidth = sizes[s][0];
        g_hudReferenceViewportHeight = sizes[s][1];
        for (int views = 1; views <= VIEWS; views++) {
            struct ScreenMessageOwner *state = build_owner(run, views);
            Camera_UpdateViewportLayoutAndBounds(state);
            digest_view(hash, &state->rendering);
            float area = 0.0f;
            for (int i = 0; i < views; i++) {
                digest_view(hash, &s_views[i]);
                Test_Check(s_views[i].viewWidth > 0.0f && s_views[i].viewHeight > 0.0f,
                           "every view has an area");
                area += s_views[i].viewWidth * s_views[i].viewHeight;
            }
            Test_Check(area <= (float)sizes[s][0] * (float)sizes[s][1] * 1.0001f,
                       "the views fit the surface");
            DIGEST(hash, g_cameraClipBounds);
            DIGEST(hash, g_cameraVolumeBounds);
            digest_int(hash, g_cameraRenderFlagState.flags);
        }
    }
}

static void shake_and_recoil(Run run, uint64_t *hash) {
    struct ScreenMessageOwner *state = build_owner(run, 1);
    memset(s_shakes, run.poison, sizeof s_shakes);
    for (int i = 0; i < SHAKES; i++) {
        CShake *shake = &s_shakes[i];
        CShakeAxis *axes[3] = {&shake->x, &shake->y, &shake->z};
        for (int a = 0; a < 3; a++) {
            axes[a]->mode = a == 2 ? 0 : 1;
            axes[a]->value = 0.1f + (float)(i * 3 + a) * (run.variant ? 0.075f : 0.05f);
            axes[a]->m_LastShake = 0.0f;
            axes[a]->m_Amp = 0.0f;
        }
        shake->m_vPos = (CVector3){(float)i * 10.0f, 0.0f, 0.0f};
        shake->m_Radius = 500.0f;
        List_AppendIntrusive(&state->spareList, shake);
    }
    g_frameElapsedTime = UNITS_PER_SECOND / (float)run.hz;
    const CVector3 eye = {25.0f, 10.0f, -5.0f};
    /* Recoil is the same axis step on a single channel. */
    CShakeAxis recoil = {.mode = 0, .value = run.variant ? 2.0f : 1.5f};
    float peak = 0.0f;
    /* A kick shrinks by the square of the step, so a fast rate takes more frames than a second
     * holds. */
    for (int frame = 0; frame < run.hz * 4; frame++) {
        for (int i = 0; i < SHAKES; i++) {
            CVector3 out = {0.0f, 0.0f, 0.0f};
            Camera_AccumulateDistanceScaledShake(&s_shakes[i], eye, &out);
            DIGEST(hash, out);
        }
        Camera_UpdateViewportLayoutAndBounds(state);
        (void)Weapon_UpdateShakeAxis(&recoil);
        peak = recoil.m_Amp > peak ? recoil.m_Amp : peak;
        digest_axis(hash, &recoil);
        for (int i = 0; i < SHAKES; i++) {
            digest_axis(hash, &s_shakes[i].x);
            digest_axis(hash, &s_shakes[i].y);
            digest_axis(hash, &s_shakes[i].z);
        }
        digest_int(hash, state->spareList.count);
        digest_int(hash, state->entryList.count);
    }
    Test_Check(peak > 0.0f && recoil.m_Amp == 0.0f, "the recoil rises and dies away");
    Test_Check(state->spareList.count == 0 && state->entryList.count == SHAKES,
               "every spent shake is recycled");
}

static void ease_viewport(Run run, uint64_t *hash) {
    GameplayCamera *view = &s_views[0];
    memset(view, run.poison, sizeof *view);
    view->viewWidth = 640.0f;
    view->viewHeight = 480.0f;
    view->viewLeft = 0.0f;
    view->viewTop = 0.0f;
    g_cameraFramingTransitionTimer = 0.0f;
    for (int step = 0; step < 64; step++) {
        Camera_EaseViewportRectangle(view, run.variant ? 419.0f : 320.0f, 237.0f, 13.0f, 240.0f);
        digest_view(hash, view);
    }
    digest_float(hash, g_cameraFramingTransitionTimer);
    Test_Check(view->viewHeight == 237.0f && view->viewTop == 240.0f,
               "the rectangle lands on its target");
}

uint64_t scene_camera(Run run) {
    uint64_t hash = UINT64_C(0xCBF29CE484222325);
    memset(&s_sequence, run.poison, sizeof s_sequence);
    s_sequence.active = 0;
    s_sequence.state3C = 0;
    g_cinemaSequenceState = &s_sequence;
    g_defaultCameraSurfaceType = 0;
    split_views(run, &hash);
    shake_and_recoil(run, &hash);
    ease_viewport(run, &hash);
    digest_int(&hash, run.hz);
    return hash;
}
