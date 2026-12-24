#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "include_asm.h"
#include "PORT/GAME_AUDIO.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ENTRYRECATE.H"
#include "COMMON/PICKUP_DATA_ROWS.H"
#include "TYPES.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"

/* Returns whether a player actor can use the item picked up through InstHdr_GetActorType: never for non-players or disabled actors, always during a team round when the model says so, and otherwise by the item's table: a g_pickupPowerupDefinitions power-up when the actor's team matches a g_playerSpecialModelIds entry or its slot is free while not both states 3 and 7 are in use, a g_pickupWeaponDefinitions weapon when on those teams or below the level from Player_GetAmmoCapacity_PickupCancollect, a g_pickupHealthDefinitions item when Player_GetMaxHealth_Player exceeds the actor's count at 0x5E4, any g_pickupAmmoDefinitions item, and a g_pickupSpecialDefinitions item unless it is item 0xBD6. */
extern s32 InstHdr_GetActorType(void *prop);
extern s32 Player_GetAmmoCapacity(SharedPlayer *actor, int index);
extern s32 Player_GetMaxHealth(SharedPlayer *actor);
static inline PowerupIdEntry *find_entry(char *table, s32 count, s32 size, s32 id) {
    PowerupIdEntry *entry;
    s32 i;
    entry = (PowerupIdEntry *)table;
    for (i=count; i!=-1; --i) {
        if (entry->id == id) return entry;
        entry=(PowerupIdEntry *)((char *)entry+size);
    }
    return 0;
}
extern void *Pickup_FindBonusEntry(s32 bonusId);
s32 Pickup_CanCollect(void *prop, SharedPlayer *actor) {
    PowerupIdEntry *powerup;
    PowerupIdEntry *weapon;
    PowerupIdEntry *item;
    PowerupIdEntry *bonus;
    PowerupIdEntry *special;
    s32 id;
    s32 level;
    s32 noState3;
    s32 noState7;
    s32 i;
    SharedPlayer *player;
    id = InstHdr_GetActorType(((void *)(prop)));
    if (((actor)->actor.type == 1 && ((actor)->actor.flags & 0x300000) != 0)) {
        player = actor;
        if (player->health == 0) {
            return 0;
        }
        if (g_gameSettings.counters.m_bFragTagOn != 0 && player->record->fragTagEnabled != 0) {
#line 42
            return 1;
        }
        powerup = find_entry((char *)&g_pickupPowerupDefinitions, 3, 24, id);
        if (powerup != 0) {
            noState3 = 1;
            noState7 = 1;
            if (player->actor.type == g_playerSpecialModelIds[0] || player->actor.type == g_playerSpecialModelIds[1]) {
                return 1;
            }
            if (player->slots[powerup->index].category != -1) {
                return 0;
            }
            for (i = 0; i < 22; i++) {
                if (player->slots[i].category == 3) {
                    noState3 = 0;
                } else if (player->slots[i].category == 7) {
                    noState7 = 0;
                }
            }
            if (noState3 || noState7) {
                return 1;
            }
            return 0;
        }
        weapon = find_entry((char *)&g_pickupWeaponDefinitions, 5, 20, id);
        if (weapon != 0) {
            level = Player_GetAmmoCapacity(player, weapon->index);
            if (player->actor.type == g_playerSpecialModelIds[0] || player->actor.type == g_playerSpecialModelIds[1]) {
                return 1;
            }
            return player->ammo[weapon->index] < level;
        }
        item = find_entry((char *)&g_pickupHealthDefinitions, 7, 24, id);
        if (item != 0) {
            return player->health < Player_GetMaxHealth(player);
        }
        bonus = Pickup_FindBonusEntry(id);
        if (bonus != 0) {
            return 1;
        }
        special = find_entry((char *)&g_pickupSpecialDefinitions, 2, 16, id);
        if (special != 0) {
            if ((player->actor.type == g_playerSpecialModelIds[0] || player->actor.type == g_playerSpecialModelIds[1]) && special->id != 3030) {
                return 1;
            }
            return special->id != 3030;
        }
        return 0;
    }
    return ((actor)->actor.type == 1 && ((actor)->actor.flags & 0x300000) != 0);
}
#define PICKUP_ROWS(table) (s32)(sizeof(table) / sizeof((table)[0]))
/* Dispatches an item effect with the given id to an actor that can receive it: looks the id up in each item handler table in turn (g_pickupPowerupDefinitions, g_pickupWeaponDefinitions, g_pickupHealthDefinitions, g_pickupSingleDefinitions, g_pickupAmmoDefinitions, g_pickupTargetedDefinitions and g_pickupSpecialDefinitions) and returns the first nonzero handler result, clearing the given target from every actor's two lock-on slots after the g_pickupAmmoDefinitions handler. */
s32 Pickup_DispatchHandler(SharedPlayer *actor, void *target, s32 id) {
    /* PICKUP_DEFINITIONS.H declares the cartridge widths; these are the row types the tables are defined with. */
    PickupPowerupData *powerups = (PickupPowerupData *)(void *)g_pickupPowerupDefinitions;
    PickupWeaponData *weapons = (PickupWeaponData *)(void *)g_pickupWeaponDefinitions;
    PickupHealthData *healths = (PickupHealthData *)(void *)g_pickupHealthDefinitions;
    PickupSingleData *singles = (PickupSingleData *)(void *)g_pickupSingleDefinitions;
    PickupTargetedData *targeted = (PickupTargetedData *)(void *)g_pickupTargetedDefinitions;
    PickupSpecialData *specials = (PickupSpecialData *)(void *)g_pickupSpecialDefinitions;
    struct PickupAmmoRecord *ammo;
    SharedPlayer *other;
    s32 result;
    s32 i;
    result = 0;
    if (actor->health != 0) {
        for (i = 0; i < PICKUP_ROWS(g_pickupPowerupDefinitions); i++) {
            if (powerups[i].h1[0] == id) {
                result = ((s32 (*)(SharedPlayer *, PickupPowerupData *))powerups[i].handler)(actor, &powerups[i]);
                break;
            }
        }
        if (result != 0) {
            return result;
        }
        for (i = 0; i < PICKUP_ROWS(g_pickupWeaponDefinitions); i++) {
            if (weapons[i].h1[0] == id) {
                result = ((s32 (*)(SharedPlayer *, PickupWeaponData *))weapons[i].handler)(actor, &weapons[i]);
                break;
            }
        }
        if (result != 0) {
            return result;
        }
        for (i = 0; i < PICKUP_ROWS(g_pickupHealthDefinitions); i++) {
            if (healths[i].h1[0] == id) {
                result = ((s32 (*)(SharedPlayer *, PickupHealthData *))healths[i].w2.handler)(actor, &healths[i]);
                break;
            }
        }
        if (result != 0) {
            return result;
        }
        for (i = 0; i < PICKUP_ROWS(g_pickupSingleDefinitions); i++) {
            if (singles[i].h1[0] == id) {
                result = ((s32 (*)(SharedPlayer *, PickupSingleData *))singles[i].handler)(actor, &singles[i]);
                break;
            }
        }
        if (result != 0) {
            return result;
        }
        ammo = Pickup_FindBonusEntry(id);
        if (ammo != 0) {
            result = ((s32 (*)(SharedPlayer *, struct PickupAmmoRecord *))ammo->w2)(actor, ammo);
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
        for (i = 0; i < PICKUP_ROWS(g_pickupTargetedDefinitions); i++) {
            if (targeted[i].h1[0] == id) {
                result = ((s32 (*)(SharedPlayer *, PickupTargetedData *, void *))targeted[i].handler)(actor, &targeted[i], target);
                break;
            }
        }
        if (result != 0) {
            return result;
        }
        for (i = 0; i < PICKUP_ROWS(g_pickupSpecialDefinitions); i++) {
            if (specials[i].h1[0] == id) {
                result = ((s32 (*)(SharedPlayer *, PickupSpecialData *))specials[i].handler)(actor, &specials[i]);
                break;
            }
        }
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
