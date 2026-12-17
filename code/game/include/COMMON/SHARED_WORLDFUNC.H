#include "PORT/STORAGE_VIEW.H"
#ifndef COMMON_SHARED_WORLDFUNC_H
#define COMMON_SHARED_WORLDFUNC_H
#include "TYPES.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"

#undef g_playerViewRenderContext
extern unsigned char g_playerViewRenderContext[];
#define g_playerViewRenderContext STORAGE_VIEW(g_playerViewRenderContext, Shared_MenuData)
#endif
