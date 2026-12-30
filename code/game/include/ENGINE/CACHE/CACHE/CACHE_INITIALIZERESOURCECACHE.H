#ifndef ENGINE_CACHE_CACHE_CACHE_INITIALIZERESOURCECACHE_H
#define ENGINE_CACHE_CACHE_CACHE_INITIALIZERESOURCECACHE_H
#include "TYPES.H"

void *Cache_AcquireResourceNodeWithEviction(s32 unused0, s32 flags);
void Cache_InitializeResourceCache(s32 unused, s32 count);
void Cache_WaitForResourceSlotRelease(void);
#endif
