#ifndef COMMON_MODEL_RENDER_H
#define COMMON_MODEL_RENDER_H
#include "TYPES.H"
#include "COMMON/PARTICLE_LIGHTING.H"
/* Resource render entry points: matrices and lighting are caller-owned buffers. variation is the texture variation. */
void Geometry_DrawActorModelParts(void **resource, void *owner, void *matrix, s32 segment, void *lights, void *textures, s32 variation);
void Geometry_DrawTintedModelParts(void **resource, void *owner, void *matrix, s32 segment, void *lights, void *textures, s32 variation, u8 red, u8 green, u8 blue, u8 alpha);
/* lit is the light of the placed model (Lighting_RequestLitModel), or null for a model its light record lights. */
struct LitModel;
void Geometry_DrawModelResource(void **resource, void *matrix, s32 segment, void *lights, struct LitModel *lit, s32 variation);
/* A placed level prop, drawn at once or queued for the next flush. Its corners are welded to the level lattice
 * (renderer/r_weld.h), so neighbouring props meet with no seam. */
void Geometry_DrawPickupModel(void **resource, void *matrix, void *lights, s32 variation);
void Geometry_DrawLevelModel(void **resource, void *matrix, struct LitModel *lit, s32 variation, u32 bake);
void Geometry_QueueLevelModel(void **resource, void *matrix, struct LitModel *lit, s32 variation, u32 bake);
void Geometry_DrawOwnerFilteredPass(void **resource, void *owner, void *matrix, s32 segment, Shared_ParticleLighting *lights, void *textures, s32 variation);
#endif
