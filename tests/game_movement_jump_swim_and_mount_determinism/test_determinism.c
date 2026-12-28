/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One scripted run through every kind of locomotion, over memory filled two ways and at four tick
 * rates. The digest of every tick must not follow the fill, and must follow the input and the rate.
 */
#include "locomotion_rig.h"

#include <inttypes.h>

extern void Playerai_UpdateMountedMovement(SharedPlayer *player, LevelActor *body, float frameStep);
extern float g_frameElapsedTime;

static const int rates[] = {37, 60, 144, 984};
enum { RATES = sizeof rates / sizeof rates[0], INPUTS = 3 };

static uint64_t run(int fill, int hz, float stick) {
    static LevelActor mount;
    Rig *rig = Rig_Fresh(fill);
    LevelActor *body = Rig_Body(rig);

    rig->in.lift = 1.0f;
    rig->in.stick = stick;
    Rig_Run(rig, hz, 0.75f);
    rig->in.strafe = stick;
    rig->in.held = rig->in.pressed = PRESS_JUMP;
    Rig_Run(rig, hz, 0.25f);
    rig->in.held = 0;
    Rig_Run(rig, hz, 1.0f);
    rig->in.dodge = 1;
    Rig_Run(rig, hz, 0.25f);
    rig->in.dodge = 0;

    body->motionState = BODY_WADE;
    Rig_Enter(rig, STATE_WADE);
    Rig_Run(rig, hz, 0.5f);

    body->motionState = BODY_WATER;
    Rig_Enter(rig, STATE_FLOAT_MOVING);
    rig->floorY = -100000.0f;
    rig->in.pitch = 0.5f;
    rig->in.pressed = PRESS_BOOST;
    Rig_Run(rig, hz, 1.0f);

    body->motionState = BODY_CLIMB + 0x200; /* a wall with its own step sound */
    g_gameSettings.local = 1;
    Rig_Enter(rig, STATE_CLIMB);
    Rig_Run(rig, hz, 4.0f);
    g_gameSettings.local = 0;
    rig->in.held = rig->in.pressed = PRESS_JUMP;
    Rig_Run(rig, hz, 0.25f);
    rig->in.held = 0;
    rig->floorY = body->position0.y - 100.0f;
    body->motionState = BODY_GROUND;
    Rig_Run(rig, hz, 1.0f);

    memset(&mount, 0, sizeof mount);
    rig->player.mount = &mount;
    rig->player.mountKind = 310;
    for (int i = 0; i < hz; i++) {
        g_frameElapsedTime = Rig_Step(hz);
        rig->player.movementTimeScale = g_frameElapsedTime;
        rig->player.stick = stick;
        rig->player.liftInput = 1.0f;
        rig->player.heldInput = i == 0 ? 8 : 0;
        Playerai_UpdateMountedMovement(&rig->player, body, g_frameElapsedTime);
        Rig_Mix(rig);
    }
    Test_Check(isfinite(body->position0.x) && isfinite(body->position0.y) &&
                   isfinite(body->position0.z) && isfinite(body->yaw),
               "the run stays finite");
    return rig->digest;
}

int main(void) {
    static const float inputs[INPUTS] = {0.0f, 0.5f, -0.5f};
    uint64_t digests[RATES * INPUTS];
    for (int r = 0; r < RATES; r++) {
        for (int i = 0; i < INPUTS; i++) {
            const uint64_t first = run(0xA5, rates[r], inputs[i]);
            const uint64_t second = run(0x5A, rates[r], inputs[i]);
            if (first != second) {
                (void)fprintf(stderr, "%d Hz, stick %f: %016" PRIx64 " and %016" PRIx64 "\n",
                              rates[r], (double)inputs[i], first, second);
            }
            Test_Check(first == second, "the run does not follow what memory held");
            digests[r * INPUTS + i] = first;
        }
    }
    for (int a = 0; a < RATES * INPUTS; a++) {
        for (int b = a + 1; b < RATES * INPUTS; b++) {
            Test_Check(digests[a] != digests[b], "another input or rate gives another run");
        }
    }
    puts("locomotion_determinism: ok");
    return 0;
}
