#ifndef FX_FX_SPAWNIMPACTMARK_H
#define FX_FX_SPAWNIMPACTMARK_H
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "SYSTEM/TIMED_EFFECT_AND_ITEM_MENU_VIEWS.H"
extern void Fx_AccumulateEffectComponents(EffectColorContribution *);
extern void Fx_ClampScalarRange(f32 *);
extern void Fx_AddTimedCallback(void *owner, void (*callback)(void *), void *data, s32 remainingCalls, f32 interval);
extern void Fx_ResolveEntryResource(void *unused, void *, void *);
extern void Fx_UpdateChildTransform(struct ItemMenuRenderNode *ribbon, struct RibbonSegment *segment);
extern void Fx_UpdateNodeFractions(void *);
extern void Fx_DrawEffectGeometry(void *pool, void *, void *camera);
extern void Fx_AppendAttachedTransform(void *, void *, void *, void *);
extern void *Fx_FindAttachedEffect(RibbonWorld *, void *, s32);
extern void Fx_DrawEffectPasses(void *pool, void *camera);
#endif
