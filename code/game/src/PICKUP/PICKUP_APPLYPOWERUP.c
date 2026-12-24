extern int ItemMenu_SetEntry(char *, int, int, int, int, float, int, void *, void *);
#include "include_asm.h"
#include "PORT/GAME_AUDIO.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/WORLD.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ENTRYRECATE.H"
#include "COMMON/RESULTS.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"

extern int InstHdr_GetActorType(void *prop);
extern s32 Pickup_DispatchHandler(SharedPlayer *actor, void *target, s32 id);
extern void RecycleGlobalEffectNode(void *node);
extern void Scene_SetLevelRecordStateBit(void *world, void *levelBitRecord, s32 recordIndex);
extern void Link_DispatchObjectLinks(void *triggerKey, s32 triggerFlags, void *actor);

void Pickup_TryCollectActor(void *actor, void *pickup) {
    u16 collectedFlags;
    u16 pickupFlags;

    pickupFlags = ((struct EffectSlot *)(pickup))->flags;
    if (pickupFlags & 8) {
        if (((struct EffectSlot *)(pickup))->state & 1) {
            goto block_4;
        }
    } else if (!(pickupFlags & 1)) {
block_4:
        if (Pickup_DispatchHandler(actor, pickup, InstHdr_GetActorType(pickup)) != 0) {
#line 157
            collectedFlags = ((struct EffectSlot *)(pickup))->flags | 1;
            ((struct EffectSlot *)(pickup))->flags = collectedFlags;
            if (collectedFlags & 8) {
                RecycleGlobalEffectNode(pickup);
                return;
            }
            Scene_SetLevelRecordStateBit(&g_world, pickup, 1);
            Link_DispatchObjectLinks(((struct EffectSlot *)(pickup))->owner, 0x400, actor);
        }
    }
}

#include "COMMON/MENU_MATCH_GLOBALS.H"
extern int Player_AddAmmo(void *, int, int);

/** Add the row's ammunition and announce it. */
s32 Pickup_ApplyAmmo(SharedPlayer *player, const PickupWeaponRow *row) {
    if (row->ammoSlot != -1) {
        Player_AddAmmo(player, row->ammoSlot, row->ammoCount);
    }
    Pickup_ShowFeedback(player, &row->head);
    return 1;
}

extern s32 Player_GetMaxHealth(void *player);

/** Heal a living player up to the maximum. */
s32 Pickup_ApplyHealth(SharedPlayer *player, const PickupHealthRow *row) {
    s32 limit;

    if (player->health <= 0) {
        return 0;
    }
    player->health += row->amount << 8;
    limit = Player_GetMaxHealth(player);
    if (player->health < limit) {
        limit = player->health;
    }
    player->health = limit;
    player->actor.behavior.health = limit;
    Pickup_ShowFeedback(player, &row->head);
    return 1;
}

/** Add life force points. A hundred of them buy a life, up to nine. */
s32 Pickup_ApplyLifePoints(SharedPlayer *player, const PickupLifeRow *row) {
    s32 amount;

    amount = player->fraction + row->points;
    player->fraction = amount;
    if ((s16)amount >= 100) {
        player->fraction = amount - 100;
        if (player->runType < 9) {
            player->runType = (u16)player->runType + 1;
        }
    }
    Pickup_ShowFeedback(player, &row->head);
    return 1;
}

#include "TYPES.H"

extern void Pickup_ToggleEffectAndFlash(void);
extern void Pickup_HandleItemUpdate(void);
#include "COMMON/ACTOR_DEFINITION.H"

typedef struct PickupPowerupDefinitionView PickupPowerupDefinitionView;
typedef struct PickupPowerupPayloadView PickupPowerupPayloadView;
struct PickupPowerupDefinitionView {
    ActorDefinitionHeader header;
    void *payloadRecord;
};
typedef struct EffectAmount { char pad[0xC]; f32 amount; } EffectAmount;
struct PickupPowerupPayloadView { char pad[0x14]; EffectAmount payload; };
/* The pickup definition payload (pickup definition pack section): 12 + 4 = 16 and 20 + 16 = 36 bytes. */
_Static_assert(sizeof(EffectAmount) == 16, "effect amount record");
_Static_assert(sizeof(struct PickupPowerupPayloadView) == 36, "pickup powerup payload record");

/** Apply a timed effect. pickup is the collected actor, whose definition holds the effect amount. */
s32 Pickup_ApplyPowerup(SharedPlayer *player, const PickupTimedRow *row, void *pickup) {
    EffectAmount *state_value;
    s16 command;

    state_value = &((PickupPowerupPayloadView *)(((PickupPowerupDefinitionView *)pickup)->payloadRecord))->payload;
    command = row->head.id - 1800;
    switch (command) {
    case 0:
        player->shield = 120.0f;
        break;
    case 1:
        player->secondEffectTime = 120.0f;
        break;
    case 2:
    case 3:
        player->powerupCountdown += state_value->amount;
        break;
    case 7:
        ItemMenu_SetEntry((char *)&player->toggleMenu, 1, 0, 2045,
                       0, 0, 0, (void *)Pickup_ToggleEffectAndFlash, (void *)Pickup_HandleItemUpdate);
        break;

    default: break;
    }
    Pickup_ShowFeedback(player, &row->head);
    return 1;
}
