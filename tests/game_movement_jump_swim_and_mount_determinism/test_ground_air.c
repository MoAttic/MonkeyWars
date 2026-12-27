/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Walking, the stick curve, friction, speed modifiers, jumping, gravity, air control, leaping and
 * landing. */
#include "locomotion_rig.h"

#include "COMMON/RUNTIME_DECLARATIONS.H"

extern void Player_UpdateMovementSpeedFactor(void *player, void *body,
                                             PlayerGroundContactView *ground);

static const int rates[] = {37, 60, 144, 984};
enum { RATES = sizeof rates / sizeof rates[0] };

/* The upright walk runs on the jump movement table: forward 30.72, strafe 35.84. The ground table,
 * with half those limits, is the crouched one. */
static void groundSpeeds(int hz) {
    Rig *rig = Rig_Fresh(0);
    rig->in.lift = 1.0f;
    Rig_Tick(rig, hz);
    Test_Check(rig->player.actionState == STATE_WALK, "the stick starts the walk");
    Rig_Tick(rig, hz);
    const float first = rig->player.movementSpeed;
    Test_Check(first > 0.0f && first < 30.72f,
               "the walk accelerates and does not jump to full speed");
    Rig_Run(rig, hz, 1.0f);
    Test_Check(Rig_Near(rig->player.movementSpeed, 30.72f, 0.001f),
               "full stick reaches the forward limit");
    Test_Check(rig->player.animationId == 2010, "walking forward animates forward");
    Test_Check(Rig_Body(rig)->position0.z < -100.0f && fabsf(Rig_Body(rig)->position0.x) < 0.01f,
               "a heading of zero walks towards negative z");

    rig->in.lift = 0.0f;
    Rig_Run(rig, hz, 0.1f);
    Test_Check(rig->player.movementSpeed > 0.0f && rig->player.movementSpeed < 30.72f,
               "friction takes time");
    Rig_Run(rig, hz, 0.5f);
    Test_Check(rig->player.movementSpeed == 0.0f && rig->player.actionState == STATE_STAND,
               "friction stops the player, who stands");

    rig->in.lift = 0.5f;
    Rig_Run(rig, hz, 1.0f);
    Test_Check(Rig_Near(rig->player.movementSpeed, 15.36f, 0.001f),
               "half stick holds half the limit");
    rig->in.lift = -1.0f;
    Rig_Run(rig, hz, 1.5f);
    Test_Check(Rig_Near(rig->player.movementSpeed, -30.72f, 0.001f) &&
                   rig->player.animationId == 2015,
               "back stick reverses at the same limit");

    rig->in.lift = 0.0f;
    rig->in.strafe = -1.0f;
    Rig_Run(rig, hz, 1.5f);
    Test_Check(Rig_Near(rig->player.sideSpeed, -35.84f, 0.001f) && rig->player.animationId == 2050,
               "left strafe has its own limit and animation");
    rig->in.strafe = 1.0f;
    Rig_Run(rig, hz, 1.5f);
    Test_Check(Rig_Near(rig->player.sideSpeed, 35.84f, 0.001f) && rig->player.animationId == 2060,
               "right strafe mirrors it");

    rig->in.lift = 1.0f;
    Rig_Run(rig, hz, 1.0f);
    const CVector3 from = Rig_Body(rig)->position0;
    Rig_Tick(rig, hz);
    const float step =
        hypotf(Rig_Body(rig)->position0.x - from.x, Rig_Body(rig)->position0.z - from.z);
    Test_Check(step <= 35.84f * Rig_Step(hz) * 1.001f,
               "a diagonal is no faster than the larger limit");
}

/* The movement tables of the cartridge. The feel of the game is these numbers, so no change of the input may touch them. */
static void movementConstants(void) {
    static const float upright[6] = {10.24f, 30.72f, 13.44f, 10.24f, 35.84f, 13.44f};
    static const float crouched[6] = {5.12f, 15.36f, 3.84f, 5.12f, 17.92f, 3.84f};
    const struct {
        const Tuning *table;
        const float *want;
    } tables[] = {{&g_playerJumpMovementParameters, upright}, {&g_playerGroundMovementParameters, crouched}};
    for (size_t i = 0; i < sizeof tables / sizeof tables[0]; i++) {
        const Tuning *at = tables[i].table;
        const float *want = tables[i].want;
        Test_Check(Rig_Near(at->acceleration, want[0], 1e-5f) && Rig_Near(at->speedLimit, want[1], 1e-5f) &&
                       Rig_Near(at->speedDecay, want[2], 1e-5f),
                   "the forward acceleration, limit and friction");
        Test_Check(Rig_Near(at->strafeAccelerationOrBoostSpeed, want[3], 1e-5f) &&
                       Rig_Near(at->strafeLimitOrBoostDecay, want[4], 1e-5f) &&
                       Rig_Near(at->strafeDecayOrLiftAcceleration, want[5], 1e-5f),
                   "the strafe acceleration, limit and friction");
    }
}

/* What the movement keys give the player: a run at the limits, the slant between two keys, the walk of a held Shift and the
 * run once it is let go. A push eased at full speed keeps the speed until the stick is at rest, on the cartridge as here, so
 * Shift pressed in a run walks from the next step off. */
static void keySpeeds(int hz) {
    static const float slant = 0.70710678f;
    Rig *rig = Rig_Fresh(0);
    rig->in.lift = 1.0f;
    Rig_Run(rig, hz, 1.0f);
    Test_Check(Rig_Near(rig->player.movementSpeed, 30.72f, 0.001f), "a key runs at the forward limit");
    rig->in.lift = 0.5f;
    Rig_Run(rig, hz, 1.0f);
    Test_Check(Rig_Near(rig->player.movementSpeed, 30.72f, 0.001f), "an eased push keeps the speed of the run");
    rig->in.lift = 0.0f;
    Rig_Run(rig, hz, 1.0f);
    Test_Check(rig->player.movementSpeed == 0.0f, "until the stick rests");
    rig->in.lift = 0.5f;
    Rig_Run(rig, hz, 1.0f);
    Test_Check(Rig_Near(rig->player.movementSpeed, 15.36f, 0.001f), "Shift walks at half of it");
    rig->in.lift = 1.0f;
    Rig_Run(rig, hz, 1.0f);
    Test_Check(Rig_Near(rig->player.movementSpeed, 30.72f, 0.001f), "and runs again when it is let go");
    rig = Rig_Fresh(0);
    rig->in.lift = slant;
    rig->in.strafe = slant;
    Rig_Run(rig, hz, 1.0f);
    Test_Check(Rig_Near(rig->player.movementSpeed, 30.72f * slant, 0.001f) &&
                   Rig_Near(rig->player.sideSpeed, 35.84f * slant, 0.001f),
               "two keys share the limits by the slant");
}

static void turning(int hz) {
    Rig *rig = Rig_Fresh(0);
    rig->in.stick = 1.0f;
    Rig_Run(rig, hz, 0.5f);
    const float right = Rig_Body(rig)->yaw;
    rig = Rig_Fresh(0);
    rig->in.stick = -1.0f;
    Rig_Run(rig, hz, 0.5f);
    Test_Check(right != 0.0f && Rig_Near(Rig_Body(rig)->yaw, -right, 0.001f),
               "the stick turns both ways alike");
}

static float factor(Rig *rig, PlayerGroundContactView *ground) {
    Player_UpdateMovementSpeedFactor(&rig->player, Rig_Body(rig), ground);
    return rig->player.movementRate;
}

static void speedModifiers(void) {
    Rig *rig = Rig_Fresh(0);
    MovementDescriptor *character = (MovementDescriptor *)rig->definition;
    PlayerGroundContactView mud = {0};
    mud.speedFactor = 0.5f;
    mud.flags = 0x800;
    character->speed = 1.25f;
    Rig_Body(rig)->motionState = 0;

    Test_Check(factor(rig, NULL) == 1.25f, "the character sets the speed factor");
    Test_Check(factor(rig, &mud) == 0.625f, "slow ground scales it");
    ((u8 *)&g_gameSettings)[29] = 1;
    ((Shared_Game *)&g_gameSettings)->speedFactor = 2.0f;
    Test_Check(factor(rig, NULL) == 2.5f, "the match option scales it");

    rig->player.movementRate = factor(rig, NULL);
    rig->in.lift = 1.0f;
    Rig_Run(rig, 60, 1.0f);
    const float fast = -Rig_Body(rig)->position0.z;
    rig = Rig_Fresh(0);
    rig->in.lift = 1.0f;
    Rig_Run(rig, 60, 1.0f);
    Test_Check(Rig_Near(fast, -Rig_Body(rig)->position0.z * 2.5f, 0.1f),
               "the factor scales the distance covered");
}

static void crouchStance(int hz) {
    Rig *rig = Rig_Fresh(0);
    Rig_Enter(rig, STATE_CROUCH);
    Test_Check(rig->player.animationId == 2660, "the crouch starts at rest");
    rig->in.held = 0x10; /* the ground state holds while this is down */
    rig->in.lift = 1.0f;
    Rig_Run(rig, hz, 0.5f);
    Test_Check(rig->player.actionState == STATE_CROUCH && rig->player.animationId == 2661,
               "it moves forward");
    Test_Check(Rig_Near(rig->player.movementSpeed, 15.36f, 0.001f), "at the crouched limit");
    rig->in.held = 0;
    Rig_Tick(rig, hz);
    Test_Check(rig->player.actionState == STATE_WALK, "letting go stands up into the walk");
    rig->in.lift = 0.0f;
    Rig_Run(rig, hz, 0.5f);
    Test_Check(rig->player.actionState == STATE_STAND, "and a released stick stands still");
}

/* Returns the apex and leaves the player landed. */
static float jump(int hz, float holdSeconds, float run) {
    Rig *rig = Rig_Fresh(0);
    rig->in.lift = run;
    if (run != 0.0f)
        Rig_Run(rig, hz, 1.0f);
    rig->in.held = PRESS_JUMP;
    rig->in.pressed = PRESS_JUMP;
    Rig_Tick(rig, hz);
    Test_Check(rig->player.actionState == STATE_JUMP, "the button jumps from the ground");

    float apex = 0.0f;
    float elapsed = 0.0f;
    bool fell = false;
    while (elapsed < 2.0f) {
        if (elapsed >= holdSeconds)
            rig->in.held = 0;
        Rig_Tick(rig, hz);
        elapsed += 1.0f / (float)hz;
        apex = fmaxf(apex, Rig_Body(rig)->position0.y);
        fell = fell || (rig->player.actionState == STATE_AIR && Rig_Body(rig)->position1.y < 0.0f);
        if (rig->player.actionState == STATE_STAND ||
            (fell && rig->player.actionState == STATE_WALK))
            break;
    }
    Test_Check(fell, "gravity turns the jump into a fall");
    Test_Check(elapsed < 2.0f && Rig_Body(rig)->position0.y == 0.0f,
               "the player lands and leaves the air state");
    return apex;
}

static void jumping(void) {
    float apex[RATES];
    for (int i = 0; i < RATES; i++) {
        apex[i] = jump(rates[i], 1.0f, 0.0f);
        Test_Check(apex[i] > 80.0f && apex[i] < 150.0f, "a held jump reaches its height");
        Test_Check(jump(rates[i], 0.0f, 0.0f) < apex[i] - 10.0f, "a tap jumps lower than a hold");
        jump(rates[i], 1.0f, 1.0f);
    }
    for (int i = 1; i < RATES; i++) {
        Test_Check(Rig_Near(apex[i], apex[0], apex[0] * 0.15f),
                   "the apex barely depends on the tick rate");
    }
}

static void jumpRefusals(void) {
    Rig *rig = Rig_Fresh(0);
    ((struct Model *)rig->definition)->flags = 1;
    rig->in.pressed = PRESS_JUMP;
    Rig_Tick(rig, 60);
    Test_Check(rig->player.actionState == STATE_STAND,
               "a character without the jump flag stays down");

    rig = Rig_Fresh(0);
    rig->player.jumpCooldown = 1.0f;
    rig->in.pressed = PRESS_JUMP;
    Rig_Tick(rig, 60);
    Test_Check(rig->player.actionState == STATE_STAND, "a cooldown refuses the jump");

    rig = Rig_Fresh(0);
    rig->player.zoomed = 1;
    rig->in.pressed = PRESS_JUMP;
    Rig_Tick(rig, 60);
    Test_Check(rig->player.actionState == STATE_STAND, "a zoomed player does not jump");
}

/* A knock back and air control are carried side by side: their sum is the flight with both. */
static CVector3 flight(int hz, float knock, float lift) {
    Rig *rig = Rig_Fresh(0);
    Rig_Enter(rig, STATE_AIR);
    rig->floorY = -100000.0f;
    Rig_Body(rig)->position0.y = 500.0f;
    Rig_Body(rig)->position1.x = knock;
    rig->in.lift = lift;
    Rig_Run(rig, hz, 0.5f);
    Test_Check(rig->player.actionState == STATE_AIR, "the flight stays airborne");
    Test_Check(Rig_Body(rig)->position1.x == knock, "the air takes nothing from a knock");
    return Rig_Body(rig)->position0;
}

static void airControl(int hz) {
    const CVector3 knocked = flight(hz, 200.0f, 0.0f);
    const CVector3 steered = flight(hz, 0.0f, 1.0f);
    const CVector3 both = flight(hz, 200.0f, 1.0f);
    /* Half a second in whole ticks. */
    const float flown = (float)lroundf(0.5f * (float)hz) / (float)hz;
    Test_Check(Rig_Near(knocked.x, 200.0f * flown, 1.0f) && knocked.y < 500.0f,
               "a knock carries and gravity pulls");
    Test_Check(steered.z < -50.0f, "the stick steers in the air");
    Test_Check(Rig_Near(both.x, knocked.x + steered.x, 0.1f) &&
                   Rig_Near(both.z, knocked.z + steered.z, 0.1f) &&
                   Rig_Near(both.y, knocked.y, 0.1f),
               "knock and control blend by addition");
}

static float leap(int hz, float side) {
    Rig *rig = Rig_Fresh(0);
    rig->in.strafe = side;
    rig->player.strafe = side;
    Rig_Enter(rig, STATE_LEAP);
    bool fell = false;
    for (int i = 0; i < hz * 3; i++) {
        Rig_Tick(rig, hz);
        fell = fell || rig->player.actionState == STATE_LEAP_FALL;
        if (fell && rig->player.actionState == STATE_STAND)
            break;
        if (fell)
            rig->in.strafe = 0.0f;
    }
    Test_Check(fell && Rig_Body(rig)->position0.y == 0.0f, "a side leap ends on the ground");
    return Rig_Body(rig)->position0.x;
}

static void landingDamping(void) {
    Rig *rig = Rig_Fresh(0);
    rig->player.movementSpeed = 10.0f;
    rig->player.sideSpeed = -8.0f;
    Rig_Body(rig)->position1.y = -300.0f;
    Rig_Enter(rig, 11);
    Test_Check(rig->player.movementSpeed == 5.0f && rig->player.sideSpeed == -4.0f,
               "water absorbs half the run");
    Test_Check(Rig_Body(rig)->position1.y > -300.0f, "and part of the fall");
    Test_Check(Rig_Heard(rig, 732) && !Rig_Heard(rig, 730), "with its splash");

    const float fall = Rig_Body(rig)->position1.y;
    Rig_Enter(rig, STATE_FLOAT_POSE);
    Test_Check(rig->player.movementSpeed < 5.0f && Rig_Body(rig)->position1.y > fall,
               "the float pose damps again");
}

int main(void) {
    movementConstants();
    for (int i = 0; i < RATES; i++) {
        groundSpeeds(rates[i]);
        keySpeeds(rates[i]);
        turning(rates[i]);
        crouchStance(rates[i]);
        airControl(rates[i]);
        const float left = leap(rates[i], -1.0f);
        const float right = leap(rates[i], 1.0f);
        Test_Check(left * right < 0.0f && Rig_Near(left, -right, 0.5f),
                   "leaps to the two sides mirror each other");
    }
    speedModifiers();
    jumping();
    jumpRefusals();
    landingDamping();
    puts("locomotion_ground_air: ok");
    return 0;
}
