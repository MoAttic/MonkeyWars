#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_NAVIGATION_GRAPH_H
#define COMMON_NAVIGATION_GRAPH_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"

struct Player;
struct NavigationPlatform;

typedef struct NavigationBuffer { s32 stride; s32 reserved; u8 data[1]; } NavigationBuffer;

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
    s32 flags; /* 0xC */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 25
    struct NavigationSearchNode * next; /* 0x10 */
#endif
#line 26
    f32 wait; /* 0x14 */
    f32 extra; /* 0x18 */
    f32 cost; /* 0x1C */
    f32 estimate; /* 0x20 */
    f32 total; /* 0x24 */
    s32 open; /* 0x28 */
    s32 goal; /* 0x2C */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr parent;
#else
#line 33
    struct NavigationSearchNode * parent; /* 0x30 */
#endif
#line 34
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr object;
#else
#line 34
    struct Player * object; /* 0x34 */
#endif
#line 35
    s32 ticks; /* 0x38 */
    s32 delay; /* 0x3C */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr platform;
#else
#line 37
    struct NavigationPlatform * platform; /* 0x40 */
#endif
#line 38
    CVector3 endpoint; /* 0x44 */
} NavigationSearchNode;

typedef struct CNavData_t {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr points;
#else
#line 42
    NavigationBuffer * points; /* 0x0 */
#endif
#line 43
    s32 m_nNavNodes; /* 0x4 */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr m_pusNavLinks;
#else
#line 44
    NavigationBuffer * m_pusNavLinks; /* 0x8 */
#endif
#line 45
    s32 m_nNavLinks; /* 0xC */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr links;
#else
#line 46
    NavigationBuffer * links; /* 0x10 */
#endif
#line 47
    u8 pad14[0x4];
    s32 result; /* 0x18 */
    f32 value; /* 0x1C */
    s32 selected; /* 0x20 */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr nodes;
#else
#line 51
    NavigationSearchNode * nodes; /* 0x24 */
#endif
#line 52
    u8 pad28[0x10];
    s32 m_nGoalList[64]; /* 0x38 */
} CNavData;

/* Resource tables store records with a runtime stride. */
static __inline__ void *navigationRecord(NavigationBuffer *table, s32 index) { return table->data + index * table->stride; }
/* The point's flags and object id read as the one ROM attribute word (tests that span both halves). */
static __inline__ u32 navigation_attributes(const NavigationPoint *point) {
    return point->attributes;
}
static __inline__ u16 navigation_point_flags(const NavigationPoint *point) {
    return (u16)(point->attributes >> 16);
}
static __inline__ u16 navigation_point_object_id(const NavigationPoint *point) {
    return (u16)point->attributes;
}
static __inline__ void navigation_point_clear_flags(NavigationPoint *point, u16 flags) {
    point->attributes &= ~((u32)flags << 16);
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_NAVIGATION_GRAPH_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_NAVIGATION_GRAPH_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
