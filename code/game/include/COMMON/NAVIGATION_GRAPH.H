#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_NAVIGATION_GRAPH_H
#define COMMON_NAVIGATION_GRAPH_H
#include <stddef.h>
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"

struct LevelActor;

typedef struct NavigationBuffer { s32 stride; s32 count; u8 data[1]; } NavigationBuffer;

/* The ROM attribute word holds flags in its high half and the object id in its low half; guest memory keeps it as one
   numeric word, read through the helpers below. */
typedef struct NavigationPoint {
    CVector3 position;
    u32 attributes;
} NavigationPoint;

typedef struct NavigationPortal { u16 first, second; u8 kind; } NavigationPortal;

typedef struct NavigationSearchNode {
    s32 key; /* 0x0 */
    f32 value; /* 0x4 */
    s32 state; /* 0x8 */
    void *previous;
    void *next;
#line 26
    f32 wait; /* 0x14 */
    f32 extra; /* 0x18 */
    f32 cost; /* 0x1C */
    f32 estimate; /* 0x20 */
    f32 total; /* 0x24 */
    s32 open; /* 0x28 */
    s32 goal; /* 0x2C */
    void *parent;
#line 34
    void *object;
#line 35
    s32 ticks; /* 0x38 */
    s32 delay; /* 0x3C */
    struct LevelActor *platform;
    CVector3 endpoint; /* 0x44 */
    f32 avoidCost; /* what the link to avoidKey costs a search on top, 0 for none */
    s32 avoidKey;
} NavigationSearchNode;

typedef struct CNavData_t {
    void *points;
#line 43
    s32 m_nNavNodes; /* 0x4 */
    void *m_pusNavLinks;
#line 45
    s32 m_nNavLinks; /* 0xC */
    void *links;
#line 47
    s32 visionCount;
    s32 result; /* 0x18 */
    f32 value; /* 0x1C */
    s32 selected; /* 0x20 */
    union { void *nodes; IntrusiveList searchNodes; };
    s32 m_nGoalList[64]; /* 0x38 */
} CNavData;

/* Resource tables store records with a runtime stride. */
static __inline__ void *navigationRecord(NavigationBuffer *table, s32 index) { return table->data + (ptrdiff_t)index * table->stride; }
/* The number of records in a table, 0 for a level without that section. The first word is the stride, not the count. */
static __inline__ s32 navigation_record_count(const NavigationBuffer *table) { return table != 0 ? table->count : 0; }
/* The point's flags and object id read as the one ROM attribute word (tests that span both halves). */
static __inline__ u32 navigation_attributes(const NavigationPoint *point) {
    return point->attributes;
}
static __inline__ u16 navigation_point_flags(const NavigationPoint *point) {
    return (u16)(point->attributes >> 16U);
}
static __inline__ u16 navigation_point_object_id(const NavigationPoint *point) {
    return (u16)point->attributes;
}
static __inline__ void navigation_point_clear_flags(NavigationPoint *point, u16 flags) {
    point->attributes &= ~((u32)flags << 16U);
}
#if defined(__has_include)
#endif
#endif
