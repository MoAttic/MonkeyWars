#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/VIEWFLAGS.H"
#include "TYPES.H"

extern CameraModeCallback *g_cameraGameplayModeCallbacks[][2];




void Gsky_SetGameplayMode(void *gameplayCamera, s16 requestedMode) {
    CameraModeCallback *fn;

    ((GameplayCamera *)gameplayCamera)->mode = requestedMode;
    ((GameplayCamera *)gameplayCamera)->elapsed = 0;
    ((GameplayCamera *)gameplayCamera)->state = 0;
    ((GameplayCamera *)gameplayCamera)->stateCounter = 0;
    fn = g_cameraGameplayModeCallbacks[((GameplayCamera *)gameplayCamera)->mode][0];
    if (fn != 0) {
        fn(gameplayCamera);
    }
}
