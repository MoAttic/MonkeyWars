#include "PORT/STORAGE_VIEW.H"
#include "TYPES.H"
#include "COMMON/GFX.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/CACHE_RELEASERESOURCE.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/OBJB.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"

extern const char g_statObjectIndexText[18];
#define g_statObjectIndexText STORAGE_VIEW(g_statObjectIndexText, char [])
extern s32 SetN64_GetDirectoryEntry(s32 *,s32,s32);
extern s32 SetN64_LocatePackSection(void *,s32,s32,s32 *);
extern void Cache_LockResource(void *,CacheResourceNode *);
void *Statinst_AcquireGeometry(ResourceOwner *owner,s32 index) {
    void **block;
    void *allocation;
    s32 key;
    void *table;
    s32 *entries;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(owner->resource)!= 0) {
#else
#line 20
    if (owner->resource != 0) {
#endif
#line 21
#if __SIZEOF_POINTER__ > 4
        Cache_LockResource(0,GUEST_GET(owner->resource, CacheResourceNode *));
#else
#line 21
        Cache_LockResource(0,owner->resource);
#endif
#line 22
#if __SIZEOF_POINTER__ > 4
        return GUEST_GET(owner->resource, void *);
#else
#line 22
        return owner->resource;
#endif
#line 23
    }
    if (index != owner->index) {
        block = Cache_RequestResource(0,owner->key,owner->key,24,0,0,0,g_statObjectIndexText,1);
        if (block != 0) {
#if __SIZEOF_POINTER__ > 4
            key = SetN64_GetDirectoryEntry(GUEST_GET(*(N64cGuestPtr *)block, s32 *),owner->key,1);
#else
#line 30
            key = SetN64_GetDirectoryEntry(*block,owner->key,1);
#endif
#line 31
            Cache_ReleaseResource(0,block);
            allocation = Cache_RequestWordCountedResource(0,&table,key,s_statModelsIndexText,1);
            if (allocation != 0) {
                entries = table;
                owner->selected = SetN64_LocatePackSection(table,key,index % *entries,&owner->size);
                owner->index = index;
                Cache_ReleaseResource(0,allocation);
            }
        }
    }
    if (owner->selected != 0) {
        return Cache_RequestResource(0,owner->selected,owner->selected,owner->size,0,0,g_Geometry_ExpandBasicModelAddressDe,s_statModelText,0);
    } else { return 0; }
}
