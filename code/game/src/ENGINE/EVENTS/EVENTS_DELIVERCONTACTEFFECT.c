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
/* Delivers a contact effect to objects: when the scene is in mode 4 or the effect's flags allow it, the effect's
 * handler (g_effectCallbackFlags table, flags in the second word: 2 = broadcast, 8 = scene object array) is called either
 * on the target alone or on every other object -- the scene's object array or its registered list
 * and then the player list chained at 0x16E0 -- skipping the target.
 * Byte-exact for us-rev1 (index-addressed actor loop). */
void Events_DeliverContactEffect(void *target, void *source, s32 effect, s32 unused, CVector3 position, ContactEffectStyle style) {
    (void)unused;
    s32 i;
    s32 count;
    LevelActor *objects;
    void *other;
    SharedPlayer *node;
    Shared_World *world = &g_world;
    /* The effect number comes from level data: one the table has no row for has no handler. */
    if ((u32)effect >= sizeof(g_effectCallbackFlags) / sizeof(g_effectCallbackFlags[0])) {
        return;
    }
    if (world->mode != 4 && ((u32)g_effectCallbackFlags[effect].flags & 0x10U) == 0U) {
        return;
    }
    if (((u32)g_effectCallbackFlags[effect].flags & 2U) == 0U) {
        dispatchEffect(target, source, effect, position, style);
        return;
    }
    if (((u32)g_effectCallbackFlags[effect].flags & 4U) != 0U) { /* it hurts */
        Events_PushFallen(source, position, style);
    }
    if (((u32)g_effectCallbackFlags[effect].flags & 8U) != 0U) {
        count = world->actorCount;
        objects = ((LevelActor *)(world->actors));
#line 43
        for (i = 0; i < count; i++) {
            other = &objects[i];
            if (other != target) {
                dispatchEffect(other, source, effect, position, style);
            }
        }
        for (node = ((SharedPlayer *)(g_transientPlayerList)); node != 0; node = ((SharedPlayer *)(node->next))) {
            if ((void *)node != target && (char *)&node->weapon != target) {
                dispatchEffect(node, source, effect, position, style);
            }
        }
    } else {
        count = world->registeredCount;
        for (i = 0; i < count; i++) {
            other = ((void *)(world->registered[i]));
#line 58
            if (other != target) {
                dispatchEffect(other, source, effect, position, style);
            }
        }
        node = ((SharedPlayer *)(g_transientPlayerList));
        while (node != 0) {
            if ((void *)node != target && (char *)&node->weapon != target) {
                dispatchEffect(node, source, effect, position, style);
            }
            node = ((SharedPlayer *)(node->next));
        }
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
