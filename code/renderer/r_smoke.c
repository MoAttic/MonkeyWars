/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_smoke.h"
#include "qcommon/com_curves.h"

#include <assert.h>
#include <math.h>

#include "r_rig.h"

static constexpr float UNITS = (float)R_RIG_UNITS_PER_METRE;
static constexpr float TURN = 6.2831853f;
static constexpr float SWELL_SECONDS = 0.4f;
static constexpr float PEAK_ALPHA = 0.72f;
static constexpr float SHORTEST_END = 2.5f, LONGEST_END = 4.0f; /* when the last of a puff is gone */
static constexpr float PUFF_STAGGER = 0.06f;
/* The fire of a small blast on the cartridge ends 3.2 metres from its middle to the edge of its picture, and the picture
 * fills six tenths of that. The puffs reach farther, so the smoke is wider than the fire it follows. */
static constexpr float FIRST_RADIUS_METRES = 0.8f, GROWTH_METRES = 1.6f, SPREAD_METRES = 1.15f;
static constexpr float RISE_METRES = 0.8f, LIFT_METRES = 0.5f;
/* A puff stands this share of its radius above its place, so the floor cuts little of it. */
static constexpr float FOOT_SHARE = 0.4f;
static constexpr float GOLDEN_TURN = 0.381966f; /* of a whole turn, from one puff to the next */
static constexpr float SAME_BLAST_METRES = 1.0f, SAME_BLAST_SECONDS = 0.3f;
static constexpr float OFF_WALL_METRES = 0.4f; /* as the cartridge stands its blasts off the surface */
static constexpr float HOLD = 1.4f;            /* above 1 a puff keeps its full alpha for the first part of its life */
static constexpr float NEAR_GONE_METRES = 0.4f, NEAR_FULL_METRES = 1.8f;
static constexpr float COOL_SECONDS = 0.7f, SOOT_SECONDS = 2.4f;

/* The two colours of a plume at a time of its life. */
typedef struct Tint {
    float light[3], dark[3];
} Tint;
static const Tint FIRE = {{1.0f, 0.80f, 0.52f}, {0.62f, 0.27f, 0.09f}};
static const Tint GREY = {{0.78f, 0.75f, 0.70f}, {0.20f, 0.185f, 0.17f}};
static const Tint SOOT = {{0.50f, 0.48f, 0.46f}, {0.08f, 0.077f, 0.073f}};

typedef struct Puff {
    float offset[3];
    float delay, life, turn, spin;
} Puff;

typedef struct Plume {
    float origin[3];
    float scale, age, end;
    Puff puffs[R_SMOKE_PUFFS];
    bool live;
} Plume;

static Plume s_plumes[R_SMOKE_PLUMES];
static uint32_t s_random = 0x6C078965u;

static float random_unit(void) {
    s_random ^= s_random << 13u;
    s_random ^= s_random >> 17u;
    s_random ^= s_random << 5u;
    return (float)(s_random >> 8u) / 16777216.0f;
}

void R_Smoke_Reset(void) {
    for (int i = 0; i < R_SMOKE_PLUMES; ++i)
        s_plumes[i].live = false;
    s_random = 0x6C078965u;
}

float R_Smoke_BlastScale(unsigned type) {
    switch (type) {
    case 100:  /* a fighter blows up */
    case 1001: /* the fireball, which starts 1002 */
    case 1002:
        return 1.2f;
    case 1016: /* a grenade */
        return 1.5f;
    case 1006: /* a rocket */
    case 1070: /* a flare */
    case 1072: /* a mine */
    case 1206: /* a rocket of a match */
        return 1.8f;
    default:
        return 0.0f;
    }
}

bool R_Smoke_Spawn(const float position[3], float scale) {
    if (!position || !isfinite(position[0]) || !isfinite(position[1]) || !isfinite(position[2]) || !isfinite(scale) ||
        !(scale > 0.0f))
        return false;
    Plume *room = nullptr;
    for (int i = 0; i < R_SMOKE_PLUMES; ++i) {
        Plume *plume = &s_plumes[i];
        if (!plume->live) {
            room = room ? room : plume;
            continue;
        }
        const float dx = position[0] - plume->origin[0], dy = position[1] - plume->origin[1],
                    dz = position[2] - plume->origin[2];
        if (plume->age < SAME_BLAST_SECONDS && sqrtf(dx * dx + dy * dy + dz * dz) < SAME_BLAST_METRES * UNITS)
            return false;
    }
    if (!room)
        return false;
    *room = (Plume){.origin = {position[0], position[1], position[2]}, .scale = scale, .live = true};
    const float first_turn = random_unit();
    for (int i = 0; i < R_SMOKE_PUFFS; ++i) {
        Puff *puff = &room->puffs[i];
        /* A spiral from the middle out leaves no gap and no two puffs on one place. */
        const float around = (first_turn + (float)i * GOLDEN_TURN + 0.2f * random_unit()) * TURN;
        const float away = sqrtf(((float)i + random_unit()) / (float)R_SMOKE_PUFFS) * SPREAD_METRES * UNITS * scale;
        const float end = SHORTEST_END + random_unit() * (LONGEST_END - SHORTEST_END);
        puff->offset[0] = cosf(around) * away;
        puff->offset[1] = random_unit() * LIFT_METRES * UNITS * scale;
        puff->offset[2] = sinf(around) * away;
        puff->delay = (float)i * PUFF_STAGGER;
        puff->life = end - puff->delay;
        puff->turn = random_unit() * TURN;
        puff->spin = (random_unit() - 0.5f) * 0.5f;
        room->end = fmaxf(room->end, end);
    }
    return true;
}

void R_Smoke_Advance(float seconds) {
    if (!(seconds > 0.0f))
        return;
    for (int i = 0; i < R_SMOKE_PLUMES; ++i) {
        Plume *plume = &s_plumes[i];
        if (!plume->live)
            continue;
        plume->age += seconds;
        if (plume->age >= plume->end)
            plume->live = false;
    }
}

float R_Smoke_Alpha(float age, float life) {
    if (!(age > 0.0f) || !(age < life))
        return 0.0f;
    const float in = fminf(age / SWELL_SECONDS, 1.0f);
    const float left = 1.0f - age / life;
    /* Each factor eases both ways: the plume still reads at half its life and leaves with no step. */
    return PEAK_ALPHA * Com_Smoothstep(in) * Com_Smoothstep(fminf(left * HOLD, 1.0f));
}

/* From 0 to 1 while a value goes from one place to another. */
static float ramp(float value, float from, float to) {
    return Com_Smoothstep(fminf(fmaxf((value - from) / (to - from), 0.0f), 1.0f));
}

float R_Smoke_NearShare(float depth) { return ramp(depth, NEAR_GONE_METRES * UNITS, NEAR_FULL_METRES * UNITS); }

float R_Smoke_Pull(float depth, float blast_depth) { return fmaxf(depth - (blast_depth - OFF_WALL_METRES * UNITS), 0.0f); }

static float between(float from, float to, float share) { return from + (to - from) * share; }

/* Fire cools to grey and grey darkens to soot. */
static void tint_at(float age, float light[3], float dark[3]) {
    const float cool = ramp(age, 0.0f, COOL_SECONDS), soot = ramp(age, COOL_SECONDS, COOL_SECONDS + SOOT_SECONDS);
    for (int k = 0; k < 3; ++k) {
        light[k] = between(between(FIRE.light[k], GREY.light[k], cool), SOOT.light[k], soot);
        dark[k] = between(between(FIRE.dark[k], GREY.dark[k], cool), SOOT.dark[k], soot);
    }
}

/* Places a puff of a plume. False for one that does not show. */
static bool puff_at(const Plume *plume, const Puff *puff, R_SmokePuff *out) {
    const float age = plume->age - puff->delay;
    const float alpha = R_Smoke_Alpha(age, puff->life);
    if (!(alpha > 0.0f))
        return false;
    /* Fast at first, slowing as it goes. */
    const float left = 1.0f - age / puff->life, eased = 1.0f - left * left * left;
    const float radius = (FIRST_RADIUS_METRES + GROWTH_METRES * eased) * UNITS * plume->scale;
    *out = (R_SmokePuff){.radius = radius, .alpha = alpha, .turn = puff->turn + puff->spin * age};
    for (int k = 0; k < 3; ++k)
        out->position[k] = plume->origin[k] + puff->offset[k];
    out->position[1] += radius * FOOT_SHARE + RISE_METRES * UNITS * plume->scale * eased;
    return true;
}

size_t R_Smoke_Clouds(R_SmokeCloud *out, size_t capacity) {
    size_t count = 0;
    if (!out)
        return 0;
    for (int i = 0; i < R_SMOKE_PLUMES && count < capacity; ++i) {
        const Plume *plume = &s_plumes[i];
        if (!plume->live)
            continue;
        R_SmokeCloud *cloud = &out[count];
        *cloud = (R_SmokeCloud){.origin = {plume->origin[0], plume->origin[1], plume->origin[2]}};
        for (int p = 0; p < R_SMOKE_PUFFS; ++p)
            cloud->puff_count += puff_at(plume, &plume->puffs[p], &cloud->puffs[cloud->puff_count]) ? 1u : 0u;
        if (!cloud->puff_count)
            continue;
        tint_at(plume->age, cloud->light, cloud->dark);
        ++count;
    }
    return count;
}

void R_Smoke_Corners(const R_SmokePuff *puff, const float right[3], const float up[3], float corners[4][3]) {
    const float c = cosf(puff->turn) * puff->radius, s = sinf(puff->turn) * puff->radius;
    static constexpr float SIDE[4][2] = {{-1, 1}, {1, 1}, {1, -1}, {-1, -1}};
    for (int i = 0; i < 4; ++i) {
        const float x = SIDE[i][0] * c - SIDE[i][1] * s, y = SIDE[i][0] * s + SIDE[i][1] * c;
        for (int k = 0; k < 3; ++k)
            corners[i][k] = puff->position[k] + right[k] * x + up[k] * y;
    }
}

/* A cloud of round lumps, each brightest in its middle, as the smoke of the cartridge is drawn. */
static float billow_at(float x, float y) {
    /* The middle and the radius of each lump. None reaches the border. */
    static constexpr float LUMPS[][3] = {{0.00f, 0.02f, 0.60f},  {0.34f, -0.24f, 0.42f}, {-0.30f, -0.34f, 0.44f},
                                         {-0.46f, 0.10f, 0.40f}, {0.44f, 0.20f, 0.40f},  {0.08f, 0.48f, 0.42f},
                                         {-0.30f, 0.44f, 0.36f}, {0.10f, -0.56f, 0.36f}, {-0.10f, -0.12f, 0.34f}};
    float clear = 1.0f;
    for (size_t i = 0; i < sizeof LUMPS / sizeof LUMPS[0]; ++i) {
        const float dx = x - LUMPS[i][0], dy = y - LUMPS[i][1], reach = LUMPS[i][2];
        const float height = fmaxf(1.0f - (dx * dx + dy * dy) / (reach * reach), 0.0f);
        clear *= 1.0f - 0.75f * height * sqrtf(height);
    }
    const float grain = 0.86f + 0.14f * sinf(9.0f * x + 2.0f * sinf(7.0f * y)) * sinf(8.0f * y + 2.0f * sinf(6.0f * x));
    return (1.0f - clear) * grain;
}

static float stroke_at(float x, float y) {
    const float inside = fmaxf(1.0f - (x * x + y * y), 0.0f);
    const float billow = 0.75f + 0.15f * sinf(7.0f * x + 3.0f * sinf(5.0f * y)) + 0.10f * sinf(11.0f * y + 2.0f * sinf(9.0f * x));
    return inside * inside * billow;
}

const uint8_t *R_Smoke_Mask(R_SmokeMask kind) {
    static uint8_t masks[R_SMOKE_MASKS][R_SMOKE_MASK_SIZE * R_SMOKE_MASK_SIZE];
    static bool made;
    assert((unsigned)kind < R_SMOKE_MASKS);
    if (!made) {
        /* The outer texels stay 0. */
        for (int row = 1; row < R_SMOKE_MASK_SIZE - 1; ++row) {
            for (int column = 1; column < R_SMOKE_MASK_SIZE - 1; ++column) {
                const float x = ((float)column + 0.5f) / (float)R_SMOKE_MASK_SIZE * 2.0f - 1.0f;
                const float y = ((float)row + 0.5f) / (float)R_SMOKE_MASK_SIZE * 2.0f - 1.0f;
                const int at = row * R_SMOKE_MASK_SIZE + column;
                masks[R_SMOKE_MASK_BILLOW][at] = (uint8_t)(255.0f * billow_at(x, y));
                masks[R_SMOKE_MASK_STROKE][at] = (uint8_t)(255.0f * stroke_at(x, y));
            }
        }
        made = true;
    }
    return masks[kind];
}
