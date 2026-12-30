#include <stddef.h>
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/INTEGERSTATE2C.H"
#include "COMMON/INTEGERSTATE244.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "AI/NAV/PORTAL_LOADCOLLISIONTABLE.H"
#include "RENDER/GETPACKSECTION.H"
#include "PORT/FIGHTER_SOUND.H"
#include "PORT/PACK_ARMS.H"
#include "AI/NAV/PORTAL/PORTAL_UPDATEALTERNATINGACTIONBURSTS.H"

AiConfig g_actorBehaviorActionConfigs[22];

extern f32 Barrel_GetSignedAngleToPoint(SharedPlayer *, CVector3);

/* Runs a computer player's engagement timer: while the countdown at 0x2E4 is positive it rerolls the
   wait at 0x2E8 as the config's base at 8 plus a random share (scale g_timedActionWaitRandomScale) of its spread at 0xC
   and counts down; at zero it counts the opponents in range through Particle_CountOwnerListOneEffects (three counting as
   the whole wait) and either flags waiting at 0x23C while fewer than the wait or starts pursuit with
   the countdown at -1 and a wait from the config's 0x24 and 0x28 (scale g_alternatingActionWaitRandomScale); during pursuit
   the wait runs down, ends early once the player is within g_alternatingActionTargetRange of its target on the target's
   height, and when it reaches zero flags 0x240 and acts through Portal_InitializeRandomActionSettings. Written in the style of
   Portal_UpdateMeterGatedActionBurst with the random scale loaded into a local first. */







extern s32 Particle_CountOwnerListOneEffects(char *, void *);

struct EffectSystem;
extern void Particle_AverageOwnerEffectPositions(EffectSystem *effectSystem, void *ownerId, CVector3 *averagePositionOut);

extern f32 Graphu64_GetSquaredDistance(CVector3 *, CVector3 *);

struct LevelActor;
extern void Particle_FindNearestForeignEffectDistance(struct EffectSystem *effectSystem, struct LevelActor *actor, f32 *distanceOut);

extern f32 Portal_GetEngagementDistance(void *controller);


AiConfig g_actorBehaviorActionConfigs[22];

extern f32 Barrel_GetSignedAngleToPoint(SharedPlayer *actor, CVector3 point);

/* Presses the mode button of a bot for the frames its burst still asks for. */
static void press_action(AiController *brain) {
    if (brain->actionFlagFrames > 0) {
        SharedPlayer *firing = brain->player;
        firing->actionFlags = (s32)((u32)firing->actionFlags | 0x4000U);
        firing->inputFlags = (s32)((u32)firing->inputFlags | 0x4000U);
        brain->actionFlagFrames -= 1;
    }
}

void Portal_DispatchActorBehavior(void *controller)
{
    /* Dispatch the current actor mode through its per-type behavior table. */
    void *state;
    s32 mode;
    s32 type;
    SharedPlayer *actor;

    state = controller;
    if (state == 0) {
        return;
    }
    actor = ((SharedPlayer *)(*(void **)state));
    if (0.0f < actor->jumpCooldown) {
        return;
    }

    Fighter_SeesTarget(actor);
    if (PackArms_BotFires(state)) {
        return;
    }
    mode = actor->weapon.behavior.fireMode;
    type = actor->selectedWeapon;
    mode -= 1;
    {
        /* Two fire modes per weapon. The table ends before the last two weapons, which have no behavior. */
        s32 index = mode + type * 2;
        if (index < 0 || (size_t)index >= sizeof g_actorBehaviorDispatchModes / sizeof g_actorBehaviorDispatchModes[0]) {
            return;
        }
        switch (g_actorBehaviorDispatchModes[index]) {
        case 0:
        case 1:
        case 2:
        case 3:
            Portal_UpdateTimedActionBurst(state, (char *)&g_actorBehaviorActionConfigs[type] + (ptrdiff_t)mode * (ptrdiff_t)offsetof(AiConfig, alternateDelayBase));
            break;
        case 4:
            Portal_UpdateHeldActionBurst(state, (char *)&g_actorBehaviorActionConfigs[type] + (ptrdiff_t)mode * (ptrdiff_t)offsetof(AiConfig, alternateDelayBase));
            break;
        case 5:
            Portal_UpdateAlternatingActionBursts(state, &g_actorBehaviorActionConfigs[type]);
            break;
        case 6:
            Portal_UpdateMeterGatedActionBurst(state, &g_actorBehaviorActionConfigs[type]);
            break;
        case 7:
            Portal_UpdateCountedEffectAction(state, &g_actorBehaviorActionConfigs[type]);
            break;
        case 8:
            ((AiController *)state)->actionFlagFrames = 1;
            break;
        default:
            return;
        }
    }

    press_action(state);
}

void Portal_UpdateAlternatingActionBursts(AiController *controller, AiConfig *aiConfig)
{
    s32 v0;
    f32 f20;
    f32 f1;
    f32 randomBurstScale;
    s32 s1;

    v0 = controller->alternateCountdown;
    if (v0 > 0) {
        v0 = v0 - 1;
        controller->alternateCountdown = v0;
        if (v0 == 0) {
            f20 = g_actionBurstRandomRange;
            if (Graphu64_RandomFloat(f20) < g_actionBurstAlternateChance) {
                controller->alternateCountdown = -1;
                controller->actionDelay = aiConfig->alternateDelayBase;
                controller->actionDelay = (s32) ((f32) controller->actionDelay
                    + (Graphu64_RandomFloat(f20) * (f32) aiConfig->alternateDelaySpread));
                controller->actionDuration = aiConfig->alternateDurationBase;
                controller->actionDuration = (s32) ((f32) controller->actionDuration
                    + (Graphu64_RandomFloat(f20) * (f32) aiConfig->alternateDurationSpread));
            } else {
                controller->alternateCountdown = aiConfig->alternateCountdownBase;
                controller->alternateCountdown = (s32) ((f32) controller->alternateCountdown
                    + (Graphu64_RandomFloat(f20) * (f32) aiConfig->alternateCountdownSpread));
            }
        }
    }
    if (controller->alternateCountdown == -1) {
        v0 = controller->actionDuration - 1;
        controller->actionDuration = v0;
        if (v0 == 0) {
            f20 = g_actionBurstRestartRandomRange;
            controller->alternateCountdown = aiConfig->alternateCountdownBase;
            controller->alternateCountdown = (s32) ((f32) controller->alternateCountdown
                + (Graphu64_RandomFloat(f20) * (f32) aiConfig->alternateCountdownSpread));
            controller->actionDelay = aiConfig->primaryDelayBase;
            controller->actionDelay = (s32) ((f32) controller->actionDelay
                + (Graphu64_RandomFloat(f20) * (f32) aiConfig->primaryDelaySpread));
            controller->actionDuration = aiConfig->primaryDurationBase;
            f1 = (f32) controller->actionDuration
                + (Graphu64_RandomFloat(f20) * (f32) aiConfig->primaryDurationSpread);
            controller->actionFlagFrames = 0;
            controller->actionDuration = (s32) f1;
        } else {
            controller->actionFlagFrames = 1;
        }
    }
    v0 = controller->actionDelay;
    if (v0 > 0) {
        controller->actionDelay = v0 - 1;
        return;
    }
    if (controller->actionFlagFrames > 0) {
        s1 = aiConfig->alternateDelayBase;
        randomBurstScale = Graphu64_RandomFloat(g_actionBurstAlternateDelayRandomRange);
        if (1) {
            f20 = g_actionBurstAlternateAngleLimit;
            s1 = (s32) ((f32) s1 + (randomBurstScale * (f32) aiConfig->alternateDelaySpread));
        }
    } else {
        s1 = aiConfig->primaryDelayBase;
        s1 = (s32) ((f32) s1 + (Graphu64_RandomFloat(g_actionBurstPrimaryDelayRandomRange) * (f32) aiConfig->primaryDelaySpread));
        f20 = g_actionBurstPrimaryAngleLimit;
    }
    {
        LevelActor *p = ((LevelActor *)(controller->target));
#line 179
        SharedPlayer *q = ((SharedPlayer *)(p->behavior.animation));
#line 180
        if (!(f20 < Barrel_GetSignedAngleToPoint(((SharedPlayer *)(controller->player)),
#line 181
                                    q->actor.position0))) {
            controller->fireRequested = 1;
            controller->actionDelay = s1;
        }
    }
}

void Portal_UpdateCountedEffectAction(AiController *controller, AiConfig *config) {
    s32 count;
    SharedPlayer *target;
    CVector3 pos;
    f32 range;
    f32 scale;

    if (controller->actionDelay > 0) {
        scale = g_timedActionWaitRandomScale;
        controller->actionDuration = config->primaryDurationBase;
        controller->actionDuration = (s32)(
            (f32) controller->actionDuration
            + Graphu64_RandomFloat(scale) * (f32) config->primaryDurationSpread);
        controller->actionDelay -= 1;
        return;
    }
    if (controller->actionDelay == 0) {
        count = Particle_CountOwnerListOneEffects((char *)&g_world.batchSlotPool, controller->player);
        if (count == 3) {
            controller->actionDuration = count;
        }
        if (count < controller->actionDuration) {
            controller->fireRequested = 1;
            return;
        }
        controller->actionDelay = -1;
        scale = g_alternatingActionWaitRandomScale;
        controller->actionDuration = config->alternateDurationBase;
        controller->actionDuration = (s32)(
            (f32) controller->actionDuration
            + Graphu64_RandomFloat(scale) * (f32) config->alternateDurationSpread);
        return;
    }
    controller->actionDuration -= 1;
    target = controller->target;
#line 223
    Particle_AverageOwnerEffectPositions(&g_world.batchSlotPool, controller->player, &pos);
#line 224
    range = g_alternatingActionTargetRange;
    pos.y = target->actor.position0.y;
    if (Graphu64_GetSquaredDistance(&pos, &target->actor.position0) < range) {
        controller->actionDuration = 0;
    }
    if (controller->actionDuration == 0) {
        controller->actionFlagFrames = 1;
        Portal_InitializeRandomActionSettings(controller, config);
    }
}

void Portal_UpdateMeterGatedActionBurst(void *object, void *settings) {
    AiController *controller = object;
    AiConfig *aiConfig = settings;
    s32 timer;
    s32 minus_one;
    SharedPlayer *record;
    f32 distance;

    if (controller == 0) {
        return;
    }

    timer = controller->alternateCountdown;
    if (timer == 0) {
        f32 value;

        Particle_FindNearestForeignEffectDistance(&g_world.batchSlotPool, ((struct LevelActor *)(controller->player)), &value);
#line 252
        if (value < g_meterActionEffectDistanceLimit) {
            f32 k = g_meterActionChanceBase;
            f32 threshold = Graphu64_RandomFloat(g_meterActionChanceRandomRange) + k;

            if ((f32) aiConfig->meterThreshold < threshold) {
                s32 base = aiConfig->alternateDurationBase;
                controller->actionFlagFrames =
                    (s32) ((f32) base + Graphu64_RandomFloat(k) * (f32) aiConfig->alternateDurationSpread);
            }
            controller->alternateCountdown = aiConfig->meterCooldownBase;
            controller->alternateCountdown =
                (s32) ((f32) controller->alternateCountdown +
                       Graphu64_RandomFloat(k) * (f32) aiConfig->meterCooldownSpread);
            controller->alternateCountdown += controller->actionFlagFrames;
        }
    } else {
        controller->alternateCountdown = timer - 1;
    }

    timer = controller->actionDelay;
    if (timer > 0) {
        controller->actionDelay = timer - 1;
        return;
    }
    minus_one = -1;
    if (timer == minus_one) {
        controller->fireRequested = 1;
        controller->actionDuration += minus_one;
    } else {
        record = ((SharedPlayer *)(((LevelActor *)(controller->target))->behavior.animation));
#line 282
        distance = Barrel_GetSignedAngleToPoint(((SharedPlayer *)(controller->player)),
#line 283
                                 record->actor.position0);
        if (Portal_GetEngagementDistance(controller) < distance) {
            return;
        }
        controller->fireRequested = 1;
        controller->actionDelay = minus_one;
    }
    if (controller->actionDuration == 0) {
        controller->fireRequested = 0;
        Portal_InitializeRandomActionSettings(controller, aiConfig);
    }
}

void Portal_LoadCollisionTable(void *resourcePack) {
    s32 i;
    _Static_assert(sizeof(AiConfig) == 2 * sizeof(CollisionQuery), "action config pair");
    for (i = 0; i < 22; ++i) {
        CollisionQuery pair[2];
        pair[0] = *(CollisionQuery *)GetPackSection(resourcePack, 2 * i);
        pair[1] = *(CollisionQuery *)GetPackSection(resourcePack, 2 * i + 1);
        __builtin_memcpy(&g_actorBehaviorActionConfigs[i], pair, sizeof(pair));
    }
}

void Portal_UpdateTimedActionBurst(void *controller, void *settings) {
    s32 timer;
    s32 minus_one;
    SharedPlayer *record;
    f32 distance;

    if (controller == 0) {
        return;
    }
    Portal_UpdateRandomActionPulse(controller, settings);
    timer = ((AiController *)controller)->actionDelay;
    if (timer > 0) {
        ((AiController *)controller)->actionDelay = timer - 1;
        return;
    }
    minus_one = -1;
    if (timer == minus_one) {
        ((AiController *)controller)->fireRequested = 1;
        ((AiController *)controller)->actionDuration += minus_one;
    } else {
        record = ((SharedPlayer *)(((LevelActor *)(((AiController *)controller)->target))->behavior.animation));
#line 346
        distance = Barrel_GetSignedAngleToPoint(((SharedPlayer *)(((AiController *)controller)->player)), record->actor.position0);
#line 347
        if (Portal_GetEngagementDistance(controller) < distance) {
            return;
        }
        ((AiController *)controller)->fireRequested = 1;
        ((AiController *)controller)->actionDelay = minus_one;
    }
    if (((AiController *)controller)->actionDuration == 0) {
        ((AiController *)controller)->fireRequested = 0;
        Portal_InitializeRandomActionSettings(controller, settings);
    }
}

void Portal_UpdateHeldActionBurst(void *controller, void *settings) {
    AiController *brain = controller;
    s32 timer;
    SharedPlayer *record;
    f32 distance;

    if (controller == 0) {
        return;
    }
    Portal_UpdateRandomActionPulse(controller, settings);
    timer = brain->actionDelay;
    if (timer > 0) {
        brain->actionDelay = timer - 1;
        return;
    }
    if (timer == 0) {
        brain->fireRequested = 1;
        brain->actionDuration -= 1;
    }
    if (brain->actionDuration != 0) {
        return;
    }
    brain->actionDelay = -1;
    record = ((SharedPlayer *)(((LevelActor *)(brain->target))->behavior.animation));
#line 383
    distance = Barrel_GetSignedAngleToPoint(((SharedPlayer *)(brain->player)), record->actor.position0);
#line 384
    if (Portal_GetEngagementDistance(controller) < distance) {
        brain->fireRequested = 1;
        return;
    }
    brain->fireRequested = 0;
    Portal_InitializeRandomActionSettings(controller, settings);
}

void Portal_UpdateRandomActionPulse(void *controller, void *settings) {
    AiController *o = controller;
    AiConfig *i = settings;
    s32 timer = o->alternateCountdown;

    if (timer == 0) {
        if (o->fireRequested == 0 && o->actionFlagFrames <= 0) {
            f32 k = g_actionPulseChanceBase;
            f32 threshold = Graphu64_RandomFloat(g_actionPulseChanceRandomRange) + k;

            if ((f32) i->pulseChancePercent < threshold) {
                o->actionFlagFrames = 1;
                Portal_InitializeRandomActionSettings(controller, settings);
            }
            o->alternateCountdown = i->alternateCountdownBase;
            o->alternateCountdown =
                (s32) ((f32) o->alternateCountdown +
                       Graphu64_RandomFloat(k) * (f32) i->alternateCountdownSpread);
        }
    } else {
        o->alternateCountdown = timer - 1;
    }
}

void Portal_InitializeRandomActionSettings(void *object, void *settings) {
    AiController *controller = object;
    AiConfig *aiConfig = settings;
    f32 k = g_actionSettingsRandomRange;

    controller->actionDelay = aiConfig->primaryDelayBase;
    controller->actionDelay = (s32) ((f32) controller->actionDelay + (Graphu64_RandomFloat(k) * (f32) aiConfig->primaryDelaySpread));
    controller->actionDuration = aiConfig->primaryDurationBase;
    controller->actionDuration = (s32) ((f32) controller->actionDuration + (Graphu64_RandomFloat(k) * (f32) aiConfig->primaryDurationSpread));
    if (aiConfig->pulseChancePercent == 100) {
        controller->actionFlagFrames = 1;
    }
}
