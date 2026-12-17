#include "PORT/VALUE_BITS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/TARGET.H"
#include "TYPES.H"

#include "SYSTEM/EVENTS_APPLYDAMAGEEVENT.H"
extern void Events_ApplyDamageEvent(void *, void *, s32, CVector3, Shared_DamageParameters, s32, s32, s32);

void Events_ApplyFlag100RadialDamage(void *source, void *target, s32 kind, CVector3 position, struct IntPair params) {
    Events_ApplyDamageEvent(source, target, kind, position, VALUE_BITS(Shared_DamageParameters, params), 1, 0, 0x100);
}

void Events_ApplyFlag100RadialKnockback(void *source, void *target, s32 kind, CVector3 position, struct IntPair params) {
    Events_ApplyDamageEvent(source, target, kind, position, VALUE_BITS(Shared_DamageParameters, params), 1, 1, 0x100);
}

void Events_ApplyFlag200RadialDamage(void *source, void *target, s32 kind, CVector3 position, struct IntPair params) {
    Events_ApplyDamageEvent(source, target, kind, position, VALUE_BITS(Shared_DamageParameters, params), 1, 0, 0x200);
}

void Events_ApplyFlag200RadialKnockback(void *source, void *target, s32 kind, CVector3 position, struct IntPair params) {
    Events_ApplyDamageEvent(source, target, kind, position, VALUE_BITS(Shared_DamageParameters, params), 1, 1, 0x200);
}

void Events_ApplyFlag400RadialDamage(void *source, void *target, s32 kind, CVector3 position, struct IntPair params) {
    Events_ApplyDamageEvent(source, target, kind, position, VALUE_BITS(Shared_DamageParameters, params), 1, 0, 0x400);
}
