#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/VIEWFLAGS.H"
#include "TYPES.H"

typedef void (*FuncPtr)(void);

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_cameraGameplayModeCallbacks[][2];
#else
#line 7
extern FuncPtr g_cameraGameplayModeCallbacks[][2];
#endif




void Gsky_SetGameplayMode(void *gameplayCamera, s16 requestedMode) {
    FuncPtr fn;

    ((GameplayCamera *)gameplayCamera)->mode = requestedMode;
    ((GameplayCamera *)gameplayCamera)->elapsed = 0;
    ((GameplayCamera *)gameplayCamera)->state = 0;
    ((GameplayCamera *)gameplayCamera)->stateCounter = 0;
#if RAGE_NATIVE_SETTINGS
    {
        /* A new camera mode starts from its own place: the picture before it is not a step toward this one. */
        extern void n64c_f3d_camera_cut(const void *camera);
        n64c_f3d_camera_cut(gameplayCamera);
    }
#endif
#if __SIZEOF_POINTER__ > 4
    fn = GUEST_GET_CB(g_cameraGameplayModeCallbacks[((GameplayCamera *)gameplayCamera)->mode][0], FuncPtr);
#else
#line 19
    fn = g_cameraGameplayModeCallbacks[((GameplayCamera *)gameplayCamera)->mode][0];
#endif
    if (fn != 0) {
        ((void (*)(void *))fn)(gameplayCamera);
    }
}
