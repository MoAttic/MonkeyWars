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

    if (actor == nullptr || pickup == nullptr) {
        return;
    }
    pickupFlags = ((struct EffectSlot *)(pickup))->flags;
    /* A spawned pickup (flag 8) is collectable while its state says so, a level pickup until it is collected. */
    const bool collectable = ((u32)pickupFlags & 8U) != 0 ? ((u32)((struct EffectSlot *)(pickup))->state & 1U) != 0
                                                          : ((u32)pickupFlags & 1U) == 0;
    if (!collectable || Pickup_DispatchHandler(actor, pickup, InstHdr_GetActorType(pickup)) == 0) {
        return;
    }
    collectedFlags = (u16)((u32)((struct EffectSlot *)(pickup))->flags | 1U);
    ((struct EffectSlot *)(pickup))->flags = collectedFlags;
    if (((u32)collectedFlags & 8U) != 0) {
        RecycleGlobalEffectNode(pickup);
        return;
    }
    Scene_SetLevelRecordStateBit(&g_world, pickup, 1);
    Link_DispatchObjectLinks(((struct EffectSlot *)(pickup))->owner, 0x400, actor);
}

#include "COMMON/MENU_MATCH_GLOBALS.H"
extern int Player_AddAmmo(void *, int, int);

/** Add the row's ammunition and announce it. */
s32 Pickup_ApplyAmmo(SharedPlayer *player, const PickupWeaponRow *row) {
    if (player == nullptr || row == nullptr) {
        return 0;
    }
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

    if (player == nullptr || row == nullptr || player->health <= 0) {
        return 0;
    }
    /* Health is in 256ths of a point. The sum is widened so that no amount can overflow it. */
    const s64 healed = (s64)player->health + ((s64)row->amount * 256);
    limit = Player_GetMaxHealth(player);
    if (healed < limit) {
        limit = (s32)healed;
    }
    player->health = limit;
    player->actor.behavior.health = limit;
    Pickup_ShowFeedback(player, &row->head);
    return 1;
}

/** Add life force points. A hundred of them buy a life, up to nine. */
s32 Pickup_ApplyLifePoints(SharedPlayer *player, const PickupLifeRow *row) {
    s32 amount;

    if (player == nullptr || row == nullptr) {
        return 0;
    }
    amount = player->fraction + row->points;
    player->fraction = (s16)amount;
    if ((s16)amount >= 100) {
        player->fraction = (s16)(amount - 100);
        if (player->runType < 9) {
            player->runType = (s16)(player->runType + 1);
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
    const PickupPowerupDefinitionView *definition = pickup;

    if (player == nullptr || row == nullptr) {
        return 0;
    }
    switch (row->head.id - 1800) {
    case 0:
        player->shield = 120.0f;
        break;
    case 1:
        player->secondEffectTime = 120.0f;
        break;
    case 2:
    case 3: {
        /* Only the flashlight pickups carry an amount. One without it is refused. */
        if (definition == nullptr || definition->payloadRecord == nullptr) {
            return 0;
        }
        const PickupPowerupPayloadView *payload = definition->payloadRecord;
        player->powerupCountdown += payload->payload.amount;
        break;
    }
    case 7:
        ItemMenu_SetEntry((char *)&player->toggleMenu, 1, 0, 2045,
                       0, 0, 0, (void *)Pickup_ToggleEffectAndFlash, (void *)Pickup_HandleItemUpdate);
        break;

    default: break;
    }
    Pickup_ShowFeedback(player, &row->head);
    return 1;
}
