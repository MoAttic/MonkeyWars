#include "PORT/STORAGE_VIEW.H"
#include <stddef.h>
#include "COMMON/RESOURCE_CACHE.H"
#include "include_asm.h"
#include "COMMON/ENTRYRECAT18V3.H"
extern struct ResMgr g_resourceCacheManager;
extern IntrusiveList g_resourceRecencyList;
#include "TEXTURE/CACHE_RECYCLELOADREQUEST.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MANAGER.H"
#include "COMMON/TRIPLE.H"
#include "stddef.h"
#include "TYPES.H"
#include "COMMON/EXTERNS.H"
#include "AUDIO/HASHTABLE.H"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"

extern unsigned char g_resourceCacheFrameStamp[];
#define g_resourceCacheFrameStamp STORAGE_VIEW(g_resourceCacheFrameStamp, s32 [])


/* Obtains a free node, marks it active and moves it to the active list, retrying while processing permits. */


static inline ResourceLoadRequest *take(s32 active) {
 ResourceLoadRequest *node = g_resourceAvailableRequests.head;
#line 29
 if(node) {List_RemoveIntrusive(&g_resourceAvailableRequests,node); node->flags=active;List_PrependIntrusive(&g_resourcePendingRequests,node);}
 return node;
}



/* Finds an evictable entry of a list: skips entries flagged 0x702 and returns the first one untouched for at least five ticks of g_resourceCacheFrameStamp, remembering the first recently used candidate in *recent when that slot is still empty; returns null when none qualifies. */







void Cache_ClearResourceSlotProtection(s32 unusedCache, s32 resourceSlot)
{
  s32 mask;
  u32 count;
  int lockUsers;
  u32 nodeLimit;
  s32 offset;
  u32 limit;
  mask = -0x201;
  if (resourceSlot != 0)
  {
    mask = -0x401;
  }
 do { count = 0; limit = g_resourceCacheNodeCapacity; } while (0);
  nodeLimit = limit;
  if (limit != 0)
  {
    for (count = 0; count < nodeLimit; ++count)
        ((CMemEntry *)g_resourceCacheManager.nodes)[count].flags &= mask;
  }
  g_resourceSlotActivity[resourceSlot] = 0;
}

void Cache_TouchResource(void *unused0, void *resource) {
    CMemEntry *animationResource = resource;
    s32 *p = g_resourceCacheFrameStamp;
    animationResource->lastUsed = *p;
    List_MoveIntrusiveToHead(&g_resourceRecencyList, resource);
#line 78
}

void Cache_DetachResourceRequest(void *unused0, void *resourceCacheEntry) {
    void *ownerRequest;
    void *requestToRecycle;

    ownerRequest = ((void *)(((CMemEntry *)resourceCacheEntry)->owner));
    if (ownerRequest != 0) {
        HashTable_RemoveResourceByKey(((ResourceLoadRequest *)ownerRequest)->key);
        requestToRecycle = ((void *)(((CMemEntry *)resourceCacheEntry)->owner));
#line 88
        List_RemoveIntrusive(&g_resourcePendingRequests, requestToRecycle);
        ((ResourceLoadRequest *)requestToRecycle)->flags = 0;
        List_PrependIntrusive(&g_resourceAvailableRequests, requestToRecycle);
    }
}

void *Cache_AcquireLoadRequest(void) {
    IntrusiveList *p = &g_resourceAvailableRequests;
    void *head = ((void *)(p->head));
#line 97
    if (head != 0) {
        List_RemoveIntrusive(p, head);
        ((ResourceLoadRequest *)head)->flags = 1;
        List_PrependIntrusive(&g_resourcePendingRequests, head);
    }
    return head;
}

void Cache_RecycleLoadRequest(s32 unused0, void *request) {
    List_RemoveIntrusive(&g_resourcePendingRequests, request);
    ((RequestCacheRunResourceCompletionWorker *)request)->flags = 0;
    List_PrependIntrusive(&g_resourceAvailableRequests, request);
}

void *Cache_AcquireLoadRequestWithEviction(s32 unused,s32 flags) {
 ResourceLoadRequest *node=take(1);
 if (!node) {
  s32 active=1;
  flags &= 0x10;
  while(Cache_EvictResource(0,2,flags==0)) {node=take(active);if(node)break;}
 }
 return node;
}

void Cache_AcknowledgeResourceSlotRelease(s32 unused, s32 request) {
    s32 mask;
    u32 count;
    s32 lockUsers;
    u32 nodeLimit;
    s32 offset;
    u32 limit;

    if (g_resourceSlotOwners[request] != 0) {
        g_resourceSlotOwners[request] = 0;
        osSendMesg(&g_resourceCacheManager.lock, 0, 1);
    }
    mask = -0x201;
    if (request != 0) {
        mask = -0x401;
    }
    do { count = 0; limit = g_resourceCacheNodeCapacity; } while (0);
    nodeLimit = limit;
    if (limit != 0) {
        for (count = 0; count < nodeLimit; ++count)
        ((CMemEntry *)g_resourceCacheManager.nodes)[count].flags &= mask;
    }
    do { g_resourceSlotActivity[request] = 0; } while (0);
}

CacheEvictionEntry *Cache_FindEvictableResource(s32 unused, EntryList *list, CacheEvictionEntry **recent)
{
    CacheEvictionEntry *e = ((CacheEvictionEntry *)(list->first));
#line 154

    if (*recent == 0) {
        for (; e != 0; e = ((CacheEvictionEntry *)(e->next))) {
#line 157
            if (!(e->flags & 0x702)) {
                if ((u32)(g_resourceCacheFrameStamp[0] - e->stamp) >= 5) {
                    return e;
                }
                *recent = e;
                break;
            }
        }
    }
    for (; e != 0; e = ((CacheEvictionEntry *)(e->next))) {
#line 167
        if (!(e->flags & 0x702) && (u32)(g_resourceCacheFrameStamp[0] - e->stamp) >= 5) {
            return e;
        }
    }
    return 0;
}

#if defined(VERSION_US)
unsigned int func_80255048_de_padding_55C84[1] = {
    0x00000000,
};
#endif

#if defined(VERSION_US)
char s_CacheAcquireloadrequestwithevictionOSMesgText[8] =
    "\000\015OSMesg";
#endif
