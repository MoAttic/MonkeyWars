#include "PORT/STORAGE_VIEW.H"
#ifndef COMMON_LONE_CONTROLLER_RUMBLE_POOL_H
#define COMMON_LONE_CONTROLLER_RUMBLE_POOL_H
#include "TYPES.H"
extern char g_controllerRumblePool;
#define g_controllerRumblePool STORAGE_VIEW(g_controllerRumblePool, s32)
#endif
