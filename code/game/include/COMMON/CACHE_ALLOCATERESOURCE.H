#include "PORT/STORAGE_VIEW.H"
#ifndef COMMON_CACHE_ALLOCATERESOURCE_H
#define COMMON_CACHE_ALLOCATERESOURCE_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"

struct CacheResourceBlockView *Cache_AllocateResource(s32, s32, u32, void *);
extern const char g_pakPakStateNoteName[16];
#define g_pakPakStateNoteName STORAGE_VIEW(g_pakPakStateNoteName, s32)

extern GUEST_PTR_FIELD(void *) g_controllerPakNoteLists;
#endif
