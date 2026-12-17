#include "PORT/STORAGE_VIEW.H"
#include "COMMON/SCENE_FRAME_AND_EFFECT_UPDATES.H"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ENTRYRECAT8V4.H"
#include "TYPES.H"
#include "MENU/TRACK_UPDATETRACKCAMERA.H"
#include "RENDER/SETN64_GETPACKSECTION.H"

/* Evaluates keyframe track 3 of the current record's resource at time t: before the first key or
   after the last it holds that key's value, otherwise it finds the surrounding keys and blends
   their values with the smoothstep weight 3u^2 - 2u^3; an empty track yields g_trackSplineOutputBounds[1]. */
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
f32 Track_EvaluateTrackScalar(f32 t) {
    s32 *track;
    ScalarPair *key;
    s32 count;
    s32 i;
    f32 u;
#if __SIZEOF_POINTER__ > 4
    track = SetN64_GetPackSection(GUEST_GET(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->resource, void *), 3);
#else
#line 22
    track = SetN64_GetPackSection(g_cinemaSequenceState->resource, 3);
#endif
#line 23
    key = (ScalarPair *)(track + 2);
    count = track[1];
    for (i = 0; i < count; i++) {
    }
    if (count == 0) {
        return g_trackSplineOutputBounds[1];
    }
    if (t <= key[0].second) {
        return key[0].first;
    }
    if (key[count - 1].second <= t) {
        return key[count - 1].first;
    }
    while (key->second < t) {
        key++;
    }
    u = (t - key[-1].second) / (key->second - key[-1].second);
    u = u * (u * g_trackSmoothInterpolationConstants[0]) - 2.0f * u * u * u;
    return key[-1].first * ((g_trackSmoothInterpolationConstants[1]) - u) + key->first * u;
}

#include "COMMON/WORLD.H"
extern f32 g_trackCameraScaleAndYawOffset[];
extern struct CollisionInfo g_defaultProbeMotionSettings;
#define g_defaultProbeMotionSettings STORAGE_VIEW(g_defaultProbeMotionSettings, u8 [])
extern void CCinema_DrawMessages(void);
extern CVector3 Track_GetTrackEyePosition(f32);
extern CVector3 Track_GetTrackTargetPosition(f32);
extern void Graphu64_IdentityMatrix(void *);
extern void Graphu64_MatrixFromEulerXYZ(void *, f32, f32, f32);
extern void Graphu64_TransformPoint(void *, CVector3 *, CVector3 *);
extern void Scene_RequestVisibleGridSections(void *);
/* The definition takes the target as one record: see SETN64.c. */
extern s32 Unicol_MoveActorWithCollision(SharedTrackObject *, CVector3, void *);
#line 55
extern f32 Graphu64_GetVerticalAngle(CVector3 *);
/* Follow the keyframe camera and keep the collision result across world cleanup. */
void Track_UpdateTrackCamera(SharedTrackCamera *camera) {
    CVector3 eye;
    CVector3 target;
    CVector3 delta;
    SharedTrackObjectPrefix saved;
    f32 matrix[16];
    CVector3 rotated;
    SharedTrackObject *actor;
    s32 collisionHit;
    f32 yaw;
    f32 pitch;
    f32 scale;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->active == 0) {
#else
#line 70
    if (g_cinemaSequenceState->active == 0) {
#endif
        return;
    }
    if (Cinema_IsSequenceInWindow() == 0) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time < GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->start || GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->end < GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time) {
#else
#line 76
    if (g_cinemaSequenceState->time < g_cinemaSequenceState->start || g_cinemaSequenceState->end < g_cinemaSequenceState->time) {
#endif
        return;
    }
#if !RAGE_NATIVE_SETTINGS
#line 79
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->messageCount > 0) {
#else
#line 79
    if (g_cinemaSequenceState->messageCount > 0) {
#endif
        CCinema_DrawMessages();
    }
#endif
#line 82
#if __SIZEOF_POINTER__ > 4
    eye = Track_GetTrackEyePosition(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time);
#else
#line 82
    eye = Track_GetTrackEyePosition(g_cinemaSequenceState->time);
#endif
#if __SIZEOF_POINTER__ > 4
    target = Track_GetTrackTargetPosition(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->time);
#else
#line 83
    target = Track_GetTrackTargetPosition(g_cinemaSequenceState->time);
#endif
    scale = g_trackCameraScaleAndYawOffset[0];
    Graphu64_ScaleVector(&eye, &eye, scale);
    Graphu64_ScaleVector(&target, &target, scale);
    camera->distance = 0.0f;
    Graphu64_SubtractVectors(&delta, &target, &eye);
#if __SIZEOF_POINTER__ > 4
    if (((GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->spec.flags & 1) && GUEST_GET_WORD(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->target)!= 0) || (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->spec.flags & 2)) {
#else
#line 89
    if (((g_cinemaSequenceState->spec.flags & 1) && g_cinemaSequenceState->target != 0) || (g_cinemaSequenceState->spec.flags & 2)) {
#endif
#line 90
#if __SIZEOF_POINTER__ > 4
        actor = GUEST_GET(g_transientPlayerList.actorList, SharedTrackObject *);
#else
#line 90
        actor = g_transientPlayerList.actorList;
#endif
#line 91
#if __SIZEOF_POINTER__ > 4
        if ((GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->spec.flags & 1) && GUEST_GET_WORD(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->target)!= 0) {
#else
#line 91
        if ((g_cinemaSequenceState->spec.flags & 1) && g_cinemaSequenceState->target != 0) {
#endif
#line 92
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->position = GUEST_GET(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->target, struct SharedTrackObject *)->prefix.position;
#else
#line 92
            g_cinemaSequenceState->position = g_cinemaSequenceState->target->prefix.position;
#endif
#line 93
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->yaw = GUEST_GET(GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->target, struct SharedTrackObject *)->yaw + g_trackCameraScaleAndYawOffset[1];
#else
#line 93
            g_cinemaSequenceState->yaw = g_cinemaSequenceState->target->yaw + g_trackCameraScaleAndYawOffset[1];
#endif
#line 94
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->spec.flags & 2) {
#else
#line 95
        if (g_cinemaSequenceState->spec.flags & 2) {
#endif
            if (actor != 0) {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->position = actor->prefix.position;
#else
#line 97
                g_cinemaSequenceState->position = actor->prefix.position;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->yaw = actor->yaw;
#else
#line 98
                g_cinemaSequenceState->yaw = actor->yaw;
#endif
            } else {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->position.x = 0.0f;
#else
#line 100
                g_cinemaSequenceState->position.x = 0.0f;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->position.y = 0.0f;
#else
#line 101
                g_cinemaSequenceState->position.y = 0.0f;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->position.z = 0.0f;
#else
#line 102
                g_cinemaSequenceState->position.z = 0.0f;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->yaw = 0.0f;
#else
#line 103
                g_cinemaSequenceState->yaw = 0.0f;
#endif
            }
        }
        Graphu64_IdentityMatrix(matrix);
#if __SIZEOF_POINTER__ > 4
        Graphu64_MatrixFromEulerXYZ(matrix, 0.0f, GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->yaw, 0.0f);
#else
#line 107
        Graphu64_MatrixFromEulerXYZ(matrix, 0.0f, g_cinemaSequenceState->yaw, 0.0f);
#endif
        Graphu64_TransformPoint(matrix, &target, &rotated);
        target = rotated;
        Graphu64_TransformPoint(matrix, &eye, &rotated);
        eye = rotated;
#if __SIZEOF_POINTER__ > 4
        Graphu64_AddVec3(&target, &target, &GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->position);
#else
#line 112
        Graphu64_AddVec3(&target, &target, &g_cinemaSequenceState->position);
#endif
#if __SIZEOF_POINTER__ > 4
        Graphu64_AddVec3(&eye, &eye, &GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->position);
#else
#line 113
        Graphu64_AddVec3(&eye, &eye, &g_cinemaSequenceState->position);
#endif
        Graphu64_SubtractVectors(&delta, &target, &eye);
        if (actor != 0) {
            saved = actor->prefix;
            actor->prefix.position = target;
            Scene_RequestVisibleGridSections(&g_world);
            collisionHit = Unicol_MoveActorWithCollision(actor, eye, g_defaultProbeMotionSettings);
#line 121
            Scene_UnlockActiveSectionResources(&g_world);
            actor->prefix = saved;
            if (collisionHit != 0) {
                eye = *(CVector3 *)&g_particleContactState;
            }
        }
    }
    yaw = Graphu64_GetHorizontalAngle(&delta);
    pitch = Graphu64_GetVerticalAngle(&delta);
    camera->distance += yaw;
    camera->pitch = -pitch;
    camera->position = eye;
}
