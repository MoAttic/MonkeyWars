#ifndef OVLGAME_OVLGAME_INITIALIZEDYNAMICLIGHTPOOL_H
#define OVLGAME_OVLGAME_INITIALIZEDYNAMICLIGHTPOOL_H
#include "TYPES.H"
#include "COMMON/OBJB.H"
/* The dynamic-light pool: the active list, the free list holding all eight records, and the records. */
struct CGameDynamicLight_t {
    IntrusiveList m_ActiveList;
    IntrusiveList m_FreeList;
    struct CDLight_t m_DLights[8];
};
extern void Ovlgame_InitializeDynamicLightPool(struct CGameDynamicLight_t*lightPool);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_OVLGAME_OVLGAME_INITIALIZEDYNAMICLIGHTPOOL_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_OVLGAME_OVLGAME_INITIALIZEDYNAMICLIGHTPOOL_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
