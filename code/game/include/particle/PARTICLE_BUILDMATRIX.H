#ifndef PARTICLE_PARTICLE_BUILDMATRIX_H
#define PARTICLE_PARTICLE_BUILDMATRIX_H
#include "TYPES.H"
struct CVector3_t;
struct GameplayCamera;
struct PackedMatrixWords;
struct Shared_Particle;
extern f32 *Particle_ParentTransform(struct Shared_Particle *particle, struct GameplayCamera *camera);
extern void Particle_Attach(struct Shared_Particle *particle, struct CVector3_t *outPosition,
                            struct CVector3_t *outDirection);
extern void Particle_BuildMatrix(struct Shared_Particle *particle, struct PackedMatrixWords *out,
                                 struct GameplayCamera *camera, f32 depth);
#if RAGE_NATIVE_SETTINGS
/* Particle_BuildMatrix with the vertical field of view the size is corrected for given, so a view can be drawn
 * through another lens (the held weapon's) without changing the camera. */
extern void Particle_BuildMatrixFov(struct Shared_Particle *particle, struct PackedMatrixWords *out,
                                    struct GameplayCamera *camera, f32 depth, f32 fovY);
#endif
#endif
