#include <stddef.h>
#include "COMMON/RESOURCE_CACHE.H"
#include "include_asm.h"
#include "COMMON/ENTRYRECAT18V3.H"
#include "TEXTURE/CACHE_RECYCLELOADREQUEST.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MANAGER.H"
#include "COMMON/TRIPLE.H"
#include "stddef.h"
#include "TYPES.H"
#include "COMMON/EXTERNS.H"
#include "ENGINE/CACHE_HASHTABLE.H"
#include "TYPES.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "ENGINE/CACHE/CACHE/CACHE_ACQUIRELOADREQUESTWITHEVICTION.H"



/* Obtains a free node, marks it active and moves it to the active list, retrying while processing permits. */


static inline ResourceLoadRequest *take(s32 active) {
 ResourceLoadRequest *node = g_resourceAvailableRequests.head;
#line 29
 if(node) {List_RemoveIntrusive(&g_resourceAvailableRequests,node); node->flags=active;List_PrependIntrusive(&g_resourcePendingRequests,node);}
 return node;
}



/* Finds an evictable entry of a list: skips entries flagged 0x702 and returns the first one untouched for at least five ticks of the frame stamp g_resourceActivityState.count, remembering the first recently used candidate in *recent when that slot is still empty; returns null when none qualifies. */







/* Clears the in-use flag of one frame slot, 0 or 1, from every node of the pool. */
static void clear_slot_flag(s32 slot) {
    const u32 flag = slot != 0 ? 0x400U : 0x200U;
    CMemEntry *nodes = (CMemEntry *)g_resourceCacheManager.nodes;
    u32 count;

    for (count = 0; count < (u32)g_resourceCacheNodeCapacity; ++count) {
        nodes[count].flags = (s32)((u32)nodes[count].flags & ~flag);
    }
}

void Cache_ClearResourceSlotProtection(s32 unusedCache, s32 resourceSlot)
{
    (void)unusedCache;
  if (resourceSlot != 0 && resourceSlot != 1)
  {
    return;
  }
  clear_slot_flag(resourceSlot);
  g_resourceSlotActivity[resourceSlot] = 0;
}

void Cache_TouchResource(void *unused0, void *resource) {
    (void)unused0;
    CMemEntry *animationResource = resource;
    animationResource->lastUsed = g_resourceActivityState.count;
    List_MoveIntrusiveToHead(&g_resourceRecencyList, resource);
#line 78
}

void Cache_DetachResourceRequest(void *unused0, void *resourceCacheEntry) {
    (void)unused0;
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
    (void)unused0;
    List_RemoveIntrusive(&g_resourcePendingRequests, request);
    ((RequestCacheRunResourceCompletionWorker *)request)->flags = 0;
    List_PrependIntrusive(&g_resourceAvailableRequests, request);
}

void *Cache_AcquireLoadRequestWithEviction(s32 unused,s32 flags) {
    (void)unused;
 ResourceLoadRequest *node=take(1);
 if (!node) {
  s32 active=1;
  flags = (s32)((u32)flags & 0x10U);
  while(Cache_EvictResource(0,2,flags==0)) {node=take(active);if(node)break;}
 }
 return node;
}

/**
 * Marks one frame slot as released and clears the slot flag of every cache node.
 * @param unused Unused cache argument kept for the call shape.
 * @param request Frame slot number to release.
 */
void Cache_AcknowledgeResourceSlotRelease(s32 unused, s32 request) {
    (void)unused;
    if (request != 0 && request != 1) {
        return;
    }
    g_resourceSlotOwners[request] = 0;
    clear_slot_flag(request);
    g_resourceSlotActivity[request] = 0;
}

CacheEvictionNode *Cache_FindEvictableResource(s32 unused, EntryList *list, CacheEvictionNode **recent)
{
    (void)unused;
    CacheEvictionNode *e = ((CacheEvictionNode *)(list->first));
#line 154

    if (*recent == 0) {
        for (; e != 0; e = ((CacheEvictionNode *)(e->next))) {
#line 157
            if (!(e->flags & 0x702U)) {
                if ((u32)(g_resourceActivityState.count - e->stamp) >= 5U) {
                    return e;
                }
                *recent = e;
                break;
            }
        }
    }
    for (; e != 0; e = ((CacheEvictionNode *)(e->next))) {
#line 167
        if (!(e->flags & 0x702U) && (u32)(g_resourceActivityState.count - e->stamp) >= 5U) {
            return e;
        }
    }
    return 0;
}
