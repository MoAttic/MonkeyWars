#ifndef ENGINE_CACHE_CACHE_CACHE_DRAWMEMORYUSAGE_H
#define ENGINE_CACHE_CACHE_CACHE_DRAWMEMORYUSAGE_H
#include "TYPES.H"
#include "COMMON/MANAGER.H"

void Cache_DrawMemoryUsage(s32 unused, s32 left, s32 top, s32 right, s32 bottom);
ResourceLoadRequest *Cache_FinalizeResourceLoad(s32 unused, ResourceLoadRequest *request, s32 dropReference);
#endif
