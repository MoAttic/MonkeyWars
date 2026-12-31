/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What a bot spawns with, which weapons a difficulty tier lets it pick and how the tier scales its
 * settings. */
#include "fixture.h"

#include <math.h>

extern f32 Scaled_GetScaledAggression(AiController *controller);
extern f32 Scaled_ScaleCharacterSettingByDifficulty(AiController *controller);
extern f32 Scaled_GetScaledAttackRange(AiController *controller);
extern f32 Scaled_GetDifficultyEngagementAdjustment(AiController *controller);
extern f32 Scaled_UpdateDifficultyAimJitter(void *controller);
extern int Nav_SelectWeaponFromFirstAmmoGroup(void *controller);

static Level level;

static AiController *bot_of(int tier, int weapon) {
    reset_globals(7);
    level_begin(&level, 0x5A);
    add_node(&level, 0.0f, 0.0f, 0.0f, 0, 0);
    return spawn_bot(&level, 0, (BotSpawn){tier, 0, weapon});
}

static void test_spawn_loadout(void) {
    for (int weapon = 0; weapon < 16; weapon++) {
        (void)bot_of(1, weapon);
        const SharedPlayer *player = &level.players[0];
        Test_Check(player->selectedWeapon == weapon && player->requestedWeapon == weapon,
                   "a bot spawns holding the weapon of its definition");
        Test_Check(player->queuedAction == weapon && player->lastAction == weapon,
                   "nothing else is queued");
        Test_Check(player->ammo[0] == 50, "a bot spawns with fifty bullets");
        for (int slot = 1; slot < AMMO_CLASS_COUNT; slot++)
            Test_Check(player->ammo[slot] == 0, "and with nothing else");
        for (int slot = 1; slot < WEAPON_SLOTS; slot++)
            Test_Check(player->slots[slot].kind == 0 && player->slots[slot].category == -1,
                       "no weapon is left over");
    }
}

/* The Raptor and the Mantid Mites fight with their body, whatever weapon the definition names. */
static void test_built_in_weapons(void) {
    static const struct {
        s8 character;
        int weapon;
    } rows[] = {{17, 16}, {18, 17}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        (void)bot_of(1, 3);
        SharedPlayer *player = &level.players[0];
        player->slot = rows[i].character;
        Player_ResetPlayerWeapons(player);
        Test_Check(player->selectedWeapon == rows[i].weapon && player->requestedWeapon == rows[i].weapon &&
                       player->queuedAction == rows[i].weapon && player->lastAction == rows[i].weapon,
                   "a round starts with the claw of the Raptor and the bite of the Mites");
    }
}

static u32 weapon_bit(int weapon) {
    return 1U << (unsigned)weapon;
}

/* The weapons the bot asks for over many choices, as a bit set. */
static u32 choices_of(int tier, const int *carried, int count) {
    AiController *bot = bot_of(tier, 0);
    SharedPlayer *player = &level.players[0];
    u32 seen = 0;

    for (int i = 0; i < 8; i++) {
        level.definition.model.slots[i] = i < count ? WEAPON_ID_BASE + carried[i] : 0;
        level.definition.selection.ammoGroups[0][i] = i < count;
    }
    for (int i = 0; i < AMMO_CLASS_COUNT; i++)
        player->ammo[i] = AMMO_CAPACITY;
    for (int i = 0; i < 200; i++) {
        player->selectedWeapon = 0;
        bot->actionDelay = 100;
        (void)Nav_SelectWeaponFromFirstAmmoGroup(bot);
        Test_Check(bot->actionDelay == 0, "a change of weapon ends the wait");
        seen |= weapon_bit(player->requestedWeapon);
    }
    return seen;
}

static void test_weapon_tiers(void) {
    const int bullets = weapon_of_class(0, 1);
    const int energy = weapon_of_class(1, 1);
    const int explosive = weapon_of_class(2, 1);
    const int carried[] = {bullets, energy, explosive};

    Test_Check(choices_of(0, carried, 3) == weapon_bit(bullets),
               "an easy bot picks bullet weapons only");
    Test_Check(choices_of(1, carried, 3) == (weapon_bit(bullets) | weapon_bit(energy)),
               "a normal bot adds energy weapons");
    Test_Check(choices_of(2, carried, 3) ==
                   (weapon_bit(bullets) | weapon_bit(energy) | weapon_bit(explosive)),
               "a hard bot picks every weapon it carries");
}

static void test_weapon_refusals(void) {
    const int bullets = weapon_of_class(0, 1);
    AiController *bot = bot_of(2, bullets);
    SharedPlayer *player = &level.players[0];

    level.definition.model.slots[0] = WEAPON_ID_BASE + weapon_of_class(1, 1);
    for (int i = 1; i < 8; i++)
        level.definition.model.slots[i] = 0;
    level.definition.selection.ammoGroups[0][0] = 1;
    player->requestedWeapon = (s16)bullets;
    (void)Nav_SelectWeaponFromFirstAmmoGroup(bot);
    Test_Check(player->requestedWeapon == bullets, "an empty weapon is not asked for");

    player->ammo[1] = AMMO_CAPACITY;
    level.definition.selection.ammoGroups[0][0] = 0;
    (void)Nav_SelectWeaponFromFirstAmmoGroup(bot);
    Test_Check(player->requestedWeapon == bullets,
               "a weapon the group leaves out is not asked for");

    level.definition.selection.ammoGroups[0][0] = 1;
    player->computerControlled = 0;
    (void)Nav_SelectWeaponFromFirstAmmoGroup(bot);
    Test_Check(player->requestedWeapon == bullets, "a human keeps the choice");
}

static void test_tier_scaling(void) {
    f32 (*const settings[])(AiController *) = {
        Scaled_GetScaledAggression, Scaled_ScaleCharacterSettingByDifficulty,
        Scaled_GetScaledAttackRange, Scaled_GetDifficultyEngagementAdjustment};
    for (size_t i = 0; i < sizeof settings / sizeof settings[0]; i++) {
        f32 value[3];
        for (int tier = 0; tier < 3; tier++)
            value[tier] = settings[i](bot_of(tier, 0));
        Test_Check(value[1] > 0.0f, "a setting of the definition is kept");
        Test_Check(fabsf(value[0] / value[1] - 0.9f) < 0.0001f, "easy is nine tenths of normal");
        Test_Check(fabsf(value[2] / value[1] - 1.1f) < 0.0001f, "hard is eleven tenths of normal");

        AiController *bot = bot_of(7, 0);
        Test_Check(settings[i](bot) == value[0] && level.records[0].team == 0,
                   "an unknown tier becomes easy");
    }
}

static void test_aim_tiers(void) {
    static const f32 limit[3] = {1.2217305f, 0.8726646f, 0.5235988f};
    f32 mean[3];

    for (int tier = 0; tier < 3; tier++) {
        AiController *bot = bot_of(tier, 0);
        f32 sum = 0.0f;
        bot->aim = 0.0f;
        for (int i = 0; i < 2000; i++) {
            const f32 aim = Scaled_UpdateDifficultyAimJitter(bot);
            Test_Check(aim == bot->aim && fabsf(aim) <= limit[tier] + 0.2618f,
                       "the aim error stays near its limit");
            sum += fabsf(aim);
        }
        mean[tier] = sum / 2000.0f;
    }
    Test_Check(mean[0] > mean[1] && mean[1] > mean[2], "a harder bot aims truer");
}

/**
 * Runs the loadout and difficulty checks.
 *
 * @return 0 when every check holds.
 */
int main(void) {
    test_spawn_loadout();
    test_built_in_weapons();
    test_weapon_tiers();
    test_weapon_refusals();
    test_tier_scaling();
    test_aim_tiers();
    puts("ai loadout and difficulty: ok");
    return 0;
}
