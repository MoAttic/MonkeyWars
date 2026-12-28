#ifndef SYSTEM_FX_SPAWNIMPACTMARK_H
#define SYSTEM_FX_SPAWNIMPACTMARK_H
#include "COMMON/OBJRECAT18V6.H"
#include "SYSTEM/TIMED_EFFECT_AND_ITEM_MENU_VIEWS.H"
#include "COMMON/VECTOR4F.H"
#include "renderer/r_decals.h"
extern void Fx_UpdateChildTransform(struct ItemMenuRenderNode *ribbon, struct RibbonSegment *segment);
extern void Fx_UpdateNodeFractions(void *node);
/** Lays a mark of a colour on the level around a hit, one a frame at most. */
extern bool Fx_SpawnImpactMark(RibbonWorld *scene, CVector3 position, CVector3 normal, R_DecalKind kind,
                               const float color[4]);
/** Lays a mark of a size and a colour on the level, however many the frame holds. The scale counts from the usual size of
 * the kind. */
extern bool Fx_LayMark(RibbonWorld *scene, CVector3 position, CVector3 normal, R_DecalKind kind, float scale,
                       const float color[4]);
/** Starts a smoke plume at a blast. */
extern void Fx_SpawnBlastSmoke(RibbonWorld *scene, CVector3 position, float scale);
/** Drops every mark and plume, for a scene that was set up anew. */
extern void Fx_ResetImpactEffects(void);
#endif
