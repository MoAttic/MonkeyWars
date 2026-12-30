#include "PORT/VALUE_BITS.H"
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/TARGET.H"
#include "TYPES.H"

#include "SYSTEM/EVENTS_APPLYDAMAGEEVENT.H"
#include "ENGINE/EVENTS/EVENTS_APPLYFLAG100RADIALDAMAGE.H"
extern void Events_ApplyDamageEvent(void *, void *, s32, CVector3, Shared_DamageParameters, s32, s32, s32);

_Static_assert(sizeof(struct IntPair) == sizeof(ContactEffectStyle), "Events_ApplyFlag100RadialDamage payload has the size of the handler payload");
void Events_ApplyFlag100RadialDamage(void *source, void *target, s32 kind, CVector3 position, ContactEffectStyle paramsBits) {
    struct IntPair params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
    Events_ApplyDamageEvent(source, target, kind, position, VALUE_BITS(Shared_DamageParameters, params), 1, 0, 0x100);
}

_Static_assert(sizeof(struct IntPair) == sizeof(ContactEffectStyle), "Events_ApplyFlag100RadialKnockback payload has the size of the handler payload");
void Events_ApplyFlag100RadialKnockback(void *source, void *target, s32 kind, CVector3 position, ContactEffectStyle paramsBits) {
    struct IntPair params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
    Events_ApplyDamageEvent(source, target, kind, position, VALUE_BITS(Shared_DamageParameters, params), 1, 1, 0x100);
}

_Static_assert(sizeof(struct IntPair) == sizeof(ContactEffectStyle), "Events_ApplyFlag200RadialDamage payload has the size of the handler payload");
void Events_ApplyFlag200RadialDamage(void *source, void *target, s32 kind, CVector3 position, ContactEffectStyle paramsBits) {
    struct IntPair params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
    Events_ApplyDamageEvent(source, target, kind, position, VALUE_BITS(Shared_DamageParameters, params), 1, 0, 0x200);
}

_Static_assert(sizeof(struct IntPair) == sizeof(ContactEffectStyle), "Events_ApplyFlag200RadialKnockback payload has the size of the handler payload");
void Events_ApplyFlag200RadialKnockback(void *source, void *target, s32 kind, CVector3 position, ContactEffectStyle paramsBits) {
    struct IntPair params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
    Events_ApplyDamageEvent(source, target, kind, position, VALUE_BITS(Shared_DamageParameters, params), 1, 1, 0x200);
}

_Static_assert(sizeof(struct IntPair) == sizeof(ContactEffectStyle), "Events_ApplyFlag400RadialDamage payload has the size of the handler payload");
void Events_ApplyFlag400RadialDamage(void *source, void *target, s32 kind, CVector3 position, ContactEffectStyle paramsBits) {
    struct IntPair params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
    Events_ApplyDamageEvent(source, target, kind, position, VALUE_BITS(Shared_DamageParameters, params), 1, 0, 0x400);
}
