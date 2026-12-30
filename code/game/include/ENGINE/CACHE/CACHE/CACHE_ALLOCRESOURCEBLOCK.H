#ifndef ENGINE_CACHE_CACHE_CACHE_ALLOCRESOURCEBLOCK_H
#define ENGINE_CACHE_CACHE_CACHE_ALLOCRESOURCEBLOCK_H
#include "TYPES.H"

struct CacheResourceBlockView;

struct CacheResourceBlockView *Cache_AllocResourceBlock(s32 unusedCache, void *handle, s32 total);
struct CacheResourceBlockView *Cache_AllocatePinnedResourceBlock(s32 unused0, s32 byteCount);
struct CacheResourceBlockView *Cache_AllocateResourceNodeStorage(s32 arg0_unused, s32 byteCount, u32 allocationFlags);
int Cache_GetFreeResourceNodeCount(void);
#endif
