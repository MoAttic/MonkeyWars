#ifndef ENGINE_CACHE_CACHE_CACHE_H
#define ENGINE_CACHE_CACHE_CACHE_H
#include "TYPES.H"
#include "COMMON/RESOURCELOCKSTATE.H"
#include "COMMON/ITEMRECAT20V1.H"

struct CacheResourceBlockView;

void Cache_ReplaceResourceBlock(s32 unused, struct CacheResourceBlockView **handle, struct CacheResourceBlockView *replacement);
void Cache_ReplaceResourcePairFirst(s32 unusedCache, ResourceNodePair *resourcePair, CacheResourceNode *replacementResource);
void **Cache_RequestPackSection(s32 unusedCache, void *handle, s32 sectionSelector, s32 resourceKey, void *world, void *resourceTag, const void *loadTag);
void *Cache_RequestWordCountedResourcePinned(s32 unusedCache, void **handle, s32 resourceKey, const void *loadTag);
void Cache_SendCompletionMessage(s32 unusedCache, s32 message);
void Cache_TouchResourceByKey(s32 unusedCache, s32 resourceKey);
#endif
