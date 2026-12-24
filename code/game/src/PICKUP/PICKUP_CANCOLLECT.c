#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "include_asm.h"
#include "PORT/GAME_AUDIO.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ENTRYRECATE.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "TYPES.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"

extern s32 InstHdr_GetActorType(void *prop);
extern s32 Player_GetMaxHealth(SharedPlayer *actor);

static inline s32 is_special_model(const SharedPlayer *player) {
    return player->actor.type == g_playerSpecialModelIds[0] || player->actor.type == g_playerSpecialModelIds[1];
}

/* Returns whether a player actor can use the item picked up through InstHdr_GetActorType: never for non-players or disabled actors, always during a team round when the model says so, and otherwise by the item's table: a g_pickupPowerupDefinitions power-up when the actor's team matches a g_playerSpecialModelIds entry or its slot is free while not both states 3 and 7 are in use, a g_pickupWeaponDefinitions weapon when on those teams or below the level from Player_GetAmmoCapacity, a g_pickupHealthDefinitions item when Player_GetMaxHealth exceeds the actor's health, any g_pickupAmmoDefinitions item, and a g_pickupSpecialDefinitions item unless it is item 0xBD6. A life or timed item is refused: only a tagged player of a Frag Tag match touches one. */
s32 Pickup_CanCollect(void *prop, SharedPlayer *actor) {
    const PickupPowerupRow *powerup;
    const PickupWeaponRow *weapon;
    const PickupSpecialRow *special;
    s32 id;
    s32 noState3;
    s32 noState7;
    s32 i;
    id = InstHdr_GetActorType(prop);
    if (actor->actor.kind != 1 || (actor->actor.flags & 0x300000) == 0) {
        return 0;
    }
    if (actor->health == 0) {
        return 0;
    }
    if (g_gameSettings.counters.m_bFragTagOn != 0 && actor->record->fragTagEnabled != 0) {
        return 1;
    }
    powerup = Pickup_FindPowerup(id);
    if (powerup != 0) {
        noState3 = 1;
        noState7 = 1;
        if (is_special_model(actor)) {
            return 1;
        }
        if (actor->slots[powerup->slot].category != -1) {
            return 0;
        }
        for (i = 0; i < 22; i++) {
            if (actor->slots[i].category == 3) {
                noState3 = 0;
            } else if (actor->slots[i].category == 7) {
                noState7 = 0;
            }
        }
        return noState3 || noState7;
    }
    weapon = Pickup_FindWeapon(id);
    if (weapon != 0) {
        s32 level = Player_GetAmmoCapacity(actor, weapon->ammoSlot);
        if (is_special_model(actor)) {
            return 1;
        }
        return actor->ammo[weapon->ammoSlot] < level;
    }
    if (Pickup_FindHealth(id) != 0) {
        return actor->health < Player_GetMaxHealth(actor);
    }
    if (Pickup_FindBundle(id) != 0) {
        return 1;
    }
    special = Pickup_FindSpecial(id);
    if (special != 0) {
        return special->head.id != 3030;
    }
    return 0;
}

/* Dispatches an item effect with the given id to an actor that can receive it: looks the id up in each pickup table in turn (powerup, weapon, health, life, ammo pack, timed and special) and returns the first nonzero handler result, clearing the given target from every actor's two lock-on slots after the ammo pack handler. */
s32 Pickup_DispatchHandler(SharedPlayer *actor, void *target, s32 id) {
    const PickupPowerupRow *powerup;
    const PickupWeaponRow *weapon;
    const PickupHealthRow *health;
    const PickupLifeRow *life;
    const PickupBundleRow *bundle;
    const PickupTimedRow *timed;
    const PickupSpecialRow *special;
    SharedPlayer *other;
    s32 result = 0;

    if (actor->health == 0) {
        return 0;
    }
    powerup = Pickup_FindPowerup(id);
    if (powerup != 0) {
        result = powerup->apply(actor, powerup);
    }
    if (result != 0) {
        return result;
    }
    weapon = Pickup_FindWeapon(id);
    if (weapon != 0) {
        result = weapon->apply(actor, weapon);
    }
    if (result != 0) {
        return result;
    }
    health = Pickup_FindHealth(id);
    if (health != 0) {
        result = health->apply(actor, health);
    }
    if (result != 0) {
        return result;
    }
    life = Pickup_FindLife(id);
    if (life != 0) {
        result = life->apply(actor, life);
    }
    if (result != 0) {
        return result;
    }
    bundle = Pickup_FindBundle(id);
    if (bundle != 0) {
        result = bundle->apply(actor, bundle);
    }
    for (other = g_transientPlayerList; other != 0; other = other->next) {
        if (other->projectiles[0] == target) {
            other->projectiles[0] = 0;
        } else if (other->projectiles[1] == target) {
            other->projectiles[1] = 0;
        }
    }
    if (result != 0) {
        return result;
    }
    timed = Pickup_FindTimed(id);
    if (timed != 0) {
        result = timed->apply(actor, timed, target);
    }
    if (result != 0) {
        return result;
    }
    special = Pickup_FindSpecial(id);
    if (special != 0) {
        result = special->apply(actor, special);
    }
    return result;
}

#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/MENU_ABBDC_VERSIONS.H"
typedef struct DraftPickupAB97C { void *label; s16 pad4, sound, event, padA, index, ammoType, ammoAmount; } DraftPickupAB97C;
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
extern s32 Player_AddAmmo(void *, s32, s32);

s32 Pickup_ApplyWeaponPickup(SharedPlayer *player, DraftPickupAB97C *pickup)
{
    s32 changed = 0;
    s32 owned;
    WeaponRecord *weapon;
    u8 **label;
    s32 sound, event;
    if (pickup->ammoType != -1 && player->slots[pickup->index].kind) {
        changed = Player_AddAmmo(player, pickup->ammoType, pickup->ammoAmount);
        if (!changed) {
            Shared_Game *game = &g_gameSettings;
            if (!(game->local && ((Shared_PlayerSettingsRecord *)player->record)->fragTagEnabled && game->counters.m_bFragTagOn)) return 0;
        }
    }
    if (g_gameSettings.local) { if (!(g_weaponInfoByType[pickup->index]->flags & 8)) return 0; }
    else if (g_weaponInfoByType[pickup->index]->flags & 8) return 0;
    owned = player->slots[pickup->index].kind;
    player->slots[pickup->index].kind = 1;
    weapon = g_weaponInfoByType[pickup->index];
    if (player->selectedWeapon < pickup->index) {
        if (player->actor.motionState & 0x1000 ? weapon->flags & 2 : weapon->flags & 1) {
            if (!g_gameSettings.local && !owned) player->requestedWeapon = pickup->index;
        }
    }
    label = ((u8 **)(pickup->label)); sound = pickup->sound; event = pickup->event;
    if (((void *)(player->view))) {
        Gsky_StartFade(((void *)(player->view)), 128, 50, 50, 75, 0, 0, 2);
        if (label != 0) Camera_PostScreenMessage(g_gameSession.players, ((void *)(player->view)), ((u8 *)(((void **)label)[MENU_LANGUAGE])));
    }
    if (sound) G_SoundAt(sound, player->actor.position0, -1);
    if (event) G_SoundFlat(event);
    if (!changed) Player_AddAmmo(player, pickup->ammoType, pickup->ammoAmount);
    return 1;
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
