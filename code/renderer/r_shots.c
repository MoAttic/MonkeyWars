/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The rows of the light spec and the effect types that fall into them. */
#include "renderer/r_shots.h"

#include <math.h>
#include <stddef.h>

#include "renderer/r_lights.h"

/** The rows of the spec. */
typedef enum ShotRow {
    SHOT_BULLET,
    SHOT_SHOTGUN,
    SHOT_BOLT,
    SHOT_ROCKET,
    SHOT_FLARE, /* as a rocket, in the colour of the flare */
    SHOT_BLAST,
    SHOT_COLORED_BURST,
    SHOT_GRENADE,
    SHOT_SPARK,
    SHOT_CARRIED_LAMP,
    SHOT_ROWS
} ShotRow;

static const R_Shot k_rows[SHOT_ROWS] = {
    [SHOT_BULLET] = {3.0f, 0.40f, 7.0f, {1.00f, 0.72f, 0.42f}, true, false, R_LIGHT_MUZZLE | R_LIGHT_SHADOW, 0.05f},
    [SHOT_SHOTGUN] = {6.0f, 0.45f, 9.0f, {1.00f, 0.66f, 0.36f}, true, false, R_LIGHT_MUZZLE | R_LIGHT_SHADOW, 0.07f},
    [SHOT_BOLT] = {2.0f, 0.50f, 7.0f, {0}, false, false, R_LIGHT_MUZZLE | R_LIGHT_SHADOW, 0.0f},
    [SHOT_ROCKET] = {3.0f, 0.60f, 9.0f, {1.00f, 0.55f, 0.22f}, true, false, R_LIGHT_ROCKET | R_LIGHT_SHADOW, 0.0f},
    [SHOT_FLARE] = {3.0f, 0.60f, 9.0f, {0}, false, false, R_LIGHT_FLARE | R_LIGHT_SHADOW, 0.0f},
    /* Its reach is short, so a room keeps its colour behind the fire. */
    [SHOT_BLAST] = {20.0f, 0.60f, 7.0f, {1.00f, 0.55f, 0.22f}, true, true, R_LIGHT_ROCKET | R_LIGHT_SHADOW, 0.0f},
    [SHOT_COLORED_BURST] = {20.0f, 0.60f, 14.0f, {0}, false, true, R_LIGHT_ROCKET | R_LIGHT_SHADOW, 0.0f},
    [SHOT_GRENADE] = {1.0f, 0.40f, 4.0f, {1.00f, 0.55f, 0.22f}, true, false, R_LIGHT_ROCKET | R_LIGHT_SHADOW, 0.0f},
    [SHOT_SPARK] = {0.5f, 0.10f, 2.0f, {0}, false, false, R_LIGHT_SPARK, 0.0f},
    [SHOT_CARRIED_LAMP] = {1.5f, 0.45f, 4.0f, {0}, false, false, R_LIGHT_WORLD, 0.0f}};

/** The effects by type, rising. The second number of a pair is the same shot fired by a bot. */
static const struct {
    unsigned type;
    ShotRow row;
} k_types[] = {
    {7, SHOT_SHOTGUN},          /* shotgun */
    {86, SHOT_FLARE},           /* flare in a wall */
    {87, SHOT_COLORED_BURST},   /* shockwave that clears mines */
    {100, SHOT_BLAST},          /* a fighter blows up */
    {294, SHOT_FLARE},          /* burning flare in a wall */
    {297, SHOT_BOLT},           /* Cerebral Bore */
    {1000, SHOT_BOLT},          /* crossbow */
    {1001, SHOT_BLAST},         /* fireball */
    {1002, SHOT_BLAST},         /* heavy blast */
    {1003, SHOT_GRENADE},       /* explosive arrow */
    {1004, SHOT_ROCKET},        /* rocket launcher */
    {1006, SHOT_BLAST},         /* warhead or mine */
    {1009, SHOT_BULLET},        /* Mag 60 */
    {1013, SHOT_BOLT},          /* plasma rifle */
    {1015, SHOT_GRENADE},       /* grenade */
    {1017, SHOT_BULLET},        /* minigun */
    {1019, SHOT_BOLT},          /* Emaciator beam */
    {1021, SHOT_BOLT},          /* Emaciator beam that is held */
    {1022, SHOT_COLORED_BURST}, /* Emaciator surge */
    {1023, SHOT_BOLT},          /* Chest Burster */
    {1025, SHOT_FLARE},         /* flare gun */
    {1027, SHOT_FLARE},         /* flare gun, the large flare */
    {1029, SHOT_BOLT},          /* freeze gun */
    {1032, SHOT_BOLT},          /* Inflator */
    {1039, SHOT_BOLT},          /* shock trap */
    {1044, SHOT_BOLT},          /* Razor Wind */
    {1046, SHOT_BOLT},          /* plasma stream */
    {1049, SHOT_COLORED_BURST}, /* Chest Burster, the burst */
    {1051, SHOT_COLORED_BURST}, /* freeze gun, the burst */
    {1065, SHOT_BULLET},        /* flash of the weapon in the hand */
    {1069, SHOT_BOLT},          /* Razor Wind, charged */
    {1070, SHOT_BLAST},         /* a blast as 1006, in its fire and its sound */
    {1072, SHOT_BLAST},         /* the same with a ring */
    {1073, SHOT_BULLET},        /* Mag 60, the burst */
    {1074, SHOT_COLORED_BURST}, /* Inflator, the burst */
    {1075, SHOT_BULLET},        /* assault rifle */
    {1079, SHOT_BULLET},        /* assault rifle, scoped */
    {1081, SHOT_SHOTGUN},       /* Shredder */
    {1200, SHOT_BOLT},          {1201, SHOT_GRENADE}, {1204, SHOT_ROCKET},        {1211, SHOT_BULLET},
    {1212, SHOT_BULLET},        {1217, SHOT_BULLET},  {1218, SHOT_BULLET},        {1220, SHOT_SHOTGUN},
    {1221, SHOT_BOLT},          {1225, SHOT_GRENADE}, {1227, SHOT_BULLET},        {1229, SHOT_BOLT},
    {1231, SHOT_BOLT},          {1232, SHOT_COLORED_BURST}, {1233, SHOT_BOLT},    {1235, SHOT_COLORED_BURST},
    {1242, SHOT_BOLT},          {1245, SHOT_COLORED_BURST}, {1248, SHOT_BOLT},    {1251, SHOT_COLORED_BURST},
    {1283, SHOT_SPARK},         {1284, SHOT_SPARK},   {1285, SHOT_SPARK},         {1286, SHOT_SPARK}};

const R_Shot *R_ShotFor(unsigned type) {
    size_t low = 0, high = sizeof k_types / sizeof k_types[0];
    while (low < high) {
        const size_t middle = low + (high - low) / 2u;
        if (k_types[middle].type == type)
            return &k_rows[k_types[middle].row];
        if (k_types[middle].type < type)
            low = middle + 1u;
        else
            high = middle;
    }
    return NULL;
}

const R_Shot *R_ShotCarriedLamp(void) { return &k_rows[SHOT_CARRIED_LAMP]; }

float R_ShotShare(const R_Shot *shot, float seconds) {
    static constexpr float FULL_SECONDS = 0.06f, GONE_SECONDS = 0.4f;
    if (!shot || !isfinite(seconds))
        return 0.0f;
    if (shot->life > 0.0f)
        return fminf(fmaxf(1.0f - seconds / shot->life, 0.0f), 1.0f);
    if (!shot->burst || seconds <= FULL_SECONDS)
        return 1.0f;
    if (seconds >= GONE_SECONDS)
        return 0.0f;
    const float left = (GONE_SECONDS - seconds) / (GONE_SECONDS - FULL_SECONDS);
    return left * left * (3.0f - 2.0f * left);
}

void R_ShotLinear(const float shown[3], float linear[3]) {
    for (int k = 0; k < 3; ++k) {
        const float c = isfinite(shown[k]) ? fminf(fmaxf(shown[k], 0.0f), 1.0f) : 0.0f;
        linear[k] = c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f);
    }
}
