#include "PORT/PTR_OPS.H"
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
    void *next;
#line 13
    s32 wait;
    s32 extra;
    s32 cost;
    s32 estimate;
    s32 total;
    s32 open;
    s32 goal;
    s32 parent;
    void *owner;
#line 22
};

struct RouteRelationTableView;
typedef struct RouteRelationTableView RouteRelationTableView;

struct Node;
struct Node {
    int id;
    char pad4[0xC];
    void *next;
#line 32
    char pad14[0x18];
    int active;
};

struct NavigationNodeFlagsView;
typedef struct NavigationNodeFlagsView NavigationNodeFlagsView;


extern float g_portalRelatedGoalDefaultValue;





struct IntPair;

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
    void *relationBytes;
#line 74
};








union NavigationPackedFlags;
typedef union NavigationPackedFlags NavigationPackedFlags;

struct NavigationStridedTableView;
struct NavigationStridedTableView {
    s32 stride;
    char data[4];
};

struct NavigationSearchGraphView;
struct NavigationSearchGraphView {
    void *records;
#line 99
    s32 count;
    char pad8[8];
    void *links;
#line 102
    char pad14[4];
    s32 result;
    f32 value;
    s32 selected;
    void *nodes;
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
    void *list;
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
struct LinkTable;




#include "COMMON/AIPROFILE.H"



#include "COMMON/REC.H"
typedef struct NavigationPlatform {
    u8 pad0[8];
    CVector3 pos;
    u8 pad14[4];
    void *resource;
#line 172
    u8 pad1C[0xC8];
    u16 objectId;
    u8 padE6[0x8A];
    ActorMotionState motion;
    u8 pad2E0[8];
} NavigationPlatform;
typedef struct PlatformRoute { s16 reserved; s16 count; } PlatformRoute;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
