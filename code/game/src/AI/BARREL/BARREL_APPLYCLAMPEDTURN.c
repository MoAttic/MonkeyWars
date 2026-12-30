#include "COMMON/FIELD_VEC_B0.H"
#include "TYPES.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "WEAPONS/BARREL_ADDACTORYAW.H"
#include "WEAPONS/BARREL_APPLYCLAMPEDTURN.H"

void Barrel_ApplyClampedTurn(void *actor, void *state, f32 turnLimit, f32 desiredTurn) {
    f32 step;
    f32 magnitude;

    (void)state;
    step = desiredTurn;
    if (turnLimit < desiredTurn) {
        step = turnLimit;
    } else if (desiredTurn < -turnLimit) {
        step = -turnLimit;
    }
    step *= g_frameElapsedTime;
    /* A long frame never turns past the desired angle. */
    magnitude = step < 0.0f ? -step : step;
    if ((desiredTurn < 0.0f ? -desiredTurn : desiredTurn) < magnitude) {
        step = desiredTurn;
    }
    Barrel_AddActorYaw(actor, step);
}
