#include "COMMON/LIBSN_AND_RESIDENT_CALLBACKS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "COMMON/OBJ.H"
#include "COMMON/REC.H"
#include "TYPES.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "AI/ENEMIES/TURRETAI/TURRET_SETUP_DEATH.H"

extern s32 Turret_TrackTarget(NavActor *actor, Dest *state);


extern s32 Barrel_SpawnFlaggedEffects(void *actor, void *emittedFlags, s32 emissionFlag, s32 primaryEffectMask, s32 secondaryEffectMask);

extern void Rumble_SetActorStateBit(Shared_World *, void *, s32);

extern void Link_DispatchActorLinks(void *actor, s32 eventMask, void *eventSource);

s32 Animpool_ReleaseSceneEffect(void *);

extern s32 Rumble_TestActorStateBit(void *, void *);

void Turret_Code_IDLE(struct LevelActor *actor, struct Dest *state) {
    if (Turret_TrackTarget((NavActor *)actor, state) != 0) {
        Actor_RequestActorState(actor, state, 63);
    }
}

void Turret_Code_FIRE(struct LevelActor *actor, struct Dest *state) {
    if (Turret_TrackTarget((NavActor *)actor, state) == 0) {
        Actor_RequestActorState(actor, state, 62);
    }
}

void Turret_Setup_DEATH(struct LevelActor *actor, struct Dest *state) {
    LevelActor *actorView = actor;
    Dest *stateView = state;
    ActorMotionDefinition *motion;
    u32 clearedFlags;
    Shared_World *world;

    motion = &(((ActorMotionResource *)(actorView->definition)))->motion;
#line 44
    Barrel_SpawnFlaggedEffects(actor, state, 4, motion->eventMask, motion->secondaryEventMask);
    world = &g_world;
    ((stateView->hit) = (void *)(0));
#line 47
    Rumble_SetActorStateBit(world, actor, 1);
    Link_DispatchActorLinks(actor, 1, actor);
    clearedFlags = (u32)actorView->flags & 0xFFFEFFFFU;
    actorView->flags = (s32)clearedFlags;
    if (world->mode != 4) {
        actorView->flags = (s32)(clearedFlags | 0x08000000U);
    }
}

void Turret_Code_DEATH(LevelActor *actor, Dest *state) {
    if ((state->busy != 0) && ((u32)actor->flags & 0x80000U)) {
        Animpool_ReleaseSceneEffect(actor);
    }
}

void Turret_LinkEffect_MakeVisible(LevelActor *actor,
                                   struct Dest *unusedBehavior,
                                   struct Trigger *unusedTriggerRecord) {
    (void)unusedBehavior;
    (void)unusedTriggerRecord;
    if (Rumble_TestActorStateBit(&g_world, actor) == 0) {
        actor->flags = (s32)((u32)actor->flags | 0x2100U);
    }
}
