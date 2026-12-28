/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One second of a player turning, swimming and walking. The players stay zoomed and in motion, so
 * no state change that needs a loaded level is requested. */
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "digest.h"

extern float g_frameElapsedTime;

extern void Player_UpdateSwimmingState(SharedPlayer *player, struct LevelActor *body, float frameStep);
extern void Playerai_UpdateWalkingMovement(struct SharedPlayer *player, struct LevelActor *body, float frameStep);

static SharedPlayer player;
static LevelActor body;
static Shared_PlayerSettingsRecord profile;

static void start_player(const Case *at) {
    memset(&player, 0, sizeof player);
    memset(&body, 0, sizeof body);
    memset(&profile, 0, sizeof profile);
    g_frameElapsedTime = frame_step(at);
    profile.yawSensitivity = 160;
    profile.sensitivity = 96;
    player.record = &profile;
    player.zoomed = 1;
    player.movementTimeScale = frame_step(at);
    player.movementPosition.x = at->width * 0.5f;
    player.movementPosition.z = at->depth * 0.5f;
    body.position0 = player.movementPosition;
    body.yaw = 0.75f;
}

/* Stick, pitch, lift and strafe input that changes four times a second. */
static void steer(const Case *at, int tick) {
    const int phase = tick * 4 / at->hz;

    player.stick = (float)(phase % 3 - 1) * 0.75f;
    player.pitchInput = (float)(phase % 2) - 0.5f;
    player.strafe = (float)((phase + 1) % 3 - 1) * 0.5f;
}

static void digest_player(Digest *digest) {
    digest_floats(digest, &player.movementPosition, 3);
    digest_float(digest, player.movementSpeed);
    digest_float(digest, player.sideSpeed);
    digest_float(digest, player.pitch);
    digest_float(digest, player.stateTime);
    digest_float(digest, body.yaw);
    digest_int(digest, player.animationId);
}

static void swim_scenario(Digest *digest, const Case *at) {
    start_player(at);
    body.motionState = 0x100;
    for (int tick = 0; tick < at->hz; tick++) {
        steer(at, tick);
        player.liftInput = (tick * 3 / at->hz) == 1 ? 0.0f : 0.75f;
        player.stateTime += g_frameElapsedTime;
        Player_UpdateSwimmingState(&player, &body, g_frameElapsedTime);
        body.yaw += player.turnAccumulator * g_frameElapsedTime / 64.0f;
        digest_player(digest);
        digest_float(digest, player.turnAccumulator);
        digest_float(digest, player.kickPitch);
        digest_float(digest, player.strideRoll);
        digest_float(digest, player.strideSign);
    }
}

/* The walk turns the body through the view angles, thrusts along its yaw and keeps the footstep
 * time. */
static void walk_scenario(Digest *digest, const Case *at) {
    start_player(at);
    body.motionState = 0x4000;
    player.onGround = 1;
    for (int tick = 0; tick < at->hz; tick++) {
        steer(at, tick);
        player.liftInput = 0.5f;
        player.verticalSpeed = (float)(tick % 5);
        player.crouch = (tick * 2 / at->hz) ? 1.0f : 0.0f;
        Playerai_UpdateWalkingMovement(&player, &body, g_frameElapsedTime);
        digest_player(digest);
        digest_float(digest, player.soundTime);
        digest_float(digest, player.strideRoll);
        digest_float(digest, player.forwardBoostSpeed);
        digest_float(digest, player.boostStrength);
        digest_float(digest, player.weaponOffset.y);
    }
}

int main(void) {
    check_scenario("swim", swim_scenario, 16);
    check_scenario("walk", walk_scenario, 16);
    return 0;
}
