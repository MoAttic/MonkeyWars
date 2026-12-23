#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_MEASURED_STORAGE_H
#define COMMON_MEASURED_STORAGE_H
#include "TYPES.H"

/* Shared storage-access views. Each describes one measured field, not an object stride. */
struct PlayerWeaponClassView { unsigned char padding[1582]; s16 value; };
struct CollisionPlaneEnabledView { unsigned char padding[8]; s32 value; };
struct CollisionPlaneNormalXView { unsigned char padding[72]; f32 value; };
struct CollisionPlaneNormalZView { unsigned char padding[80]; f32 value; };
#if defined(__has_include)
#endif
#endif
