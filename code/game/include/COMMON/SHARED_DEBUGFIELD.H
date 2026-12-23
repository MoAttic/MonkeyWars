#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_SHARED_DEBUGFIELD_H
#define COMMON_SHARED_DEBUGFIELD_H
#include "COMMON/SHARED_MENUSELECTION.H"
#include "TYPES.H"
typedef struct Shared_DebugField Shared_DebugField;
struct Shared_DebugField {
    void *name;
#line 8
    u32 type;
    f32 minimum;
    f32 maximum;
    f32 step;
    f32 scale;
    void *get;
#line 12
};





extern void *g_profileSelectionResources[];
#if defined(__has_include)
#endif
#endif
