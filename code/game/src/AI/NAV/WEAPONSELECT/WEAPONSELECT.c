#include "PORT/STORAGE_VIEW.H"
#include <stddef.h>
#include "COMMON/NAVIGATION_ACTOR_SEARCH_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/S2.H"
#include "GAME/WEAPONSELECT.H"
#include "TYPES.H"
#include "COMMON/SELF.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "PORT/RUNNER_MATCH.H"

/* Picks a computer player's next weapon: in state 14 defers to Nav_RequestRandomArmedWeapon; otherwise gathers the loaded weapons it carries (slot kinds from 0x4C3, with ammunition and allowed by Nav_IsWeaponAllowed_de), filtering the specials by the record's weapon mode (mode 0 or an unknown mode, reset to 0, skips class-1 weapons and treats kind 6 as 5; modes 0 and 1 skip class-2 weapons; mode 2 allows all), and unless it already holds one of them and should keep it (holding kind 4 in gear 2, Particle_CountOwnerListOneEffects reporting a threat, or a 79 percent roll through Nav_RollRandom_de) chooses one at random into 0x770, clearing the brain's switch timer at 0x2E4 when it changes. */









extern void *g_weaponInfoByType[];

extern unsigned char g_actorParticleEffectSystem[];
#define g_actorParticleEffectSystem STORAGE_VIEW(g_actorParticleEffectSystem, char[])

extern void Nav_RequestRandomArmedWeapon(WeaponSelectBrain *);

extern s32 Playerai_PlayerHasAmmoForWeapon(SharedPlayer *, s32);

extern s32 Particle_CountOwnerListOneEffects(char *, SharedPlayer *);


extern void Nav_SelectAvailableWeapon(WeaponSelectBrain *, s32 *);

/* The player's ammunition slots (the cartridge keeps seven). */
#define WEAPON_AMMO_SLOTS 7

/* Fills the ammunition slot one of a weapon's ammunition class records names. A record is the slot, the most the slot
 * holds, an id and the cost of one use. The slot ends up holding its most, and at least one use. */
static void Weapon_SupplyAmmoClass(Shared_ActorView *actor, const s16 *record) {
    /* Old layout quirk, handled here: the view declares three slots, the cartridge keeps seven (slots 3 to 6 belong to
     * Cerebral Bore, PFM Mine, the Sentry Turret and Iron Claw), so the array is indexed through a pointer. */
    s16 *ammo = actor->ammo;
    s32 slot;
    s32 supply;

    if (record == 0) {
        return;
    }
    slot = record[0];
    if (slot < 0 || slot >= WEAPON_AMMO_SLOTS) {
        return;
    }
    supply = record[1];
    if (supply < record[3]) {
        supply = record[3];
    }
    if (ammo[slot] < supply) {
        ammo[slot] = (s16)supply;
    }
}

/* Supplies every ammunition slot the weapon draws on, whatever its slot (a weapon from 18 up has its own slot above 2,
 * and its viewmodel is not drawn and it cannot fire while that slot is empty). */
void Weapon_SupplyAmmoClasses(Shared_ActorView *actor, s32 weapon) {
    WeaponInfo *info;

    info = ((WeaponInfo *)(g_weaponInfoByType[weapon]));
    Weapon_SupplyAmmoClass(actor, ((const s16 *)(info->weaponClass)));
    Weapon_SupplyAmmoClass(actor, ((const s16 *)(info->alternateClass)));
    Weapon_SupplyAmmoClass(actor, ((const s16 *)(info->thirdClass)));
}

/* A runner match can pin a seat to one weapon (Runner_PinnedWeapon): the seat owns it, keeps it supplied with
 * ammunition and always selects it. Answers 1 for a pinned seat, which the callers then leave alone. */
int Weapon_HoldPinned(void *player) {
    Shared_ActorView *actor = (Shared_ActorView *)player;
    const void *record;
    const char *name;
    s32 weapon;

    record = ((void *)(actor->controls));
    weapon = Runner_PinnedWeapon(record);
    if (weapon < 0 || weapon >= 22) {
        return 0;
    }
    actor->actions[weapon].kind = 1;
    actor->actions[weapon].category = 0;
    Weapon_SupplyAmmoClasses(actor, weapon);
    actor->nextWeapon = (s16)weapon;
    name = ((const char *)(*((void **)(*((void **)(g_weaponInfoByType[weapon]))))));
    Random_NoteRunnerWeapon(record, actor->selectedAction, name);
    return 1;
}

int Nav_HoldPinnedWeapon(WeaponSelectBrain *brain) {
    Shared_ActorView *actor;

    actor = (Shared_ActorView *)((SharedPlayer *)(brain->player));
    if (!Weapon_HoldPinned(actor)) {
        return 0;
    }
    if (actor->selectedAction != actor->nextWeapon) {
        brain->switchTimer = 0;
    }
    return 1;
}

void Nav_SelectAvailableWeapon(WeaponSelectBrain *brain, s32 *ammo) {
    s32 choices[8];
    u32 count;
    s32 holding;
    u32 i;
    s32 weapon;
    s32 pick;

    if (((SharedPlayer *)(brain->player))->views1450.view1450_1.computer == 0) {
#line 41
        return;
    }
    if (Nav_HoldPinnedWeapon(brain)) {
        return;
    }
    if (((SharedPlayer *)(brain->player))->views5DC.view5E0_9.state == 14) {
#line 44
        Nav_RequestRandomArmedWeapon(brain);
        return;
    }
    holding = count = 0;
    for (i = count; i < 8; i++) {
        weapon = ((struct Model *)(((SharedPlayer *)(brain->player))->views18.view18_2.model))->slots[i];
#line 50
        weapon -= 1219;
        if (weapon < 0 || ammo[i] == 0 || Playerai_PlayerHasAmmoForWeapon(((SharedPlayer *)(brain->player)), weapon) == 0) {
#line 52
            continue;
        }
        if ((u32)weapon >= 2) {
            switch (((struct Record *)(((SharedPlayer *)(brain->player))->views5D8.view5D8_1.record))->difficulty) {
#line 56
            case 1:
                goto second;
            case 0:
                break;
            case 2:
                goto add;
            default:
                ((struct Record *)(((SharedPlayer *)(brain->player))->views5D8.view5D8_1.record))->difficulty = 0;
#line 64
                break;
            }
            if (*((s16 *)(((WeaponInfo *)(g_weaponInfoByType[weapon]))->weaponClass)) == 1) {
#line 67
                continue;
            }
            if (weapon == 6) {
                weapon = 5;
            }
        second:
            if (*((s16 *)(((WeaponInfo *)(g_weaponInfoByType[weapon]))->weaponClass)) == 2) {
#line 74
                continue;
            }
        }
    add:
        choices[count++] = weapon;
        if (weapon == ((SharedPlayer *)(brain->player))->views5E8.view62E_14.weapon) {
#line 80
            holding = 1;
        }
    }
    if (holding) {
        if (((SharedPlayer *)(brain->player))->views5E8.view62E_14.weapon == 4 && ((SharedPlayer *)(brain->player))->views1C.view594_39.gear == 2) {
#line 85
            return;
        }
        if (Particle_CountOwnerListOneEffects(g_actorParticleEffectSystem, ((SharedPlayer *)(brain->player))) > 0) {
#line 88
            return;
        }
        if (Graphu64_NextRandom() % 100 >= 21) {
            return;
        }
    }
    if (count == 0) {
        return;
    }
    pick = choices[Graphu64_NextRandom() % count];
    ((SharedPlayer *)(brain->player))->views5E8.view770_92.nextWeapon = pick;
#line 99
    if (pick != ((SharedPlayer *)(brain->player))->views5E8.view62E_14.weapon) {
#line 100
        brain->switchTimer = 0;
    }
}

int Nav_SelectWeaponFromFirstAmmoGroup(void *controller) {
    WeaponSelectBrain *brain = controller;
    char *ammo = ((char *)(((SharedPlayer *)(brain->player))->views18.view18_1.track));
#line 107
    Nav_SelectAvailableWeapon(brain, ammo + ((ptrdiff_t)offsetof(WeaponSelectionDefinition, ammoGroups[0])));
    return 1;
}

int Nav_SelectWeaponFromSecondAmmoGroup(void *controller) {
    WeaponSelectBrain *brain = controller;
    char *ammo = ((char *)(((SharedPlayer *)(brain->player))->views18.view18_1.track));
#line 114
    Nav_SelectAvailableWeapon(brain, ammo + ((ptrdiff_t)offsetof(WeaponSelectionDefinition, ammoGroups[1])));
    return 1;
}

int Nav_SelectWeaponFromThirdAmmoGroup(void *controller) {
    WeaponSelectBrain *brain = controller;
    char *ammo = ((char *)(((SharedPlayer *)(brain->player))->views18.view18_1.track));
#line 121
    Nav_SelectAvailableWeapon(brain, ammo + ((ptrdiff_t)offsetof(WeaponSelectionDefinition, ammoGroups[2])));
    return 1;
}

int Nav_SelectSecondAmmoGroupVariantOne(void *controller) {
    WeaponSelectBrain *brain = controller;
    char *ammo = ((char *)(((SharedPlayer *)(brain->player))->views18.view18_1.track));
#line 128
    Nav_SelectAvailableWeapon(brain, ammo + ((ptrdiff_t)offsetof(WeaponSelectionDefinition, ammoGroups[1])));
    return 1;
}

int Nav_SelectSecondAmmoGroupVariantTwo(void *controller) {
    WeaponSelectBrain *brain = controller;
    char *ammo = ((char *)(((SharedPlayer *)(brain->player))->views18.view18_1.track));
#line 135
    Nav_SelectAvailableWeapon(brain, ammo + ((ptrdiff_t)offsetof(WeaponSelectionDefinition, ammoGroups[1])));
    return 1;
}
