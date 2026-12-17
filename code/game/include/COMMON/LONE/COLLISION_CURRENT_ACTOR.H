#ifndef COMMON_LONE_COLLISION_CURRENT_ACTOR_H
#define COMMON_LONE_COLLISION_CURRENT_ACTOR_H
#include "TYPES.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_collisionCurrentActor;
#else
#line 4
extern void *g_collisionCurrentActor;
#endif
#endif
