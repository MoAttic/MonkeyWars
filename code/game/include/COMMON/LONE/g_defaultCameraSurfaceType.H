#include "PORT/STORAGE_VIEW.H"
#ifndef COMMON_LONE_G_DEFAULTCAMERASURFACETYPE_H
#define COMMON_LONE_G_DEFAULTCAMERASURFACETYPE_H
#include "TYPES.H"
extern unsigned char g_defaultCameraSurfaceType[];
#define g_defaultCameraSurfaceType STORAGE_VIEW(g_defaultCameraSurfaceType, s32)
#endif
