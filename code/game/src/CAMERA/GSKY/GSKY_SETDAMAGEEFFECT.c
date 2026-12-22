#include "COMMON/VIEWFLAGS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"

void Gsky_SetDamageEffect(GameplayCamera *racer, signed char effectMode, signed char delay) {
    if (racer != 0) {
        racer->mode548 = effectMode;
        racer->mode549 = delay;
    }
}
