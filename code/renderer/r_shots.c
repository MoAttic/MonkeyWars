/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The rows of the light spec and the effect types that fall into them. */
#include "renderer/r_shots.h"

#include <math.h>
#include <stddef.h>

#include "renderer/r_lights.h"

/** The rows of the spec. */
typedef enum ShotRow {
    SHOT_BULLET,
    SHOT_RAPID, /* a bullet of a gun that fires without a pause */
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

/* The colours are linear. A gun flashes in a pale gold white, so a grey wall beside it takes little colour. */
static const R_Shot k_rows[SHOT_ROWS] = {
    [SHOT_BULLET] = {.strength = 1.8f, .size = 0.50f, .range = 6.0f, .color = {1.00f, 0.85f, 0.64f}, .own_color = true,
                     .flags = R_LIGHT_MUZZLE | R_LIGHT_SHADOW, .life = 0.05f, .lead = 0.6f, .held = true, .glow = 0.7f,
                     .hand = 1.4f},
    /* Its flashes run together, so they stand farther off the body and light the gun in the hand more. */
    [SHOT_RAPID] = {.strength = 2.0f, .size = 0.50f, .range = 6.5f, .color = {1.00f, 0.85f, 0.64f}, .own_color = true,
                    .flags = R_LIGHT_MUZZLE | R_LIGHT_SHADOW, .life = 0.05f, .lead = 1.0f, .held = true, .glow = 1.0f,
                    .hand = 2.8f},
    [SHOT_SHOTGUN] = {.strength = 2.8f, .size = 0.55f, .range = 7.0f, .color = {1.00f, 0.80f, 0.56f}, .own_color = true,
                      .flags = R_LIGHT_MUZZLE | R_LIGHT_SHADOW, .life = 0.07f, .lead = 0.8f, .held = true, .glow = 0.7f,
                      .hand = 1.9f},
    [SHOT_BOLT] = {.strength = 2.0f, .size = 0.50f, .range = 7.0f, .flags = R_LIGHT_MUZZLE | R_LIGHT_SHADOW, .lead = 0.3f,
                   .held = true},
    [SHOT_ROCKET] = {.strength = 3.0f, .size = 0.60f, .range = 9.0f, .color = {1.00f, 0.55f, 0.22f}, .own_color = true,
                     .flags = R_LIGHT_ROCKET | R_LIGHT_SHADOW, .lead = 0.35f, .held = true},
    /* A flare burns on in the wall it hits, and its shooter may stand beside it, so it lights the shooter as it lights all. */
    [SHOT_FLARE] = {.strength = 3.0f, .size = 0.60f, .range = 9.0f, .flags = R_LIGHT_FLARE | R_LIGHT_SHADOW, .lead = 0.3f},
    /* Its reach is short, so a room keeps its colour behind the fire. */
    [SHOT_BLAST] = {.strength = 20.0f, .size = 0.60f, .range = 7.0f, .color = {1.00f, 0.55f, 0.22f}, .own_color = true,
                    .burst = true, .flags = R_LIGHT_ROCKET | R_LIGHT_SHADOW, .lead = 0.4f},
    [SHOT_COLORED_BURST] = {.strength = 20.0f, .size = 0.60f, .range = 14.0f, .burst = true,
                            .flags = R_LIGHT_ROCKET | R_LIGHT_SHADOW, .lead = 0.4f},
    [SHOT_GRENADE] = {.strength = 1.0f, .size = 0.40f, .range = 4.0f, .color = {1.00f, 0.55f, 0.22f}, .own_color = true,
                      .flags = R_LIGHT_ROCKET | R_LIGHT_SHADOW, .lead = 0.1f, .held = true},
    [SHOT_SPARK] = {.strength = 0.5f, .size = 0.10f, .range = 2.0f, .color = {1.00f, 0.90f, 0.76f}, .own_color = true,
                    .flags = R_LIGHT_SPARK, .lead = 0.1f},
    [SHOT_CARRIED_LAMP] = {.strength = 1.5f, .size = 0.45f, .range = 4.0f, .flags = R_LIGHT_WORLD}};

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
    {1017, SHOT_RAPID},         /* minigun */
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
    {1065, SHOT_RAPID},         /* flash of the weapon in the hand */
    {1066, SHOT_RAPID},         /* Mag 60, the flash of the burst */
    {1067, SHOT_RAPID},         /* assault rifle, the flash in the hand */
    {1068, SHOT_RAPID},         /* assault rifle, its second flash */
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
    {1221, SHOT_BOLT},          {1225, SHOT_GRENADE}, {1227, SHOT_RAPID},         {1229, SHOT_BOLT},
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

bool R_ShotIsBlast(unsigned type) { return R_ShotFor(type) == &k_rows[SHOT_BLAST]; }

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

void R_ShotPlace(const R_Shot *shot, const float at[3], const float toward[3], float out[3]) {
    float way[3], length = 0.0f;
    for (int k = 0; k < 3; ++k) {
        out[k] = at[k];
        way[k] = toward[k] - at[k];
        length += way[k] * way[k];
    }
    length = sqrtf(length);
    if (!isfinite(length) || length < 1.0e-3f)
        return;
    const float part = fminf(shot->lead * R_SHOT_METRE / length, 0.5f);
    for (int k = 0; k < 3; ++k)
        out[k] += way[k] * part;
}

bool R_ShotInHand(const R_Shot *shot, R_Shot *out) {
    static constexpr float TOWARD_EYE = 0.35f, REACH = 3.0f;
    if (!shot || shot->hand <= 0.0f)
        return false;
    *out = *shot;
    out->strength = shot->hand;
    out->range = REACH;
    out->lead = TOWARD_EYE;
    out->held = false;
    out->flags = (shot->flags & ~R_LIGHT_SHADOW) | R_LIGHT_VIEWMODEL;
    return true;
}

float R_ShotGlow(const R_Shot *shot, int frames) {
    static constexpr int FLASH_FRAMES = 5;
    return shot && frames <= FLASH_FRAMES ? shot->glow : 0.0f;
}

unsigned char R_ShotLift(unsigned char channel, float glow) {
    const float c = (float)channel;
    return (unsigned char)(c + fminf(fmaxf(glow, 0.0f), 1.0f) * c * (255.0f - c) / 255.0f + 0.5f);
}

float R_ShotFade(float alpha, float glow) { return alpha + (255.0f - alpha) * fminf(fmaxf(glow, 0.0f), 1.0f); }

bool R_ShotTracer(unsigned type) {
    switch (type) {
    case 1009: /* Mag 60 */
    case 1017: /* minigun */
    case 1073: /* Mag 60, the burst */
    case 1075: /* assault rifle */
    case 1079: /* assault rifle, scoped */
    case 1211: /* the same five fired by a bot */
    case 1212:
    case 1217:
    case 1218:
    case 1227:
        return true;
    default:
        return false;
    }
}

bool R_ShotStreak(const float from[3], const float to[3], const float eye[3], float half_width, float matrix[16]) {
    float way[3], look[3];
    for (int k = 0; k < 3; ++k) {
        way[k] = to[k] - from[k];
        look[k] = eye[k] - to[k];
    }
    const float step = sqrtf(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
    const float across[3] = {way[1] * look[2] - way[2] * look[1], way[2] * look[0] - way[0] * look[2],
                             way[0] * look[1] - way[1] * look[0]};
    const float side = sqrtf(across[0] * across[0] + across[1] * across[1] + across[2] * across[2]);
    const bool finite = isfinite(step) && isfinite(side);
    if (!finite || step < R_SHOT_TRACER_STEP)
        return false;
    const bool seen = side >= 1.0e-3f && half_width > 0.0f;
    if (!seen)
        return false;
    const float half = 0.5f * fminf(step, R_SHOT_TRACER_LENGTH);
    for (int k = 0; k < 16; ++k)
        matrix[k] = 0.0f;
    for (int k = 0; k < 3; ++k) {
        matrix[k] = across[k] / side * half_width;
        matrix[4 + k] = way[k] / step * half;
        matrix[12 + k] = to[k] - way[k] / step * half;
    }
    matrix[15] = 1.0f;
    return true;
}

void R_ShotLinear(const float shown[3], float linear[3]) {
    for (int k = 0; k < 3; ++k) {
        const float c = isfinite(shown[k]) ? fminf(fmaxf(shown[k], 0.0f), 1.0f) : 0.0f;
        linear[k] = c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f);
    }
}
