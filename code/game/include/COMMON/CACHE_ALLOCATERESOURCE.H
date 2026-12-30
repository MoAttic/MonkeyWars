#ifndef COMMON_CACHE_ALLOCATERESOURCE_H
#define COMMON_CACHE_ALLOCATERESOURCE_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"

struct CacheResourceBlockView *Cache_AllocateResource(s32, s32, u32, const void *);

extern void * g_controllerPakNoteLists;
#endif
