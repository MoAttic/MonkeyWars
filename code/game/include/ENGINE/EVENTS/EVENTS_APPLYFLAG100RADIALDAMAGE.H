#ifndef ENGINE_EVENTS_EVENTS_APPLYFLAG100RADIALDAMAGE_H
#define ENGINE_EVENTS_EVENTS_APPLYFLAG100RADIALDAMAGE_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/BOX_CONTACT.H"

void Events_ApplyFlag100RadialDamage(void *source, void *target, s32 kind, CVector3 position, ContactEffectStyle paramsBits);
void Events_ApplyFlag100RadialKnockback(void *source, void *target, s32 kind, CVector3 position, ContactEffectStyle paramsBits);
void Events_ApplyFlag200RadialDamage(void *source, void *target, s32 kind, CVector3 position, ContactEffectStyle paramsBits);
void Events_ApplyFlag200RadialKnockback(void *source, void *target, s32 kind, CVector3 position, ContactEffectStyle paramsBits);
void Events_ApplyFlag400RadialDamage(void *source, void *target, s32 kind, CVector3 position, ContactEffectStyle paramsBits);
#endif
