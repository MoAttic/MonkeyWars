#ifndef SYSTEM_FX_SPAWNIMPACTMARK_H
#define SYSTEM_FX_SPAWNIMPACTMARK_H
#include "COMMON/OBJRECAT18V6.H"
#include "SYSTEM/TIMED_EFFECT_AND_ITEM_MENU_VIEWS.H"
#include "COMMON/VECTOR4F.H"
#include "renderer/r_decals.h"
#include "renderer/r_smoke.h"
extern void Fx_UpdateChildTransform(struct ItemMenuRenderNode *ribbon, struct RibbonSegment *segment);
extern void Fx_UpdateNodeFractions(void *node);
/** Lays a mark of a colour on the level around a hit, one a frame at most. */
extern bool Fx_SpawnImpactMark(RibbonWorld *scene, CVector3 position, CVector3 normal, R_DecalKind kind,
                               const float color[4]);
/** Lays a mark of a size and a colour on the level, however many the frame holds. The scale counts from the usual size of
 * the kind. */
extern bool Fx_LayMark(RibbonWorld *scene, CVector3 position, CVector3 normal, R_DecalKind kind, float scale,
                       const float color[4]);
/** The kind of the mark a wound leaves: the blood of a fighter or the oil of a machine. */
static inline R_DecalKind Fx_BloodKind(bool oil) {
    return oil ? R_DECAL_OIL : R_DECAL_BLOOD;
}
/** The colour of that mark. Blood shows its own picture, so only the alpha of its colour counts. */
static inline const float *Fx_BloodInk(bool oil) {
    static const float blood_ink[4] = {1.0f, 1.0f, 1.0f, 0.85f}, oil_ink[4] = {0.05f, 0.04f, 0.03f, 0.85f};
    return oil ? oil_ink : blood_ink;
}
/** Throws the blood of a shot on past the body it struck: onto the wall behind it and the floor under it, where the level
 * has them near. The way is that of the shot. */
extern void Fx_SpatterBlood(RibbonWorld *scene, CVector3 place, CVector3 way, bool oil);
/** Starts a weapon smoke, muzzle wisp, impact dust or vapor plume from a profile. */
extern void Fx_SpawnWeaponSmoke(RibbonWorld *scene, CVector3 position, const R_SmokeProfile *profile);
/** Drops every mark and plume, for a scene that was set up anew. */
extern void Fx_ResetImpactEffects(void);

void Fx_DetachEffectObject(ItemMenuRenderNode *state);
void Fx_UpdateAttachedEffects(RibbonWorld *owner);
void Fx_UpdateTimedCallbacks(void *owner);
#endif
