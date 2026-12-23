#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/CHANNEL.H"

int Gsky_StartFadeModeTwo(struct GameplayCamera *output) {
    output->fadeParameterState = 0;
    output->fadeParameterMode = 2;
    return 2;
}
