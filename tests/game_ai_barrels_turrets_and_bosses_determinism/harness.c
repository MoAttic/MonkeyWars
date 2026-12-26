/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <string.h>

#include "COMMON/CHANNEL.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "PORT/GAME_AUDIO.H"
#include "harness.h"
#include "qcommon/com_rng.h"

Outside g_outside;

static void record(Call call, const void *subject, int64_t value) {
    int index = -1;
    for (int i = 0; i < g_outside.knownCount; ++i) {
        if (g_outside.known[i] == subject) {
            index = i;
        }
    }
    ++g_outside.calls[call];
    Digest_Int(call);
    Digest_Int(index);
    Digest_Int(value);
}

void Run_Reset(void) {
    g_outside = (Outside){.digest = 14695981039346656037ULL};
    /* The real generator of the blast sounds and the weighted picks, from one seed. */
    Com_RngReseed(1);
    memset(&g_world, 0, sizeof g_world);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    g_frameElapsedTime = 1.0f;
    g_actionStateTransitionPending = 0;
    g_collisionCurrentActor = nullptr;
}

/* Read at each call, so the compiler cannot tell that the filled bytes are never read and drop the
 * fill. */
static void *(*volatile g_fillMemory)(void *, int, size_t) = memset;

__attribute__((noinline)) void Run_ScrubStack(int fill) {
    unsigned char scratch[4096];
    g_fillMemory(scratch, fill, sizeof scratch);
}

void Run_Know(const void *fixture) {
    g_outside.known[g_outside.knownCount++] = fixture;
}

void Digest_Bytes(const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; ++i) {
        g_outside.digest = (g_outside.digest ^ bytes[i]) * 1099511628211ULL;
    }
}

void Digest_Int(int64_t value) {
    Digest_Bytes(&value, sizeof value);
}

void Digest_Float(f32 value) {
    Digest_Bytes(&value, sizeof value);
}

void Digest_Behavior(const struct Dest *behavior) {
    Digest_Int(behavior->state);
    Digest_Int(behavior->requestedState);
    Digest_Int(behavior->health);
    Digest_Int(behavior->busy);
    Digest_Int(behavior->flags);
    Digest_Float(behavior->stateTimer);
    Digest_Float(behavior->cueTimer);
    Digest_Float(behavior->pitch);
    Digest_Float(behavior->charge);
    Digest_Float(behavior->restPitch);
    Digest_Int(behavior->motionPhase);
    Digest_Int(behavior->actionTimer);
    Digest_Int(behavior->actionDuration);
    Digest_Bytes(&behavior->previousPosition, sizeof behavior->previousPosition);
}

void Matrix_Check(const char *name, Scenario *scenario, int variants) {
    static const int rates[] = {37, 60, 144, 984};
    enum { RATES = sizeof rates / sizeof rates[0], MOST_VARIANTS = 4 };
    uint64_t seen[RATES * MOST_VARIANTS];
    int count = 0;

    Test_Check(variants <= MOST_VARIANTS, "the matrix holds every variant");
    for (int variant = 0; variant < variants; ++variant) {
        for (int rate = 0; rate < RATES; ++rate) {
            const uint64_t first = scenario(rates[rate], variant, FILL_FIRST);
            const uint64_t second = scenario(rates[rate], variant, FILL_SECOND);
            if (first != second) {
                (void)fprintf(stderr, "%s variant %d at %d Hz: %016llx and %016llx\n", name,
                              variant, rates[rate], (unsigned long long)first,
                              (unsigned long long)second);
            }
            Test_Check(first == second, "two fills of the memory give one digest");
            for (int i = 0; i < count; ++i) {
                Test_Check(seen[i] != first, "another rate or input gives another digest");
            }
            seen[count++] = first;
        }
    }
}

/* The clearance the clear aim search is asked for, which no native unit defines. */
float g_barrelClearAimClearance = 0.0f;

/* The calls the units make outside the AI. */

/* The device state table also names these, and no case reaches them. */
static void unreached(void) {
    Test_Check(false, "no case draws a device or runs a level link of its table");
}
void Geometry_QueueModelInstance(void **view, void *matrices, s32 count, void *lighting,
                                 struct LitModel *model, s32 flags, uint64_t caster) {
    (void)view;
    (void)matrices;
    (void)count;
    (void)lighting;
    (void)model;
    (void)flags;
    (void)caster;
    unreached();
}
void Link_CaptureActorTransform(void) {
    unreached();
}
void Link_ClearActorFlagMask(void) {
    unreached();
}
void Link_ClearActorStateBit(struct LevelActor *actor, struct Dest *behavior,
                             struct Trigger *trigger) {
    (void)actor;
    (void)behavior;
    (void)trigger;
    unreached();
}
void Link_DeactivateActorState(void) {
    unreached();
}
void Link_SetActorFlagMask(void) {
    unreached();
}
void Link_SetActorStateBit(struct LevelActor *actor, struct Dest *behavior,
                           struct Trigger *trigger) {
    (void)actor;
    (void)behavior;
    (void)trigger;
    unreached();
}

void Scene_SetLevelActorStateBit(void *world, int owner, int actor, int value) {
    (void)world;
    record(CALL_STATE_BIT, nullptr, (int64_t)owner * 4 + (int64_t)actor * 2 + value);
}

s32 Rumble_TestActorStateBit(void *world, void *actor) {
    (void)world;
    (void)actor;
    return g_outside.stateBit;
}

void Rumble_SetActorStateBit(Shared_World *world, void *actor, s32 value) {
    (void)world;
    record(CALL_STATE_BIT, actor, value);
}

void Link_DispatchActorLinks(void *actor, s32 mask, void *source) {
    (void)source;
    record(CALL_LINKS, actor, mask);
    if (g_outside.onLinks != nullptr) {
        g_outside.onLinks(actor, mask);
    }
}

void Events_DispatchCallback(void *actor, void *source, s32 event, CVector3 position,
                             ResourceManagerState state) {
    (void)source;
    (void)state;
    record(CALL_EVENT, actor, event);
    Digest_Bytes(&position, sizeof position);
}

uint32_t G_SoundFlat(uint32_t cue) {
    record(CALL_SOUND, nullptr, cue);
    return cue + 1;
}

uint32_t G_SoundAt(uint32_t cue, CVector3 position, intptr_t owner) {
    (void)owner;
    record(CALL_SOUND, nullptr, cue);
    Digest_Bytes(&position, sizeof position);
    return cue + 1;
}

void G_SoundStop(uint32_t voice) {
    record(CALL_SOUND_STOP, nullptr, voice);
}

void G_SoundStopOwner(intptr_t owner) {
    (void)owner;
}

void Barrel_SpawnActorEffect(void *actor, s32 kind, Triple position, s32 extra) {
    (void)extra;
    record(CALL_EFFECT, actor, kind);
    Digest_Bytes(&position, sizeof position);
}

void Fx_RecycleOwnerParticles(struct RibbonWorld *scene, void *actor) {
    (void)scene;
    record(CALL_RECYCLE, actor, 0);
}

s32 Animpool_ReleaseSceneEffect(void *actor) {
    record(CALL_RELEASE, actor, 0);
    return 1;
}

void Insthdr_PlayActorGraphSound(void *actor, CVector3 position, s32 sound, f32 volume) {
    record(CALL_GRAPH_SOUND, actor, sound);
    Digest_Bytes(&position, sizeof position);
    Digest_Float(volume);
}

f32 Gobjinst_GetActorHeight(SharedPlayer *actor) {
    (void)actor;
    return 40.0f;
}

s32 CCollision_SweepPoint(SharedPlayer *mover, CVector3 from, CVector3 to, char *result) {
    static CollisionResult blocker;
    (void)mover;
    (void)result;
    Digest_Bytes(&from, sizeof from);
    Digest_Bytes(&to, sizeof to);
    blocker.actor = g_outside.sightBlocker;
    g_collisionCurrentActor = &blocker;
    return g_outside.sightBlocked;
}

void Barrel_FillAnchorTargetInfo(void *actor, void *tracker, void *goals) {
    CTargetInfo *anchor = goals;
    record(CALL_GOAL, actor, 0);
    ((struct Dest *)tracker)->anchorTarget = g_outside.transientPlayer;
    *anchor = (CTargetInfo){.kind = 1, .target = g_outside.transientPlayer, .m_XZDistFrom = 100.0f};
}

void Cbarrel_ResolveTrackGoal(void *actor, void *tracker, void *goal) {
    (void)tracker;
    record(CALL_GOAL, actor, 1);
    *(CTargetInfo *)goal = (CTargetInfo){.kind = 2};
}

f32 Barrel_FindClearAimAngle(void *actor, CVector3 point, void *target, f32 clearance) {
    (void)actor;
    (void)point;
    (void)target;
    (void)clearance;
    return g_outside.clearAimAngle;
}

s32 Gobjinst_ChooseAnimationVariant(void *owner, s32 animation, s32 variant) {
    (void)owner;
    (void)variant;
    /* The fixture model has no animation above 900. */
    return animation < 900 ? 0 : -1;
}

u8 *Playerai_FindTransientPlayer(u8 *menu) {
    (void)menu;
    return (u8 *)g_outside.transientPlayer;
}

void Playerai_UpdateTeamScore(void *player, void *other, s32 points) {
    (void)other;
    record(CALL_SCORE, player, points);
}

CCameraText *Camera_PostScreenMessage(struct ScreenMessageOwner *owner, GameplayCamera *view,
                                      u8 *text) {
    (void)owner;
    (void)view;
    (void)text;
    record(CALL_MESSAGE, nullptr, 0);
    return nullptr;
}
