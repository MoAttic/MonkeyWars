#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/VIEWFLAGS.H"
#include "TYPES.H"

typedef void (*FuncPtr)(void);

extern void *g_cameraGameplayModeCallbacks[][2];




void Gsky_SetGameplayMode(void *gameplayCamera, s16 requestedMode) {
    FuncPtr fn;

    ((GameplayCamera *)gameplayCamera)->mode = requestedMode;
    ((GameplayCamera *)gameplayCamera)->elapsed = 0;
    ((GameplayCamera *)gameplayCamera)->state = 0;
    ((GameplayCamera *)gameplayCamera)->stateCounter = 0;
    {
        /* A new camera mode starts from its own place: the picture before it is not a step toward this one. */
        extern void R_MarkCameraCut(const void *camera);
        R_MarkCameraCut(gameplayCamera);
    }
    fn = ((FuncPtr)(g_cameraGameplayModeCallbacks[((GameplayCamera *)gameplayCamera)->mode][0]));
    if (fn != 0) {
        ((void (*)(void *))fn)(gameplayCamera);
    }
}
