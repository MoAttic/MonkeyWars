#include "PORT/STORAGE_VIEW.H"
#ifndef COMMON_LONE_G_CURRENTSTAGEPRESET_H
#define COMMON_LONE_G_CURRENTSTAGEPRESET_H
#include "TYPES.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_currentStagePreset;
#else
#line 4
extern GUEST_PTR_FIELD(void *) g_currentStagePreset;
#define g_currentStagePreset STORAGE_VIEW(g_currentStagePreset, u8 *)
#endif
#endif
