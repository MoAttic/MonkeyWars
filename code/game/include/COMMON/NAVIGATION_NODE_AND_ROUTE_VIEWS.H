#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_NAVIGATION_NODE_AND_ROUTE_VIEWS_H
#define COMMON_NAVIGATION_NODE_AND_ROUTE_VIEWS_H
#include "TYPES.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/ITEMRECAT20V1.H"
struct NavigationSearchNodeView;
struct NavigationSearchNodeView {
    s32 key;
    f32 value;
    s32 state;
    s32 flags;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 12
    struct NavigationSearchNodeView *next;
#endif
#line 13
    s32 wait;
    s32 extra;
    s32 cost;
    s32 estimate;
    s32 total;
    s32 open;
    s32 goal;
    s32 parent;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr owner;
#else
#line 21
    char * owner;
#endif
#line 22
};

struct RouteRelationTableView;
typedef struct RouteRelationTableView RouteRelationTableView;

struct Node;
struct Node {
    int id;
    char pad4[0xC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 31
    struct Node *next;
#endif
#line 32
    char pad14[0x18];
    int active;
};

struct NavigationNodeFlagsView;
typedef struct NavigationNodeFlagsView NavigationNodeFlagsView;


extern float g_portalRelatedGoalDefaultValue;





struct NavigationLinkListView;
struct IntPair;
struct NavigationLinkListView {
    s32 pad0[2];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr table;
#else
#line 50
    struct IntPair *table;
#endif
#line 51
    s32 count;
};

struct NavigationSearchNodeView;
typedef struct NavigationSearchNodeView NavigationSearchNodeView;


struct ObjNavAddGoalNode;
typedef struct ObjNavAddGoalNode ObjNavAddGoalNode;

struct NavigationStridedTableView;
typedef struct NavigationStridedTableView NavigationStridedTableView;

struct NavigationSearchGraphView;
typedef struct NavigationSearchGraphView NavigationSearchGraphView;


struct RouteRelationTableView;
struct RouteRelationTableView {
    char pad0[0x4];
    int nodeCount;
    char pad4[0x10 - 0x4 - sizeof(int)];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr relationBytes;
#else
#line 73
    char * relationBytes;
#endif
#line 74
};

struct NavigationLinkListView;
typedef struct NavigationLinkListView NavigationLinkListView;

struct Graph;
typedef struct Graph Graph;






union NavigationPackedFlags;
typedef union NavigationPackedFlags NavigationPackedFlags;

struct NavigationStridedTableView;
struct NavigationStridedTableView {
    s32 stride;
    char data[4];
};

struct NavigationSearchGraphView;
struct NavigationSearchGraphView {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr records;
#else
#line 98
    NavigationStridedTableView *records;
#endif
#line 99
    s32 count;
    char pad8[8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr links;
#else
#line 101
    NavigationStridedTableView *links;
#endif
#line 102
    char pad14[4];
    s32 result;
    f32 value;
    s32 selected;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr nodes;
#else
#line 106
    NavigationSearchNodeView *nodes;
#endif
#line 107
};

union NavigationPackedFlags;
union NavigationPackedFlags {
    u32 v0; /* one flags word: the original's lhu of +0 (its high half) is v0 >> 16 */
};

struct NavigationNodeFlagsView;
struct NavigationNodeFlagsView {
    char pad0[0xC];
    NavigationPackedFlags flags;
};

struct Node;
struct ObjNavAddGoalNode;
struct ObjNavAddGoalNode {
    char pad[0x24];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr list;
#else
#line 124
    struct Node *list;
#endif
#line 125
    char pad28[0x10];
    int ids[64];
};



extern float g_portalResetSearchValue;






struct Node;
typedef struct Node Node;


extern float g_portalNodeInitialValue;


struct LinkTable;
struct LinkTable {
    int stride;
    int pad4;
    Link first;
};
struct Graph;
struct LinkTable;
struct Graph {
    char pad0[8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr links;
#else
#line 155
    struct LinkTable *links;
#endif
#line 156
    int count;
};




#include "COMMON/AIPROFILE.H"



#include "COMMON/REC.H"
typedef struct NavigationPlatform {
    u8 pad0[8];
    CVector3 pos;
    u8 pad14[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr resource;
#else
#line 171
    ActorMotionResource *resource;
#endif
#line 172
    u8 pad1C[0xC8];
    u16 objectId;
    u8 padE6[0x8A];
    ActorMotionState motion;
    u8 pad2E0[8];
} NavigationPlatform;
typedef struct PlatformRoute { s16 reserved; s16 count; } PlatformRoute;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_NAVIGATION_NODE_AND_ROUTE_VIEWS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_NAVIGATION_NODE_AND_ROUTE_VIEWS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
