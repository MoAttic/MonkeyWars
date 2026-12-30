#ifndef SCENE_CACHE_ALLOCATEHEAPWITHEVICTION_H
#define SCENE_CACHE_ALLOCATEHEAPWITHEVICTION_H
#include "COMMON/RESOURCELOCKSTATE.H"
extern void Cache_ClearCurrentResourceSlot(void);
extern void *Cache_AcquirePendingResourceEntry(s32 unused0, s32 requestFlags);

#include "TYPES.H"
void Cache_InsertResourceByAddress(s32 unused, void *object);
void Cache_ReleaseResourceCompletely(void *unused, void *address);
int Cache_SelectAllocationCandidate(int unused, int keepRecent, int allocationFlags);
#endif
