#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_MANAGER_H
#define COMMON_MANAGER_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"

struct Manager;

extern int g_resourceSlotOwners[];

struct CachedResource;
typedef struct CachedResource CachedResource;

struct Manager;

struct NodeCacheRunResourceCompletionWorker;
typedef struct NodeCacheRunResourceCompletionWorker NodeCacheRunResourceCompletionWorker;


struct GeometryVariantByteView;
typedef struct GeometryVariantByteView GeometryVariantByteView;



struct CMemEntry;
struct CMemEntry {
    s32 resource;
    s32 size;
    s32 references;
    s32 flags;
    s32 lastUsed;
    s32 owner;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 33
    struct CMemEntry *next;
#endif
#line 34
    s32 key;
    s32 pending;
    s32 callback;
};

struct CachedResource;
struct ResourceLoadRequest;
struct CachedResource {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr data;
#else
#line 42
    void *data;
#endif
#line 43
    s32 dataSize;
    s32 count;
    s32 flags;
    s32 stamp;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr owner;
#else
#line 47
    struct ResourceLoadRequest *owner;
#endif
#line 48
};

struct ResourceLoadRequest {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr node;
#else
#line 51
    struct CachedResource *node;
#endif
#line 52
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr extra;
#else
#line 52
    struct CachedResource *extra; /* 0x04: optional companion resource */
#endif
#line 53
    s32 key;
    s32 priority;
    s32 flags;                         /* 0x10 */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr tag;
#else
#line 56
    void *tag;                         /* 0x14 */
#endif
#line 57
    s32 owner;                         /* 0x18: bank/variation id */
    s32 mode;                          /* 0x1C */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr replyQueue;
#else
#line 59
    void *replyQueue;                  /* 0x20 */
#endif
#line 60
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 60
    struct ResourceLoadRequest *next; /* 0x24 */
#endif
#line 61
};

struct ResourceHashEntry;
struct ResourceLoadRequest;
struct ResourceHashEntry {
    s32 key;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr value;
#else
#line 67
    struct ResourceLoadRequest *value;
#endif
#line 68
    s32 reservedWord;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 69
    struct ResourceHashEntry *next;
#endif
#line 70
};

struct Manager;
typedef struct Manager Manager;






struct RequestCacheRunResourceCompletionWorker;
typedef struct RequestCacheRunResourceCompletionWorker RequestCacheRunResourceCompletionWorker;

struct GeometryVariantByteView;

struct Manager;

struct NodeCacheRunResourceCompletionWorker;
struct NodeCacheRunResourceCompletionWorker {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr data;
#else
#line 89
    void *data;
#endif
#line 90
    s32 pad4;
    s32 count;
    s32 flags;
};

struct NodeCacheRunResourceCompletionWorker;
struct RequestCacheRunResourceCompletionWorker;
struct RequestCacheRunResourceCompletionWorker {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr node;
#else
#line 98
    struct NodeCacheRunResourceCompletionWorker *node;
#endif
#line 99
    s32 pad4[3];
    s32 flags;
};

struct OwnerStaticInstanceDrawGeometryVariant;

struct CMemEntry;
typedef struct CMemEntry CMemEntry;


struct CachedResource;






extern int Statinst_AdvanceResourceKey(void);





struct LevelActor;




struct ActorResourceStatusView;
typedef struct ActorResourceStatusView ActorResourceStatusView;

struct ActorResourceStatusView;

struct ResourceHashEntry;
typedef struct ResourceHashEntry ResourceHashEntry;



struct OwnerStaticInstanceDrawGeometryVariant;
typedef struct OwnerStaticInstanceDrawGeometryVariant OwnerStaticInstanceDrawGeometryVariant;

struct ResourceHashEntry;

struct ResourceLoadRequest;
typedef struct ResourceLoadRequest ResourceLoadRequest;

struct CacheAllocationNodeView;

struct ResourceLoadRequest;








/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_MANAGER_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_MANAGER_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
