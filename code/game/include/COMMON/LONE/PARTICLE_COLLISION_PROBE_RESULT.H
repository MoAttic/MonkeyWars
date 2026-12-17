#include "PORT/STORAGE_VIEW.H"
#ifndef COMMON_LONE_PARTICLE_COLLISION_PROBE_RESULT_H
#define COMMON_LONE_PARTICLE_COLLISION_PROBE_RESULT_H
#include "TYPES.H"
extern unsigned char g_particleCollisionProbeResult[];
#define g_particleCollisionProbeResult STORAGE_VIEW(g_particleCollisionProbeResult, char)
#endif
