#ifndef COMMON_MODEL_RENDER_H
#define COMMON_MODEL_RENDER_H
#include <stdbool.h>
#include <stdint.h>
#include "TYPES.H"
#include "COMMON/PARTICLE_LIGHTING.H"
/* Resource render entry points: matrices and lighting are caller-owned buffers. variation is the texture variation. */
void Geometry_DrawActorModelParts(void **resource, void *owner, void *matrix, s32 segment, void *lights, void *textures, s32 variation);
void Geometry_DrawTintedModelParts(void **resource, void *owner, void *matrix, s32 segment, void *lights, void *textures, s32 variation, u8 red, u8 green, u8 blue, u8 alpha);
/* lit is the light of the placed model (Lighting_RequestLitModel), or null for a model its light record lights. */
struct LitModel;
void Geometry_DrawModelResource(void **resource, void *matrix, s32 segment, void *lights, struct LitModel *lit, s32 variation);
/* Every part of a pickup at once. */
void Geometry_DrawPickupModel(void **resource, void *matrix, void *lights, s32 variation);
void Geometry_DrawOwnerFilteredPass(void **resource, void *owner, void *matrix, s32 segment, Shared_ParticleLighting *lights, void *textures, s32 variation);
/* The renderer's handle of a loaded model and the state one part of a still level prop is drawn with under the fill in
 * force, for the world of renderer/r_world.h. False when the part does not show. */
struct R_ModelState;
bool Geometry_ModelLook(uint32_t key, uint32_t part, struct LitModel *lit, int32_t variation, uint32_t bake,
                        uint32_t *handle, struct R_ModelState *look);
/* A number that changes when Geometry_ModelLook may give another look for the same arguments, fill and alpha of the fill. A
 * flickering variation changes without it. */
uint32_t Geometry_LookStamp(void);
/* Calls released before a model that Geometry_ModelLook gave a handle of goes. */
void Geometry_ModelsWatch(void (*released)(void));
#endif
