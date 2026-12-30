#include "TYPES.H"
#include "COMMON/MANAGER.H"
#include "COMMON/RESOURCELOCKSTATE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/CACHE_RELEASERESOURCE.H"
#include "COMMON/PROPGEOMETRY.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "COMMON/OBJB.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "PORT/GAME_FAIL.H"
#include "ENGINE/INSTANCE/SIMPINST/SIMPINST.H"

extern CachedResource *Cache_RequestPairedResource(s32, s32, CachedResource *, CachedResource *, s32, void *, void *, void *, s32);
extern s32 GetDirectoryEntry(s32 *, s32, s32);
extern s32 LocatePackSection(void *, s32, s32, s32 *);
extern void Cache_UnlockResource(void *, CacheResourceNode *);
#include "RENDER/GEOMETRY_MODEL.H"
void Simpinst_RegisterModelVariantResources(StaticObject *obj, void *unused) {
    (void)unused;
    void *header;
    s32 *table;
    void **resource;
    void **found;
    s32 key;
    s32 index;
    index = obj->model + 0; /* promoted with its sign */
    if (index != obj->animation) {
        resource = (void **)Cache_RequestResource(0, (u32)obj->animationKey, (u32)obj->animationKey, 24, 0, 0, 0, g_simpObjectIndexText, 1);
        if (resource != 0) {
            key = GetDirectoryEntry(((s32 *)(*(void **)resource)), obj->animationKey, 1);
#line 34
            Cache_ReleaseResource(0, (void *)resource);
            found = (void **)Cache_RequestWordCountedResource(0, &header, key, g_simpModelsIndexText, 1);
            if (found != 0) {
                table = header;
                if (table[0] <= 0) {
                    G_Fatal("simple model directory %d holds no variant", (int)key);
                }
                const uint32_t variant = (uint32_t)(index % table[0]);
                obj->resource = LocatePackSection(table, key, (s32)variant, &obj->resourceSize);
                Geometry_ModelKeyRegisterIndexedVariant((uint32_t)obj->resource, obj->animationKey, variant);
                obj->animation = index;
                Cache_ReleaseResource(0, (void *)found);
            }
        }
    }
    if (obj->resource != 0) {
        resource = (void **)Cache_RequestResource(0, (u32)obj->resource, (u32)obj->resource, (u32)obj->resourceSize, 0, 0, (void *)&Geometry_ExpandModelWithSentinel, g_simpModelText, 0);
    } else {
        resource = 0;
    }
    if (resource != 0) {
        Cache_UnlockResource(0, (void *)resource);
    }
}
