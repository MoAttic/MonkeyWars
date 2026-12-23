#include "PORT/PTR_OPS.H"
#line 1
#ifndef MENU_BOUND_H
#define MENU_BOUND_H
#include "TYPES.H"
#include "COMMON/PARTICLE_LIGHTING.H"
struct MenuBindingItemView {
    char pad[20];
    void *binding;
#line 8
};
struct ObjectItemsDrawActorWithRedMenuEffect {
    char pad[0x140];
    Shared_ParticleLighting view[1];
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
