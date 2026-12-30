#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MANAGER.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"
#include "COMMON/TRIGGER_AND_FLOAT_VALUE_OPERATIONS.H"
#include "PORT/LOAD_SOURCE.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "TEXTURE/CACHE_RECYCLELOADREQUEST.H"
#include "SYSTEM/LIST.H"
#include "ENGINE/CACHE/CACHE/CACHE_REQUESTRESOURCE.H"

extern Manager g_resourceRequestManager;
extern void *g_resourceHashBuckets;
extern void *Cache_AcquireLoadRequestWithEviction(s32, s32);
extern void *Cache_AcquireResourceNodeWithEviction(s32, s32);
extern void Cache_ReleasePendingResourceEntry(s32 unused0, void *entryAddress);
extern void Cache_InsertResourceByAddress(s32 unused, void *object);
extern ResourceLoadRequest *Cache_FinalizeResourceLoad(s32 unused, ResourceLoadRequest *request, s32 dropReference);

/* The request the hash table holds for a key, or null. */
static inline ResourceLoadRequest *find(u32 key) {
    const u32 slot = ((key << 5U) ^ (key >> 1U) ^ (key >> 9U) ^ (key >> 17U)) & g_resourceHashEvenIndexMask;
    const ResourceHashEntry *node = (const ResourceHashEntry *)g_resourceHashBuckets + slot;

    while (node != NULL && (u32)node->key != key) {
        node = (const ResourceHashEntry *)node->next;
    }
    return node != NULL ? (ResourceLoadRequest *)node->value : NULL;
}

static inline void addref(CachedResource *node) {
    node->count++;
    node->flags = (s32)((u32)node->flags | 0x100U);
}

static inline void stamp(CachedResource *node) {
    node->stamp = g_resourceActivityState.count;
    List_MoveIntrusiveToHead(&g_resourceRecencyList, node);
}

static inline CachedResource *allocate(u32 size, u32 flags) {
    CachedResource *node = Cache_AcquireResourceNodeWithEviction(0, (s32)flags);

    if (node != NULL) {
        addref(node);
        node->data = Cache_AllocateHeapWithEviction(0, size, (s32)((flags >> 5U) & 1U), flags);
        if (node->data != NULL) {
            node->dataSize = (s32)size;
            node->flags = (s32)((u32)node->flags | flags);
            Cache_InsertResourceByAddress(0, node);
        } else {
            if (--node->count == 0) {
                node->flags = (s32)((u32)node->flags & ~0x100U);
            }
            Cache_ReleasePendingResourceEntry(0, node);
            node = NULL;
        }
    }
    return node;
}

/* Reads and decodes a claimed request on the caller and returns the node that now holds its key. */
static void *load_now(ResourceLoadRequest *request, u32 source, u32 size, const void *tag) {
    ResourceLoadRequest *resolved;

    if (tag != NULL) {
        request->flags = (s32)((u32)request->flags | 4U);
    }
    Cache_ReadSource(source, size, ((CachedResource *)request->node)->data);
    if (tag != NULL) {
        Cache_RunDecoder(request);
        request->flags = (s32)((u32)request->flags & ~4U);
    }
    resolved = Cache_FinalizeResourceLoad(0, request, 0);
    if (resolved == NULL) {
        return NULL;
    }
    if (resolved != request) {
        addref((CachedResource *)resolved->node);
    }
    return (void *)resolved->node;
}

/* Whether a queued read of at least size bytes for the key is already on its way. */
static int is_queued(u32 key, u32 size) {
    const ResourceLoadRequest *scan = (const ResourceLoadRequest *)g_resourceCompletionRequests.head;

    while (scan != NULL) {
        if ((u32)scan->key == key && size <= (u32)scan->priority) {
            return 1;
        }
        scan = (const ResourceLoadRequest *)scan->next;
    }
    return 0;
}

bool Cache_LoadAtOnce(bool at_once) {
    const bool before = g_resourceRequestManager.mask != 0;
    g_resourceRequestManager.mask = at_once ? 1 : 0;
    return before;
}

void *Cache_RequestResource(s32 unused, u32 key, u32 source, u32 size,
                          u32 mode, uintptr_t owner, void *tag, const char *spare, u32 direct) {
    ResourceLoadRequest *request = find(key);
    CachedResource *node;
    u32 flags;
    u32 oldFlags;

    (void)unused;
    (void)spare;
    if (request != NULL && (u32)request->priority <= size) {
        addref((CachedResource *)request->node);
        stamp((CachedResource *)request->node);
        return (void *)request->node;
    }
    direct |= (u32)g_resourceRequestManager.mask;
    if (direct == 0U && is_queued(key, size)) {
        return NULL;
    }
    request = Cache_AcquireLoadRequestWithEviction(0, (s32)mode);
    if (request == NULL) {
        return NULL;
    }
    flags = tag != NULL ? (mode & 0x1CU) | 0x22U : mode;
    request->extra = NULL;
    node = allocate(size, flags);
    request->node = node;
    if (node == NULL) {
        Cache_RecycleLoadRequest(0, request);
        return NULL;
    }
    if ((size & 1U) != 0U) {
        size++;
    }
    request->key = (s32)key;
    request->priority = (s32)size;
    request->owner = owner;
    request->tag = tag;
    request->mode = (s32)mode;
    List_RemoveIntrusive(&g_resourcePendingRequests, request);
    List_AppendIntrusive(&g_resourceCompletionRequests, request);
    if (direct != 0U) {
        return load_now(request, source, size, tag);
    }
    oldFlags = (u32)request->flags;
    request->flags = (s32)(oldFlags | (tag != NULL ? 0xEU : 2U));
    Cache_ReadSourceAsync(source, size, ((CachedResource *)request->node)->data, request);
    return NULL;
}
