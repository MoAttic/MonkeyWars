#include <stdint.h>
#include "include_asm.h"
#include "RENDER/GEOMETRY_MODEL.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "RENDER/GETPACKSECTION.H"
#include "COMMON/OBJB.H"
#include "COMMON/CACHE_RELEASERESOURCE.H"

extern s32 Scene_FindModelIdIndex(struct Shared_World *, s32);
extern s32 Scene_GetIndexedModelResource(void *, s32);
extern s32 GetDirectoryEntry(s32 *, s32, s32);
extern s32 LocatePackSection(void *, s32, s32, s32 *);
typedef struct { u32 w[7]; } Blk28;
void Scene_CopySimpleModelHeader(void *level, void *buffer, s32 name) {
    void *table;
    s32 bytes;
    s32 key;
    s32 size;
    s32 shapeKey;
    s32 index;
    void **header;
    void **resource;
    void **shape;
    void *first;
    u32 *source;
    index = Scene_FindModelIdIndex(level, name);
    if (index == -1) {
        ((u32 *)buffer)[2] = 0;
    } else {
        size = Scene_GetIndexedModelResource(level, index);
        header = Cache_RequestResource(0, size, size, 24, 0, 0, 0, g_constructMapObjectIndex, 1);
        if (header != 0) {
            key = GetDirectoryEntry(((s32 *)(*(void **)header)), size, 1);
            resource = Cache_RequestWordCountedResource(0, &table, key, g_constructMapSimpModelsIndex, 1);
            if (resource != 0) {
                shapeKey = LocatePackSection(table, key, 0, &bytes);
                Geometry_ModelKeyRegister((uint32_t)shapeKey, (uint32_t)index);
                shape = Cache_RequestResource(0, shapeKey, shapeKey, bytes, 0, 0, &Geometry_ExpandModelWithSentinel, g_constructMapSimpleModel, 1);
                if (shape != 0) {
                    first = GetPackSection(((void *)(*(void **)shape)), 2);
#line 38
                    first = GetPackSection(first, 0);
                    source = GetPackSection(first, 0);
                    *(Blk28 *)buffer = *(Blk28 *)source;
                    Cache_ReleaseResource(0, shape);
                }
                Cache_ReleaseResource(0, resource);
            }
            Cache_ReleaseResource(0, header);
        }
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
