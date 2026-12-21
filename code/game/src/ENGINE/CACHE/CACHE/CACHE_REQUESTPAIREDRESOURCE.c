#include "PORT/STORAGE_VIEW.H"
#include "COMMON/MANAGER.H"
#include "COMMON/LONE/RESOURCE_REQUEST_QUEUE.H"
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "UTIL/HEAP.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/S1.H"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "TYPES.H"
#include "SCENE/CACHE_RUNRESOURCECOMPLETIONWORKER.H"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "TEXTURE/CACHE_RECYCLELOADREQUEST.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"

/* Looks a key up in the request hash table under the manager lock: an existing request bumps its
   node's reference count and flags, stamps it and hands the node to List_MoveIntrusiveToHead; otherwise, unless
   a request for the key is already active, a fresh request is taken, filled in from the arguments,
   given a reference on each of the two nodes and moved to the active list. Outside the lock the
   request is then either started asynchronously through Cache_SubmitResourceLoadAndWait and Cache_FinalizeResourceLoad, or run
   synchronously through Cache_TrySubmitResourceLoad, whose failure gives the two references back and finishes the
   request. The lock, the hash lookup and the reference bump are the inline forms of Cache_RunResourceCompletionWorker,
   Cache_RetainResourceByKey and Cache_FinalizeResourceLoad. The eighth argument is never read.

   Manager is one object, which is what lets the compiler reach its lock queue from whichever of its
   members is already in a base register; g_resourceHeapLockUsers is a separate symbol although it lies past the
   members named here, because every reference to it materialises its own address. */











extern s32 g_resourceRecencyList;

extern unsigned char g_resourceCacheFrameStamp[];
#define g_resourceCacheFrameStamp STORAGE_VIEW(g_resourceCacheFrameStamp, s32)

extern unsigned char g_resourceHashEvenIndexMask[];
#define g_resourceHashEvenIndexMask STORAGE_VIEW(g_resourceHashEvenIndexMask, s32)

extern void * g_resourceHashBuckets;




extern ResourceLoadRequest *Cache_AcquireLoadRequestWithEviction(s32, s32);

extern void Cache_SubmitResourceLoadAndWait(s32 *, ResourceLoadRequest *);


extern ResourceLoadRequest *Cache_FinalizeResourceLoad(s32 unused, ResourceLoadRequest *request, s32 dropReference);

static inline void addref(CachedResource *node) {
    node->count += 1;
    node->flags |= 0x100;
}

static inline void stamp(CachedResource *node) {
    node->stamp = g_resourceCacheFrameStamp;
    List_MoveIntrusiveToHead(&g_resourceRecencyList, node);
#line 66
}

static inline void unref(CachedResource *node) {
    if (--node->count == 0) {
        node->flags &= ~0x100;
    }
}

static inline void acquire(void) {
    extern Manager g_resourceRequestManager;
extern OSMesgQueue g_resourceHeapLockQueue;
    s32 counter = g_resourceHeapLockUsers + 1;

    g_resourceHeapLockUsers = counter;
    if (counter != 1) {
        osRecvMesg(&g_resourceHeapLockQueue, 0, 1);
    } else {
    }
}

static inline void release(void) {
    extern Manager g_resourceRequestManager;
extern OSMesgQueue g_resourceHeapLockQueue;
    s32 counter = g_resourceHeapLockUsers - 1;

    g_resourceHeapLockUsers = counter;
    if (counter != 0) {
        osSendMesg(&g_resourceHeapLockQueue, 0, 1);
    } else {
    }
}

/* Runs the resource manager thread: waits for messages on its queue g_resourceRequestManager and, under the manager lock, frees the heap for messages 0 and 1, retries or completes a pending load request (flag 8) by unlinking it, draining its node's reference count, releasing an unused node's data and handle, and finishing the request, or otherwise (flag 4) starts it through Cache_FinalizeResourceLoad. The flag 8 path clears its reference loop with an inner do-while, and each branch unlocks itself. */










extern void Cache_AcknowledgeResourceSlotRelease(s32 unused, s32 request);
extern s32 Cache_TrySubmitResourceLoad(void *, void *, Manager *);

extern void Cache_DetachResourceRequest(void *unused0, void *resourceCacheEntry);


extern void Cache_ReleasePendingResourceEntry(s32 unused0, void *entryAddress);

static inline void lock(void) {
    extern Manager g_resourceRequestManager;
extern OSMesgQueue g_resourceHeapLockQueue;
    s32 counter = g_resourceHeapLockUsers + 1;

    g_resourceHeapLockUsers = counter;
    if (counter != 1) {
        osRecvMesg(&g_resourceHeapLockQueue, 0, 1);
    } else {
    }
}

static inline void unlock(void) {
    extern Manager g_resourceRequestManager;
extern OSMesgQueue g_resourceHeapLockQueue;
    s32 counter = g_resourceHeapLockUsers - 1;

    g_resourceHeapLockUsers = counter;
    if (counter != 0) {
        osSendMesg(&g_resourceHeapLockQueue, 0, 1);
    } else {
    }
}

CachedResource *Cache_RequestPairedResource(s32 unused, s32 key, CachedResource *first, CachedResource *second, s32 mode, void *owner,
                    void *tag, void *spare, s32 async) {
    extern Manager g_resourceRequestManager;
extern OSMesgQueue g_resourceHeapLockQueue;
    ResourceHashEntry *node;
    ResourceLoadRequest *found;
    ResourceLoadRequest **out;
    ResourceLoadRequest *scan;
    s32 busy;

    acquire();

    out = &found;
    node = (ResourceHashEntry *)g_resourceHashBuckets + (((((u32)key << 5) ^ ((u32)key >> 1) ^ ((u32)key >> 9) ^ ((u32)key >> 17))) & g_resourceHashEvenIndexMask);
#line 165
    if (node->key != key) {
        goto not_initial;
    }
    found = ((ResourceLoadRequest *)(node->value));
#line 169
    goto done;
loop_found:
    *out = ((ResourceLoadRequest *)(node->value));
#line 172
    goto done;
not_initial:
    found = 0;
    if (node == 0) {
        goto done;
    }
loop:
    if (node->key == key) {
        goto loop_found;
    }
    node = ((ResourceHashEntry *)(node->next));
#line 183
    if (node != 0) {
        goto loop;
    }
done:

    busy = 0;
    if (found != 0) {
        addref(((CachedResource *)(found->node)));
#line 191
        stamp(((CachedResource *)(found->node)));
#line 192
        release();
        return ((CachedResource *)(found->node));
#line 194
    }

    async |= g_resourceRequestManager.mask;
    scan = ((ResourceLoadRequest *)(g_resourceCompletionRequests.head));
#line 198
    while (scan != 0) {
        if (scan->key == key) {
            busy = 1;
            break;
        }
        scan = ((ResourceLoadRequest *)(scan->next));
#line 204
    }
    if (busy == 0) {
        found = Cache_AcquireLoadRequestWithEviction(0, mode);
        if (found != 0) {
            found->key = key;
            found->priority = 0;
            found->owner = (uintptr_t)owner;
#line 211
            ((found->tag) = (tag));
#line 212
            found->mode = mode;
            ((found->node) = (first));
#line 214
            ((found->extra) = (second));
#line 215

            if (first != 0) {
                addref(first);
            }
            if (second != 0) {
                addref(second);
            }

            List_RemoveIntrusive(&g_resourcePendingRequests, found);
            List_AppendIntrusive(&g_resourceCompletionRequests, found);
            release();

            if (async != 0) {
                found->flags &= ~0xE;
                Cache_SubmitResourceLoadAndWait(&g_resourceCacheWorker, found);
                acquire();
                found = Cache_FinalizeResourceLoad(0, found, 0);
                release();
                if (found != 0) {
                    return ((CachedResource *)(found->node));
#line 235
                }
                return 0;
            }

            if (Cache_TrySubmitResourceLoad(&g_resourceCacheWorker, found, &g_resourceRequestManager) == 0) {
                acquire();
                if (first != 0) {
                    unref(first);
                }
                if (second != 0) {
                    unref(second);
                }
                List_RemoveIntrusive(&g_resourceCompletionRequests, found);
                List_PrependIntrusive(&g_resourcePendingRequests, found);
                Cache_RecycleLoadRequest(0, found);
                release();
            }
            return 0;
        }
    }
    release();
    return 0;
}

void Cache_RunResourceCompletionWorker(void *arg) {
    extern Manager g_resourceRequestManager;
extern OSMesgQueue g_resourceHeapLockQueue;
    RequestCacheRunResourceCompletionWorker *request;
    NodeCacheRunResourceCompletionWorker *node;
    s32 flags;

    for (;;) {
        OSMesg reqMsg;
        osRecvMesg(&g_resourceRequestManager, &reqMsg, 1);
        if (reqMsg < 2u) {
            lock();
            Cache_AcknowledgeResourceSlotRelease(0, (s32)reqMsg);
            unlock();
        } else {
            request = ((RequestCacheRunResourceCompletionWorker *)(reqMsg));
#line 272
            request->flags &= ~2;
            flags = request->flags;
            if (flags & 8) {
                request->flags = flags & ~8;
                if (Cache_TrySubmitResourceLoad(&g_resourceCacheWorker, request, &g_resourceRequestManager) == 0) {
                    lock();
                    List_RemoveIntrusive(&g_resourceCompletionRequests, request);
                    List_PrependIntrusive(&g_resourcePendingRequests, request);
                    node = ((NodeCacheRunResourceCompletionWorker *)(request->node));
#line 281
                    node->flags &= ~2;
                    while (node->count != 0) {
                        do {
                        } while (--node->count != 0);
                        node->flags &= ~0x100;
                    }
                    if (!(node->flags & 0x702)) {
                        Cache_DetachResourceRequest(0, node);
                        Heap_FreeAllocation(&g_runtimeHeap, ((void *)(node->data)));
#line 290
                        Cache_ReleasePendingResourceEntry(0, node);
#line 291
                    }
                    Cache_RecycleLoadRequest(0, request);
                    unlock();
                }
            } else {
                request->flags = flags & ~4;
                lock();
                Cache_FinalizeResourceLoad(0, request, 1);
                unlock();
            }
        }
    }
}

extern void Cache_ResumeParkedLoads(void);

/* One message of the resource completion worker, run as a native task step with no thread and no stack: the same work as one
   turn of Cache_RunResourceCompletionWorker. After a message that completes a load, the loads parked for a read they
   waited on are run again. */
void Cache_ResourceCompletionStep(void *message, unsigned guest_word, void *arg) {
    extern Manager g_resourceRequestManager;
extern OSMesgQueue g_resourceHeapLockQueue;
    RequestCacheRunResourceCompletionWorker *request;
    NodeCacheRunResourceCompletionWorker *node;
    s32 flags;

    (void)arg;
    (void)message;
    if ((uintptr_t)message < 2u) {
        lock();
        Cache_AcknowledgeResourceSlotRelease(0, (s32)guest_word);
        unlock();
        return;
    }
    request = ((RequestCacheRunResourceCompletionWorker *)(message));
    request->flags &= ~2;
    flags = request->flags;
    if (flags & 8) {
        request->flags = flags & ~8;
        if (Cache_TrySubmitResourceLoad(&g_resourceCacheWorker, request, &g_resourceRequestManager) == 0) {
            lock();
            List_RemoveIntrusive(&g_resourceCompletionRequests, request);
            List_PrependIntrusive(&g_resourcePendingRequests, request);
            node = ((NodeCacheRunResourceCompletionWorker *)(request->node));
            node->flags &= ~2;
            while (node->count != 0) {
                do {
                } while (--node->count != 0);
                node->flags &= ~0x100;
            }
            if (!(node->flags & 0x702)) {
                Cache_DetachResourceRequest(0, node);
                Heap_FreeAllocation(&g_runtimeHeap, ((void *)(node->data)));
                Cache_ReleasePendingResourceEntry(0, node);
            }
            Cache_RecycleLoadRequest(0, request);
            unlock();
        }
    } else {
        request->flags = flags & ~4;
        lock();
        Cache_FinalizeResourceLoad(0, request, 1);
        unlock();
        Cache_ResumeParkedLoads();
    }
}
