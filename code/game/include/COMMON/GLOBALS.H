#include "PORT/STORAGE_VIEW.H"
#ifndef COMMON_GLOBALS_H
#define COMMON_GLOBALS_H
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/TRACK_REQUESTTRACKBYKEY.H"
#include "COMMON/SHARED_MENUREPLY.H"








extern f32 g_cameraAspectRatios[];

extern GUEST_PTR_FIELD(void *) g_gameplayCameraList;
#define g_gameplayCameraList STORAGE_VIEW(g_gameplayCameraList, GlobalsMenuSetOptionsSceneSelection)



extern int Cache_GetResourceActivityState(void);
#endif
