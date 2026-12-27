/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_smoke.h"
#include "qcommon/com_curves.h"

#include <math.h>

#include "r_rig.h"

static constexpr float UNITS = (float)R_RIG_UNITS_PER_METRE;
static constexpr float TURN = 6.2831853f;
static constexpr float SWELL_SECONDS = 0.3f;
static constexpr float PEAK_ALPHA = 0.58f;
static constexpr float SHORTEST_END = 2.5f, LONGEST_END = 4.0f; /* when the last of a puff is gone */
static constexpr float PUFF_STAGGER = 0.08f;
static constexpr float RISE_METRES = 1.4f;
static constexpr float FIRST_RADIUS_METRES = 0.35f, GROWTH_METRES = 0.85f, SPREAD_METRES = 0.45f;
static constexpr float SAME_BLAST_METRES = 1.0f, SAME_BLAST_SECONDS = 0.3f;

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
    for (int i = 0; i < R_SMOKE_PUFFS; ++i) {
        Puff *puff = &room->puffs[i];
        const float around = random_unit() * TURN, away = random_unit() * SPREAD_METRES * UNITS * scale;
        const float end = SHORTEST_END + random_unit() * (LONGEST_END - SHORTEST_END);
        puff->offset[0] = cosf(around) * away;
        puff->offset[1] = random_unit() * SPREAD_METRES * UNITS * scale * 0.5f;
        puff->offset[2] = sinf(around) * away;
        puff->delay = (float)i * PUFF_STAGGER;
        puff->life = end - puff->delay;
        puff->turn = random_unit() * TURN;
        puff->spin = (random_unit() - 0.5f) * 0.6f;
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
    return PEAK_ALPHA * Com_Smoothstep(in) * Com_Smoothstep(left);
}

size_t R_Smoke_Puffs(R_SmokePuff *out, size_t capacity) {
    size_t count = 0;
    if (!out)
        return 0;
    for (int i = 0; i < R_SMOKE_PLUMES; ++i) {
        const Plume *plume = &s_plumes[i];
        for (int p = 0; plume->live && p < R_SMOKE_PUFFS && count < capacity; ++p) {
            const Puff *puff = &plume->puffs[p];
            const float age = plume->age - puff->delay;
            const float alpha = R_Smoke_Alpha(age, puff->life);
            if (alpha <= 0.0f)
                continue;
            const float share = age / puff->life;
            /* Fast at first, slowing as it goes. */
            const float eased = share * (2.0f - share);
            R_SmokePuff *shown = &out[count++];
            *shown = (R_SmokePuff){.radius = (FIRST_RADIUS_METRES + GROWTH_METRES * eased) * UNITS * plume->scale,
                                   .alpha = alpha,
                                   .turn = puff->turn + puff->spin * age};
            for (int k = 0; k < 3; ++k)
                shown->position[k] = plume->origin[k] + puff->offset[k];
            shown->position[1] += RISE_METRES * UNITS * plume->scale * eased;
        }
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

const uint8_t *R_Smoke_Mask(void) {
    static uint8_t mask[R_SMOKE_MASK_SIZE * R_SMOKE_MASK_SIZE];
    static bool made;
    if (made)
        return mask;
    for (int row = 0; row < R_SMOKE_MASK_SIZE; ++row) {
        for (int column = 0; column < R_SMOKE_MASK_SIZE; ++column) {
            const float x = ((float)column + 0.5f) / (float)R_SMOKE_MASK_SIZE * 2.0f - 1.0f;
            const float y = ((float)row + 0.5f) / (float)R_SMOKE_MASK_SIZE * 2.0f - 1.0f;
            const float inside = fmaxf(1.0f - (x * x + y * y), 0.0f);
            const float billow = 0.75f + 0.15f * sinf(7.0f * x + 3.0f * sinf(5.0f * y)) +
                                 0.10f * sinf(11.0f * y + 2.0f * sinf(9.0f * x));
            const bool border = !row || !column || row == R_SMOKE_MASK_SIZE - 1 || column == R_SMOKE_MASK_SIZE - 1;
            mask[row * R_SMOKE_MASK_SIZE + column] = border ? 0 : (uint8_t)(255.0f * inside * inside * billow);
        }
    }
    made = true;
    return mask;
}
