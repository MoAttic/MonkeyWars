/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file gore.c
 * @brief The levels of the gib setting, the throws of the parts and the splat of a bounce.
 */
#include "fighter/gore.h"

#include <math.h>

#include "motech/status.h"

enum { WEAPON_SHOTGUN = 4, WEAPON_FREEZE = 8, WEAPON_BORE = 18, EFFECT_BORE = 297 };
/* The share of the speed that goes along the hit for each part, so the chunks separate. */
static constexpr float STAGGER[GIB_PARTS] = {
    [GIB_TORSO] = 0.7f,     [GIB_HEAD] = 1.15f,     [GIB_LEFT_ARM] = 1.0f,
    [GIB_RIGHT_ARM] = 0.9f, [GIB_LEFT_LEG] = 0.55f, [GIB_RIGHT_LEG] = 0.45f};
static constexpr float SPREAD = 0.25f;     /* away from the torso */
static constexpr float SCATTER = 0.75f;    /* away from the torso, for the shotgun */
static constexpr float JITTER = 0.15f;     /* drawn on each axis */
static constexpr float LIFT = 0.25f;       /* upward */
static constexpr float SLASH_LIFT = 0.55f; /* upward, for a blade */
static constexpr float BLAST_LIFT = 0.5f;
static constexpr float HEAD_SPEED = 1.4f;
static constexpr float SHATTER_SPEED = 0.35f;
static constexpr float SPIN = 9.0f; /* radians in a second, at most on each axis */
static constexpr float SLASH_SPIN = 2.0f;

int Gore_Tier(int level, GoreTier *out) {
    static const GoreTier TIERS[GORE_LEVELS] = {
        [GORE_OFF] = {.stock = false},
        [GORE_ORIGINAL] = {.stock = true},
        [GORE_HIGH] = {.split = true,
                       .overkill = 0.5f,
                       .spray_seconds = 0.6f,
                       .spray_every = 3,
                       .throw_scale = 1.0f,
                       .mark_scale = 0.8f,
                       .smash_speed = 11.0f},
        [GORE_EXTREME] = {.split = true,
                          .overkill = 0.25f,
                          .spray_seconds = 0.8f,
                          .spray_every = 2,
                          .throw_scale = 1.25f,
                          .mark_scale = 1.4f,
                          .drip_scale = 0.6f,
                          .drip_every = 4,
                          .smash_speed = 8.5f},
    };
    if (out == nullptr || level < 0 || level >= GORE_LEVELS) {
        return MOTECH_ERR_INVALID;
    }
    *out = TIERS[level];
    return MOTECH_OK;
}

GoreReaction Gore_ReactionOf(uint32_t effect, int32_t weapon, bool swing, bool blast) {
    if (effect == EFFECT_BORE) {
        return GORE_HEAD_FIRST;
    }
    if (weapon == WEAPON_FREEZE) {
        return GORE_SHATTER;
    }
    if (blast) {
        return GORE_BLAST;
    }
    if (swing) {
        return GORE_SLASH;
    }
    if (weapon == WEAPON_SHOTGUN) {
        return GORE_SCATTER;
    }
    return GORE_ALONG;
}

bool Gore_Splits(const GoreTier *tier, GoreReaction reaction, float overkill_share) {
    if (!tier->split) {
        return false;
    }
    return reaction == GORE_BLAST || reaction == GORE_HEAD_FIRST || overkill_share >= tier->overkill;
}

static bool finite3(MoTechVec3 v) {
    return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}

static MoTechVec3 direction_of(MoTechVec3 v) {
    if (motech_vec3_length(v) > 0.0f) {
        return motech_vec3_normalize(v);
    }
    return (MoTechVec3){0.0f, 0.0f, 0.0f};
}

/* The velocity that the hit gives one part, before the jitter. apart points from the torso to the part. */
static MoTechVec3 push_of(const GoreBlow *blow, MoTechVec3 place, MoTechVec3 apart, size_t i) {
    const MoTechVec3 up = {0.0f, 1.0f, 0.0f};
    const MoTechVec3 along = direction_of(blow->direction);
    MoTechVec3 way = motech_vec3_add(motech_vec3_scale(along, STAGGER[i]), motech_vec3_scale(apart, SPREAD));
    float speed = blow->speed;
    switch (blow->reaction) {
    case GORE_ALONG:
        way = motech_vec3_add(way, motech_vec3_scale(up, LIFT));
        break;
    case GORE_SCATTER:
        way = motech_vec3_add(way, motech_vec3_scale(apart, SCATTER));
        break;
    case GORE_SLASH:
        way = motech_vec3_add(way, motech_vec3_scale(up, SLASH_LIFT));
        break;
    case GORE_BLAST:
        way = motech_vec3_add(direction_of(motech_vec3_sub(place, blow->origin)), motech_vec3_scale(up, BLAST_LIFT));
        break;
    case GORE_HEAD_FIRST:
        way = motech_vec3_add(up, motech_vec3_scale(along, LIFT));
        speed *= i == GIB_HEAD ? HEAD_SPEED : 0.0f;
        break;
    case GORE_SHATTER:
        way = motech_vec3_add(apart, motech_vec3_scale(up, LIFT));
        speed *= SHATTER_SPEED;
        break;
    }
    if (i == GIB_HEAD) {
        way = motech_vec3_add(way, motech_vec3_scale(up, LIFT));
    }
    return motech_vec3_scale(way, speed);
}

/* The half size of the body of a part: its box, but never below the least side of the template. */
static MoTechVec3 half_of(const GibBox *box, MoTechVec3 least) {
    return motech_vec3(fmaxf(box->half.x, least.x), fmaxf(box->half.y, least.y), fmaxf(box->half.z, least.z));
}

static float volume_of(const GibBox *box, MoTechVec3 least) {
    if (!box->drawn) {
        return 0.0f;
    }
    const MoTechVec3 half = half_of(box, least);
    return half.x * half.y * half.z;
}

static MoTechVec3 draw3(MoTechRng *rng) {
    const float x = motech_rng_centered_f32(rng);
    const float y = motech_rng_centered_f32(rng);
    const float z = motech_rng_centered_f32(rng);
    return motech_vec3(x, y, z);
}

static bool blow_valid(const GoreBlow *blow) {
    const bool known = blow->reaction >= GORE_ALONG && blow->reaction <= GORE_SHATTER;
    const bool placed = finite3(blow->direction) && finite3(blow->origin);
    const bool fast = isfinite(blow->speed) && blow->speed >= 0.0f;
    return known && placed && fast;
}

int Gore_Plan(const GoreBlow *blow, const GibBox boxes[GIB_PARTS], const MoTechBodyDesc *body, MoTechRng *rng,
              GoreThrows *out) {
    if (blow == nullptr || boxes == nullptr || body == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    if (rng == nullptr || out == nullptr || !blow_valid(blow)) {
        return MOTECH_ERR_INVALID;
    }
    float whole = 0.0f;
    for (size_t i = 0; i < GIB_PARTS; i++) {
        whole += volume_of(&boxes[i], body->size);
    }
    MoTechRng drawn = *rng;
    GoreThrows throws = {0};
    for (size_t i = 0; i < GIB_PARTS; i++) {
        /* Every part draws, so one part never shifts the draws of the next. */
        const MoTechVec3 jitter = draw3(&drawn);
        const MoTechVec3 turn = draw3(&drawn);
        if (!boxes[i].drawn) {
            continue;
        }
        MoTechBodyDesc own = *body;
        own.size = half_of(&boxes[i], body->size);
        own.position = boxes[i].center;
        own.rotation = boxes[i].rotation;
        own.mass = body->mass * volume_of(&boxes[i], body->size) / whole;
        const float spin = blow->reaction == GORE_SLASH ? SPIN * SLASH_SPIN : SPIN;
        own.spin = motech_vec3_add(body->spin, motech_vec3_scale(turn, spin));
        const int status = motech_body_validate(&own);
        if (status != MOTECH_OK) {
            return status;
        }
        const MoTechVec3 apart = direction_of(motech_vec3_sub(boxes[i].center, boxes[GIB_TORSO].center));
        const MoTechVec3 push = motech_vec3_add(push_of(blow, boxes[i].center, apart, i),
                                                motech_vec3_scale(jitter, JITTER * blow->speed));
        throws.list[throws.count] = (MoTechDebrisThrow){.body = own, .impulse = motech_vec3_scale(push, own.mass)};
        throws.part[throws.count++] = (uint8_t)i;
    }
    *rng = drawn;
    *out = throws;
    return MOTECH_OK;
}

int Gore_Splat(const MoTechCharacterWorld *world, const GoreBounce *bounce, MoTechRayHit *out) {
    if (world == nullptr || bounce == nullptr || out == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    const bool moved = finite3(bounce->before) && finite3(bounce->after);
    if (!moved || !finite3(bounce->position) || !(bounce->reach > 0.0f)) {
        return MOTECH_ERR_INVALID;
    }
    MoTechVec3 change = motech_vec3_sub(bounce->after, bounce->before);
    change.y += bounce->fall;
    if (!(motech_vec3_length(change) > bounce->min_speed)) {
        return 0;
    }
    const MoTechRay ray = {.origin = bounce->position,
                           .direction = motech_vec3_scale(motech_vec3_normalize(change), -1.0f),
                           .max_distance = bounce->reach,
                           .mask = bounce->mask};
    return world->api->raycast(world->world, &ray, out);
}

int Gore_Impact(const MoTechCharacterWorld *world, const GoreBounce *bounce, MoTechRayHit *out, float *speed) {
    if (speed == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    const int found = Gore_Splat(world, bounce, out);
    if (found != 1) {
        return found;
    }
    const float into = -motech_vec3_dot(bounce->before, out->normal);
    if (!(into > 0.0f)) {
        return 0;
    }
    *speed = into;
    return 1;
}

bool Gore_Smashes(const GoreTier *tier, float speed) {
    return tier->split && speed >= tier->smash_speed;
}

int Gore_Drip(const MoTechCharacterWorld *world, const GoreDrop *drop, MoTechRayHit *out) {
    if (world == nullptr || drop == nullptr || out == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    if (!finite3(drop->position) || !(drop->reach > 0.0f)) {
        return MOTECH_ERR_INVALID;
    }
    const MoTechRay ray = {.origin = drop->position,
                           .direction = {0.0f, -1.0f, 0.0f},
                           .max_distance = drop->reach,
                           .mask = drop->mask};
    return world->api->raycast(world->world, &ray, out);
}

bool Gore_Drips(const GoreTier *tier, uint32_t puff) {
    return tier->drip_every != 0 && puff % tier->drip_every == tier->drip_every - 1;
}
