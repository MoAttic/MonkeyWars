#ifndef ENGINE_CACHE_HASHTABLE_HASHTABLE_H
#define ENGINE_CACHE_HASHTABLE_HASHTABLE_H
#include "TYPES.H"

struct ResourceLoadRequest;

void HashTable_GetMaximumResourceChainLength(void);
void HashTable_SetResourceByKey(u32 key, struct ResourceLoadRequest *value);
#endif
