#ifndef OVLGAME_OVLGAME_INITIALIZEDYNAMICLIGHTPOOL_H
#define OVLGAME_OVLGAME_INITIALIZEDYNAMICLIGHTPOOL_H
#include "TYPES.H"
#include "COMMON/OBJB.H"
/* The dynamic-light pool: the active list, the free list holding all eight records, and the records. */

extern void Ovlgame_InitializeDynamicLightPool(struct CGameDynamicLight_t*lightPool);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
