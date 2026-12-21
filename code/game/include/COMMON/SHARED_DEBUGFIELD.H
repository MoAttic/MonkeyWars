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
    u32 unknown08[3];
    f32 scale;
    void *get;
#line 12
};
typedef struct Shared_DebugWidget Shared_DebugWidget;
struct PlayerRankInner;
struct Shared_DebugWidget {
    u32 unknown00;
    s16 type;
    u16 unknown06;
    u32 unknown08[3];
    union {
        void *field;
#line 22
        void *text;
#line 23
    };
    void *inner;
#line 25
};





extern void *g_profileSelectionResources[];
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
