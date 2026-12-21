#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_ACTOR_HEADER_H
#define COMMON_ACTOR_HEADER_H
#include "TYPES.H"
/* Common actor header occupies player offsets 0 through 0x1B. */
struct ModelBlend;
struct EffectOwnerObject {
    char pad[0x18];
    void *owner;
#line 9
    u8 reserved1C[0x740 - 0x1C];
    f32 effect740;
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
