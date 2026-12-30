#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/CACHE_RELEASERESOURCE.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/OBJB.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "PORT/GAME_FAIL.H"
#include "ENGINE/INSTANCE/STATINST/STATINST_ACQUIREGEOMETRY.H"

extern s32 GetDirectoryEntry(s32 *,s32,s32);
extern s32 LocatePackSection(void *,s32,s32,s32 *);
extern void Cache_LockResource(void *,CacheResourceNode *);
void *Statinst_AcquireGeometry(PlacedProp *owner,s32 index) {
    void **block;
    void **allocation;
    s32 key;
    void *table;
    s32 *entries;
    if (((uintptr_t)(owner->loadedResource))!= 0) {
#line 21
        Cache_LockResource(0,((CacheResourceNode *)(owner->loadedResource)));
#line 22
        return ((void *)(owner->loadedResource));
#line 23
    }
    if (index != owner->index) {
        block = (void **)Cache_RequestResource(0,(u32)owner->owner,(u32)owner->owner,24,0,0,0,g_statObjectIndexText,1);
        if (block != 0) {
            key = GetDirectoryEntry(((s32 *)(*(void **)block)),owner->owner,1);
#line 31
            Cache_ReleaseResource(0,(void *)block);
            allocation = (void **)Cache_RequestWordCountedResource(0,&table,key,s_statModelsIndexText,1);
            if (allocation != 0) {
                entries = table;
                if (*entries <= 0) {
                    G_Fatal("static model directory %d holds no variant", (int)key);
                }
                const uint32_t variant = (uint32_t)(index % *entries);
                owner->selected = LocatePackSection(table,key,(s32)variant,&owner->size);
                Geometry_ModelKeyRegisterIndexedVariant((uint32_t)owner->selected, owner->owner, variant);
                owner->index = index;
                Cache_ReleaseResource(0,(void *)allocation);
            }
        }
    }
    if (owner->selected != 0) {
        return Cache_RequestResource(0,(u32)owner->selected,(u32)owner->selected,(u32)owner->size,0,0,(void *)Geometry_ExpandBasicModel,s_statModelText,1);
    } else { return 0; }
}
