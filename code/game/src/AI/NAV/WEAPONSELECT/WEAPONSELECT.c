#include "PORT/STORAGE_VIEW.H"
#include "COMMON/NAVIGATION_ACTOR_SEARCH_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/S2.H"
#include "GAME/WEAPONSELECT.H"
#include "TYPES.H"
#include "COMMON/SELF.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "PORT/NATIVE_HARNESS.H"

/* Picks a computer player's next weapon: in state 14 defers to Nav_RequestRandomArmedWeapon; otherwise gathers the loaded weapons it carries (slot kinds from 0x4C3, with ammunition and allowed by Nav_IsWeaponAllowed_de), filtering the specials by the record's weapon mode (mode 0 or an unknown mode, reset to 0, skips class-1 weapons and treats kind 6 as 5; modes 0 and 1 skip class-2 weapons; mode 2 allows all), and unless it already holds one of them and should keep it (holding kind 4 in gear 2, Particle_CountOwnerListOneEffects reporting a threat, or a 79 percent roll through Nav_RollRandom_de) chooses one at random into 0x770, clearing the brain's switch timer at 0x2E4 when it changes. */









#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_weaponInfoByType[];
#else
#line 19
extern WeaponInfo *g_weaponInfoByType[];
#endif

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

#if __SIZEOF_POINTER__ > 4
    info = GUEST_GET(g_weaponInfoByType[weapon], WeaponInfo *);
    Weapon_SupplyAmmoClass(actor, GUEST_GET(info->weaponClass, const s16 *));
    Weapon_SupplyAmmoClass(actor, GUEST_GET(info->alternateClass, const s16 *));
    Weapon_SupplyAmmoClass(actor, GUEST_GET(info->thirdClass, const s16 *));
#else
    info = g_weaponInfoByType[weapon];
    Weapon_SupplyAmmoClass(actor, info->weaponClass);
    Weapon_SupplyAmmoClass(actor, info->alternateClass);
    Weapon_SupplyAmmoClass(actor, info->thirdClass);
#endif
}

/* A harness match can pin a seat to one weapon (NativeHarness_PinnedWeapon): the seat owns it, keeps it supplied with
 * ammunition and always selects it. Answers 1 for a pinned seat, which the callers then leave alone. */
int Weapon_HoldPinned(void *player) {
    Shared_ActorView *actor = (Shared_ActorView *)player;
    const void *record;
    const char *name;
    s32 weapon;

#if __SIZEOF_POINTER__ > 4
    record = GUEST_GET(actor->controls, void *);
#else
    record = actor->controls;
#endif
    weapon = NativeHarness_PinnedWeapon(record);
    if (weapon < 0 || weapon >= 22) {
        return 0;
    }
    actor->actions[weapon].kind = 1;
    actor->actions[weapon].category = 0;
    Weapon_SupplyAmmoClasses(actor, weapon);
    actor->nextWeapon = (s16)weapon;
#if __SIZEOF_POINTER__ > 4
    name = GUEST_GET(*GUEST_GET(*GUEST_GET(g_weaponInfoByType[weapon], N64cGuestPtr *), N64cGuestPtr *), const char *);
#else
    name = (const char *)*(void **)*(void **)g_weaponInfoByType[weapon];
#endif
    Random_NoteHarnessWeapon(record, actor->selectedAction, name);
    return 1;
}

int Nav_HoldPinnedWeapon(WeaponSelectBrain *brain) {
    Shared_ActorView *actor;

#if __SIZEOF_POINTER__ > 4
    actor = (Shared_ActorView *)GUEST_GET(brain->player, SharedPlayer *);
#else
    actor = (Shared_ActorView *)brain->player;
#endif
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

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(brain->player, SharedPlayer *)->views1450.view1450_1.computer == 0) {
#else
#line 40
    if (brain->player->views1450.view1450_1.computer == 0) {
#endif
#line 41
        return;
    }
    if (Nav_HoldPinnedWeapon(brain)) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(brain->player, SharedPlayer *)->views5DC.view5E0_9.state == 14) {
#else
#line 43
    if (brain->player->views5DC.view5E0_9.state == 14) {
#endif
#line 44
        Nav_RequestRandomArmedWeapon(brain);
        return;
    }
    holding = count = 0;
    for (i = count; i < 8; i++) {
#if __SIZEOF_POINTER__ > 4
        weapon = GUEST_GET(GUEST_GET(brain->player, SharedPlayer *)->views18.view18_2.model, struct Model *)->slots[i];
#else
#line 49
        weapon = brain->player->views18.view18_2.model->slots[i];
#endif
#line 50
        weapon -= 1219;
#if __SIZEOF_POINTER__ > 4
        if (weapon < 0 || ammo[i] == 0 || Playerai_PlayerHasAmmoForWeapon(GUEST_GET(brain->player, SharedPlayer *), weapon) == 0) {
#else
#line 51
        if (weapon < 0 || ammo[i] == 0 || Playerai_PlayerHasAmmoForWeapon(brain->player, weapon) == 0) {
#endif
#line 52
            continue;
        }
        if ((u32)weapon >= 2) {
#if __SIZEOF_POINTER__ > 4
            switch (GUEST_GET(GUEST_GET(brain->player, SharedPlayer *)->views5D8.view5D8_1.record, struct Record *)->difficulty) {
#else
#line 55
            switch (brain->player->views5D8.view5D8_1.record->difficulty) {
#endif
#line 56
            case 1:
                goto second;
            case 0:
                break;
            case 2:
                goto add;
            default:
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(GUEST_GET(brain->player, SharedPlayer *)->views5D8.view5D8_1.record, struct Record *)->difficulty = 0;
#else
#line 63
                brain->player->views5D8.view5D8_1.record->difficulty = 0;
#endif
#line 64
                break;
            }
#if __SIZEOF_POINTER__ > 4
            if (*GUEST_GET(GUEST_GET(g_weaponInfoByType[weapon], WeaponInfo *)->weaponClass, s16 *) == 1) {
#else
#line 66
            if (*g_weaponInfoByType[weapon]->weaponClass == 1) {
#endif
#line 67
                continue;
            }
            if (weapon == 6) {
                weapon = 5;
            }
        second:
#if __SIZEOF_POINTER__ > 4
            if (*GUEST_GET(GUEST_GET(g_weaponInfoByType[weapon], WeaponInfo *)->weaponClass, s16 *) == 2) {
#else
#line 73
            if (*g_weaponInfoByType[weapon]->weaponClass == 2) {
#endif
#line 74
                continue;
            }
        }
    add:
        choices[count++] = weapon;
#if __SIZEOF_POINTER__ > 4
        if (weapon == GUEST_GET(brain->player, SharedPlayer *)->views5E8.view62E_14.weapon) {
#else
#line 79
        if (weapon == brain->player->views5E8.view62E_14.weapon) {
#endif
#line 80
            holding = 1;
        }
    }
    if (holding) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(brain->player, SharedPlayer *)->views5E8.view62E_14.weapon == 4 && GUEST_GET(brain->player, SharedPlayer *)->views1C.view594_39.gear == 2) {
#else
#line 84
        if (brain->player->views5E8.view62E_14.weapon == 4 && brain->player->views1C.view594_39.gear == 2) {
#endif
#line 85
            return;
        }
#if __SIZEOF_POINTER__ > 4
        if (Particle_CountOwnerListOneEffects(g_actorParticleEffectSystem, GUEST_GET(brain->player, SharedPlayer *)) > 0) {
#else
#line 87
        if (Particle_CountOwnerListOneEffects(g_actorParticleEffectSystem, brain->player) > 0) {
#endif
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
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(brain->player, SharedPlayer *)->views5E8.view770_92.nextWeapon = pick;
#else
#line 98
    brain->player->views5E8.view770_92.nextWeapon = pick;
#endif
#line 99
#if __SIZEOF_POINTER__ > 4
    if (pick != GUEST_GET(brain->player, SharedPlayer *)->views5E8.view62E_14.weapon) {
#else
#line 99
    if (pick != brain->player->views5E8.view62E_14.weapon) {
#endif
#line 100
        brain->switchTimer = 0;
    }
}

int Nav_SelectWeaponFromFirstAmmoGroup(void *controller) {
    WeaponSelectBrain *brain = controller;
#if __SIZEOF_POINTER__ > 4
    char *ammo = GUEST_GET(GUEST_GET(brain->player, SharedPlayer *)->views18.view18_1.track, char *);
#else
#line 106
    char *ammo = brain->player->views18.view18_1.track;
#endif
#line 107
    Nav_SelectAvailableWeapon(brain, ammo + ((char *)&((WeaponSelectionDefinition *)0)->ammoGroups[0] - (char *)0));
    return 1;
}

int Nav_SelectWeaponFromSecondAmmoGroup(void *controller) {
    WeaponSelectBrain *brain = controller;
#if __SIZEOF_POINTER__ > 4
    char *ammo = GUEST_GET(GUEST_GET(brain->player, SharedPlayer *)->views18.view18_1.track, char *);
#else
#line 113
    char *ammo = brain->player->views18.view18_1.track;
#endif
#line 114
    Nav_SelectAvailableWeapon(brain, ammo + ((char *)&((WeaponSelectionDefinition *)0)->ammoGroups[1] - (char *)0));
    return 1;
}

int Nav_SelectWeaponFromThirdAmmoGroup(void *controller) {
    WeaponSelectBrain *brain = controller;
#if __SIZEOF_POINTER__ > 4
    char *ammo = GUEST_GET(GUEST_GET(brain->player, SharedPlayer *)->views18.view18_1.track, char *);
#else
#line 120
    char *ammo = brain->player->views18.view18_1.track;
#endif
#line 121
    Nav_SelectAvailableWeapon(brain, ammo + ((char *)&((WeaponSelectionDefinition *)0)->ammoGroups[2] - (char *)0));
    return 1;
}

int Nav_SelectSecondAmmoGroupVariantOne(void *controller) {
    WeaponSelectBrain *brain = controller;
#if __SIZEOF_POINTER__ > 4
    char *ammo = GUEST_GET(GUEST_GET(brain->player, SharedPlayer *)->views18.view18_1.track, char *);
#else
#line 127
    char *ammo = brain->player->views18.view18_1.track;
#endif
#line 128
    Nav_SelectAvailableWeapon(brain, ammo + ((char *)&((WeaponSelectionDefinition *)0)->ammoGroups[1] - (char *)0));
    return 1;
}

int Nav_SelectSecondAmmoGroupVariantTwo(void *controller) {
    WeaponSelectBrain *brain = controller;
#if __SIZEOF_POINTER__ > 4
    char *ammo = GUEST_GET(GUEST_GET(brain->player, SharedPlayer *)->views18.view18_1.track, char *);
#else
#line 134
    char *ammo = brain->player->views18.view18_1.track;
#endif
#line 135
    Nav_SelectAvailableWeapon(brain, ammo + ((char *)&((WeaponSelectionDefinition *)0)->ammoGroups[1] - (char *)0));
    return 1;
}
