/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What a pack weapon fires: hits at once, projectiles in flight, splashes, and the lines, models and lights they show.
 */
#include <math.h>
#include <string.h>

#include "COMMON/COLLISION_PROFILES.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "FX/FX_LINE.H"
#include "PORT/FIGHTER_FALLEN.H"
#include "PORT/PACK_ARMS.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "SYSTEM/EVENTS_APPLYDAMAGEEVENT.H"
#include "pack_arms.h"
#include "renderer/r_lights.h"
#include "renderer/r_smoke.h"
#include "qcommon/com_opaque.h"

extern CCollisionInfo2_t g_particleCollisionProbeResult;
extern s32 CCollision_SweepPoint(void *actor, CVector3 from, CVector3 to, void *profile);
extern s32 Gobjinst_FindNearestBoneBounds(void *actor, CVector3 place, struct Shield *out);
extern f32 Gobjinst_GetActorHeight(void *actor);
extern f32 Gobjinst_GetActorRadius(void *actor);
extern s32 Events_CanDamageActor(LevelActor *victim, LevelActor *damager);
extern void Events_ApplyDamageEvent(LevelActor *victim, LevelActor *damager, s32 kind, CVector3 place, Shared_DamageParameters params,
                                    s32 falloff, s32 knockback, s32 flags);
extern void GraphU64_PackFixedMatrix(float *source, void *record);
extern s32 Graphu64_NextRandom(void);
extern void Scene_SampleWorldLighting(Shared_World *world, CVector3 *position, Shared_ParticleLighting *out);

enum {
    SHOTS = 256, EFFECTS = 256, LINES = 128, TRAIL_PLACES = 12,
    KIND_ACTOR = 1,
    FLAG_PLAYER = 0x300000, /* a body or a weapon actor of a player */
    HIT_DIRECT = 0x80, HIT_BLAST = 0x200, /* of a damage event */
    BLOWS_MOST = 8
};
static constexpr u32 SHARES = 0x8000;
static constexpr float HEALTH_UNITS = 256.0f; /* the game counts health in 256ths of a point */
static constexpr float BLOW_MOST = 255.0f;    /* points one damage event holds */
static constexpr float HOMING_COSINE = 0.866f; /* a homing shot takes a target within 30 degrees of its way */
static constexpr float HOMING_REACH = 60.0f;   /* metres */
static constexpr float CATCH_REACH = 1.5f;     /* metres from its owner at which a boomerang is caught */

/** A projectile in flight. */
typedef struct Shot {
    SharedPlayer *owner;
    Arm *arm;
    const SharedPlayer *target;
    uint32_t mode;
    float power;
    float trail_age;
    uint32_t trail_count;
    Shared_ParticleLighting light;
    ArmsFlight flight;
    uint32_t record[16];
    CVector3 trail[TRAIL_PLACES]; /* the newest first */
    bool live;
    bool placed;  /* record and light are of a step */
    bool returns; /* a boomerang on its way back */
} Shot;

/** A model or a light that shows for a while. */
typedef struct Effect {
    uint32_t key; /* 0 for a light alone */
    CVector3 place;
    float scale, seconds, left;
    Pack_WeaponLight light; /* radius 0 for none */
    uint32_t light_kind;
    bool placed;
    uint32_t record[16];
} Effect;

typedef struct Line {
    CVector3 from, to;
    Pack_WeaponLine look;
    float left;
} Line;

static Shot s_shots[SHOTS];
static Effect s_effects[EFFECTS];
static Line s_lines[LINES];
static uint32_t s_next_shot, s_next_effect, s_next_line;

/**
 * Draws a share.
 * @return From 0 to 1, one of the simulation's own random numbers.
 */
static float share(void) {
    return (float)((u32)Graphu64_NextRandom() & (SHARES - 1)) / (float)SHARES;
}

/**
 * Shows an effect model and a light at a place.
 * @param arm The weapon.
 * @param part The part of the effect model.
 * @param look The model's size and time.
 * @param light The light.
 * @param kind The kind of the light, an R_LIGHT flag.
 * @param place Where.
 */
static void show(Arm *arm, ArmsPart part, const Pack_WeaponFx *look, const Pack_WeaponLight *light, uint32_t kind, CVector3 place) {
    if (look->seconds > 0.0f) {
        Effect *effect = &s_effects[s_next_effect++ % EFFECTS];
        *effect = (Effect){.key = Arms_Model(arm, part), .place = place, .scale = look->scale, .seconds = look->seconds, .left = look->seconds};
    }
    if (light->radius > 0.0f) {
        Effect *effect = &s_effects[s_next_effect++ % EFFECTS];
        *effect = (Effect){.place = place, .seconds = light->seconds, .left = light->seconds, .light = *light, .light_kind = kind};
    }
}

/**
 * Finds the body a sweep hit.
 * @param hit The actor of the hit, which may be the weapon in the hands of a player.
 * @return The actor that takes the damage, NULL for a wall.
 */
static LevelActor *victim_of(LevelActor *hit) {
    if (hit == NULL || hit->kind != KIND_ACTOR)
        return NULL;
    return ((u32)hit->flags & (u32)FLAG_PLAYER) != 0 ? &((SharedPlayer *)hit->behavior.animation)->actor : hit;
}

/**
 * Gives a body its damage in as many events as it needs.
 * @param victim The body.
 * @param owner Who fired.
 * @param place Where it was hit.
 * @param points Health points.
 * @param radius Metres of the hit.
 * @param flags HIT_DIRECT or HIT_BLAST.
 */
static void hurt(LevelActor *victim, SharedPlayer *owner, CVector3 place, float points, float radius, s32 flags) {
    for (int blow = 0; blow < BLOWS_MOST; ++blow) {
        const float left = points - (float)blow * BLOW_MOST;
        if (!(left > 0.0f))
            return;
        const Shared_DamageParameters params = {.radius = (u16)(fminf(radius * LEVEL_UNITS_PER_METRE, UINT16_MAX)),
                                                .damage = (u16)(fminf(left, BLOW_MOST) * HEALTH_UNITS)};
        Events_ApplyDamageEvent(victim, &owner->actor, 0, place, params, 0, 0, flags);
    }
}

/**
 * Hits a body directly. The game scales a direct hit by the box of the bone it meets, over 1 on a head and under 1 on a limb.
 * The factors of the mode stand in place of that scale.
 * @param victim The body.
 * @param owner Who fired.
 * @param mode The mode.
 * @param place Where it was hit.
 * @param points Health points of a hit on the trunk.
 */
static void strike(LevelActor *victim, SharedPlayer *owner, const Pack_WeaponMode *mode, CVector3 place, float points) {
    struct Shield box;
    const float bone = Gobjinst_FindNearestBoneBounds(victim, place, &box) != 0 && box.factor > 0.0f ? box.factor : 1.0f;
    float factor = 1.0f;
    if (bone > 1.0f)
        factor = mode->head;
    else if (bone < 1.0f)
        factor = mode->limb;
    hurt(victim, owner, place, points * factor / bone, 0.0f, HIT_DIRECT);
}

/**
 * Measures how far a place is from the upright middle line of a body, less its radius.
 * @param body The body.
 * @param place The place.
 * @return World units, 0 inside the body.
 */
static float gap(LevelActor *body, CVector3 place) {
    const float low = body->position0.y + body->eyeHeight, high = low + Gobjinst_GetActorHeight(body);
    const float up = place.y - fmaxf(low, fminf(high, place.y));
    const float x = place.x - body->position0.x, z = place.z - body->position0.z;
    return fmaxf(sqrtf(x * x + up * up + z * z) - Gobjinst_GetActorRadius(body), 0.0f);
}

/**
 * Hurts a body that a splash reaches with nothing solid between.
 * @param body The body.
 * @param owner Who fired.
 * @param mode The mode.
 * @param place The middle of the splash.
 * @param power The share of the damage.
 */
static void splash_body(LevelActor *body, SharedPlayer *owner, const Pack_WeaponMode *mode, CVector3 place, float power) {
    const float points = power * Arms_Splash(mode, gap(body, place) / LEVEL_UNITS_PER_METRE);
    if (points <= 0.0f || Events_CanDamageActor(body, &owner->actor) == 0)
        return;
    const CVector3 middle = {body->position0.x, body->position0.y + body->eyeHeight + 0.5f * Gobjinst_GetActorHeight(body), body->position0.z};
    if (CCollision_SweepPoint(owner, place, middle, &g_particleCollisionProbeResult) != 0 &&
        victim_of(g_collisionCurrentActor->actor) == NULL)
        return;
    hurt(body, owner, place, points, mode->splash_radius, HIT_BLAST);
}

static R_SmokeStyle smoke_style_of(Pack_SmokeStyle style) {
    if (style == PACK_SMOKE_BLAST)
        return R_SMOKE_STYLE_BLAST;
    if (style == PACK_SMOKE_WISP)
        return R_SMOKE_STYLE_WISP;
    if (style == PACK_SMOKE_DUST)
        return R_SMOKE_STYLE_DUST;
    return R_SMOKE_STYLE_VAPOR;
}

static void fill_smoke_profile(R_SmokeStyle style, float scale, float alpha, float life, const float light_rgb[3],
                               const float dark_rgb[3], R_SmokeProfile *out) {
    const bool blast = style == R_SMOKE_STYLE_BLAST;
    const uint32_t puffs = blast ? 5u : 2u;
    const float swell_cap = blast ? 0.35f : 0.12f;
    const float spread = blast ? 0.95f : 0.18f;
    const float rise = blast ? 0.65f : 0.30f;
    const float dedup_metres = blast ? 0.90f : 0.30f;
    const float dedup_seconds = blast ? 0.25f : 0.08f;
    *out = (R_SmokeProfile){.style = style,
                            .puffs = puffs,
                            .scale = scale,
                            .alpha = alpha,
                            .life_min = fmaxf(0.05f, life * 0.72f),
                            .life_max = life,
                            .swell = fminf(life * 0.22f, swell_cap),
                            .spread = spread,
                            .rise = rise,
                            .cool_seconds = life * 0.25f,
                            .settle_seconds = life * 0.55f,
                            .dedup_metres = dedup_metres,
                            .dedup_seconds = dedup_seconds};
    for (int k = 0; k < 3; ++k) {
        const float mid = 0.76f * 0.55f + light_rgb[k] * 0.45f;
        const float end = blast ? 0.50f : 0.72f * 0.70f + light_rgb[k] * 0.30f;
        const float mid_d = 0.30f * 0.55f + dark_rgb[k] * 0.45f;
        const float end_d = blast ? 0.10f : 0.28f * 0.70f + dark_rgb[k] * 0.30f;
        out->start_light[k] = light_rgb[k];
        out->start_dark[k] = dark_rgb[k];
        out->mid_light[k] = mid;
        out->mid_dark[k] = mid_d;
        out->end_light[k] = end;
        out->end_dark[k] = end_d;
    }
}

static bool build_authored_smoke(const Pack_WeaponSmoke *custom, R_SmokeProfile *out) {
    if (custom->style == PACK_SMOKE_NONE)
        return false;
    float dark[3];
    for (int k = 0; k < 3; ++k)
        dark[k] = custom->has_dark_color ? custom->dark_color[k] : custom->color[k] * 0.35f;
    fill_smoke_profile(smoke_style_of(custom->style), custom->scale, custom->alpha, custom->life, custom->color, dark, out);
    if (custom->puffs > 0u)
        out->puffs = custom->puffs;
    if (custom->has_spread)
        out->spread = custom->spread;
    if (custom->has_rise)
        out->rise = custom->rise;
    return true;
}

static void emit_muzzle_smoke(const Pack_WeaponSpec *spec, const Pack_WeaponMode *mode, CVector3 place) {
    R_SmokeProfile profile;
    if (mode->muzzle_smoke.style != PACK_SMOKE_UNSET) {
        if (build_authored_smoke(&mode->muzzle_smoke, &profile))
            R_Smoke_SpawnProfile(&place.x, &profile);
        return;
    }
    if (spec->suppressed || mode->kind == PACK_FIRE_MELEE)
        return;
    const bool is_projectile = mode->kind == PACK_FIRE_PROJECTILE || mode->kind == PACK_FIRE_HOMING;
    if (mode->kind == PACK_FIRE_BEAM) {
        const float dark[3] = {mode->beam.color[0] * 0.35f, mode->beam.color[1] * 0.35f, mode->beam.color[2] * 0.35f};
        fill_smoke_profile(R_SMOKE_STYLE_VAPOR, 0.26f, 0.32f, 0.65f, mode->beam.color, dark, &profile);
    } else if (mode->kind == PACK_FIRE_EXPLOSIVE || mode->splash_radius > 0.0f) {
        const float light_rgb[3] = {1.00f, 0.84f, 0.60f}, dark_rgb[3] = {0.52f, 0.36f, 0.22f};
        fill_smoke_profile(R_SMOKE_STYLE_WISP, 0.38f, 0.38f, 0.90f, light_rgb, dark_rgb, &profile);
    } else if (is_projectile && mode->projectile.light.radius > 0.0f) {
        const float *c = mode->projectile.light.color;
        const float dark[3] = {c[0] * 0.35f, c[1] * 0.35f, c[2] * 0.35f};
        fill_smoke_profile(R_SMOKE_STYLE_VAPOR, 0.26f, 0.30f, 0.65f, c, dark, &profile);
    } else {
        const float light_rgb[3] = {0.98f, 0.93f, 0.82f}, dark_rgb[3] = {0.46f, 0.43f, 0.38f};
        fill_smoke_profile(R_SMOKE_STYLE_WISP, 0.22f, 0.28f, 0.60f, light_rgb, dark_rgb, &profile);
    }
    R_Smoke_SpawnProfile(&place.x, &profile);
}

static void emit_impact_smoke(const Pack_WeaponMode *mode, CVector3 place) {
    R_SmokeProfile profile;
    if (mode->impact_smoke.style != PACK_SMOKE_UNSET) {
        if (build_authored_smoke(&mode->impact_smoke, &profile))
            R_Smoke_SpawnProfile(&place.x, &profile);
        return;
    }
    if (mode->kind == PACK_FIRE_EXPLOSIVE || mode->splash_radius > 0.0f) {
        const float scale = fminf(fmaxf(mode->splash_radius * 0.32f, 0.85f), 2.0f);
        const float light_rgb[3] = {1.00f, 0.80f, 0.50f}, dark_rgb[3] = {0.60f, 0.28f, 0.10f};
        fill_smoke_profile(R_SMOKE_STYLE_BLAST, scale, 0.66f, 3.0f, light_rgb, dark_rgb, &profile);
    } else if (mode->kind == PACK_FIRE_BEAM) {
        const float dark[3] = {mode->beam.color[0] * 0.35f, mode->beam.color[1] * 0.35f, mode->beam.color[2] * 0.35f};
        fill_smoke_profile(R_SMOKE_STYLE_VAPOR, 0.28f, 0.34f, 0.65f, mode->beam.color, dark, &profile);
    } else {
        const float light_rgb[3] = {0.92f, 0.86f, 0.74f}, dark_rgb[3] = {0.46f, 0.41f, 0.34f};
        fill_smoke_profile(R_SMOKE_STYLE_DUST, 0.24f, 0.36f, 0.65f, light_rgb, dark_rgb, &profile);
    }
    R_Smoke_SpawnProfile(&place.x, &profile);
}

/**
 * Ends a shot at a place: its splash, its effect, its light and its sound.
 * @param owner Who fired.
 * @param arm The weapon.
 * @param m The mode.
 * @param place Where.
 * @param power The share of the damage.
 */
static void burst(SharedPlayer *owner, Arm *arm, uint32_t m, CVector3 place, float power) {
    const Pack_WeaponMode *mode = &arm->spec->modes[m];
    show(arm, m == 0 ? ARMS_PART_IMPACT : ARMS_PART_IMPACT_ALT, &mode->impact_fx, &mode->impact_light, R_LIGHT_SPARK, place);
    emit_impact_smoke(mode, place);
    (void)Arms_Cue(arm, mode->splash_radius > 0.0f ? "explode" : "impact", place);
    if (!(mode->splash_radius > 0.0f))
        return;
    static LevelActor splash; /* nobody, so bodies take it as a blast of its damage */
    Fighter_PushFallen(&(FighterHit){&splash, place, power * Arms_Splash(mode, 0.0f),
                                     mode->splash_radius * LEVEL_UNITS_PER_METRE, true});
    for (SharedPlayer *player = g_transientPlayerList; player != NULL; player = player->next) {
        if (player->health > 0)
            splash_body(&player->actor, owner, mode, place, power);
    }
    for (s32 i = 0; i < g_world.registeredCount; ++i) {
        LevelActor *actor = g_world.registered[i];
        if (actor->behavior.hit != NULL)
            splash_body(actor, owner, mode, place, power);
    }
}

/**
 * Finds the eye and the way of a player.
 * @param player The player.
 * @param eye Receives the eye.
 * @return The way it looks, of unit length.
 */
static MoTechVec3 way_of(SharedPlayer *player, CVector3 *eye) {
    float view[16];
    Arms_Eye(player, view);
    *eye = (CVector3){view[12], view[13], view[14]};
    return motech_vec3_normalize(motech_vec3(-view[8], -view[9], -view[10]));
}

/**
 * Turns the way of a bot ahead of its moving target. Its own error of aim stays.
 * @param player The bot.
 * @param arm The weapon.
 * @param mode The mode.
 * @param eye Its eye.
 * @param way The way it looks.
 * @return The way it fires.
 */
static MoTechVec3 lead_way(const SharedPlayer *player, const Arm *arm, const Pack_WeaponMode *mode, CVector3 eye, MoTechVec3 way) {
    const AiController *brain = player->computerControlled != 0 ? player->aiController : NULL;
    const LevelActor *target = brain == NULL ? NULL : (const LevelActor *)brain->target;
    if (target == NULL || !(mode->projectile.speed > 0.0f))
        return way;
    const MoTechVec3 from = Arms_Metres(eye), at = Arms_Metres(target->position0);
    const MoTechVec3 speed = motech_vec3_scale(Arms_Metres(target->position1), (float)GAME_TIME_UNITS_PER_SECOND);
    const MoTechVec3 ahead = motech_vec3_sub(Arms_Lead(from, at, speed, mode->projectile.speed, arm->spec->bot.lead), at);
    const float distance = motech_vec3_length(motech_vec3_sub(at, from));
    const MoTechVec3 aimed = motech_vec3_normalize(motech_vec3_add(motech_vec3_scale(way, distance), ahead));
    return motech_vec3_length(aimed) > 0.0f ? aimed : way;
}

/**
 * Tells whether two players fight each other.
 * @param one A player.
 * @param other Another one.
 * @return False for one player and for two of one team.
 */
static bool foes(const SharedPlayer *one, const SharedPlayer *other) {
    const bool opposed = g_gameSettings.counters.teams == 0 || one->record->rank != other->record->rank;
    return opposed && one != other && other->health > 0;
}

/**
 * Finds what a homing shot follows: the foe nearest to its way.
 * @param owner Who fires.
 * @param from The start.
 * @param way The way.
 * @return The foe, NULL for none in reach.
 */
static const SharedPlayer *homing_target(const SharedPlayer *owner, MoTechVec3 from, MoTechVec3 way) {
    const SharedPlayer *best = NULL;
    float nearest = HOMING_COSINE;
    for (const SharedPlayer *player = g_transientPlayerList; player != NULL; player = player->next) {
        const MoTechVec3 off = motech_vec3_sub(Arms_Metres(player->actor.position0), from);
        const float along = motech_vec3_dot(motech_vec3_normalize(off), way);
        if (foes(owner, player) && motech_vec3_length(off) < HOMING_REACH && along > nearest) {
            nearest = along;
            best = player;
        }
    }
    return best;
}

/**
 * Sends one pellet that arrives at once.
 * @param player Who fires.
 * @param arm The weapon.
 * @param m The mode.
 * @param eye Where it starts.
 * @param way Its way.
 * @param muzzle Where its line starts.
 * @param power The share of the damage.
 */
static void ray(SharedPlayer *player, Arm *arm, uint32_t m, CVector3 eye, MoTechVec3 way, CVector3 muzzle, float power) {
    const Pack_WeaponMode *mode = &arm->spec->modes[m];
    CVector3 end = Arms_Units(motech_vec3_add(Arms_Metres(eye), motech_vec3_scale(way, mode->range)));
    if (CCollision_SweepPoint(player, eye, end, &g_particleCollisionProbeResult) != 0) {
        LevelActor *victim = victim_of(g_collisionCurrentActor->actor);
        end = g_collisionCurrentActor->point;
        if (victim != NULL)
            strike(victim, player, mode, end, mode->damage * power);
        burst(player, arm, m, end, power);
    }
    if (mode->beam.seconds > 0.0f)
        s_lines[s_next_line++ % LINES] = (Line){muzzle, end, mode->beam, mode->beam.seconds};
}

/**
 * Throws one projectile.
 * @param player Who fires.
 * @param arm The weapon.
 * @param m The mode.
 * @param eye The eye.
 * @param way Its way from the eye.
 * @param muzzle Where it leaves the weapon.
 * @param power The share of the damage.
 */
static void throw_shot(SharedPlayer *player, Arm *arm, uint32_t m, CVector3 eye, MoTechVec3 way, CVector3 muzzle, float power) {
    const Pack_WeaponMode *mode = &arm->spec->modes[m];
    CVector3 aim = Arms_Units(motech_vec3_add(Arms_Metres(eye), motech_vec3_scale(way, mode->range)));
    if (CCollision_SweepPoint(player, eye, aim, &g_particleCollisionProbeResult) != 0)
        aim = g_collisionCurrentActor->point;
    /* A muzzle behind a wall that the eye sees past starts the shot at the eye. */
    const bool blocked = CCollision_SweepPoint(player, eye, muzzle, &g_particleCollisionProbeResult) != 0;
    const MoTechVec3 from = Arms_Metres(blocked ? eye : muzzle);
    const MoTechVec3 toward = motech_vec3_sub(Arms_Metres(aim), from);
    /* Right before the eye the way from the muzzle would point aside, or back. */
    const bool near = motech_vec3_dot(toward, way) < 1.0f;
    Shot *shot = &s_shots[s_next_shot++ % SHOTS];
    *shot = (Shot){.live = true, .owner = player, .arm = arm, .mode = m, .power = power,
                   .flight = Arms_Launch(&mode->projectile, from,
                                         motech_vec3_scale(near ? way : motech_vec3_normalize(toward), Arms_LaunchShare(mode, power)))};
    shot->trail[0] = Arms_Units(from);
    shot->trail_count = 1;
    if (mode->kind == PACK_FIRE_HOMING)
        shot->target = homing_target(player, from, way);
    (void)Arms_ShotCue(arm, "flight", player, shot->trail[0]);
}

/**
 * Fires one shot of the mode in use.
 * @param player The player.
 * @param arm The weapon.
 * @param m The mode.
 * @param power The share of the damage.
 */
void Arms_Fire(SharedPlayer *player, Arm *arm, uint32_t m, float power) {
    const Pack_WeaponMode *mode = &arm->spec->modes[m];
    CVector3 eye;
    const MoTechVec3 looks = way_of(player, &eye);
    const MoTechVec3 way = lead_way(player, arm, mode, eye, looks);
    const CVector3 muzzle = Arms_Muzzle(player, arm);
    show(arm, m == 0 ? ARMS_PART_MUZZLE : ARMS_PART_MUZZLE_ALT, &mode->muzzle_fx, &mode->muzzle_light, R_LIGHT_MUZZLE, muzzle);
    emit_muzzle_smoke(arm->spec, mode, muzzle);
    for (uint32_t pellet = 0; pellet < mode->pellets; ++pellet) {
        const float around = share(), out = share();
        const MoTechVec3 thrown = Arms_Spread(way, mode->spread, around, out);
        if (mode->projectile.model[0] != '\0')
            throw_shot(player, arm, m, eye, thrown, muzzle, power);
        else
            ray(player, arm, m, eye, thrown, muzzle, power);
    }
}

/**
 * Tells whether a player is still in the match.
 * @param player The player.
 * @return True for one of the list.
 */
static bool plays(const SharedPlayer *player) {
    const SharedPlayer *other = g_transientPlayerList;
    while (other != NULL && other != player)
        other = other->next;
    return other != NULL;
}

/**
 * Keeps the places a trail runs through.
 * @param shot The projectile.
 * @param seconds The step.
 */
static void step_trail(Shot *shot, float seconds) {
    const Pack_WeaponLine *look = &shot->arm->spec->modes[shot->mode].projectile.trail;
    if (!(look->seconds > 0.0f))
        return;
    shot->trail_age += seconds;
    if (shot->trail_age >= look->seconds / (float)TRAIL_PLACES) {
        shot->trail_age = 0.0f;
        memmove(&shot->trail[1], &shot->trail[0], (TRAIL_PLACES - 1) * sizeof shot->trail[0]);
        if (shot->trail_count < TRAIL_PLACES)
            shot->trail_count++;
    }
    shot->trail[0] = Arms_Units(shot->flight.place);
}

/**
 * Writes the matrix of a projectile that flies along its velocity.
 * @param shot The projectile.
 */
static void place_shot(Shot *shot) {
    const Pack_Projectile *look = &shot->arm->spec->modes[shot->mode].projectile;
    const MoTechVec3 way = motech_vec3_normalize(shot->flight.velocity);
    const MoTechVec3 other = fabsf(way.y) < 0.99f ? motech_vec3(0.0f, 1.0f, 0.0f) : motech_vec3(0.0f, 0.0f, 1.0f);
    const MoTechVec3 right = motech_vec3_normalize(motech_vec3_cross(other, way)), up = motech_vec3_cross(way, right);
    const float size = look->scale * LEVEL_UNITS_PER_METRE;
    CVector3 at = Arms_Units(shot->flight.place);
    float matrix[16] = {-right.x * size, -right.y * size, -right.z * size, 0, up.x * size, up.y * size, up.z * size, 0,
                        way.x * size, way.y * size, way.z * size, 0, at.x, at.y, at.z, 1};
    GraphU64_PackFixedMatrix(matrix, shot->record);
    Scene_SampleWorldLighting(&g_world, &at, &shot->light);
    shot->placed = true;
}

/**
 * Turns a boomerang back to its owner once half of its life is over. The way back has the whole life again.
 * @param shot The projectile.
 */
static void turn_back(Shot *shot) {
    const Pack_WeaponSpec *spec = shot->arm->spec;
    const float life = spec->modes[shot->mode].projectile.life;
    if (!Pack_WeaponReturns(spec) || shot->returns || shot->flight.left > 0.5f * life)
        return;
    shot->returns = true;
    shot->target = shot->owner;
    shot->flight.left = life;
}

/**
 * Flies a projectile for one frame.
 * @param shot The projectile.
 */
static void step_shot(Shot *shot) {
    if (!plays(shot->owner)) {
        shot->live = false;
        return;
    }
    const Pack_WeaponMode *mode = &shot->arm->spec->modes[shot->mode];
    const float seconds = Player_WeaponFrameStep(shot->owner, g_frameElapsedTime) / (float)GAME_TIME_UNITS_PER_SECOND;
    turn_back(shot);
    const bool follows = shot->target != NULL && plays(shot->target) && shot->target->health > 0;
    if (!follows)
        shot->target = NULL;
    MoTechVec3 goal = {0.0f, 0.0f, 0.0f};
    if (shot->target != NULL) {
        goal = Arms_Metres(shot->target->actor.position0);
        goal.y += 0.5f * Gobjinst_GetActorHeight(Com_Opaque(&shot->target->actor)) / LEVEL_UNITS_PER_METRE;
    }
    const MoTechVec3 next = Arms_Fly(&shot->flight, &mode->projectile, shot->target != NULL ? &goal : NULL, seconds);
    /* The sweep reaches past the step by the radius, so a wide shot hits before its middle does. */
    const MoTechVec3 reach = motech_vec3_scale(motech_vec3_normalize(shot->flight.velocity), mode->projectile.radius);
    const CVector3 from = Arms_Units(shot->flight.place), to = Arms_Units(motech_vec3_add(next, reach));
    if (CCollision_SweepPoint(shot->owner, from, to, &g_particleCollisionProbeResult) != 0) {
        LevelActor *victim = victim_of(g_collisionCurrentActor->actor);
        const CVector3 at = g_collisionCurrentActor->point, normal = g_collisionCurrentActor->normal;
        if (victim != NULL)
            strike(victim, shot->owner, mode, at, mode->damage * shot->power);
        const bool bounced = victim == NULL &&
                             Arms_Bounce(&shot->flight, Arms_Metres(at), motech_vec3_normalize(motech_vec3(normal.x, normal.y, normal.z)));
        if (!bounced) {
            burst(shot->owner, shot->arm, shot->mode, at, shot->power);
            shot->live = false;
            return;
        }
        (void)Arms_Cue(shot->arm, "impact", at);
    } else {
        shot->flight.place = next;
    }
    if (shot->returns && shot->target != NULL && motech_vec3_length(motech_vec3_sub(goal, shot->flight.place)) < CATCH_REACH) {
        shot->live = false; /* caught */
        return;
    }
    if (shot->flight.left <= 0.0f) {
        burst(shot->owner, shot->arm, shot->mode, Arms_Units(shot->flight.place), shot->power);
        shot->live = false;
        return;
    }
    step_trail(shot, seconds);
    place_shot(shot);
}

/**
 * Shines a light of a weapon in the frame in work.
 * @param light The light.
 * @param place Where.
 * @param strength The share of its intensity.
 * @param kind An R_LIGHT flag.
 */
static void shine(const Pack_WeaponLight *light, CVector3 place, float strength, uint32_t kind) {
    if (light->radius > 0.0f)
        R_LightsAdd(place.x, place.y, place.z, light->radius * LEVEL_UNITS_PER_METRE, light->color[0], light->color[1], light->color[2],
                    light->intensity * strength, kind);
}

/**
 * Steps an effect for one frame.
 * @param effect The effect.
 * @param seconds The step.
 */
static void step_effect(Effect *effect, float seconds) {
    effect->left -= seconds;
    if (effect->left <= 0.0f)
        return;
    shine(&effect->light, effect->place, effect->left / effect->seconds, effect->light_kind);
    const float size = effect->scale * LEVEL_UNITS_PER_METRE;
    float matrix[16] = {-size, 0, 0, 0, 0, size, 0, 0, 0, 0, size, 0, effect->place.x, effect->place.y, effect->place.z, 1};
    GraphU64_PackFixedMatrix(matrix, effect->record);
    effect->placed = true;
}

/**
 * Steps the views of the seats, the shots, the effects and the lights once a frame.
 */
void PackArms_Step(void) {
    const float seconds = g_frameElapsedTime / (float)GAME_TIME_UNITS_PER_SECOND;
    for (SharedPlayer *player = g_transientPlayerList; player != NULL; player = player->next) {
        Arm *arm;
        ArmsSeat *seat = Arms_SeatOf(player, &arm);
        if (seat != NULL)
            Arms_StepView(seat, arm, Player_WeaponFrameStep(player, seconds));
    }
    for (size_t i = 0; i < SHOTS; ++i) {
        Shot *shot = &s_shots[i];
        if (shot->live)
            step_shot(shot);
        if (shot->live)
            shine(&shot->arm->spec->modes[shot->mode].projectile.light, Arms_Units(shot->flight.place), 1.0f, R_LIGHT_ROCKET);
    }
    for (size_t i = 0; i < EFFECTS; ++i) {
        if (s_effects[i].left > 0.0f)
            step_effect(&s_effects[i], seconds);
    }
    for (size_t i = 0; i < LINES; ++i)
        s_lines[i].left -= s_lines[i].left > 0.0f ? seconds : 0.0f;
}

/**
 * Ends every shot and effect and forgets who took which pickup.
 */
void PackArms_Reset(void) {
    memset(s_shots, 0, sizeof s_shots);
    memset(s_effects, 0, sizeof s_effects);
    memset(s_lines, 0, sizeof s_lines);
    Arms_PickupsForget();
}

/**
 * Queues the shots and the effects of the world for a view.
 * @param view The view.
 */
void PackArms_DrawWorld(const GameplayCamera *view) {
    (void)view;
    for (size_t i = 0; i < SHOTS; ++i) {
        Shot *shot = &s_shots[i];
        if (!shot->live || !shot->placed)
            continue; /* one thrown after the step of this frame has no place yet */
        const uint32_t key = Arms_Model(shot->arm, shot->mode == 0 ? ARMS_PART_SHOT : ARMS_PART_SHOT_ALT);
        if (key == 0)
            continue;
        Geometry_PoseOwner(shot);
        Geometry_QueueKey(key, shot->record, 0, &shot->light, NULL, 0, false, 0, 0);
    }
    for (size_t i = 0; i < EFFECTS; ++i) {
        const Effect *effect = &s_effects[i];
        if (effect->left > 0.0f && effect->key != 0 && effect->placed) {
            Geometry_PoseOwner(effect);
            Geometry_QueueKey(effect->key, effect->record, 0, &g_defaultParticleLighting, NULL, R_VARIATION_CYCLE, false, 0, 0);
        }
    }
    Geometry_PoseOwner(NULL);
}

/**
 * Draws the trails, the beams and the tracers for the view in work.
 */
void PackArms_DrawLines(void) {
    for (size_t i = 0; i < SHOTS; ++i) {
        const Shot *shot = &s_shots[i];
        const Pack_WeaponLine *look = shot->live ? &shot->arm->spec->modes[shot->mode].projectile.trail : NULL;
        for (uint32_t k = 1; look != NULL && look->seconds > 0.0f && k < shot->trail_count; ++k) {
            const float fade = 1.0f - (float)k / (float)TRAIL_PLACES;
            Fx_DrawLine(shot->trail[k - 1], shot->trail[k], look->width * LEVEL_UNITS_PER_METRE, look->color, look->color[3] * fade);
        }
    }
    for (size_t i = 0; i < LINES; ++i) {
        const Line *line = &s_lines[i];
        if (line->left > 0.0f)
            Fx_DrawLine(line->from, line->to, line->look.width * LEVEL_UNITS_PER_METRE, line->look.color,
                        line->look.color[3] * line->left / line->look.seconds);
    }
}
