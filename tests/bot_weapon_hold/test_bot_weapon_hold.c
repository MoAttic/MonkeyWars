/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module How long a bot stays with its weapon. With g_botRapidSwap 0 a bot that swapped keeps the loaded weapon for five
 * seconds, whatever the range group and the rolls say. With 1 it draws again in 21 of 100 choices, as on the console. A pack
 * weapon in hand counts as held at both rates.
 */
#include "COMMON/NAVIGATION_ACTOR_SEARCH_VIEWS.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

enum { WEAPONS = 22, ITEM_BASE = 1219, HARD = 2, PACK = 64, WAIT = 150, CHOICES = 1000 };
enum { WARHAMMER = 0, FIRST = 5, SECOND = 7 };

Shared_World g_world;
Shared_Game g_gameSettings; /* a match of no Trials run */
WeaponRecord *g_weaponInfoByType[WEAPONS];

void Nav_SelectAvailableWeapon(AiController *brain, s32 *ammo);

static bool s_rapid;       /* g_botRapidSwap */
static u32 s_armed;        /* one bit for each weapon with rounds */
static bool s_pack_holds;  /* the pack weapon is loaded and reaches the foe */
static s32 s_pack_choice;  /* what the pack answers, -1 for none */
static int s_pack_asked;
static u32 s_random;

bool Nav_SwapsRapidly(void) { return s_rapid; }
s32 Graphu64_NextRandom(void) {
    s_random = s_random * 1103515245u + 12345u;
    return (s32)(s_random >> 16u & 0x7fffu);
}
s32 Playerai_PlayerHasAmmoForWeapon(void *player, s32 weapon) {
    (void)player;
    Test_Check(weapon >= 0 && weapon < WEAPONS, "a weapon inside the table");
    return (s32)(s_armed >> (u32)weapon & 1u);
}
s32 Particle_CountOwnerListOneEffects(char *pool, SharedPlayer *player) { return (void)pool, (void)player, 0; }
s32 Weapon_PickRandomArmedWeapon(void *player) { return (void)player, Graphu64_NextRandom() % 16; }
bool PackArms_BotHolds(const struct AiController *brain, s32 number) { return (void)brain, number == PACK && s_pack_holds; }
s32 PackArms_BotChoice(struct AiController *brain, u32 others) {
    (void)brain, (void)others;
    s_pack_asked++;
    return s_pack_choice;
}
bool PackArms_Give(struct SharedPlayer *player, s32 number, s32 place) { return (void)player, (void)number, (void)place, false; }
void PackArms_Supply(struct SharedPlayer *player, s32 number) { (void)player, (void)number; }
int Runner_PinnedWeapon(const void *record) { return (void)record, -1; }
void Random_NoteRunnerWeapon(const void *record, int selected, const char *name) { (void)record, (void)selected, (void)name; }

static WeaponRecord s_infos[WEAPONS];
static s16 s_classes[WEAPONS][4];
static struct Model s_model;
static Shared_PlayerSettingsRecord s_record;
static SharedPlayer s_player;
static AiController s_brain;
static s32 s_every[8] = {1, 1, 1, 1, 1, 1, 1, 1};

/**
 * Makes a hard bot with a hammer and two guns.
 * @param rapid Whether it swaps at the rate of the console.
 * @param weapon The weapon in its hand.
 */
static void stand(bool rapid, s32 weapon) {
    for (int i = 0; i < WEAPONS; i++) {
        s_infos[i].classes.weaponClass = s_classes[i];
        g_weaponInfoByType[i] = &s_infos[i];
    }
    s_model = (struct Model){0};
    s_model.slots[0] = ITEM_BASE + FIRST;
    s_model.slots[1] = ITEM_BASE + SECOND;
    s_record = (Shared_PlayerSettingsRecord){.team = HARD};
    s_player = (SharedPlayer){.computerControlled = 1, .record = &s_record};
    s_player.actor.definition = &s_model;
    s_player.selectedWeapon = s_player.requestedWeapon = (s16)weapon;
    s_brain = (AiController){.player = &s_player};
    s_rapid = rapid;
    s_armed = 0x3FFFFF;
    s_pack_holds = false;
    s_pack_choice = -1;
    s_pack_asked = 0;
    s_random = 7;
}

/** Puts the weapon the bot asks for into its hand. @return Whether it is another one. */
static bool serve(void) {
    const bool other = s_player.requestedWeapon != s_player.selectedWeapon;
    s_player.selectedWeapon = s_player.requestedWeapon;
    return other;
}

/** Lets the bot choose until it swaps, and serves the swap. */
static void swap_once(void) {
    int choices = 0;
    do {
        Nav_SelectAvailableWeapon(&s_brain, s_every);
        Test_Check(++choices < CHOICES, "a bot swaps in the end");
    } while (!serve());
}

/** Counts the swaps over many choices, with the wait counted down by some frames after each. */
static int swaps_of(int frames) {
    int swaps = 0;
    for (int i = 0; i < CHOICES; i++) {
        Nav_SelectAvailableWeapon(&s_brain, s_every);
        swaps += serve();
        s_brain.swapSeconds = fmaxf(0.0f, s_brain.swapSeconds - (float)frames / 30.0f);
    }
    return swaps;
}

static void stays_with_a_swap(void) {
    s32 none[8] = {0};
    stand(false, FIRST);
    swap_once();
    Test_Check(s_player.selectedWeapon == SECOND && s_brain.swapSeconds == (float)WAIT / 30.0f, "a swap starts the wait of five seconds");
    for (int i = 0; i < CHOICES; i++) {
        Nav_SelectAvailableWeapon(&s_brain, i % 2 ? none : s_every);
        Test_Check(!serve(), "no roll and no range group swaps it while the wait lasts");
    }
    s_brain.swapSeconds = 0.0f;
    swap_once();
    Test_Check(s_player.selectedWeapon == FIRST, "after the wait it swaps again");

    s_armed = 1u << (u32)SECOND;
    Nav_SelectAvailableWeapon(&s_brain, s_every);
    Test_Check(serve() && s_player.selectedWeapon == SECOND, "a dry weapon is put away at once");
}

static void keeps_the_request(void) {
    stand(false, FIRST);
    do {
        Nav_SelectAvailableWeapon(&s_brain, s_every);
    } while (s_player.requestedWeapon == FIRST);
    for (int i = 0; i < CHOICES; i++) {
        Nav_SelectAvailableWeapon(&s_brain, s_every);
        Test_Check(s_player.requestedWeapon == SECOND, "a weapon on its way to the hand is not called back");
    }
}

static void swaps_as_the_console(void) {
    stand(true, FIRST);
    const int rapid = swaps_of(8);
    /* 21 of 100 choices draw, and one of the two weapons is the other one. */
    Test_Check(rapid > CHOICES * 7 / 100 && rapid < CHOICES * 14 / 100, "the rate of the console");
    stand(false, FIRST);
    const int calm = swaps_of(8);
    Test_Check(calm * 2 < rapid && calm > 0, "without the option it swaps less than half as often");
}

static void leaves_a_hammer(void) {
    s32 guns[8] = {0, 1, 1, 0, 0, 0, 0, 0};
    stand(false, FIRST);
    s_model.slots[0] = ITEM_BASE + WARHAMMER;
    s_model.slots[2] = ITEM_BASE + FIRST;
    s_player.selectedWeapon = s_player.requestedWeapon = WARHAMMER;
    s_brain.swapSeconds = (float)WAIT / 30.0f;
    swap_once();
    Test_Check(s_player.selectedWeapon != WARHAMMER, "a hammer is put away before the wait is over");
    s_player.selectedWeapon = s_player.requestedWeapon = WARHAMMER;
    Nav_SelectAvailableWeapon(&s_brain, guns);
    Test_Check(serve(), "and goes at once where only a gun reaches");
}

/** A bot whose Warhammer gave way to a melee weapon of a pack no longer reaches for the Warhammer. */
static void leaves_the_hammer_behind(void) {
    static WeaponRecord blade;
    stand(false, FIRST);
    s_model.slots[0] = ITEM_BASE + WARHAMMER;
    s_player.slots[WARHAMMER].category = -1;
    for (s32 weapon = 1; weapon < WEAPONS; weapon++)
        s_player.slots[weapon].category = -1;
    s_player.packs[0] = (WeaponHeld){.record = &blade, .number = PACK, .owned = 1};
    for (int i = 0; i < CHOICES; i++) {
        s_brain.swapSeconds = 0.0f;
        Nav_SelectAvailableWeapon(&s_brain, s_every);
        (void)serve();
        Test_Check(s_player.selectedWeapon != WARHAMMER, "it is not there to draw");
    }
}

static void holds_a_pack_weapon(void) {
    for (int rapid = 0; rapid < 2; rapid++) {
        stand(rapid != 0, PACK);
        s_pack_holds = true;
        s_pack_choice = FIRST;
        s_brain.swapSeconds = 0.0f;
        for (int i = 0; i < CHOICES; i++) {
            s_player.requestedWeapon = PACK;
            Nav_SelectAvailableWeapon(&s_brain, s_every);
        }
        Test_Check(s_pack_asked > (rapid ? CHOICES * 16 / 100 : 0) && s_pack_asked < CHOICES * 26 / 100,
                   "a pack weapon in hand is kept in 79 of 100 choices");
    }
    stand(false, FIRST);
    s_pack_choice = PACK;
    s_pack_holds = true;
    swap_once();
    Test_Check(s_player.selectedWeapon == PACK && s_brain.swapSeconds == (float)WAIT / 30.0f, "a pack weapon is chosen past the roll");
    s_pack_asked = 0;
    Test_Check(swaps_of(0) == 0 && s_pack_asked == 0, "and kept through the wait with no draw");
    s_pack_holds = false;
    s_pack_choice = -1;
    Nav_SelectAvailableWeapon(&s_brain, s_every);
    Test_Check(serve() && s_player.selectedWeapon < WEAPONS, "one that cannot reach the foe is put away at once");
}

static void waits_in_state_fourteen(void) {
    stand(false, FIRST);
    s_player.slot = 14;
    swap_once();
    const s32 drawn = s_player.selectedWeapon;
    Test_Check(s_brain.swapSeconds == (float)WAIT / 30.0f, "a random weapon starts the wait too");
    if (drawn != WARHAMMER)
        Test_Check(swaps_of(0) == 0, "and is kept");
}

/** A bot with a Warhammer, a Mag 60 and a Shotgun, whose foe moves in and out of its range groups, as in Stronghold. */
static void holds_still_over_three_weapons(void) {
    enum { MAG_60 = 3, SHOTGUN = 4, FRAMES = 17 * 30, MOST_SWAPS = 2 * (FRAMES / WAIT + 1), SEED = 23 };
    s32 groups[][8] = {{1, 1, 1}, {0, 1, 1}, {1, 0, 0}};
    stand(false, MAG_60);
    s_model.slots[0] = ITEM_BASE + WARHAMMER;
    s_model.slots[1] = ITEM_BASE + MAG_60;
    s_model.slots[2] = ITEM_BASE + SHOTGUN;
    s_random = SEED;
    int swaps = 0;
    for (int i = 0; i < FRAMES; i++) {
        Nav_SelectAvailableWeapon(&s_brain, groups[(u32)Graphu64_NextRandom() % 3u]);
        swaps += serve();
        s_brain.swapSeconds = fmaxf(0.0f, s_brain.swapSeconds - 1.0f / 30.0f);
    }
    Test_Check(swaps > 0 && swaps <= MOST_SWAPS, "no more than a gun and a hammer in five seconds");
}

int main(void) {
    stays_with_a_swap();
    keeps_the_request();
    swaps_as_the_console();
    leaves_a_hammer();
    leaves_the_hammer_behind();
    holds_a_pack_weapon();
    waits_in_state_fourteen();
    holds_still_over_three_weapons();
    return 0;
}
