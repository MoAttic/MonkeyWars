#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MENU_BOUND_H
#define MENU_BOUND_H
#include "TYPES.H"
#include "COMMON/PARTICLE_LIGHTING.H"
struct MenuBindingItemView {
    char pad[20];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr binding;
#else
#line 7
    struct Binding *binding;
#endif
#line 8
};
struct ObjectItemsDrawActorWithRedMenuEffect {
    char pad[0x140];
    Shared_ParticleLighting view[1];
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_BOUND_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_BOUND_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
