/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Camera effects: damage shake, recoil kick, weapon sway settling, underwater tint and sway, the
 * orbit camera and the reset of a view and a player for a new life. */
#include "camera_view.h"

#include "CAMERA/FADE_AND_COLOR_BLEND_VIEWS.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"

extern u32 Weapon_UpdateShakeAxis(CShakeAxis *axis);
extern void Gsky_ResetHeadBob(GameplayCamera *camera);
extern void Gsky_ResetFadeState(void *camera);
extern void Camera_BlendEnvironmentColors(GameplayCamera *camera);
extern void Player_UpdateWeaponSwayAndBob(SharedPlayer *player, LevelActor *body, float frameStep);
extern void Player_UpdatePlayerCamera(SharedPlayer *player, LevelActor *body);
extern void Playerai_InitializeMovementAndAim(void *player);
extern s32 g_gameLoopFrameCount;

static void update(GameplayCamera *camera) {
    Camera_UpdateViewProjectionAndEffects(camera);
}

static void test_damage_shake(void) {
    view_world(1, (ViewSurface){640, 480}, 1.0f);
    GameplayCamera *camera = &view_cams[0];
    update(camera);
    const CVector3 rest = camera->position;

    view_shake(camera, 40.0f);
    float moved = 0.0f;
    int ticks = 0;
    for (; ticks < 400; ticks++) {
        update(camera);
        const float dx = camera->position.x - rest.x, dy = camera->position.y - rest.y,
                    dz = camera->position.z - rest.z;
        moved = fmaxf(moved, sqrtf(dx * dx + dy * dy + dz * dz));
        if (ticks > 4 && camera->shake.x.m_Amp == 0.0f && camera->shake.y.m_Amp == 0.0f &&
            camera->shake.z.m_Amp == 0.0f)
            break;
    }
    EXPECT(moved > 0.5f, "a damage shake moved the camera %g", moved);
    EXPECT(ticks < 400, "the shake never died away");
    update(camera);
    EXPECT(camera->position.x == rest.x && camera->position.y == rest.y &&
               camera->position.z == rest.z,
           "the camera rests at %g %g %g", camera->position.x, camera->position.y,
           camera->position.z);
}

static void test_recoil_kick(void) {
    view_world(1, (ViewSurface){640, 480}, 1.0f);
    GameplayCamera *camera = &view_cams[0];
    update(camera);
    const float rest_fov = camera->fovY;
    camera->kickStep = 0;
    float previous = 0.0f;
    for (int tick = 0; tick < 5; tick++) {
        update(camera);
        EXPECT(camera->kickStep == 10 * (tick + 1), "tick %d: kick step %u", tick,
               camera->kickStep);
        EXPECT(tick == 0 ? camera->stretchY == 5.0f : camera->stretchY < previous,
               "tick %d: stretch %g", tick, camera->stretchY);
        previous = camera->stretchY;
        EXPECT(tick != 0 || camera->fovY < rest_fov, "the kick did not change the lens: %g",
               camera->fovY);
    }
    update(camera);
    EXPECT(camera->kickStep == 50 && camera->stretchY == 1.0f && camera->fovY == rest_fov,
           "after the kick: step %u stretch %g fov %g", camera->kickStep, camera->stretchY,
           camera->fovY);
}

static void test_sway_settles(void) {
    view_world(1, (ViewSurface){640, 480}, 1.0f);
    SharedPlayer *player = &view_players[0];
    LevelActor body = {0};
    player->kickPitch = 0.4f;
    player->strideRoll = 0.3f;
    player->sway[0] = 0.5f;
    player->sway[1] = -0.5f;
    player->sway[2] = 0.2f;
    player->bobSpeed = 500.0f;
    player->bobStrength = 50.0f;
    Player_UpdateWeaponSwayAndBob(player, &body, g_frameElapsedTime);
    EXPECT(player->bobSpeed <= 21.0f && player->bobStrength <= 0.1f, "bob is not capped: %g %g",
           player->bobSpeed, player->bobStrength);
    for (int tick = 0; tick < 400; tick++) {
        player->stateTime += g_frameElapsedTime;
        Player_UpdateWeaponSwayAndBob(player, &body, g_frameElapsedTime);
    }
    EXPECT(player->sway[0] == 0.0f && player->sway[1] == 0.0f && player->sway[2] == 0.0f,
           "sway stays at %g %g %g", player->sway[0], player->sway[1], player->sway[2]);
    EXPECT(fabsf(player->kickPitch) < 1e-6f && fabsf(player->strideRoll) < 1e-6f, "kick %g roll %g",
           player->kickPitch, player->strideRoll);
    EXPECT(player->bobSpeed == 0.0f && player->bobStrength == 0.0f, "bob stays at %g %g",
           player->bobSpeed, player->bobStrength);

    /* A recoil cooldown holds the sway where it is. */
    player->sway[0] = 0.5f;
    player->jumpCooldown = 1.0f;
    Player_UpdateWeaponSwayAndBob(player, &body, g_frameElapsedTime);
    EXPECT(player->sway[0] == 0.5f, "a cooldown let the sway move to %g", player->sway[0]);
}

static void test_underwater(void) {
    view_world(1, (ViewSurface){640, 480}, 1.0f);
    GameplayCamera *camera = &view_cams[0];
    SharedPlayer *player = &view_players[0];

    /* A lens stretch that swings while the player is under water and stops when they surface. */
    Gsky_ResetHeadBob(camera);
    player->stateTimer = 0x40;
    float low = 1.0f, high = 0.0f;
    for (int tick = 0; tick < 200; tick++) {
        update(camera);
        EXPECT(camera->stretchX >= 0.8f && camera->stretchX <= 1.0f && camera->stretchY >= 0.9f &&
                   camera->stretchY <= 1.0f,
               "tick %d: stretch %g %g", tick, camera->stretchX, camera->stretchY);
        low = fminf(low, camera->stretchX);
        high = fmaxf(high, camera->stretchX);
    }
    EXPECT(high - low > 0.05f, "the under water lens held still: %g to %g", low, high);
    player->stateTimer = 0;
    update(camera);
    EXPECT(camera->stretchX == 1.0f && camera->stretchY == 1.0f, "surfaced stretch %g %g",
           camera->stretchX, camera->stretchY);

    /* The environment record of the floor holds a second set of colours and planes for under water.
     */
    static struct {
        u32 count, offset, end;
        u32 stride, records;
        union {
            ColorBlendRecord record;
            u8 bytes[SCENE_MODEL_RECORD_STRIDE];
        };
    } pack;
    pack.count = 1;
    pack.offset = 12;
    pack.end = sizeof pack;
    pack.stride = SCENE_MODEL_RECORD_STRIDE;
    pack.records = 1;
    pack.record = (ColorBlendRecord){.color = {10, 20, 30, 0},
                                     .heldColor = {0, 40, 200, 120},
                                     .n = 900,
                                     .heldN = 500,
                                     .a = 7000.0f,
                                     .b = 60.0f,
                                     .heldA = 2000.0f,
                                     .heldB = 50.0f};
    static u16 floor_index;
    void *const sections = g_world.modelSections;
    g_world.modelSections = (void *)&pack;
    g_gameLoopFrameCount = 1;
    camera->floorPoly = &floor_index;
    camera->lastKey = -1;
    for (int under = 1; under >= 0; under--) {
        player->stateTimer = under ? 0x40 : 0;
        Camera_BlendEnvironmentColors(camera);
        const u8 *want = under ? pack.record.heldColor : pack.record.color;
        EXPECT(memcmp(camera->color, want, 3) == 0, "under %d: tint %u %u %u", under,
               camera->color[0], camera->color[1], camera->color[2]);
        EXPECT(camera->fogNear == (under ? 500 : 900) &&
                   camera->farPlane == (under ? 2000.0f : 7000.0f),
               "under %d: fog %d far %g", under, camera->fogNear, camera->farPlane);
    }
    g_world.modelSections = sections;
}

/* The orbit view follows the body at a set distance and turns with the debug stick bits. */
static void test_orbit_follow(void) {
    view_world(1, (ViewSurface){640, 480}, 1.0f);
    SharedPlayer *player = &view_players[0];
    GameplayCamera *camera = &view_cams[0];
    LevelActor body = {0};
    player->controlKind = 2;
    g_playerDebugThrowHeadingOffset = 0.0f;
    g_playerDebugThrowDistance = 200.0f;
    for (int step = 0; step < 8; step++) {
        body.yaw = (float)step * 0.8f;
        body.position0 = (CVector3){(float)step * 100.0f, 5.0f, -(float)step * 50.0f};
        Player_UpdatePlayerCamera(player, &body);
        const float dx = camera->position.x - body.position0.x,
                    dz = camera->position.z - body.position0.z;
        EXPECT(close_to(sqrtf(dx * dx + dz * dz), 200.0f, 0.1f), "step %d: orbit radius %g", step,
               sqrtf(dx * dx + dz * dz));
        EXPECT(close_to(camera->position.y - body.position0.y, 81.92f, 0.01f),
               "step %d: orbit height %g", step, camera->position.y - body.position0.y);
    }
    player->inputFlags = 0x400;
    Player_UpdatePlayerCamera(player, &body);
    EXPECT(g_playerDebugThrowDistance > 200.0f, "the orbit did not push out");

    /* The first person eye never drops under its floor, however far the crouch and swim offsets
     * pull it. */
    player->controlKind = 1;
    player->inputFlags = 0;
    player->crouch = 1000.0f;
    Player_UpdatePlayerCamera(player, &body);
    EXPECT(camera->floorHeightOffset == 40.96f, "the eye floor is %g", camera->floorHeightOffset);
}

static void test_respawn_reset(void) {
    view_world(1, (ViewSurface){640, 480}, 1.0f);
    GameplayCamera *camera = &view_cams[0];
    camera->bobPhaseX = camera->bobPhaseY = 3.0f;
    camera->bobAmplitudeX = camera->bobRateX = 9.0f;
    camera->fadeParameterMode = camera->fadeParameterState = 2;
    camera->fadeParameterOne = camera->fadeParameterTwo = 7;
    camera->fadeScalarOne = camera->fadeScalarTwo = 0.25f;
    Gsky_ResetHeadBob(camera);
    Gsky_ResetFadeState(camera);
    EXPECT(camera->bobPhaseX == 0.0f && camera->bobPhaseY == 0.0f &&
               camera->bobAmplitudeX == 0.2f && camera->bobRateX == 1.57079649f,
           "the head bob was not reset");
    EXPECT(camera->fadeParameterMode == 0 && camera->fadeParameterState == 0 &&
               camera->fadeParameterOne == 0 && camera->fadeParameterTwo == 0 &&
               camera->fadeScalarOne == 1.0f && camera->fadeScalarTwo == 1.0f,
           "the fade was not reset");

    static struct ActionState states[64];
    SharedPlayer *player = &view_players[0];
    player->character = states;
    player->pitch = 0.9f;
    player->kickPitch = player->strideRoll = player->sway[0] = player->sway[1] = player->sway[2] =
        0.5f;
    player->zoomed = 1;
    player->smoothedZoom = player->targetZoom = 0.7f;
    player->crouch = player->swim = player->cameraHeightOffset = 12.0f;
    player->locked = player->frozen = 1;
    player->actor.position0 = (CVector3){1.0f, 2.0f, 3.0f};
    Playerai_InitializeMovementAndAim(player);
    EXPECT(player->pitch == 0.0f && player->kickPitch == 0.0f && player->strideRoll == 0.0f &&
               player->sway[0] == 0.0f && player->sway[1] == 0.0f && player->sway[2] == 0.0f,
           "a new life keeps view angles");
    EXPECT(player->zoomed == 0 && player->smoothedZoom == 0.0f && player->targetZoom == 0.0f,
           "a new life keeps zoom");
    EXPECT(player->crouch == 0.0f && player->swim == 0.0f && player->cameraHeightOffset == 0.0f &&
               !player->locked && !player->frozen,
           "a new life keeps body offsets or locks");
    EXPECT(player->movementPosition.x == 1.0f && player->movementPosition.z == 3.0f,
           "a new life is not at its body");
}

int main(void) {
    view_boot();
    test_damage_shake();
    test_recoil_kick();
    test_sway_settles();
    test_underwater();
    test_orbit_follow();
    test_respawn_reset();
    return view_finish("camera effects");
}
