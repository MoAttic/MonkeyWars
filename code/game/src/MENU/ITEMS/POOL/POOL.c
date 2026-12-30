#include "COMMON/OBJB.H"
#include "MENU/SCENE_RESOURCE_PREVIEW_AND_COLLISION_VIEWS.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "MENU/ITEMS/POOL/POOL.H"

void Pool_InitEntryPool(void *storage) {
    struct Scene *pool = storage;
    s32 i;
    struct SkyLayerRuntimeView *entry;

    List_InitializeIntrusive(&pool->active, 0, sizeof(void *));
    List_InitializeIntrusive(&pool->freeObjects, 0, sizeof(void *));
    for (i = 0, entry = pool->entries; i < 4; i++, entry++) {
        List_AppendIntrusive(&pool->freeObjects, entry);
    }
    pool->effectMask = 0;
}
