#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_OSVISCALE_H
#define COMMON_OSVISCALE_H
#include "acmd.h"
#include "TYPES.H"

struct OSThread_s;
struct OSPiHandle_s;


struct OSMesgQueue;

struct OSMesgQueue;
struct OSThread;


struct OSViCommonRegs;
struct OSViCommonRegs {
    u32 ctrl;
    u32 width;
    u32 burst;
    u32 vSync;
    u32 hSync;
    u32 leap;
    u32 hStart;
    u32 xScale;
    u32 vCurrent;
};


struct OSViFieldRegs;
typedef struct OSViFieldRegs OSViFieldRegs;


struct OSViMode;


struct OSViCommonRegs;
typedef struct OSViCommonRegs OSViCommonRegs;

struct OSViFieldRegs;
struct OSViFieldRegs {
    u32 origin;
    u32 yScale;
    u32 vStart;
    u32 vBurst;
    u32 vIntr;
};

struct OSViMode {
    u8 type;
    OSViCommonRegs comRegs;
    OSViFieldRegs fldRegs[2];
};


typedef struct OSViMode Modep;

struct OSViMode;
typedef struct OSViMode OSViMode;

#if defined(__has_include)
#endif
#endif
