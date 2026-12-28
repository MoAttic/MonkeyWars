/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Riding a mount, standing on a moving platform, recovery from out of bounds and the velocity
 * resets. */
#include "locomotion_rig.h"

extern void Playerai_UpdateMountedMovement(SharedPlayer *player, LevelActor *body, f32 frameStep);
extern void Actor_ApplySupportingPlatformMotion(LevelActor *body, void *unused, f32 frameStep);
extern void Playerai_RecoverOutOfBoundsActor(SharedPlayer *player, LevelActor *body);
extern void Playerai_ResetMotionAndSelectIdleAnimation(SharedPlayer *player);
extern void Player_ResetMovementInput(SharedPlayer *player, LevelActor *body);
extern void Player_ZeroBodyVelocity(SharedPlayer *player, LevelActor *body);
extern float g_frameElapsedTime;

static const int rates[] = {37, 60, 144, 984};
enum { RATES = sizeof rates / sizeof rates[0] };

/* The standalone recovery unit has no caller in the game and nothing under code/ defines its
 * margin. The game links because the linker drops the unit. The value here is the margin written
 * into the body update, which is the live path. */
f32 g_playerOutOfBoundsAndMarkerHeightConstants = 5120.0f;

static LevelActor mount;

static Rig *rider(void) {
    Rig *rig = Rig_Fresh(0);
    memset(&mount, 0, sizeof mount);
    mount.behavior.state = 46; /* a charging mount keeps its speed over bumps */
    rig->player.mount = &mount;
    return rig;
}

/* One tick of riding. The mounted update is not a state of the table: it runs on its own. */
static void ride(Rig *rig, int hz, float seconds) {
    SharedPlayer *p = &rig->player;
    const int ticks = (int)lroundf(seconds * (float)hz);
    for (int i = 0; i < ticks; i++) {
        g_frameElapsedTime = Rig_Step(hz);
        p->stick = rig->in.stick;
        p->strafe = rig->in.strafe;
        p->liftInput = rig->in.lift;
        p->heldInput = rig->in.dodge;
        p->actionFlags = rig->in.pressed;
        p->movementTimeScale = g_frameElapsedTime;
        Playerai_UpdateMountedMovement(p, Rig_Body(rig), g_frameElapsedTime);
        rig->in.pressed = 0;
        rig->in.dodge = 0;
    }
}

static void mounted(int hz) {
    Rig *rig = rider();
    rig->in.lift = 1.0f;
    ride(rig, hz, 12.0f);
    Test_Check(Rig_Near(rig->player.movementSpeed, 34.5599976f, 0.001f),
               "a mount is faster than the walk");
    rig->in.lift = -1.0f;
    ride(rig, hz, 12.0f);
    Test_Check(Rig_Near(rig->player.movementSpeed, -21.5999985f, 0.001f), "and slower in reverse");

    rig = rider();
    rig->in.dodge = 8;
    ride(rig, hz, 1.0f / (float)hz);
    Test_Check(g_rigWorld.mountRequests == 1 && g_rigWorld.mountAction == 46,
               "a charge asks the mount to charge");
    Test_Check(rig->player.movementSpeed > 34.56f, "and bursts past the limit");
    rig->in.lift = 1.0f;
    ride(rig, hz, 12.0f);
    Test_Check(rig->player.movementSpeed <= 34.561f, "the burst wears off");

    rig = rider();
    rig->in.stick = 1.0f;
    ride(rig, hz, 0.5f);
    const float right = Rig_Body(rig)->yaw;
    rig = rider();
    rig->in.stick = -1.0f;
    ride(rig, hz, 0.5f);
    Test_Check(right != 0.0f && Rig_Near(Rig_Body(rig)->yaw, -right, 0.001f),
               "a mount turns both ways alike");

    rig = rider();
    rig->in.pressed = PRESS_JUMP;
    ride(rig, hz, 0.2f);
    Test_Check(rig->player.actionState == STATE_STAND && Rig_Body(rig)->position1.y == 0.0f,
               "a rider cannot jump");

    rig = rider();
    mount.behavior.state = 0;
    rig->in.lift = 1.0f;
    ride(rig, hz, 12.0f);
    float slowest = rig->player.movementSpeed;
    for (int i = 0; i < 64; i++) {
        ride(rig, hz, 1.0f / (float)hz);
        slowest = fminf(slowest, rig->player.movementSpeed);
    }
    Test_Check(slowest < 34.0f, "a walking mount loses speed on its bumps");

    rig = rider();
    rig->player.mountKind = 310;
    ride(rig, hz, 0.1f);
    Test_Check(rig->player.weaponOffset.y > 100.0f, "the tall mount lifts its rider");
}

static void platform(void) {
    static _Alignas(16) u8 definition[256];
    static LevelActor lift;
    Rig *rig = Rig_Fresh(0);
    LevelActor *body = Rig_Body(rig);
    memset(&lift, 0, sizeof lift);
    ((struct ActorDefinitionFlagsView *)definition)->kind = 2;
    lift.definition = definition;
    g_rigWorld.platform = &lift;
    g_rigWorld.platformStep = (CVector3){4.0f, 2.0f, -6.0f};
    g_rigWorld.platformTurn = 0.0f;
    body->position0 = (CVector3){10.0f, 0.0f, 20.0f};
    body->position1 = (CVector3){1.0f, 2.0f, 3.0f};
    Actor_ApplySupportingPlatformMotion(body, NULL, g_frameElapsedTime);
    Test_Check(body->position0.x == 14.0f && body->position0.y == 2.0f &&
                   body->position0.z == 14.0f,
               "a platform carries its rider");
    Test_Check(body->position1.x == 1.0f && body->position1.y == 2.0f && body->position1.z == 3.0f,
               "and leaves the rider's own velocity");

    body->motionState = BODY_WATER;
    g_rigWorld.platformStep.y = -2.0f;
    const CVector3 before = body->position0;
    Actor_ApplySupportingPlatformMotion(body, NULL, g_frameElapsedTime);
    Test_Check(body->position0.x == before.x && body->position0.y == before.y,
               "a sinking platform does not drag a swimmer");

    g_rigWorld.platformTurn = 0.5f;
    body->motionState = 0;
    body->yaw = 1.0f;
    Actor_ApplySupportingPlatformMotion(body, NULL, g_frameElapsedTime);
    Test_Check(body->yaw == 1.5f, "a turning platform turns its rider");
}

static void outOfBounds(int hz) {
    static Shared_Surface pit;
    Rig *rig = Rig_Fresh(0);
    LevelActor *body = Rig_Body(rig);
    g_world.resources.minimumCollisionY = -1000.0f;
    g_rigWorld.spawn = (CVector3){50.0f, 0.0f, 60.0f};

    body->position0 = (CVector3){5.0f, 0.0f, 6.0f};
    Playerai_RecoverOutOfBoundsActor(&rig->player, body);
    Test_Check(g_rigWorld.placements == 0 && rig->player.previousTargetPosition.x == 5.0f,
               "a grounded player is remembered and left alone");

    rig->floorY = -100000.0f;
    Rig_Enter(rig, STATE_AIR);
    int ticks = 0;
    while (g_rigWorld.placements == 0 && ticks < hz * 5) {
        Rig_Tick(rig, hz);
        Playerai_RecoverOutOfBoundsActor(&rig->player, body);
        ticks++;
    }
    Test_Check(g_rigWorld.placements == 1 && body->position0.x == 50.0f &&
                   body->position0.y == 0.0f,
               "a fall into the void ends at the spawn");
    Test_Check(rig->player.previousTargetPosition.x == 50.0f, "which is remembered");

    Test_Check(body->position1.y < 0.0f,
               "the recovery itself leaves the fall speed to the spawn placement");
    rig->player.movementSpeed = 9.0f;
    Playerai_ResetMotionAndSelectIdleAnimation(&rig->player);
    Test_Check(body->position1.x == 0.0f && body->position1.y == 0.0f && body->position1.z == 0.0f,
               "a respawn reset stops the body");
    Test_Check(rig->player.animationId == 1, "and idles it");

    memset(&pit, 0, sizeof pit);
    pit.flags = 0x4000;
    g_rigWorld.surface = &pit;
    body->position0.y = -5000.0f;
    body->position1.y = -700.0f;
    Playerai_RecoverOutOfBoundsActor(&rig->player, body);
    Test_Check(g_rigWorld.placements == 1 && body->position1.y == 0.0f,
               "a catching surface stops the fall instead");
}

static void resets(void) {
    Rig *rig = Rig_Fresh(0);
    LevelActor *body = Rig_Body(rig);
    rig->player.movementSpeed = 5.0f;
    rig->player.sideSpeed = -5.0f;
    body->position1 = (CVector3){1.0f, 2.0f, 3.0f};
    Player_ResetMovementInput(&rig->player, body);
    Test_Check(rig->player.movementSpeed == 0.0f && rig->player.sideSpeed == 0.0f,
               "a climb starts from rest");
    Test_Check(body->position1.x == 0.0f && body->position1.y == 0.0f && body->position1.z == 0.0f,
               "body too");
    body->position1 = (CVector3){1.0f, 2.0f, 3.0f};
    Player_ZeroBodyVelocity(&rig->player, body);
    Test_Check(body->position1.x == 0.0f && body->position1.y == 0.0f && body->position1.z == 0.0f,
               "fly mode starts from rest");
}

int main(void) {
    for (int i = 0; i < RATES; i++) {
        mounted(rates[i]);
        outOfBounds(rates[i]);
    }
    platform();
    resets();
    puts("locomotion_mounted_recovery: ok");
    return 0;
}
