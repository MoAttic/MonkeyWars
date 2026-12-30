/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The bot tiers, kept in the seat's team byte: 0 easy, 1 medium, 2 hard. The real tier scaling, aim
 * jitter and weapon choice run over the real tuning constants. An unknown tier is played as easy
 * and written back as easy. Also the personality the match skill deals: its tier mix, the even mix
 * of Quickmatch, and the draw weight of a melee only character. */
#include "support.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "COMMON/INTEGERSTATE2C.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "PORT/QUICKMATCH.H"
#include "motech/status.h"

extern f32 Scaled_GetDifficultyEngagementAdjustment(AiController *controller);
extern f32 Scaled_GetScaledAggression(AiController *controller);
extern f32 Scaled_ScaleCharacterSettingByDifficulty(AiController *controller);
extern f32 Scaled_GetScaledAttackRange(AiController *controller);
extern f32 Scaled_UpdateDifficultyAimJitter(void *controller);
extern void Nav_SelectAvailableWeapon(AiController *brain, s32 *ammo);

enum { EASY = 0, MEDIUM = 1, HARD = 2, BOT_WEAPONS = 8, PICKS = 512, AIM_TICKS = 4096 };

WeaponRecord *g_weaponInfoByType[WEAPONS];

static WeaponRecord weapon_records[BOT_WEAPONS];
/* The class of each weapon: class 1 is refused to easy bots, class 2 to easy and medium bots. */
static s16 weapon_classes[BOT_WEAPONS] = {0, 0, 0, 1, 2, 0, 0, 1};

static SharedPlayer player;
static Shared_PlayerSettingsRecord record;
static AiCharacterDefinition definition;
static struct Model model;
static AiController brain;

/* No runner pins a weapon here, so the note of one is never made. */
void Runner_NoteWeapon(int seat, int pinned, int selected, const char *name) {
    (void)seat;
    (void)pinned;
    (void)selected;
    (void)name;
}
void Nav_RequestRandomArmedWeapon(AiController *controller) {
    (void)controller;
}
s32 Particle_CountOwnerListOneEffects(char *pool, SharedPlayer *owner) {
    (void)pool;
    (void)owner;
    return 0;
}
s32 Playerai_PlayerHasAmmoForWeapon(SharedPlayer *actor, s32 weapon) {
    (void)actor;
    (void)weapon;
    return 1;
}

static void reset_bot(u8 tier, void *actor_definition) {
    memset(&player, 0, sizeof player);
    memset(&record, 0, sizeof record);
    memset(&brain, 0, sizeof brain);
    record.team = tier;
    player.record = &record;
    player.computerControlled = 1;
    player.actor.definition = actor_definition;
    brain.player = &player;
}

static int near(f32 actual, f32 expected) {
    return fabsf(actual - expected) <= fabsf(expected) * 1e-5f;
}

static void check_scaling(void) {
    static const struct {
        f32 (*get)(AiController *);
        size_t field;
    } traits[] = {
        {Scaled_GetScaledAggression, offsetof(AiCharacterDefinition, aggression)},
        {Scaled_GetDifficultyEngagementAdjustment, offsetof(AiCharacterDefinition, engagement)},
        {Scaled_GetScaledAttackRange, offsetof(AiCharacterDefinition, attackRange)},
        {Scaled_ScaleCharacterSettingByDifficulty,
         offsetof(AiCharacterDefinition, characterSetting)},
    };
    static const f32 scale[TIERS] = {0.9f, 1.0f, 1.1f};
    static const u8 bad_tiers[] = {3, 4, 127, 255};

    for (size_t i = 0; i < sizeof traits / sizeof traits[0]; ++i) {
        const f32 base = 250.0f;
        memset(&definition, 0, sizeof definition);
        memcpy((char *)&definition + traits[i].field, &base, sizeof base);
        for (int tier = EASY; tier <= HARD; ++tier) {
            reset_bot((u8)tier, &definition);
            Test_Check(near(traits[i].get(&brain), base * 0.01f * scale[tier]),
                       "a trait scales by its tier");
            Test_Check(record.team == tier, "a known tier is kept");
        }
        for (size_t bad = 0; bad < sizeof bad_tiers; ++bad) {
            reset_bot(bad_tiers[bad], &definition);
            Test_Check(near(traits[i].get(&brain), base * 0.01f * scale[EASY]),
                       "an unknown tier plays as easy");
            Test_Check(record.team == EASY, "an unknown tier is written back as easy");
        }
    }
}

/* The aim error steps toward a draw inside the tier's limit, so it stays within that limit and one
 * step. */
static f32 widest_aim(u8 tier) {
    const f32 step = 0.261799425f;
    static const f32 limits[TIERS] = {1.2217305f, 0.87266469f, 0.52359885f};
    Com_RngReseed(21);
    reset_bot(tier, &definition);
    f32 widest = 0.0f;
    for (int tick = 0; tick < AIM_TICKS; ++tick) {
        const f32 aim = Scaled_UpdateDifficultyAimJitter(&brain);
        Test_Check(aim == brain.aim, "the jitter is kept on the brain");
        widest = fmaxf(widest, fabsf(aim));
    }
    const u8 played = tier < TIERS ? tier : EASY;
    Test_Check(record.team == played, "the jitter clamps the tier");
    Test_Check(widest <= limits[played] + step, "the aim error stays inside the tier's limit");
    return widest;
}

static void check_aim(void) {
    const f32 easy = widest_aim(EASY);
    const f32 medium = widest_aim(MEDIUM);
    const f32 hard = widest_aim(HARD);
    Test_Check(easy > medium && medium > hard, "a harder bot aims tighter");
    Test_Check(widest_aim(200) == easy, "an unknown tier aims as easy");
}

/* Gives the weapons a bot of a tier asks for over many choices, one bit each. */
static u32 weapons_chosen(u8 tier) {
    s32 ammo[BOT_WEAPONS];
    for (int i = 0; i < BOT_WEAPONS; ++i) {
        ammo[i] = 1;
    }
    Com_RngReseed(31);
    reset_bot(tier, &model);
    u32 chosen = 0;
    for (int pick = 0; pick < PICKS; ++pick) {
        player.selectedWeapon = -1;
        brain.actionDelay = 9;
        Nav_SelectAvailableWeapon(&brain, ammo);
        chosen |= 1u << (u32)player.requestedWeapon;
        Test_Check(brain.actionDelay == 0, "a new weapon restarts the switch timer");
    }
    return chosen;
}

static void check_weapon_preference(void) {
    for (int i = 0; i < BOT_WEAPONS; ++i) {
        weapon_records[i].classes.weaponClass = &weapon_classes[i];
        g_weaponInfoByType[i] = &weapon_records[i];
        model.slots[i] = FIRST_WEAPON_MODEL + i;
    }
    /* Easy takes 5 in place of 6 and no class 1 or 2 weapon. Medium takes all but class 2. */
    const u32 easy = (1u << 0u) | (1u << 1u) | (1u << 2u) | (1u << 5u);
    const u32 medium = 0xFFu & ~(1u << 4u);
    Test_Check(weapons_chosen(EASY) == easy, "the easy weapons");
    Test_Check(record.team == EASY, "easy stays easy");
    Test_Check(weapons_chosen(MEDIUM) == medium, "the medium weapons");
    Test_Check(weapons_chosen(HARD) == 0xFFu, "hard takes every weapon");
    Test_Check(weapons_chosen(77) == easy, "an unknown tier chooses as easy");
    Test_Check(record.team == EASY, "the choice writes the tier back");
}

/* A higher match skill never deals weaker bots, and a skill or count outside its range deals
 * nothing. */
static void check_match_skill(void) {
    for (int count = 1; count <= REQUESTS; ++count) {
        s32 weaker = 0;
        for (int skill = 0; skill <= QUICK_MATCH_SKILL_MAX; ++skill) {
            Fixture_Poison(0xA5);
            Com_RngReseed(5);
            Join_RandomizeJoinRequestEntries(count, skill);
            s32 points = 0;
            for (int i = 0; i < count; ++i) {
                Test_Check(g_joinRequestEntries[i].variant >= EASY &&
                               g_joinRequestEntries[i].variant <= HARD,
                           "a dealt tier is in range");
                points += (s32)(5u << (u32)g_joinRequestEntries[i].variant);
            }
            Test_Check(points >= weaker, "a higher skill deals at least as strong a team");
            weaker = points;
        }
    }
    static const struct {
        s32 count, skill;
    } refused[] = {{0, 2}, {REQUESTS + 1, 2}, {-1, 2}, {1, -1}, {1, 5}, {3, 1000}};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i) {
        Fixture_Poison(0x5A);
        Com_RngReseed(5);
        Join_RandomizeJoinRequestEntries(refused[i].count, refused[i].skill);
        Test_Check(Join_CountUsedSlots() == 0, "a count or skill out of range deals nothing");
    }
    QuickMatchChoices choices = {.skill = 2};
    Test_Check(!QuickMatch_FromText(&choices, "5") && !QuickMatch_FromText(&choices, "-1") &&
                   choices.skill == 2,
               "a bad skill text is refused");
}

/* Counts the tiers of the bots of matches seated through the front end, for a number of humans. */
static void count_tiers(int humans, int skill, int matches, int tiers[TIERS]) {
    memset(tiers, 0, TIERS * sizeof tiers[0]);
    Fixture_Poison(0xA5);
    Com_RngReseed((uint64_t)humans + 41);
    CL_QuickMatchSetup setup = Fixture_Draw(3, skill);
    for (int match = 0; match < matches; ++match) {
        int dealt[TIERS] = {0};
        Fixture_Seat(humans, &setup);
        for (int i = humans; i < PLAYERS; ++i) {
            const int tier = g_gameSettings.playerSettings[SEATS - 1 - (i - humans)].team;
            Test_Check(tier >= EASY && tier <= HARD, "a seated tier is in range");
            ++dealt[tier];
            ++tiers[tier];
        }
        if (skill == 2) {
            const int most = humans == 0 ? 2 : 1;
            Test_Check(dealt[EASY] <= most && dealt[MEDIUM] <= most && dealt[HARD] <= most,
                       "no tier comes twice while another is missing");
        }
    }
}

/* Quickmatch plays at skill 2 and gives a third of its bots each tier, for every number of humans.
 * The easiest and the hardest skill still deal one tier alone. */
static void check_quickmatch_tiers(void) {
    enum { MATCHES = 3000 };
    int tiers[TIERS];
    QuickMatchChoices choices;
    QuickMatch_Defaults(&choices);
    Test_Check(choices.skill == 2, "Quickmatch plays at the middle skill");
    for (int humans = 0; humans < PLAYERS; ++humans) {
        const int bots = MATCHES * (PLAYERS - humans);
        count_tiers(humans, choices.skill, MATCHES, tiers);
        printf("%d bots: tier 0 %.2f%%, tier 1 %.2f%%, tier 2 %.2f%%\n", PLAYERS - humans,
               100.0 * tiers[EASY] / bots, 100.0 * tiers[MEDIUM] / bots,
               100.0 * tiers[HARD] / bots);
        for (int tier = EASY; tier <= HARD; ++tier) {
            Test_Check(abs(tiers[tier] - bots / TIERS) < bots / 40,
                       "a third of the bots in each tier");
        }
    }
    count_tiers(1, QUICK_MATCH_SKILL_MIN, 100, tiers);
    Test_Check(tiers[EASY] == 300, "the easiest skill deals easy bots alone");
    count_tiers(1, QUICK_MATCH_SKILL_MAX, 100, tiers);
    Test_Check(tiers[HARD] == 300, "the hardest skill deals hard bots alone");
    count_tiers(1, QUICK_MATCH_SKILL_MAX - 1, 100, tiers);
    Test_Check(tiers[HARD] >= 100, "the second hardest skill deals a hard bot to every match");
}

/* The hardest skill makes every bot hard for any count and any draw, and the choice of a weapon leaves the seat hard. */
static void check_hardest_skill(void) {
    for (int count = 1; count <= REQUESTS; ++count) {
        for (int seed = 1; seed <= 32; ++seed) {
            Fixture_Poison(0xA5);
            Com_RngReseed((uint64_t)seed);
            Join_RandomizeJoinRequestEntries(count, QUICK_MATCH_SKILL_MAX);
            for (int i = 0; i < count; ++i) {
                Test_Check(g_joinRequestEntries[i].variant == HARD, "a bot of the hardest skill is hard");
            }
        }
    }
    (void)weapons_chosen(HARD);
    Test_Check(record.team == HARD, "a hard bot stays hard when it chooses a weapon");
}

/* The even deal on its own: a full table holds every tier once, and a count outside the table deals
 * nothing. */
static void check_even_deal(void) {
    static const s32 refused[] = {INT_MIN, -1, 0, REQUESTS + 1, INT_MAX};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i) {
        Fixture_Poison(0x5A);
        Join_SpreadJoinRequestEntries(refused[i]);
        Test_Check(Join_CountUsedSlots() == 0, "a count out of range deals nothing");
    }
    u32 pairs = 0; /* a bit for each tier and skin that met */
    for (int seed = 1; seed <= 64; ++seed) {
        Fixture_Poison(0xA5);
        Com_RngReseed((uint64_t)seed);
        Join_SpreadJoinRequestEntries(REQUESTS);
        u32 held = 0;
        for (int i = 0; i < REQUESTS; ++i) {
            held |= 1u << (u32)g_joinRequestEntries[i].variant;
            const struct PlayerJoinRequestEntry *entry = &g_joinRequestEntries[i];
            Test_Check(entry->variantC >= 0 && entry->variantC <= HARD && entry->id >= 0,
                       "a request has a skin and a model");
            pairs |= 1u << (u32)(entry->variant * 3 + entry->variantC);
        }
        Test_Check(held == 7u, "every tier once");
    }
    Test_Check(pairs == 0x1FFu, "every tier comes in every skin");
}

/* The Warhammer, the Raptor Claw and the Mite Bite are melee weapons. The Razor Wind and the Tek Crossbow, which stand behind the
 * Warhammer in the weapon table, are none, alone or beside a melee weapon. */
static void check_melee_weapons(void) {
    enum { WARHAMMER = 0, RAZOR_WIND = 1, TEK_CROSSBOW = 2, RAPTOR_CLAW = 16, MITE_BITE = 17 };
    for (s32 weapon = 0; weapon < WEAPONS; ++weapon) {
        const bool melee = weapon == WARHAMMER || weapon == RAPTOR_CLAW || weapon == MITE_BITE;
        const s32 alone[2] = {FIRST_WEAPON_MODEL + weapon, 0};
        const s32 beside[2] = {FIRST_WEAPON_MODEL + RAPTOR_CLAW, FIRST_WEAPON_MODEL + weapon};
        Test_Check((Weapon_SlotsAreMeleeOnly(alone, 2) != 0) == melee, "a weapon alone in the slots");
        Test_Check((Weapon_SlotsAreMeleeOnly(beside, 2) != 0) == melee, "a weapon beside the Raptor Claw");
    }
    Test_Check(!Weapon_IsMelee(RAZOR_WIND) && !Weapon_IsMelee(TEK_CROSSBOW), "the Razor Wind and the Tek Crossbow fly");
    Test_Check(!Weapon_IsMelee(-1) && !Weapon_IsMelee(WEAPONS), "a number outside the table is no melee weapon");
    const s32 none[2] = {0, 0};
    Test_Check(!Weapon_SlotsAreMeleeOnly(none, 2), "slots without a weapon are not melee");
}

static int melee_only(int character) {
    static const s32 melee[] = {WEAPON_MELEE_WARHAMMER, WEAPON_MELEE_RAPTOR_CLAW, WEAPON_MELEE_MITE_BITE};
    s32 slots[2] = {FIRST_WEAPON_MODEL + melee[character % 3], 0};
    if (character % 2 != 0) {
        slots[1] = FIRST_WEAPON_MODEL + 7;
    }
    return Weapon_SlotsAreMeleeOnly(slots, 2);
}

static void check_character_weights(void) {
    int weights[QUICK_MATCH_CHARACTERS];
    QuickMatch_CharacterWeights(weights, melee_only);
    for (int i = 0; i < QUICK_MATCH_CHARACTERS; ++i) {
        const int expected = QuickMatch_Characters[i] % 2 == 0 ? QUICK_MATCH_WEIGHT_MELEE_ONLY
                                                               : QUICK_MATCH_WEIGHT_FULL;
        Test_Check(weights[i] == expected, "a melee only character weighs less");
    }
}

int main(void) {
    Fixture_Poison(0);
    check_scaling();
    check_aim();
    check_weapon_preference();
    check_match_skill();
    check_quickmatch_tiers();
    check_hardest_skill();
    check_even_deal();
    check_melee_weapons();
    check_character_weights();
    return 0;
}
