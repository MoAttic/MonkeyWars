#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/CHANNEL.H"

/** Reset the fade state and enable fade mode one. */
void Gsky_StartFadeModeOne(struct GameplayCamera *output) {
    output->fadeParameterState = 0;
    output->fadeParameterMode = 1;
}
