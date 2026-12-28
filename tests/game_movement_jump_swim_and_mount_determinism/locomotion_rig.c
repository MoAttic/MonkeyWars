/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "locomotion_rig.h"

#include "COMMON/FIXED_STEP.H"
#include "COMMON/PROBE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"

extern void CCollision_Initialize(void);
extern void CCollision_IntegrateGravityAndDrag(ActorMotion *motion, f32 frameStep);
extern float g_frameElapsedTime;

RigWorld g_rigWorld;
static Rig g_rig;

/* The seams. Each takes the calls of its wrapped symbol through the assembler name. */
#define SEAM(symbol) __asm__("__wrap_" #symbol)
s32 seamMotionState(void *actor) SEAM(InstHdr_GetActorMotionState);
void *seamModelEntry(void *actor) SEAM(InstHdr_FindActorModelEntry);
f32 seamShadowHeight(void *actor, s32 mode) SEAM(InstHdr_GetShadowGroundHeight);
u8 *seamEnabledItem(void *actor) SEAM(InstHdr_GetEnabledItemValue);
void seamTargetOffset(u8 *platform, CVector3 *offset) SEAM(InstHdr_GetActorTargetOffset);
f32 seamTargetHeight(u8 *platform) SEAM(InstHdr_GetActorTargetHeight);
uint32_t seamSoundAt(uint32_t cue, CVector3 position, intptr_t owner) SEAM(G_SoundAt);
int seamMove(LevelActor *actor, CVector3 destination, CCollisionInfo2_t *collision, f32 frameStep)
    SEAM(Unicol_MoveActorWithCollision);
void seamPlace(SharedPlayer *player, s32 model, s32 scale, s32 reset)
    SEAM(Player_PlacePlayerAtSpawnPoint);
void seamRelease(SharedPlayer *player) SEAM(Player_ReleaseObjectHandles);
void seamHeadBob(struct GameplayCamera *camera) SEAM(Gsky_ResetHeadBob);
s32 seamActorState(void *actor, void *controller, s32 action) SEAM(Actor_RequestActorState);
int seamSequenceActive(void) SEAM(Cinema_IsSequenceActive);
f32 seamRandom(f32 range) SEAM(Graphu64_RandomFloat);

s32 seamMotionState(void *actor) {
    const LevelActor *body = actor;
    return body->position0.y <= g_rig.floorY && body->position1.y <= 0.0f;
}

void *seamModelEntry(void *actor) {
    (void)actor;
    return g_rigWorld.surface;
}

f32 seamShadowHeight(void *actor, s32 mode) {
    (void)mode;
    return ((const LevelActor *)actor)->position0.y - g_rig.floorY;
}

u8 *seamEnabledItem(void *actor) {
    (void)actor;
    return (u8 *)g_rigWorld.platform;
}

void seamTargetOffset(u8 *platform, CVector3 *offset) {
    (void)platform;
    *offset = g_rigWorld.platformStep;
}

f32 seamTargetHeight(u8 *platform) {
    (void)platform;
    return g_rigWorld.platformTurn;
}

uint32_t seamSoundAt(uint32_t cue, CVector3 position, intptr_t owner) {
    (void)position;
    (void)owner;
    if (g_rig.soundCount < RIG_SOUNDS)
        g_rig.sounds[g_rig.soundCount] = cue;
    g_rig.soundCount++;
    return 0;
}

int seamMove(LevelActor *actor, CVector3 destination, CCollisionInfo2_t *collision, f32 frameStep) {
    (void)collision;
    (void)frameStep;
    actor->position0 = destination;
    return 0;
}

void seamPlace(SharedPlayer *player, s32 model, s32 scale, s32 reset) {
    (void)model;
    (void)scale;
    (void)reset;
    g_rigWorld.placements++;
    g_rig.floorY = g_rigWorld.spawn.y; /* a spawn stands on a floor */
    player->actor.position0 = g_rigWorld.spawn;
    player->movementPosition = g_rigWorld.spawn;
}

void seamRelease(SharedPlayer *player) {
    (void)player;
    g_rigWorld.releases++;
}

void seamHeadBob(struct GameplayCamera *camera) {
    (void)camera;
}

s32 seamActorState(void *actor, void *controller, s32 action) {
    (void)actor;
    (void)controller;
    g_rigWorld.mountRequests++;
    g_rigWorld.mountAction = action;
    return 1;
}

int seamSequenceActive(void) {
    return 0;
}

f32 seamRandom(f32 range) {
    return range * 0.5f;
}

/* Fills the stack the next calls will use, so an unset local in the game reads the fill. */
static __attribute__((noinline)) void poisonStack(int fill) {
    volatile u8 scratch[16384];
    for (size_t i = 0; i < sizeof scratch; i++)
        scratch[i] = (u8)fill;
}

/* Every field locomotion reads is set by name over the fill, so a read of anything else shows up as
 * a digest that follows the fill. */
static void resetPlayer(Rig *rig) {
    SharedPlayer *p = &rig->player;
    memset(&p->actor, 0, sizeof p->actor);
    memset(&p->weapon, 0, sizeof p->weapon);
    p->controlKind = 1;
    p->playerIndex = 0;
    p->record = &rig->record;
    p->view = NULL;
    p->slot = 1;
    p->health = 25600;
    p->computerControlled = 0;
    p->controller = &rig->pad;
    p->character = g_playerActionStateHandlers;
    p->currentItem = 0;
    p->stick = p->strafe = p->liftInput = p->pitchInput = 0.0f;
    p->inputFlags = p->actionFlags = p->heldInput = 0;
    p->movementSpeed = p->sideSpeed = p->verticalSpeed = 0.0f;
    p->onGround = 1;
    p->jumpDelay = 0.0f;
    p->jumpCooldown = 0.0f;
    memset(&p->movementPosition, 0, sizeof p->movementPosition);
    memset(&p->previousTargetPosition, 0, sizeof p->previousTargetPosition);
    memset(&p->weaponOffset, 0, sizeof p->weaponOffset);
    memset(&p->mountOffset, 0, sizeof p->mountOffset);
    p->lift = p->crouch = p->swim = p->kickPitch = 0.0f;
    p->forceCrouch = 0;
    p->movementRate = 1.0f;
    p->movementTimeScale = 0.0f;
    p->mount = NULL;
    p->mountKind = 0;
    p->rideTime = p->bump = 0.0f;
    p->surfaced = 0;
    p->frozen = 0;
    p->locked = 0;
    p->zoomed = 0;
    p->zoom = 0.0f;
    p->smoothedZoom = 0.0f;
    p->actor.rotation.w = 1.0f; /* upright: the swim thrust is built on this turn */
    p->pitch = p->viewPitch = p->strideRoll = 0.0f;
    p->strideSign = 1.0f;
    p->turnAccumulator = 0.0f;
    p->sway[0] = p->sway[1] = p->sway[2] = 0.0f;
    p->bobSpeed = p->bobStrength = 0.0f;
    p->boostCooldown = p->forwardBoostSpeed = p->boostStrength = 0.0f;
    p->soundTime = 0.0f;
    p->collisionState = 0;
    p->animationId = 1;
    p->actionState = STATE_STAND;
    p->previousActionState = STATE_STAND;
    p->stateTimer = 0;
    p->previousTimer = 0;
    p->stateTime = 0.0f;
}

Rig *Rig_Fresh(int fill) {
    Rig *rig = &g_rig;
    memset(rig, fill, sizeof *rig);
    memset(&g_rigWorld, 0, sizeof g_rigWorld);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&rig->record, 0, sizeof rig->record);
    memset(&rig->pad, 0, sizeof rig->pad);
    memset(rig->definition, 0, sizeof rig->definition);
    memset(&rig->in, 0, sizeof rig->in);
    memset(rig->sounds, 0, sizeof rig->sounds);
    rig->floorY = 0.0f;
    rig->soundCount = 0;
    rig->digest = UINT64_C(14695981039346656037);
    rig->record.yawSensitivity = 128;
    rig->record.sensitivity = 128;

    /* A character that can jump and climb, with unit jump and walk factors. */
    ((struct Model *)rig->definition)->kind = 1;
    ((struct Model *)rig->definition)->flags = 3;
    ((struct Model *)rig->definition)->height = 91.0f;
    ((Resource_u1 *)rig->definition)->value20 = 1.0f;

    resetPlayer(rig);
    rig->player.actor.definition = rig->definition;
    rig->player.actor.behavior.animation = (void *)&rig->player;
    rig->player.actor.flags = 0x100000; /* a player's body */
    rig->player.actor.motionState = BODY_GROUND;
    g_frameElapsedTime = 0.0f;
    CCollision_Initialize();
    poisonStack(fill);
    return rig;
}

LevelActor *Rig_Body(Rig *rig) {
    return &rig->player.actor;
}

void Rig_Enter(Rig *rig, int state) {
    Test_Check(Player_SetPlayerState(&rig->player, Rig_Body(rig), state) == 1,
               "the state is entered");
}

float Rig_Step(int hz) {
    return (float)GAME_TIME_UNITS_PER_SECOND / (float)hz;
}

bool Rig_Heard(const Rig *rig, uint32_t cue) {
    for (int i = 0; i < rig->soundCount && i < RIG_SOUNDS; i++) {
        if (rig->sounds[i] == cue)
            return true;
    }
    return false;
}

static void mixBytes(Rig *rig, const void *data, size_t size) {
    const u8 *bytes = data;
    for (size_t i = 0; i < size; i++)
        rig->digest = (rig->digest ^ bytes[i]) * UINT64_C(1099511628211);
}

#define MIX(value) mixBytes(rig, &(value), sizeof(value))

void Rig_Mix(Rig *rig) {
    SharedPlayer *p = &rig->player;
    LevelActor *body = Rig_Body(rig);
    MIX(body->position0);
    MIX(body->position1);
    MIX(body->yaw);
    MIX(body->motionState);
    MIX(p->actionState);
    MIX(p->stateTimer);
    MIX(p->stateTime);
    MIX(p->animationId);
    MIX(p->movementSpeed);
    MIX(p->sideSpeed);
    MIX(p->forwardBoostSpeed);
    MIX(p->boostStrength);
    MIX(p->boostCooldown);
    MIX(p->movementPosition);
    MIX(p->previousTargetPosition);
    MIX(p->pitch);
    MIX(p->kickPitch);
    MIX(p->strideRoll);
    MIX(p->strideSign);
    MIX(p->turnAccumulator);
    MIX(p->sway);
    MIX(p->crouch);
    MIX(p->rideTime);
    MIX(p->bump);
    MIX(p->lift);
    MIX(p->weaponOffset);
    MIX(p->soundTime);
    MIX(rig->soundCount);
    MIX(rig->sounds);
}

void Rig_Tick(Rig *rig, int hz) {
    SharedPlayer *p = &rig->player;
    LevelActor *body = Rig_Body(rig);
    ActorMotion motion;
    const float dt = Rig_Step(hz);
    const CVector3 from = body->position0;

    g_frameElapsedTime = dt;
    p->stick = rig->in.stick;
    p->strafe = rig->in.strafe;
    p->liftInput = rig->in.lift;
    p->pitchInput = rig->in.pitch;
    p->inputFlags = rig->in.held;
    p->actionFlags = rig->in.pressed;
    p->heldInput = rig->in.dodge;
    p->movementTimeScale = dt * p->movementRate;
    p->stateTime += dt;
    /* The body update's rule: the delay grows only off the ground, off a wall and out of a wade. */
    if (body->position0.y > rig->floorY && p->actionState != STATE_CLIMB &&
        ((u32)body->motionState & (u32)BODY_WADE) == 0U)
        p->jumpDelay += dt;
    else
        p->jumpDelay = 0.0f;
    p->movementPosition = body->position0;

    if (g_playerActionStateHandlers[p->actionState].update != NULL) {
        g_playerActionStateHandlers[p->actionState].update(p, body, g_frameElapsedTime);
    }

    memset(&motion, 0, sizeof motion);
    motion.motionSettings = g_playerActionStateHandlers[p->actionState].collisionInfo;
    motion.orientationActive = 1;
    motion.candidateIndex = 1;
    motion.orientation = body->position1;
    motion.end = p->movementPosition;
    CCollision_IntegrateGravityAndDrag(&motion, g_frameElapsedTime);
    if (motion.end.y <= rig->floorY && motion.orientation.y <= 0.0f) {
        motion.end.y = rig->floorY;
        motion.orientation.y = 0.0f;
    }
    body->position0 = motion.end;
    body->position1 = motion.orientation;
    p->movementPosition = motion.end;
    p->verticalSpeed = hypotf(body->position0.x - from.x, body->position0.z - from.z) / dt;
    rig->in.pressed = 0;
    Rig_Mix(rig);
}

void Rig_Run(Rig *rig, int hz, float seconds) {
    const int ticks = (int)lroundf(seconds * (float)hz);
    for (int i = 0; i < ticks; i++)
        Rig_Tick(rig, hz);
}
