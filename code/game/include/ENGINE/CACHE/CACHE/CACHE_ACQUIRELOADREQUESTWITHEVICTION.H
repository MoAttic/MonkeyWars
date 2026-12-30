#ifndef ENGINE_CACHE_CACHE_CACHE_ACQUIRELOADREQUESTWITHEVICTION_H
#define ENGINE_CACHE_CACHE_CACHE_ACQUIRELOADREQUESTWITHEVICTION_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ENTRYRECAT18V3.H"

void Cache_AcknowledgeResourceSlotRelease(s32 unused, s32 request);
void *Cache_AcquireLoadRequest(void);
void *Cache_AcquireLoadRequestWithEviction(s32 unused,s32 flags);
void Cache_DetachResourceRequest(void *unused0, void *resourceCacheEntry);
CacheEvictionNode *Cache_FindEvictableResource(s32 unused, EntryList *list, CacheEvictionNode **recent);
void Cache_TouchResource(void *unused0, void *resource);
#endif
