#ifndef SCENE_CACHE_REQUESTRESOURCE_H
#define SCENE_CACHE_REQUESTRESOURCE_H
#include "TYPES.H"
[[nodiscard]] extern void *Cache_RequestResource(s32 unused, u32 key, u32 source, u32 size, u32 mode, uintptr_t owner, void *tag, const char *spare, u32 direct);
#endif
