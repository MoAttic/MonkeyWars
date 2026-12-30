#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_NAVIGATION_NODE_AND_ROUTE_VIEWS_H
#define COMMON_NAVIGATION_NODE_AND_ROUTE_VIEWS_H
#include "TYPES.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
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



extern float g_portalRelatedGoalDefaultValue;





struct IntPair;

struct NavigationSearchNodeView;
typedef struct NavigationSearchNodeView NavigationSearchNodeView;


struct NavigationStridedTableView;
typedef struct NavigationStridedTableView NavigationStridedTableView;







struct NavigationStridedTableView;
struct NavigationStridedTableView {
    s32 stride;
    char data[]; /* one record for each pair of nodes, stride bytes apart */
};

extern float g_portalResetSearchValue;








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
typedef struct PlatformRoute { s16 reserved; s16 count; } PlatformRoute;
#if defined(__has_include)
#endif
#endif
