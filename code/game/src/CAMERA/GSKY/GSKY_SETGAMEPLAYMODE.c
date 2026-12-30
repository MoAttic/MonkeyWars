#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/VIEWFLAGS.H"
#include "TYPES.H"
#include "PORT/GAME_FAIL.H"
#include "CAMERA/GSKY/GSKY_SETGAMEPLAYMODE.H"

extern CameraModeCallback *g_cameraGameplayModeCallbacks[][2];

/* The rows of g_cameraGameplayModeCallbacks. */
enum { CAMERA_GAMEPLAY_MODE_COUNT = 1 };


void Gsky_SetGameplayMode(void *gameplayCamera, s16 requestedMode) {
    CameraModeCallback *fn;

    if (requestedMode < 0 || requestedMode >= CAMERA_GAMEPLAY_MODE_COUNT) {
        G_Fatal("camera gameplay mode %d is outside the %d modes", requestedMode, CAMERA_GAMEPLAY_MODE_COUNT);
    }
    ((GameplayCamera *)gameplayCamera)->mode = requestedMode;
    ((GameplayCamera *)gameplayCamera)->elapsed = 0;
    ((GameplayCamera *)gameplayCamera)->state = 0;
    ((GameplayCamera *)gameplayCamera)->stateCounter = 0;
    fn = g_cameraGameplayModeCallbacks[((GameplayCamera *)gameplayCamera)->mode][0];
    if (fn != 0) {
        fn(gameplayCamera);
    }
}
