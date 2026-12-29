/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file fighter_force.c
 * @brief The push of every weapon. Each fires one effect for a player and most fire another for a
 * bot, so both stand here with the same push.
 */
#include "fighter/fighter_force.h"

#include <math.h>

constexpr float HURT_SPEED = 0.12f; /* metres in a second for each point of health */
constexpr float HURT_MOST = 12.0f;
constexpr float BLAST_LIFT = 0.6f;

#define SHOT(effect, weapon, speed, lift, most) {(effect), (weapon), {(speed), (lift), (most), false}}
#define BLAST(effect, weapon, speed, lift) {(effect), (weapon), {(speed), (lift), (speed), true}}

static const FighterForceRow ROWS[] = {
    SHOT(7, 4, 1.8f, 0.1f, 7.0f),          /* Shotgun: each pellet adds to the blow */
    SHOT(86, 2, 3.0f, 0.05f, 3.0f),        /* Tek Crossbow: the arrow that sticks */
    SHOT(294, 9, 2.0f, 0.05f, 2.0f),       /* Flare Gun: the flare that sticks */
    SHOT(297, 18, 3.0f, 0.2f, 3.0f),       /* Cerebral Bore */
    SHOT(1000, 2, 3.5f, 0.05f, 3.5f),      /* Tek Crossbow */
    BLAST(1001, -1, 9.0f, BLAST_LIFT),     /* the small explosion */
    BLAST(1002, -1, 12.0f, BLAST_LIFT),    /* the large explosion */
    BLAST(1003, 2, 9.0f, BLAST_LIFT),      /* Tek Crossbow: the arrow that explodes */
    BLAST(1004, 11, 13.0f, BLAST_LIFT),    /* Scorpion */
    BLAST(1006, -1, 13.0f, BLAST_LIFT),    /* the explosion of a warhead or a mine */
    BLAST(1007, 12, 5.0f, 0.4f),           /* Napalm Gel */
    SHOT(1009, 3, 2.2f, 0.05f, 4.0f),      /* Mag 60 */
    SHOT(1013, 7, 3.0f, 0.1f, 6.0f),       /* Plasma Rifle */
    BLAST(1015, 10, 11.0f, BLAST_LIFT),    /* Grenades */
    SHOT(1017, 6, 1.6f, 0.05f, 5.0f),      /* Minigun */
    SHOT(1019, 13, 0.8f, 0.0f, 1.5f),      /* Emaciator */
    SHOT(1021, 13, 0.8f, 0.0f, 1.5f),      /* Emaciator: the beam */
    SHOT(1022, 13, 3.0f, 0.2f, 3.0f),      /* Emaciator: the surge */
    SHOT(1023, 15, 4.0f, 0.2f, 4.0f),      /* Chest Burster */
    SHOT(1025, 9, 2.5f, 0.1f, 2.5f),       /* Flare Gun */
    SHOT(1026, 9, 1.0f, 0.1f, 2.0f),       /* Flare Gun: the flare that burns where it fell */
    SHOT(1027, 9, 4.0f, 0.2f, 4.0f),       /* Flare Gun: the large flare */
    SHOT(1028, 9, 1.0f, 0.1f, 2.0f),       /* Flare Gun: the large flare as it burns */
    SHOT(1029, 8, 1.2f, 0.0f, 2.0f),       /* Freeze Gun: a frozen fighter hardly flies */
    SHOT(1032, 14, 1.5f, 1.0f, 3.0f),      /* Inflator: up */
    BLAST(1034, 19, 13.0f, 0.9f),          /* PFM Mine in flight */
    BLAST(1035, 19, 13.0f, 0.9f),          /* PFM Mine: the armed one goes off from below */
    SHOT(1036, 21, 2.0f, 0.05f, 4.0f),     /* Sentry Turret */
    SHOT(1038, 20, 3.0f, 0.3f, 3.0f),      /* Iron Claw */
    BLAST(1039, 20, 4.0f, 0.5f),           /* Iron Claw: the open one */
    SHOT(1044, 1, 4.0f, 0.1f, 4.0f),       /* Boomerang */
    SHOT(1046, 7, 5.0f, 0.15f, 7.0f),      /* Plasma Rifle: the charge */
    SHOT(1049, 15, 5.0f, 0.4f, 5.0f),      /* Chest Burster: the second fire */
    BLAST(1051, 8, 4.0f, 0.2f),            /* Freeze Gun: the burst */
    BLAST(1054, 12, 5.0f, 0.4f),           /* Napalm Gel on a wall */
    SHOT(1061, 10, 1.0f, 0.0f, 1.0f),      /* Grenades: the sleeping gas */
    SHOT(1063, 21, 2.0f, 0.05f, 4.0f),     /* Sentry Turret: what it fires */
    SHOT(1069, 1, 6.0f, 0.15f, 6.0f),      /* Boomerang: the charged throw */
    BLAST(1070, -1, 13.0f, BLAST_LIFT),    /* two more blasts with the fire of 1006 */
    BLAST(1072, -1, 13.0f, BLAST_LIFT),
    SHOT(1073, 3, 3.0f, 0.1f, 6.0f),       /* Mag 60: the burst */
    BLAST(1074, 14, 8.0f, 0.9f),           /* Inflator: the burst */
    SHOT(1075, 5, 1.8f, 0.05f, 4.5f),      /* Assault Rifle */
    SHOT(1079, 5, 5.0f, 0.1f, 5.0f),       /* Assault Rifle: the aimed shot */
    SHOT(1081, 4, 3.0f, 0.15f, 9.0f),      /* Shotgun: the heavy shell */
    SHOT(1084, 9, 1.0f, 0.1f, 2.0f),       /* Flare Gun: the large flare as it burns on a body */
    /* What a bot fires with the same weapons. */
    SHOT(1200, 2, 3.5f, 0.05f, 3.5f),
    BLAST(1201, 2, 9.0f, BLAST_LIFT),
    BLAST(1204, 11, 13.0f, BLAST_LIFT),
    SHOT(1211, 3, 2.2f, 0.05f, 4.0f),
    SHOT(1212, 3, 3.0f, 0.1f, 6.0f),
    SHOT(1217, 5, 1.8f, 0.05f, 4.5f),
    SHOT(1218, 5, 5.0f, 0.1f, 5.0f),
    SHOT(1220, 4, 3.0f, 0.15f, 9.0f),
    SHOT(1221, 7, 3.0f, 0.1f, 6.0f),
    BLAST(1225, 10, 11.0f, BLAST_LIFT),
    SHOT(1226, 10, 1.0f, 0.0f, 1.0f),
    SHOT(1227, 6, 1.6f, 0.05f, 5.0f),
    SHOT(1229, 13, 0.8f, 0.0f, 1.5f),
    SHOT(1231, 13, 0.8f, 0.0f, 1.5f),
    SHOT(1232, 13, 3.0f, 0.2f, 3.0f),
    SHOT(1233, 15, 4.0f, 0.2f, 4.0f),
    SHOT(1235, 15, 5.0f, 0.4f, 5.0f),
    SHOT(1242, 8, 1.2f, 0.0f, 2.0f),
    BLAST(1245, 8, 4.0f, 0.2f),
    SHOT(1248, 14, 1.5f, 1.0f, 3.0f),
    BLAST(1251, 14, 8.0f, 0.9f),
};
enum { ROW_COUNT = sizeof ROWS / sizeof ROWS[0] };

const FighterForceRow *FighterForce_OfEffect(uint32_t effect) {
    size_t low = 0, high = ROW_COUNT;
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        if (ROWS[middle].effect == effect) {
            return &ROWS[middle];
        }
        if (ROWS[middle].effect < effect) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    return nullptr;
}

const FighterForceRow *FighterForce_Rows(size_t *count) {
    *count = ROW_COUNT;
    return ROWS;
}

bool FighterForce_OfSwing(int32_t weapon, bool big, FighterForce *out) {
    switch (weapon) {
    case FIGHTER_WEAPON_HAMMER:
        /* the normal swing makes them fly a bit, the big one far away */
        *out = big ? (FighterForce){14.0f, 0.45f, 14.0f, false}
                   : (FighterForce){4.5f, 0.4f, 4.5f, false};
        return true;
    case FIGHTER_WEAPON_CLAW:
        *out = big ? (FighterForce){8.0f, 0.4f, 8.0f, false}
                   : (FighterForce){3.5f, 0.2f, 3.5f, false};
        return true;
    case FIGHTER_WEAPON_BITE:
        *out = big ? (FighterForce){4.0f, 0.3f, 4.0f, false}
                   : (FighterForce){2.0f, 0.2f, 2.0f, false};
        return true;
    default:
        return false;
    }
}

FighterForce FighterForce_OfDamage(float health, bool blast) {
    const float speed = fminf(fmaxf(health, 0.0f) * HURT_SPEED, HURT_MOST);
    return (FighterForce){speed, blast ? BLAST_LIFT : 0.1f, HURT_MOST, blast};
}
