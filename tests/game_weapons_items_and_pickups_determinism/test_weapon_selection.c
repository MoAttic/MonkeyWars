/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Weapon choice: the loadout a reset gives, next and fall back cycling, the switch an emptied or
 * refilled class causes, the alternate fire toggle, ids outside the table and the weapon wheel at
 * every tick rate, and the ammunition a drawn Quickmatch rack spawns with. */
#include "fixture.h"
#include "COMMON/PLAYER_CALLS.H"
#include "FRONTEND/ENTRYRECAT4D4.H"

extern s32 Weaponai_NextAvailableWeapon(SharedPlayer *player);
extern s32 Weaponai_FindNextUsableWeapon(void *player);
extern void Weaponai_UpdateAlternateFire(struct LevelActor *actor, struct Dest *attack);
extern void Playerai_SelectAlternateWeapon(SharedPlayer *player);
extern s32 Weapon_IsPrimarySwitchGroup(s32 weapon);
extern s32 Weapon_IsSecondarySwitchGroup(s32 weapon);
extern s32 Weapon_IsSpecialSwitchGroup(s32 weapon);
extern void TeamSelect_UpdateDraftPanel(CBarrel *state, SharedPlayer *player, s32 unused);
extern void TeamSelect_InitWeaponChoices(CBarrel *barrel, s32 buttonAWheel, SharedPlayer *player);
extern s32 Player_AddAmmo(void *player, s32 slot, s32 amount);

enum {
    BUTTON_WHEEL = 0x8000,
    ACTION_ALTERNATE = 0x4000,
    ACTION_SWAP = 0x200,
    ACTOR_FIRING = 0x400
};

static void fill_classes(SharedPlayer *player, s16 count) {
    for (int i = 0; i < AMMO_CLASS_COUNT; i++) {
        player->ammo[i] = count;
    }
}

static void check_reset(Det *det) {
    const SharedPlayer *player = &g_fixPlayers[0];
    Test_Check(player->selectedWeapon == 3 && player->requestedWeapon == 3,
               "a reset draws the weapon of place 1");
    Test_Check(player->ammo[0] == 50 && player->ammo[1] == 0 && player->ammo[2] == 0,
               "a reset gives bullets alone");
    for (int place = 0; place < FIX_WHEEL_PLACES; place++) {
        Test_Check(player->slots[g_fixLoadout[place]].category == place,
                   "a reset fills every place of the wheel");
    }
    Test_Check(player->weaponWheel.m_Mode == 0 && player->weaponWheel.m_Selected == -1,
               "a reset closes the wheel");
    Fixture_Digest(det, player);
}

/** Arms a seat with a drawn rack and resets its weapons, as every spawn and respawn of a local match does. */
static SharedPlayer *spawn_drawn(const s32 items[EQUIP_GUN_COLUMNS]) {
    SharedPlayer *player = &g_fixPlayers[0];
    Equip_ArmDrawn(&g_fixRecords[0], items);
    fill_classes(player, 7);
    Player_ResetPlayerWeapons(player);
    return player;
}

static bool ammo_is(const SharedPlayer *player, s32 bullets, s32 energy, s32 explosives) {
    return player->ammo[0] == bullets && player->ammo[1] == energy && player->ammo[2] == explosives &&
           player->ammo[3] == 0;
}

/** Whether every drawn weapon can fire both of its modes. */
static bool every_drawn_weapon_fires(SharedPlayer *player) {
    bool fires = true;
    for (s32 weapon = 1; weapon < 16; weapon++) {
        if (g_fixRecords[0].weapons[weapon] != 1) {
            continue;
        }
        player->weapon.behavior.fireMode = 1;
        fires = fires && Player_HasAmmoForMode(player, weapon) != 0;
        player->weapon.behavior.fireMode = 2;
        fires = fires && Player_HasAmmoForMode(player, weapon) != 0;
    }
    player->weapon.behavior.fireMode = 1;
    return fires;
}

/* Places of the loadout page: 0 to 3 the main guns, 4 to 11 the energy weapons, 12 to 14 the explosive ones. */
static void check_drawn_rack_ammo(Det *det) {
    static const s32 special[EQUIP_GUN_COLUMNS] = {4, 5, 12, 13, 14};
    static const s32 bulletsOnly[EQUIP_GUN_COLUMNS] = {0, 1, 2, 3, -1};
    static const s32 mixed[EQUIP_GUN_COLUMNS] = {3, 11, 4, 0, 6};
    static const s32 page[EQUIP_ITEM_COLUMNS] = {0, 0, 1, 0, 1, 0};
    SharedPlayer *player = spawn_drawn(special);

    Test_Check(ammo_is(player, 0, 100, 5), "energy and explosive weapons bring their own rounds");
    Test_Check(player->selectedWeapon != 0 && every_drawn_weapon_fires(player),
               "the weapon in hand and every other drawn one fire at once");
    Fixture_Digest(det, player);
    Test_Check(ammo_is(spawn_drawn(bulletsOnly), 50, 0, 0), "main guns alone bring bullets alone");
    Test_Check(every_drawn_weapon_fires(player), "every main gun fires at once");
    Test_Check(ammo_is(spawn_drawn(mixed), 50, 100, 0), "each drawn class is supplied and no other");
    Test_Check(every_drawn_weapon_fires(player), "a mixed rack fires at once");

    struct Character *const character = (struct Character *)player->actor.definition;
    character->caps[1] = 60;
    Test_Check(ammo_is(spawn_drawn(special), 0, 60, 5), "the capacity of the character holds");
    character->caps[1] = FIX_CAPACITY;

    (void)spawn_drawn(special);
    g_fixRecords[0].drawnRack = 0;
    Player_ResetPlayerWeapons(player);
    Test_Check(ammo_is(player, 50, 0, 0), "an unmarked seat spawns as before");
    Equip_ArmRecord(&g_fixRecords[0], page);
    player->slots[0].category = -1; /* a pack melee weapon had the place in the life before */
    Player_ResetPlayerWeapons(player);
    Test_Check(player->slots[0].kind == 1 && player->slots[0].category == 0, "the Warhammer has its place back");
    Test_Check(ammo_is(player, 50, 0, 0), "a rack of the loadout page spawns with bullets alone");
    (void)spawn_drawn(special);
    player->computerControlled = 1;
    Player_ResetPlayerWeapons(player);
    Test_Check(ammo_is(player, 50, 0, 0), "a computer player spawns as before");
    player->computerControlled = 0;
    g_gameSettings.controllerMode = 4;
    Player_ResetPlayerWeapons(player);
    Test_Check(ammo_is(player, 50, 0, 0), "a trial leaves the mark of an earlier match unread");
    g_gameSettings.controllerMode = 0;
}

static void check_cycling(Det *det) {
    SharedPlayer *player = &g_fixPlayers[0];
    fill_classes(player, 100);
    player->selectedWeapon = 0;
    for (int step = 0; step < 2 * FIX_WHEEL_PLACES; step++) {
        const s32 next = Weaponai_NextAvailableWeapon(player);
        const u8 place = (u8)player->slots[player->selectedWeapon].category;
        if (place + 1 < FIX_WHEEL_PLACES) {
            Test_Check(next == g_fixLoadout[place + 1], "next steps one place around the wheel");
        }
        player->selectedWeapon = (s16)next;
        Det_Int(det, next);
    }

    /* A computer player never falls forward onto the weapons from 18 up. */
    player->selectedWeapon = 12;
    Test_Check(Weaponai_FindNextUsableWeapon(player) == 18,
               "a person falls forward to the power weapon");
    player->computerControlled = 1;
    Test_Check(Weaponai_FindNextUsableWeapon(player) == 8, "a computer player falls back instead");
    player->computerControlled = 0;

    /* The minigun wants more than ten bullets to be fallen onto. */
    player->selectedWeapon = 19;
    player->ammo[0] = 10;
    const s32 low = Weaponai_FindNextUsableWeapon(player);
    player->ammo[0] = 11;
    Test_Check(low != 6 && Weaponai_FindNextUsableWeapon(player) == 6,
               "the minigun needs eleven bullets");

    fill_classes(player, 0);
    for (int place = 0; place < FIX_WHEEL_PLACES; place++) {
        player->selectedWeapon = (s16)g_fixLoadout[place];
        const s32 fallback = Weaponai_FindNextUsableWeapon(player);
        Test_Check(fallback == 0 || fallback == 18 || fallback == 19,
                   "with no ammunition only unmetered weapons are chosen");
        Det_Int(det, fallback);
    }
}

static void check_refill(Det *det) {
    static const s32 wheelPlace[3] = {1, 5, 4};
    SharedPlayer *player = &g_fixPlayers[0];
    fill_classes(player, 0);
    for (s32 ammoClass = 0; ammoClass < 3; ammoClass++) {
        Test_Check(Player_AddAmmo(player, ammoClass, 30) == 1, "an empty class takes ammunition");
        Test_Check(player->weaponWheel.m_DisplaySlot == wheelPlace[ammoClass],
                   "the first rounds raise their weapons");
        TeamSelect_InitWeaponChoices(&player->weaponWheel, 0, player);
        for (int place = 0; place < FIX_WHEEL_PLACES; place++) {
            const s32 shown = player->weaponWheel.m_WeaponList[place].m_Weapon;
            Det_Int(det, shown);
            Det_Int(det, player->weaponWheel.m_WeaponList[place].m_bEnabled);
            if (shown >= 0) {
                Det_Float(det, player->weaponWheel.m_WeaponList[place].m_Rot);
            }
        }
        Test_Check(player->weaponWheel.m_WeaponList[wheelPlace[ammoClass]].m_Weapon ==
                       g_fixLoadout[wheelPlace[ammoClass]],
                   "the raised place is shown");
    }
    Fixture_Digest(det, player);
}

static void check_alternate_fire(Det *det) {
    SharedPlayer *player = &g_fixPlayers[0];
    g_gameSettings.local = 0;
    fill_classes(player, 50);
    player->selectedWeapon = 3;
    player->requestedWeapon = 3;
    player->weapon.flags = ACTOR_FIRING;
    player->actionFlags = ACTION_ALTERNATE;
    Weaponai_UpdateAlternateFire(&player->weapon, &player->weapon.behavior);
    Test_Check(player->weapon.behavior.fireMode == 2, "the button chooses the alternate fire");
    Weaponai_UpdateAlternateFire(&player->weapon, &player->weapon.behavior);
    Test_Check(player->weapon.behavior.fireMode == 1, "the button goes back to the primary fire");
    player->ammo[0] = 10;
    Weaponai_UpdateAlternateFire(&player->weapon, &player->weapon.behavior);
    Test_Check(player->weapon.behavior.fireMode == 1 && Stub_Last(STUB_SOUND) == 3405,
               "too few rounds refuse the alternate fire");
    fill_classes(player, 0);
    Weaponai_UpdateAlternateFire(&player->weapon, &player->weapon.behavior);
    Test_Check(player->requestedWeapon == 19,
               "an empty weapon falls to the unmetered power weapon");
    Fixture_Digest(det, player);

    /* No weapon of the table names a second weapon, so the swap button changes nothing. */
    player->actionFlags = ACTION_SWAP;
    for (s32 weapon = 0; weapon < 22; weapon++) {
        player->requestedWeapon = (s16)weapon;
        Playerai_SelectAlternateWeapon(player);
        Test_Check(player->requestedWeapon == weapon, "the swap keeps a weapon with no partner");
    }
    g_gameSettings.local = 1;
}

static void check_invalid_ids(Det *det) {
    static const s32 ids[] = {-1, 22, 1000, INT32_MAX};
    SharedPlayer *player = &g_fixPlayers[0];
    for (size_t i = 0; i < sizeof ids / sizeof ids[0]; i++) {
        Test_Check(!Weapon_IsPrimarySwitchGroup(ids[i]) && !Weapon_IsSecondarySwitchGroup(ids[i]) &&
                       !Weapon_IsSpecialSwitchGroup(ids[i]),
                   "an id outside the table is in no switch group");
        Test_Check(Pickup_FindWeapon(ids[i]) == nullptr && Pickup_FindPowerup(ids[i]) == nullptr,
                   "an id outside the tables has no pickup row");
    }
    /* A place outside the wheel counts as place 0. */
    fill_classes(player, 100);
    player->selectedWeapon = 3;
    player->slots[3].category = 99;
    Test_Check(Weaponai_NextAvailableWeapon(player) == 4,
               "a bad place steps from the start of the wheel");
    player->slots[3].category = 1;
    Test_Check(Player_AddAmmo(player, -1, 5) == 0, "no ammunition class takes nothing");
    Fixture_Digest(det, player);
}

/** Holds the wheel button for a second with the stick to the right, then releases it for a second.
 */
static void run_wheel(Det *det, u32 hz) {
    SharedPlayer *player = &g_fixPlayers[0];
    struct ControllerProfile *pad = &g_fixPads[0];
    fill_classes(player, 100);
    player->selectedWeapon = 3;
    player->requestedWeapon = 3;
    pad->previousStickX = 80;
    for (u32 tick = 0; tick < 2u * hz; tick++) {
        pad->buttons = tick < hz ? BUTTON_WHEEL : 0;
        TeamSelect_UpdateDraftPanel(&player->weaponWheel, player, 0);
        Det_Int(det, player->weaponWheel.m_Mode);
        Det_Int(det, player->locked);
        Det_Float(det, player->weaponWheel.m_Alpha);
        Det_Float(det, player->weaponWheel.m_Glow);
        if (tick == hz - 1u) {
            Test_Check(player->weaponWheel.m_Mode == 2 && player->locked == 1,
                       "a held wheel stands open");
        }
    }
    Test_Check(player->requestedWeapon == 4,
               "the stick to the right asks for the weapon of place 2");
    Test_Check(player->weaponWheel.m_Mode == 0 && player->locked == 0, "a released wheel closes");
    Fixture_Digest(det, player);
}

static uint64_t run(const DetConfig *config, uint8_t fill) {
    Det det = Det_Begin();
    Fixture_Begin(fill, config->hz);
    check_reset(&det);
    check_cycling(&det);
    check_refill(&det);
    check_alternate_fire(&det);
    check_invalid_ids(&det);
    Fixture_Begin(fill, config->hz);
    check_drawn_rack_ammo(&det);
    Fixture_Begin(fill, config->hz);
    run_wheel(&det, config->hz);
    Det_Int(&det, (int64_t)Stub_Digest());
    return det.hash;
}

/**
 * Runs the weapon choice checks over the tick rates.
 *
 * @return 0 when every check holds.
 */
int main(void) {
    Det_CheckRates(run);
    puts("weapon selection determinism: ok");
    return 0;
}
