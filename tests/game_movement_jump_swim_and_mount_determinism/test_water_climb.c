/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Wading, swimming, surfacing and the climbing state. The game keeps no breath or oxygen timer in
 * these states. */
#include "locomotion_rig.h"

extern s32 Player_TryEnterHitReactionState(void *player, void *body);
extern s32 Playerai_TryEnterBodyFlagState(void *player, void *body);
extern s32 Playerai_TryEnterMotionFlagState(void *player, void *body);

static const int rates[] = {37, 60, 144, 984};
enum { RATES = sizeof rates / sizeof rates[0] };

static Rig *swimmer(void) {
    Rig *rig = Rig_Fresh(0);
    Rig_Body(rig)->motionState = BODY_WATER;
    Test_Check(Player_TryEnterHitReactionState(&rig->player, Rig_Body(rig)) == 1,
               "water is noticed");
    Test_Check(rig->player.actionState == STATE_FLOAT_MOVING, "and the player swims");
    rig->floorY = -100000.0f;
    return rig;
}

/* The height the thrust alone moves the swimmer with the view pitched. */
static float dive(int hz, float pitch) {
    Rig *rig = swimmer();
    rig->in.pitch = pitch;
    Rig_Run(rig, hz, 1.0f);
    rig->in.lift = 1.0f;
    Rig_Run(rig, hz, 0.5f);
    Test_Check(rig->player.movementSpeed > 0.0f && rig->player.movementSpeed <= 15.36f,
               "the stroke thrusts");
    Test_Check(rig->player.animationId == 2210, "and shows");
    return Rig_Body(rig)->position0.y;
}

static void swimming(int hz) {
    const float level = dive(hz, 0.0f);
    const float one = dive(hz, 1.0f);
    const float other = dive(hz, -1.0f);
    Test_Check((one - level) * (other - level) < 0.0f, "the pitch steers the stroke up or down");

    Rig *rig = swimmer();
    float low = 0.0f, high = 0.0f;
    for (int i = 0; i < hz * 8; i++) {
        Rig_Tick(rig, hz);
        low = fminf(low, rig->player.sway[0]);
        high = fmaxf(high, rig->player.sway[0]);
    }
    Test_Check(low < -0.03f && high > 0.03f && high <= 0.0350f && low >= -0.0350f,
               "floating bobs within 2 degrees");
    Test_Check(rig->player.actionState == STATE_FLOAT_STILL, "a swimmer at rest floats still");

    rig = swimmer();
    rig->in.held = PRESS_JUMP;
    rig->in.pressed = PRESS_JUMP;
    Rig_Tick(rig, hz);
    Test_Check(Rig_Body(rig)->position1.y > 0.0f, "the jump button strokes upward");
    Rig_Run(rig, hz, 0.5f);
    Test_Check(Rig_Body(rig)->position0.y > 0.0f, "and rises");
}

static void surfacing(int hz, s32 contact, int after) {
    Rig *rig = swimmer();
    rig->floorY = 0.0f;
    Rig_Body(rig)->motionState = contact;
    Rig_Run(rig, hz, 0.1f);
    Test_Check(rig->player.actionState == STATE_FLOAT_STILL,
               "a moment out of the water keeps swimming");
    for (int i = 0; i < hz && rig->player.actionState == STATE_FLOAT_STILL; i++)
        Rig_Tick(rig, hz);
    Test_Check(rig->player.actionState == after, "then the player surfaces");
    Test_Check(Rig_Heard(rig, 734), "with its sound");
}

static void wading(int hz) {
    Rig *rig = Rig_Fresh(0);
    Rig_Body(rig)->motionState = BODY_WADE;
    Test_Check(Player_TryEnterHitReactionState(&rig->player, Rig_Body(rig)) == 1,
               "shallow water is noticed");
    Test_Check(rig->player.actionState == STATE_WADE, "and the player wades");
    rig->in.lift = 1.0f;
    Rig_Run(rig, hz, 1.0f);
    Test_Check(Rig_Near(rig->player.movementSpeed, 23.039999f, 0.001f), "wading has its own limit");
    Rig_Body(rig)->motionState = BODY_GROUND;
    Rig_Tick(rig, hz);
    Test_Check(rig->player.actionState == STATE_WALK, "leaving the water walks on");

    rig = Rig_Fresh(0);
    Rig_Body(rig)->motionState = BODY_WADE;
    Rig_Enter(rig, STATE_WADE);
    rig->in.held = PRESS_JUMP;
    rig->in.pressed = PRESS_JUMP;
    Rig_Tick(rig, hz);
    Test_Check(rig->player.actionState == STATE_JUMP, "a wading player can jump");
}

static Rig *climber(void) {
    Rig *rig = Rig_Fresh(0);
    Rig_Body(rig)->motionState = BODY_CLIMB_TOUCH;
    Test_Check(Playerai_TryEnterBodyFlagState(&rig->player, Rig_Body(rig)) == 1,
               "a climbable wall is taken");
    Test_Check(rig->player.actionState == STATE_CLIMB &&
                   Rig_Body(rig)->motionState == BODY_CLIMB_TOUCH + BODY_CLIMB,
               "and climbed");
    rig->floorY = -100000.0f;
    return rig;
}

static void climbing(int hz) {
    Rig *rig = climber();
    Rig_Run(rig, hz, 0.5f);
    Test_Check(Rig_Body(rig)->position0.y == 0.0f, "a still climber does not slide");

    rig->in.lift = 1.0f;
    Rig_Run(rig, hz, 1.0f);
    const float up = Rig_Body(rig)->position0.y;
    Test_Check(up > 10.0f && rig->player.animationId == 2630, "forward climbs up");
    rig->in.lift = -1.0f;
    Rig_Run(rig, hz, 2.0f);
    Test_Check(Rig_Body(rig)->position0.y < up && rig->player.animationId == 2620,
               "back climbs down");

    rig->in.lift = 0.0f;
    rig->in.strafe = 1.0f;
    const float x = Rig_Body(rig)->position0.x;
    Rig_Run(rig, hz, 1.0f);
    Test_Check(fabsf(Rig_Body(rig)->position0.x - x) > 1.0f, "strafe moves along the wall");

    rig->in.strafe = 0.0f;
    Rig_Run(rig, hz, 2.0f);
    Test_Check(rig->player.movementSpeed == 0.0f && rig->player.sideSpeed == 0.0f,
               "letting go of the stick stops");

    rig->in.held = PRESS_JUMP;
    rig->in.pressed = PRESS_JUMP;
    Rig_Tick(rig, hz);
    Test_Check(rig->player.actionState == STATE_JUMP, "the button jumps off the wall");
    Test_Check(hypotf(Rig_Body(rig)->position1.x, Rig_Body(rig)->position1.z) > 0.0f,
               "away from it");

    rig = climber();
    Rig_Body(rig)->motionState = 0;
    Rig_Tick(rig, hz);
    Test_Check(rig->player.actionState == STATE_JUMP, "running off the wall releases the climb");
}

/* The wall's material picks the step sound from three entries of the stride sound table. */
static void climbSounds(void) {
    static const s32 materials[] = {0x200, 0x400, 0x800, 0};
    for (int i = 0; i < 4; i++) {
        Rig *rig = climber();
        g_gameSettings.local = 1;
        Rig_Body(rig)->motionState += materials[i];
        rig->in.lift = 1.0f;
        Rig_Run(rig, 60, 8.0f);
        Test_Check(rig->soundCount > 0, "climbing strides are heard on every material");
    }
}

/* The stride sound table ends after the fifteenth character. A later one climbs without reading past it. */
static void climbSoundsPastTheTable(void) {
    for (s32 character = 15; character < 19; character++) {
        Rig *rig = climber();
        g_gameSettings.local = 1;
        rig->player.slot = character;
        rig->soundCount = 0;
        rig->in.lift = 1.0f;
        Rig_Run(rig, 60, 8.0f);
        Test_Check(rig->soundCount > 0, "a later character still strides");
        for (int i = 0; i < rig->soundCount && i < RIG_SOUNDS; i++) {
            Test_Check(rig->sounds[i] == (uint32_t)STRIDE_SOUND_NONE, "with no sound of the table");
        }
    }
    Test_Check(strideSound(14) == 1 && strideSound(10) == STRIDE_SOUND_NONE, "the last and the silent entry");
    Test_Check(strideSound(-1) == STRIDE_SOUND_NONE && strideSound(15) == STRIDE_SOUND_NONE, "nothing outside");
}

static void floatPose(int hz) {
    Rig *rig = Rig_Fresh(0);
    rig->floorY = -100000.0f;
    Rig_Body(rig)->motionState = 0x20000;
    Test_Check(Playerai_TryEnterMotionFlagState(&rig->player, Rig_Body(rig)) == 1,
               "the lift is noticed");
    Test_Check(rig->player.actionState == STATE_FLOAT_POSE, "and the player floats");
    Rig_Run(rig, hz, 1.0f);
    Test_Check(rig->player.actionState == STATE_FLOAT_POSE, "while the lift holds");
    Rig_Body(rig)->motionState = 0;
    Rig_Run(rig, hz, 0.1f);
    Test_Check(rig->player.actionState != STATE_FLOAT_POSE, "and leaves with it");
}

int main(void) {
    for (int i = 0; i < RATES; i++) {
        swimming(rates[i]);
        surfacing(rates[i], BODY_GROUND, STATE_STAND);
        surfacing(rates[i], 0, STATE_WADE);
        wading(rates[i]);
        climbing(rates[i]);
        floatPose(rates[i]);
    }
    climbSounds();
    climbSoundsPastTheTable();
    puts("locomotion_water_climb: ok");
    return 0;
}
