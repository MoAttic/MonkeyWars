#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_OWNERRECAT8V2_H
#define COMMON_OWNERRECAT8V2_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"

struct VirtualRegionOwnerState;

struct VirtualRegionOwnerState;
typedef struct VirtualRegionOwnerState VirtualRegionOwnerState;


struct Channels;
typedef struct Channels Channels;


struct DialogPlayerState;


struct Block10;
typedef struct Block10 Block10;

struct ResourcePageMapping;
struct ResourcePageMapping {
    void *next;
#line 45
    void *prev;
#line 46
    u16 id;
    union { u16 padA; struct { u8 index; u8 slot; }; };
    s32 age;
};

extern float g_collisionMotionRetreatDistance;

struct Region;
struct Region {
    void *next;
#line 56
    u16 start;
    u16 pages;
    void *source;
#line 59
    s32 padC;
    void *map;
#line 61
    s32 pad14;
};

struct Region;
struct RegionDesc;

struct RegionDesc;
typedef struct RegionDesc RegionDesc;


struct ResourcePageMapping;
typedef struct ResourcePageMapping ResourcePageMapping;


struct NodeVirtualFindRegionForPage;
typedef struct NodeVirtualFindRegionForPage NodeVirtualFindRegionForPage;

struct NodeVirtualFindRegionForPage;
struct NodeVirtualFindRegionForPage {
    void *next;
#line 116
    u16 f4;
    u16 f6;
};

struct Region;
typedef struct Region Region;


struct Block10;


#if defined(__has_include)
#endif
#endif
