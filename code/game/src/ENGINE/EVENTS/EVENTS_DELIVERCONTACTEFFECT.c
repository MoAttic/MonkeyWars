#include "COMMON/VECTOR4F.H"
#include "include_asm.h"

#include "TYPES.H"
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/WORLD.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "SYSTEM/CONTACT_EFFECT.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "SYSTEM/EVENTS_DELIVERCONTACTEFFECT.H"
extern void Events_PushFallen(void *damager, CVector3 position, ContactEffectStyle style);
static inline void dispatchEffect(void *object, void *source, s32 effect, CVector3 position, ContactEffectStyle style) {
    if (((uintptr_t)(g_effectCallbackFlags[effect].handler))!= 0) {
#line 17
        ((ContactEffectHandler)(g_effectCallbackFlags[effect].handler))(object, source, effect, position, style);
#line 18
    }
}
/* One effect on its way to everything but its target. */
typedef struct {
    void *target;
    void *source;
    s32 effect;
    CVector3 position;
    ContactEffectStyle style;
} Delivery;

static void deliver_to(const Delivery *delivery, void *object) {
    dispatchEffect(object, delivery->source, delivery->effect, delivery->position, delivery->style);
}

static void deliver_to_scene_array(const Delivery *delivery, const Shared_World *world) {
    const s32 count = world->actorCount;
    LevelActor *objects = (LevelActor *)(world->actors);

    for (s32 i = 0; i < count; i++) {
        if ((void *)&objects[i] != delivery->target) {
            deliver_to(delivery, &objects[i]);
        }
    }
}

static void deliver_to_registered(const Delivery *delivery, const Shared_World *world) {
    const s32 count = world->registeredCount;

    for (s32 i = 0; i < count; i++) {
        void *other = (void *)(world->registered[i]);
        if (other != delivery->target) {
            deliver_to(delivery, other);
        }
    }
}

static void deliver_to_players(const Delivery *delivery) {
    for (SharedPlayer *node = (SharedPlayer *)(g_transientPlayerList); node != 0; node = (SharedPlayer *)(node->next)) {
        if ((void *)node != delivery->target && (char *)&node->weapon != delivery->target) {
            deliver_to(delivery, node);
        }
    }
}

/* Delivers a contact effect to objects: when the scene is in mode 4 or the effect's flags allow it, the effect's
 * handler (g_effectCallbackFlags table, flags in the second word: 2 = broadcast, 8 = scene object array) is called either
 * on the target alone or on every other object -- the scene's object array or its registered list
 * and then the player list chained at 0x16E0 -- skipping the target.
 * Byte-exact for us-rev1 (index-addressed actor loop). */
void Events_DeliverContactEffect(void *target, void *source, s32 effect, s32 unused, CVector3 position, ContactEffectStyle style) {
    (void)unused;
    const Shared_World *world = &g_world;
    /* The effect number comes from level data: one the table has no row for has no handler. */
    if ((u32)effect >= sizeof(g_effectCallbackFlags) / sizeof(g_effectCallbackFlags[0])) {
        return;
    }
    const u32 flags = (u32)g_effectCallbackFlags[effect].flags;
    if (world->mode != 4 && (flags & 0x10U) == 0U) {
        return;
    }
    if ((flags & 2U) == 0U) {
        dispatchEffect(target, source, effect, position, style);
        return;
    }
    if ((flags & 4U) != 0U) { /* it hurts */
        Events_PushFallen(source, position, style);
    }
    const Delivery delivery = {target, source, effect, position, style};
    if ((flags & 8U) != 0U) {
        deliver_to_scene_array(&delivery, world);
    } else {
        deliver_to_registered(&delivery, world);
    }
    deliver_to_players(&delivery);
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
