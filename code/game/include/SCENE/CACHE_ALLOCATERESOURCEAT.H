#ifndef SCENE_CACHE_ALLOCATERESOURCEAT_H
#define SCENE_CACHE_ALLOCATERESOURCEAT_H
#include "COMMON/RESOURCELOCKSTATE.H"
extern s32 Cache_FinishResourceSlot(void);
struct CacheResourceNode;
extern void Cache_UnlockResource(void *heap, struct CacheResourceNode *resource);
extern void Cache_MarkResourceInUse(s32 heap, struct CacheResourceNode *resource);

#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
struct CacheResourceBlockView;
struct CacheResourceBlockView *Cache_AllocateResourceAt(void *address, void *requestedAddress, s32 byteCount, char *name);
void Cache_LockResource(void *cacheContext, CacheResourceNode *resource);
#endif
