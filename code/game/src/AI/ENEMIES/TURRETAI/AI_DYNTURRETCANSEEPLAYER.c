#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/WORLD.H"
#include "COMMON/LIBSN_AND_RESIDENT_CALLBACKS.H"
#include "COMMON/OBJ.H"
#include "COMMON/OBJRECAT30.H"
#include "AI/ENEMIES/TURRETAI.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "AI/ENEMIES/TURRETAI/AI_DYNTURRETCANSEEPLAYER.H"

extern s32 Rumble_TestActorStateBit(void *worldState, void *actorPointer);

extern void Turret_LinkEffect_MakeVisible(struct LevelActor *levelActor,
                                          struct Dest *behavior,
                                          struct Trigger *triggerRecord);

extern void RollMatrix(void *matrixStorage, f32 rollAngle);

/* Returns whether a player may act on a target: never on its own linked object or an inactive
   target, always when the team rule g_gameSettings.counters.teams is off, otherwise only across different teams. */





/* Tests whether a viewer can see a target: raises both positions by their heights scaled by one half and casts
   a ray between them through CCollision_SweepPoint into g_particleCollisionProbeResult, returning 1 when nothing or the target itself
   blocks it. */









extern f32 Gobjinst_GetActorHeight(SharedPlayer *);

extern s32 CCollision_SweepPoint(SharedPlayer *, CVector3, CVector3, char *);

void Turret_LinkEffect_Activate(LevelActor *actor, struct Dest *state, struct Trigger *unusedArg) {
    if ((Rumble_TestActorStateBit(&g_world, actor) == 0) &&
        (state->state == 0)) {
        Turret_LinkEffect_MakeVisible(actor, state, unusedArg);
        Actor_RequestActorState(actor, state, 1);
    }
}

void Turret_SpecialEffects(float (*actor)[4], Shared_PoseContext *event) {
    LevelActor *eventOwner;
    CTurretIntelligence *turretInfo;
    struct NavigationTrack *track;

    eventOwner = (LevelActor *)(event->actor);
    track = (struct NavigationTrack *)(eventOwner->definition);
    turretInfo = &track->segment;
    if (event->index == turretInfo->m_GunNode) {
        PitchMatrix(actor, eventOwner->behavior.pitch);
    }
    if (event->index == turretInfo->m_RotNode) {
        RollMatrix(actor,
                   eventOwner->behavior.height9C -
                       eventOwner->yaw);
    }
}

void Turret_DecreaseHealth(struct LevelActor *actor, Dest *state, CDamageInfo *damage) {
    s64 health;

    health = (s64)state->health - damage->m_Hits;
    if (health < 0) {
        health = 0;
    } else if (health > INT32_MAX) {
        health = INT32_MAX;
    }
    state->health = (s32)health;
    if (health == 0) {
        Actor_RequestActorState(actor, state, 64);
    }
}

