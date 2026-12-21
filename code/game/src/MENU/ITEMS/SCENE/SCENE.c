#include "include_asm.h"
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
#if __SIZEOF_POINTER__ > 4
            key = GetDirectoryEntry(GUEST_GET(*(N64cGuestPtr *)header, s32 *), size, 1);
            resource = Cache_RequestWordCountedResource(0, &table, key, g_constructMapSimpModelsIndex, 1);
            if (resource != 0) {
                shapeKey = LocatePackSection(table, key, 0, &bytes);
                shape = Cache_RequestResource(0, shapeKey, shapeKey, bytes, 0, 0, &g_simpleModelResourceCallbackAddress, g_constructMapSimpleModel, 1);
                if (shape != 0) {
                    first = GetPackSection(GUEST_GET(*(N64cGuestPtr *)shape, void *), 2);
#else
#line 31
            key = GetDirectoryEntry(*header, size, 1);
            resource = Cache_RequestWordCountedResource(0, &table, key, g_constructMapSimpModelsIndex, 1);
            if (resource != 0) {
                shapeKey = LocatePackSection(table, key, 0, &bytes);
                shape = Cache_RequestResource(0, shapeKey, shapeKey, bytes, 0, 0, &g_simpleModelResourceCallbackAddress, g_constructMapSimpleModel, 1);
                if (shape != 0) {
                    first = GetPackSection(*shape, 2);
#endif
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
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../include/PORT/GUEST_CHECKS/SRC_MENU_ITEMS_SCENE_SCENE_C.H")
#include "../../../../include/PORT/GUEST_CHECKS/SRC_MENU_ITEMS_SCENE_SCENE_C.H"
#endif
#endif
/* end of guest layout checks */
