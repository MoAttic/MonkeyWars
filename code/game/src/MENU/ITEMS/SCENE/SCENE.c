#include <stdint.h>
#include "include_asm.h"
#include "RENDER/GEOMETRY_MODEL.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "RENDER/GETPACKSECTION.H"
#include "COMMON/OBJB.H"
#include "COMMON/CACHE_RELEASERESOURCE.H"
#include "MENU/ITEMS/SCENE/SCENE.H"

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
    index = Scene_FindModelIdIndex(level, name);
    if (index == -1) {
        ((u32 *)buffer)[2] = 0;
    } else {
        size = Scene_GetIndexedModelResource(level, index);
        header = (void **)Cache_RequestResource(0, (u32)size, (u32)size, 24, 0, 0, 0, g_constructMapObjectIndex, 1);
        if (header != 0) {
            key = GetDirectoryEntry(((s32 *)(*header)), size, 1);
            resource = Cache_RequestWordCountedResource(0, &table, key, g_constructMapSimpModelsIndex, 1);
            if (resource != 0) {
                shapeKey = LocatePackSection(table, key, 0, &bytes);
                Geometry_ModelKeyRegister((uint32_t)shapeKey, (uint32_t)index);
                shape = (void **)Cache_RequestResource(0, (u32)shapeKey, (u32)shapeKey, (u32)bytes, 0, 0, (void *)&Geometry_ExpandModelWithSentinel, g_constructMapSimpleModel, 1);
                if (shape != 0) {
                    *(Blk28 *)buffer = (Blk28){0};
                    Cache_ReleaseResource(0, (void *)shape);
                }
                Cache_ReleaseResource(0, (void *)resource);
            }
            Cache_ReleaseResource(0, (void *)header);
        }
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
