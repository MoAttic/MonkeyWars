#ifndef ENGINE_CACHE_HASHTABLE_H
#define ENGINE_CACHE_HASHTABLE_H
/**
 * @module The resource key table of ENGINE/CACHE.
 */
#include "TYPES.H"

extern void HashTable_InitializeResourceTable(s32 capacity);
extern void HashTable_RemoveResourceByKey(s32 resourceKey);
extern s32 HashTable_RoundCapacityToPowerOfTwo(s32 mask);

#endif
