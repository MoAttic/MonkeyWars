#include "COMMON/VIEWFLAGS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "CAMERA/GSKY/GSKY_RESETFADESTATE.H"

extern float k_cameraFadeResetValue[2];



/** Reset the object fields from 0xFC through 0x118. */
void Gsky_ResetFadeState(void *cameraStorage) {
    GameplayCamera *state = cameraStorage;
    float value = k_cameraFadeResetValue[0];
    state->fadeParameterMode = 0;
    state->fadeParameterState = 0;
    state->fadeParameterOne = 0;
    state->fadeParameterTwo = 0;
    state->fadeParameterThree = 0;
    state->fadeParameterFour = 0;
    state->fadeScalarOne = value;
    state->fadeScalarTwo = value;
}
