#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "PORT/MATCH_ROLES.H"
#include "include_asm.h"
#include "PORT/GAMEMODE_BRIDGE.H"
#include "PORT/GAME_AUDIO.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ENTRYRECATE.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "TYPES.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "PORT/PACK_ARMS.H"
#include "WEAPONS/WEAPON_POOLS.H"
#include "COMMON/GAME_SYSTEM_CALLS.H"
#include "PICKUP/PICKUP_CANCOLLECT.H"
#include "PICKUP/AMMO_IN_PLAY.H"
#include "TRIALS/TRIALS_DROPS.H"

extern s32 InstHdr_GetActorType(void *prop);
extern s32 Player_GetMaxHealth(SharedPlayer *actor);

static inline s32 is_special_model(const SharedPlayer *player) {
    return player->actor.type == g_playerSpecialModelIds[0] || player->actor.type == g_playerSpecialModelIds[1];
}

/* Returns whether the item gives a power-up, a weapon or a bundle. */
static bool arms_item(s32 id) {
    return Pickup_FindPowerup(id) != 0 || Pickup_FindWeapon(id) != 0 || Pickup_FindBundle(id) != 0;
}

/* Returns whether an actor can use a power-up: a special model always, a pack weapon lying there by its own rule, and otherwise while the power-up's slot is free and states 3 and 7 are not both in use. */
static s32 may_take_powerup(void *prop, SharedPlayer *actor, const PickupPowerupRow *powerup) {
    if (is_special_model(actor)) {
        return 1;
    }
    const s32 lying = PackArms_Lying(prop);
    if (lying >= 0) {
        return PackArms_MayTake(actor, lying);
    }
    if (powerup->slot < 0 || powerup->slot >= (s32)(sizeof actor->slots / sizeof actor->slots[0]) ||
        actor->slots[powerup->slot].category != -1) {
        return 0;
    }
    const bool noState3 = Weapon_InPlace(actor, 3) < 0;
    const bool noState7 = Weapon_InPlace(actor, 7) < 0;
    return noState3 || noState7;
}

/* Returns whether an actor can use a weapon item: a special model always, and otherwise while a weapon of the match fires from its store and the store or a pack pool has room. */
static s32 may_take_weapon(SharedPlayer *actor, const PickupWeaponRow *weapon) {
    const s32 level = Player_GetAmmoCapacity(actor, weapon->ammoSlot);
    if (is_special_model(actor)) {
        return 1;
    }
    if (weapon->ammoSlot < 0 || weapon->ammoSlot >= (s32)(sizeof actor->ammo / sizeof actor->ammo[0])) {
        return 0;
    }
    if (!Ammo_InPlay(weapon->ammoSlot)) {
        return 0;
    }
    return actor->ammo[weapon->ammoSlot] < level || Weapon_PoolsWant(actor, weapon->ammoSlot);
}

/* Returns whether the actor can use the item by the table that lists its id. */
static s32 may_take_item(void *prop, SharedPlayer *actor, s32 id) {
    const PickupPowerupRow *powerup = Pickup_FindPowerup(id);
    if (powerup != 0) {
        return may_take_powerup(prop, actor, powerup);
    }
    const PickupWeaponRow *weapon = Pickup_FindWeapon(id);
    if (weapon != 0) {
        return may_take_weapon(actor, weapon);
    }
    if (Pickup_FindHealth(id) != 0) {
        return actor->health < Player_GetMaxHealth(actor);
    }
    const PickupBundleRow *bundle = Pickup_FindBundle(id);
    if (bundle != 0) {
        return Ammo_BundleInPlay(bundle);
    }
    const PickupSpecialRow *special = Pickup_FindSpecial(id);
    if (special != 0) {
        return special->head.id != 3030;
    }
    return 0;
}

/* Returns whether a player actor can use the item picked up through InstHdr_GetActorType: never for non-players or disabled actors, always during a team round when the model says so, and otherwise by the item's table: a g_pickupPowerupDefinitions power-up when the actor's team matches a g_playerSpecialModelIds entry or its slot is free while not both states 3 and 7 are in use, a g_pickupWeaponDefinitions weapon when on those teams or below the level from Player_GetAmmoCapacity, a g_pickupHealthDefinitions item when Player_GetMaxHealth exceeds the actor's health, a g_pickupAmmoDefinitions item when a weapon of the match fires from one of its stores (a weapon item asks the same of its own store), and a g_pickupSpecialDefinitions item unless it is item 0xBD6. A life or timed item is refused: only a tagged player of a Frag Tag match touches one. An item to carry of a climb goes by TrialsDrops_MayTake alone. */
s32 Pickup_CanCollect(void *prop, SharedPlayer *actor) {
    if (prop == nullptr || actor == nullptr) {
        return 0;
    }
    const s32 id = InstHdr_GetActorType(prop);
    if (actor->actor.kind != 1 || ((u32)actor->actor.flags & 0x300000U) == 0) {
        return 0;
    }
    if (actor->health == 0) {
        return 0;
    }
    const TrialsItem carried = TrialsDrops_Lying(prop);
    if (carried != TRIALS_NO_ITEM) {
        return TrialsDrops_MayTake(actor, carried);
    }
    if (G_IsMonkey(actor->record)) {
        return 1;
    }
    if (actor->record != nullptr && !G_GameModeMayTakeWeapons(actor) && arms_item(id)) {
        return 0;
    }
    return may_take_item(prop, actor, id);
}

/* Applies a power-up or the pack weapon lying there. Returns 0 for any other id. */
static s32 dispatch_powerup(SharedPlayer *actor, void *target, s32 id) {
    const PickupPowerupRow *powerup = Pickup_FindPowerup(id);
    if (powerup == 0) {
        return 0;
    }
    const s32 lying = PackArms_Lying(target);
    return lying >= 0 ? PackArms_Take(actor, target, lying) : powerup->apply(actor, powerup);
}

static s32 dispatch_weapon(SharedPlayer *actor, s32 id) {
    const PickupWeaponRow *weapon = Pickup_FindWeapon(id);
    return weapon != 0 ? weapon->apply(actor, weapon) : 0;
}

static s32 dispatch_health(SharedPlayer *actor, s32 id) {
    const PickupHealthRow *health = Pickup_FindHealth(id);
    return health != 0 ? health->apply(actor, health) : 0;
}

static s32 dispatch_life(SharedPlayer *actor, s32 id) {
    const PickupLifeRow *life = Pickup_FindLife(id);
    return life != 0 ? life->apply(actor, life) : 0;
}

/* Returns the first nonzero result of the power-up, weapon, health and life tables. */
static s32 dispatch_gear(SharedPlayer *actor, void *target, s32 id) {
    s32 result = dispatch_powerup(actor, target, id);
    if (result == 0) {
        result = dispatch_weapon(actor, id);
    }
    if (result == 0) {
        result = dispatch_health(actor, id);
    }
    if (result == 0) {
        result = dispatch_life(actor, id);
    }
    return result;
}

/* Clears the target from the two lock-on slots of every actor. */
static void clear_lockons(const void *target) {
    for (SharedPlayer *other = g_transientPlayerList; other != 0; other = other->next) {
        if (other->projectiles[0] == target) {
            other->projectiles[0] = 0;
        } else if (other->projectiles[1] == target) {
            other->projectiles[1] = 0;
        }
    }
}

static s32 dispatch_ammo_pack(SharedPlayer *actor, void *target, s32 id) {
    const PickupBundleRow *bundle = Pickup_FindBundle(id);
    const s32 result = bundle != 0 ? bundle->apply(actor, bundle) : 0;
    clear_lockons(target);
    return result;
}

static s32 dispatch_timed_or_special(SharedPlayer *actor, void *target, s32 id) {
    const PickupTimedRow *timed = Pickup_FindTimed(id);
    const s32 result = timed != 0 ? timed->apply(actor, timed, target) : 0;
    if (result != 0) {
        return result;
    }
    const PickupSpecialRow *special = Pickup_FindSpecial(id);
    return special != 0 ? special->apply(actor, special) : 0;
}

/* Dispatches an item effect with the given id to an actor that can receive it: puts an item to carry into the bag of the climb, or else looks the id up in each pickup table in turn (powerup, weapon, health, life, ammo pack, timed and special) and returns the first nonzero handler result, clearing the given target from every actor's two lock-on slots after the ammo pack handler. */
s32 Pickup_DispatchHandler(SharedPlayer *actor, void *target, s32 id) {
    if (actor == nullptr || actor->health == 0) {
        return 0;
    }
    const TrialsItem carried = TrialsDrops_Lying(target);
    if (carried != TRIALS_NO_ITEM) {
        return TrialsDrops_Take(actor, carried);
    }
    s32 result = dispatch_gear(actor, target, id);
    if (result != 0) {
        return result;
    }
    result = dispatch_ammo_pack(actor, target, id);
    if (result != 0) {
        return result;
    }
    return dispatch_timed_or_special(actor, target, id);
}

