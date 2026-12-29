/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_fighter_force.c
 * @brief The push of every weapon: each effect that a weapon fires for a player or a bot has one,
 * the search finds each row, and the big swing of the hammer throws far where the normal one throws
 * a little.
 */
#include <stdio.h>
#include <stdlib.h>

#include "fighter/fighter_force.h"

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            (void)fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

/* What each weapon fires, from the ammunition table of the game: first and second fire of a player, then of a bot. */
static const struct {
    int32_t weapon;
    uint32_t effects[4];
} FIRED[] = {
    {1, {1044, 1069, 1044, 1069}},  {2, {1000, 1003, 1200, 1201}},  {3, {1009, 1073, 1211, 1212}},
    {4, {7, 1081, 7, 1220}},        {5, {1075, 1079, 1217, 1218}},  {6, {1017, 0, 1227, 0}},
    {7, {1013, 1046, 1221, 1046}},  {8, {1029, 1051, 1242, 1245}},  {9, {1025, 1027, 1025, 1027}},
    {10, {1015, 1061, 1225, 1226}}, {11, {1004, 0, 1204, 0}},       {12, {1007, 0, 1007, 0}},
    {13, {1019, 1022, 1229, 1232}}, {14, {1032, 1074, 1248, 1251}}, {15, {1023, 1049, 1233, 1235}},
    {18, {297, 0, 297, 0}},         {19, {1034, 0, 1034, 0}},       {20, {1038, 0, 1038, 0}},
    {21, {1036, 0, 1036, 0}}};
enum { WEAPONS = 22, MELEE = 3 };

static void every_weapon(void) {
    CHECK(sizeof FIRED / sizeof FIRED[0] + MELEE == WEAPONS);
    for (size_t i = 0; i < sizeof FIRED / sizeof FIRED[0]; i++) {
        FighterForce swing;
        CHECK(!FighterForce_OfSwing(FIRED[i].weapon, false, &swing));
        for (int k = 0; k < 4; k++) {
            if (FIRED[i].effects[k] == 0) {
                continue;
            }
            const FighterForceRow *row = FighterForce_OfEffect(FIRED[i].effects[k]);
            CHECK(row != nullptr && row->weapon == FIRED[i].weapon && row->force.speed > 0.0f);
        }
        /* a bot throws as hard as a player */
        const FighterForceRow *player = FighterForce_OfEffect(FIRED[i].effects[0]);
        const FighterForceRow *bot = FighterForce_OfEffect(FIRED[i].effects[2]);
        CHECK(player->force.speed == bot->force.speed && player->force.blast == bot->force.blast);
    }
}

/* What a laid weapon hurts with is another effect than what its weapon throws. Without a row of its own the hit would
 * count as one of the weapon its owner holds by then. */
static void laid_weapons(void) {
    static const struct {
        uint32_t effect;
        int32_t weapon;
        bool blast;
    } LAID[] = {{1026, 9, false}, {1028, 9, false}, {1035, 19, true}, {1039, 20, true},
                {1054, 12, true}, {1063, 21, false}, {1084, 9, false}};
    for (size_t i = 0; i < sizeof LAID / sizeof LAID[0]; i++) {
        const FighterForceRow *row = FighterForce_OfEffect(LAID[i].effect);
        CHECK(row != nullptr && row->weapon == LAID[i].weapon && row->force.blast == LAID[i].blast);
    }
    CHECK(FighterForce_OfEffect(1035)->force.speed == FighterForce_OfEffect(1034)->force.speed);
}

static void every_row(void) {
    size_t count = 0;
    const FighterForceRow *rows = FighterForce_Rows(&count);
    for (size_t i = 0; i < count; i++) {
        CHECK(i == 0 || rows[i - 1].effect < rows[i].effect);
        CHECK(FighterForce_OfEffect(rows[i].effect) == &rows[i]);
        CHECK(rows[i].force.most >= rows[i].force.speed && rows[i].force.lift >= 0.0f);
    }
    CHECK(FighterForce_OfEffect(0) == nullptr && FighterForce_OfEffect(1005) == nullptr &&
          FighterForce_OfEffect(9999) == nullptr);
}

static void swings_and_the_rest(void) {
    FighterForce normal, big;
    CHECK(FighterForce_OfSwing(FIGHTER_WEAPON_HAMMER, false, &normal));
    CHECK(FighterForce_OfSwing(FIGHTER_WEAPON_HAMMER, true, &big));
    CHECK(normal.speed >= 3.0f && big.speed >= 3.0f * normal.speed && !normal.blast && !big.blast);
    size_t count = 0;
    const FighterForceRow *rows = FighterForce_Rows(&count);
    for (size_t i = 0; i < count; i++) {
        CHECK(big.speed > rows[i].force.speed); /* nothing throws farther */
    }
    for (int32_t weapon = FIGHTER_WEAPON_CLAW; weapon <= FIGHTER_WEAPON_BITE; weapon++) {
        CHECK(FighterForce_OfSwing(weapon, false, &normal) && FighterForce_OfSwing(weapon, true, &big));
        CHECK(big.speed > normal.speed);
    }
    CHECK(FighterForce_OfDamage(0.0f, false).speed == 0.0f && FighterForce_OfDamage(-5.0f, false).speed == 0.0f);
    CHECK(FighterForce_OfDamage(50.0f, false).speed > FighterForce_OfDamage(10.0f, false).speed);
    CHECK(FighterForce_OfDamage(1.0e6f, true).speed < 20.0f && FighterForce_OfDamage(10.0f, true).blast);
}

int main(void) {
    every_weapon();
    laid_weapons();
    every_row();
    swings_and_the_rest();
    return 0;
}
