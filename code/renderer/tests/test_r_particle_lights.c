/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Validate the art-directed per-use-case dynamic lighting catalog across every weapon, AI variant,
 * flare, dark deployed ordnance, red hammer, Mag 60 viewmodel flash, explosion, spark, pickup, and pool light kind. */
#include "renderer/r_lights.h"
#include "renderer/r_particle_lights.h"

#include <math.h>
#include <stdio.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { (void)fprintf(stderr, "FAIL %s:%d: %s\n", __func__, __LINE__, #cond); ++failures; } } while (0)
/* A check the rest of the test reads through: it records the failure and leaves the test. */
#define REQUIRE(cond) do { if (!(cond)) { (void)fprintf(stderr, "FAIL %s:%d: %s\n", __func__, __LINE__, #cond); ++failures; return; } } while (0)

/* Weapon primary/alternate fire kinds from g_weaponInfoByType[0..21] plus AI variants that shine a light. The deployed
 * ordnance kinds (napalm gel 1007, PFM mine 1034, sentry turret 1036, Iron Claw 1038) are dark (k_dark_kinds). */
static const unsigned k_all_weapon_fire_kinds[] = {
    7, 297,
    1000, 1003, 1004, 1009, 1013, 1015, 1017, 1019, 1022, 1023, 1025, 1027, 1029, 1032,
    1044, 1046, 1049, 1051, 1061, 1069, 1073, 1074, 1075, 1079, 1081,
    1200, 1201, 1204, 1211, 1212, 1217, 1218, 1220, 1221, 1225, 1226, 1227, 1229, 1232,
    1233, 1235, 1242, 1245, 1248, 1251,
};

/* Own-light kinds that carry a legacy pool handle and must upgrade in place (upgrades_own == 1). */
static const unsigned k_own_light_kinds[] = {1000, 1001, 1002, 1006, 1019, 1022, 1027, 1032, 1044};

/* Deployed mines, traps, turrets and waiting napalm gel: no dynamic light, not even their own pool light. */
static const unsigned k_dark_kinds[] = {12, 15, 34, 205, 1007, 1026, 1028, 1034, 1035, 1036, 1038, 1054, 1078};

/* What those turn into when set off, and the flares, all stay lit: shock discharge, mine clearing pulse, blast flashes,
 * flare shots and stuck flares. */
static const unsigned k_triggered_and_flare_kinds[] = {1039, 87, 100, 1001, 1002, 1006, 1025, 1027, 86, 294};

/* The Minigun world flash before it was held lower for the third person model (intensity, wrap). */
#define MINIGUN_PRIOR_INTENSITY 2.58f
#define MINIGUN_AI_PRIOR_INTENSITY 2.52f
#define MINIGUN_PRIOR_WRAP 0.38f

static int near_f(float a, float b) { return fabsf(a - b) < 1e-3f; }

static void test_table_shape_and_bounds(void)
{
    unsigned count = 0;
    const R_ParticleLight *table = R_ParticleLightTable(&count);
    CHECK(count >= 60);
    for (unsigned i = 1; i < count; ++i)
        CHECK(table[i - 1].type < table[i].type); /* strictly sorted and unique for binary search */
    for (unsigned i = 0; i < count; ++i) {
        const R_ParticleLight *r = &table[i];
        CHECK(R_ParticleLightFor(r->type) == r);
        CHECK(r->radius >= 80.0f && r->radius <= 650.0f);
        CHECK(r->intensity >= 0.4f && r->intensity <= 4.0f);
        CHECK(r->falloff >= R_LIGHT_FALLOFF_MIN && r->falloff <= R_LIGHT_FALLOFF_MAX);
        CHECK(r->wrap >= R_LIGHT_WRAP_MIN && r->wrap <= R_LIGHT_WRAP_MAX);
        CHECK(r->spec_scale >= R_LIGHT_SPEC_MIN && r->spec_scale <= R_LIGHT_SPEC_MAX);
        CHECK(r->tint[0] >= 0.0f && r->tint[0] <= 1.0f);
        CHECK(r->tint[1] >= 0.0f && r->tint[1] <= 1.0f);
        CHECK(r->tint[2] >= 0.0f && r->tint[2] <= 1.0f);
        CHECK(r->tint[0] + r->tint[1] + r->tint[2] > 0.5f);
        CHECK(r->tint_mix >= 0.0f && r->tint_mix <= 1.0f);
        CHECK(r->flags != 0);
    }

    unsigned pcount = 0;
    const R_ParticleLight *ptable = R_PickupLightTable(&pcount);
    CHECK(pcount >= 30);
    for (unsigned i = 1; i < pcount; ++i)
        CHECK(ptable[i - 1].type < ptable[i].type);
    for (unsigned i = 0; i < pcount; ++i) {
        const R_ParticleLight *p = &ptable[i];
        CHECK(R_PickupLight(p->type) == p);
        CHECK((p->flags & R_LIGHT_PICKUP) != 0);
        CHECK((p->flags & R_LIGHT_SHADOW) == 0);
        CHECK(p->radius >= 80.0f && p->radius <= 160.0f);
        CHECK(p->intensity >= 0.50f && p->intensity <= 1.25f);
    }
}

static void test_zero_flat_uniform_weapon_defaults(void)
{
    unsigned count = 0;
    const R_ParticleLight *table = R_ParticleLightTable(&count);
    /* No row may carry the old flat shared FIRE_RADIUS=170.0f / FIRE_INTENSITY=1.15f pair. */
    for (unsigned i = 0; i < count; ++i) {
        CHECK(!(near_f(table[i].radius, 170.0f) && near_f(table[i].intensity, 1.15f)));
    }

    /* Count distinct (radius, intensity) profiles and distinct falloff curves across weapon rows. */
    unsigned distinct_ri = 0;
    unsigned distinct_falloff = 0;
    for (unsigned i = 0; i < sizeof k_all_weapon_fire_kinds / sizeof k_all_weapon_fire_kinds[0]; ++i) {
        const R_ParticleLight *a = R_ParticleLightFor(k_all_weapon_fire_kinds[i]);
        CHECK(a != NULL);
        if (!a) continue;
        int seen_ri = 0, seen_fo = 0;
        for (unsigned j = 0; j < i; ++j) {
            const R_ParticleLight *b = R_ParticleLightFor(k_all_weapon_fire_kinds[j]);
            if (!b) continue;
            if (near_f(a->radius, b->radius) && near_f(a->intensity, b->intensity)) seen_ri = 1;
            if (near_f(a->falloff, b->falloff)) seen_fo = 1;
        }
        if (!seen_ri) ++distinct_ri;
        if (!seen_fo) ++distinct_falloff;
    }
    CHECK(distinct_ri >= 25);
    CHECK(distinct_falloff >= 14);
}

static void test_artistic_benchmarks(void)
{
    /* 1. Minigun (1017 player, 1227 AI, 1065 FP flash): punchy warm-amber, shadow casting, held a little lower than
     * before at the third person barrel. */
    const R_ParticleLight *minigun = R_ParticleLightFor(1017);
    const R_ParticleLight *minigun_ai = R_ParticleLightFor(1227);
    const R_ParticleLight *fp_muzzle = R_ParticleLightFor(1065);
    const R_ParticleLight *mag60 = R_ParticleLightFor(1009);
    const R_ParticleLight *assault = R_ParticleLightFor(1075);
    REQUIRE(minigun != NULL && minigun_ai != NULL && fp_muzzle != NULL && mag60 != NULL && assault != NULL);
    CHECK(minigun->radius >= 300.0f && minigun->intensity >= 2.15f);
    CHECK(minigun->tint[0] > minigun->tint[1] && minigun->tint[1] > minigun->tint[2]); /* warm amber */
    CHECK((minigun->flags & (R_LIGHT_MUZZLE | R_LIGHT_SHADOW)) == (R_LIGHT_MUZZLE | R_LIGHT_SHADOW));
    CHECK(minigun->intensity > assault->intensity + 0.5f);
    CHECK(minigun->intensity > mag60->intensity + 0.7f);
    CHECK(minigun_ai->radius >= 300.0f && minigun_ai->intensity >= 2.10f);
    CHECK(fp_muzzle->radius >= 260.0f && fp_muzzle->intensity >= 2.0f);

    /* 2. Flares (1025 primary, 1027 alt super-flare, 86/294 stuck flares):
     * tasteful radioactive glow (brighter and wider than old 170/1.15, never overdone/blinding). */
    const R_ParticleLight *flare_p = R_ParticleLightFor(1025);
    const R_ParticleLight *flare_a = R_ParticleLightFor(1027);
    const R_ParticleLight *flare_wall_86 = R_ParticleLightFor(86);
    const R_ParticleLight *flare_wall_294 = R_ParticleLightFor(294);
    REQUIRE(flare_p != NULL && flare_a != NULL && flare_wall_86 != NULL && flare_wall_294 != NULL);
    CHECK(flare_p->radius >= 320.0f && flare_p->radius <= 380.0f);
    CHECK(flare_p->intensity >= 1.85f && flare_p->intensity <= 2.30f);
    CHECK(flare_p->falloff <= 1.42f && flare_p->wrap >= 0.50f);
    CHECK(flare_a->radius > flare_p->radius && flare_a->intensity > flare_p->intensity);
    CHECK(flare_a->radius <= 430.0f && flare_a->intensity <= 2.60f);
    /* Tasteful radioactive yellow-green tint: green dominant over red and blue. */
    CHECK(flare_p->tint[1] > flare_p->tint[0] && flare_p->tint[0] > flare_p->tint[2]);
    CHECK(flare_a->tint[1] > flare_a->tint[0] && flare_a->tint[0] > flare_a->tint[2]);
    CHECK((flare_p->flags & (R_LIGHT_FLARE | R_LIGHT_SHADOW)) == (R_LIGHT_FLARE | R_LIGHT_SHADOW));
    CHECK(flare_wall_86->wrap >= 0.54f && flare_wall_294->wrap >= 0.56f);

    /* 3. Traps: deployed mines are dark, the Iron Claw shock discharge (1039) still surges blue-white on the wall. */
    const R_ParticleLight *shock_trap = R_ParticleLightFor(1039);
    REQUIRE(shock_trap != NULL);
    CHECK(shock_trap->radius >= 320.0f && shock_trap->intensity >= 2.45f && shock_trap->wrap >= 0.60f);
    CHECK(shock_trap->tint[2] > shock_trap->tint[0]); /* electric blue-white */
    CHECK(R_ParticleLightFor(1034) == NULL && R_ParticleLightFor(34) == NULL && R_ParticleLightFor(1038) == NULL);

    /* 4. Red Hammer (Warhammer, weapon 0): vivid rich red idle glow and stronger swing surge. */
    const R_HeldWeaponLight *hammer = R_HeldWeaponLightFor(0);
    REQUIRE(hammer != NULL);
    const R_ParticleLight *hammer_idle = R_HeldWeaponLightProfile(hammer, 1);
    const R_ParticleLight *hammer_swing = R_HeldWeaponLightProfile(hammer, 4);
    REQUIRE(hammer_idle != NULL && hammer_swing != NULL);
    CHECK(R_HeldWeaponLightFor(5) == NULL && R_HeldWeaponLightFor(6) == NULL && R_HeldWeaponLightFor(-1) == NULL);
    CHECK(hammer_idle->tint[0] >= 0.95f && hammer_idle->tint[1] <= 0.15f && hammer_idle->tint[2] <= 0.10f);
    CHECK(hammer_swing->tint[0] >= 0.95f && hammer_swing->tint[1] <= 0.16f && hammer_swing->tint[2] <= 0.10f);
    CHECK(hammer_swing->intensity > hammer_idle->intensity + 0.75f);
    CHECK(hammer_swing->radius > hammer_idle->radius + 80.0f);
    CHECK((hammer_swing->flags & (R_LIGHT_MELEE | R_LIGHT_SHADOW)) == (R_LIGHT_MELEE | R_LIGHT_SHADOW));

    /* 5. Chromatic identity across all other weapon families. */
    const R_ParticleLight *shotgun_p = R_ParticleLightFor(7);
    const R_ParticleLight *shotgun_a = R_ParticleLightFor(1081);
    const R_ParticleLight *plasma_p = R_ParticleLightFor(1013);
    const R_ParticleLight *freeze_p = R_ParticleLightFor(1029);
    const R_ParticleLight *freeze_a = R_ParticleLightFor(1051);
    const R_ParticleLight *inflator_p = R_ParticleLightFor(1032);
    const R_ParticleLight *chest_p = R_ParticleLightFor(1023);
    const R_ParticleLight *scorpion = R_ParticleLightFor(1004);
    const R_ParticleLight *emaciator_a = R_ParticleLightFor(1022);
    const R_ParticleLight *tek_p = R_ParticleLightFor(1000);
    const R_ParticleLight *tek_a = R_ParticleLightFor(1003);
    const R_ParticleLight *tranq = R_ParticleLightFor(1061);
    const R_ParticleLight *razor_p = R_ParticleLightFor(1044);
    const R_ParticleLight *razor_a = R_ParticleLightFor(1069);
    const R_ParticleLight *bore = R_ParticleLightFor(297);
    const R_ParticleLight *spark = R_ParticleLightFor(1283);
    const R_ParticleLight *ricochet = R_ParticleLightFor(1010);
    REQUIRE(shotgun_p && shotgun_a && plasma_p && freeze_p && freeze_a && inflator_p && chest_p);
    REQUIRE(scorpion && emaciator_a && tek_p && tek_a && tranq && razor_p && razor_a && bore && spark && ricochet);
    CHECK(shotgun_a->intensity > shotgun_p->intensity);
    CHECK(plasma_p->tint[2] > plasma_p->tint[0]);       /* electric cyan-blue */
    CHECK(freeze_p->tint[2] > freeze_p->tint[0]);       /* glacial blue */
    CHECK(freeze_a->radius > freeze_p->radius);         /* cryo-nova wider than frost beam */
    CHECK(inflator_p->tint[1] > inflator_p->tint[0]);   /* bio-lime green */
    CHECK(chest_p->tint[0] > chest_p->tint[1]);         /* visceral crimson-amber */
    CHECK(scorpion->radius >= 330.0f);                  /* heavy rocket backblast */
    CHECK(emaciator_a->tint[2] > emaciator_a->tint[1]); /* ultraviolet-magenta */
    CHECK(tek_p->tint[1] > tek_p->tint[0]);             /* emerald-cyan tek bolt */
    CHECK(tek_a->tint[0] > tek_a->tint[2]);             /* orange explosive tek bolt */
    CHECK(tranq->tint[1] > tranq->tint[0]);             /* toxic-teal tranquilizer */
    CHECK(bore->tint[1] > bore->tint[0]);               /* emerald lock-on */
    CHECK((spark->flags & R_LIGHT_SHADOW) == 0);     /* sparks do not cast hard shadows */
    CHECK(ricochet->intensity < spark->intensity);      /* subtle grey ricochet puff */
}

static void test_rows_by_identity(void)
{
    for (unsigned i = 0; i < sizeof k_all_weapon_fire_kinds / sizeof k_all_weapon_fire_kinds[0]; ++i)
        CHECK(R_ParticleLightFor(k_all_weapon_fire_kinds[i]) != NULL);
    for (unsigned i = 0; i < sizeof k_own_light_kinds / sizeof k_own_light_kinds[0]; ++i) {
        const R_ParticleLight *r = R_ParticleLightFor(k_own_light_kinds[i]);
        CHECK(r != NULL && r->upgrades_own == 1);
    }
    /* The damage effect (233) is dark red and a held weapon effect: not a light. */
    CHECK(R_ParticleLightFor(233) == NULL);
    CHECK(R_ParticleLightFor(0) == NULL);
    CHECK(R_ParticleLightFor(0xFFFFFFFFu) == NULL);

    /* Pickups: health, ultra health, ammo, powerup, special all distinct and dimmer than combat flashes. */
    const R_ParticleLight *hp = R_PickupLight(0x06A6u);
    const R_ParticleLight *ultra = R_PickupLight(0x06A8u);
    const R_ParticleLight *ammo = R_PickupLight(0x0BC6u);
    const R_ParticleLight *mine_pu = R_PickupLight(0x084Cu);
    const R_ParticleLight *core = R_PickupLight(0x0BD7u);
    const R_ParticleLight *minigun = R_ParticleLightFor(1017);
    REQUIRE(hp && ultra && ammo && mine_pu && core && minigun);
    CHECK(hp->tint[1] > hp->tint[0]);
    CHECK(ultra->intensity > hp->intensity);
    CHECK(ammo->tint[0] > ammo->tint[2]);
    CHECK(mine_pu->tint[0] > mine_pu->tint[1]);
    CHECK(core->intensity < minigun->intensity);
    CHECK(R_PickupLight(0) == NULL);
}

static void test_world_light_kinds(void)
{
    /* Every kind has a profile, and nothing outside the kinds does. */
    for (unsigned k = 0; k < R_WORLD_LIGHT_KIND_COUNT; ++k) {
        const R_WorldLightProfile *p = R_WorldLightProfileFor(k);
        CHECK(p != NULL);
        CHECK(p != NULL && (p->flags & R_LIGHT_WORLD) != 0);
        CHECK(p != NULL && p->falloff >= R_LIGHT_FALLOFF_MIN && p->falloff <= R_LIGHT_FALLOFF_MAX);
        CHECK(p != NULL && p->wrap >= R_LIGHT_WRAP_MIN && p->wrap <= R_LIGHT_WRAP_MAX);
        CHECK(p != NULL && p->spec_scale >= R_LIGHT_SPEC_MIN && p->spec_scale <= R_LIGHT_SPEC_MAX);
    }
    CHECK(R_WorldLightProfileFor(R_WORLD_LIGHT_KIND_COUNT) == NULL);
    CHECK(R_WorldLightProfileFor(0xFFFFFFFFu) == NULL);

    /* An effect light keeps the renderer defaults. */
    const R_WorldLightProfile *effect = R_WorldLightProfileFor(R_WORLD_LIGHT_EFFECT);
    REQUIRE(effect != NULL);
    CHECK(effect->falloff == R_LIGHT_FALLOFF_DEFAULT && effect->wrap == R_LIGHT_WRAP_DEFAULT &&
          effect->spec_scale == R_LIGHT_SPEC_DEFAULT);
    CHECK(effect->flags == (R_LIGHT_WORLD | R_LIGHT_ROCKET | R_LIGHT_SHADOW));

    /* The player's lamps cast shadows and are no blast. The mode light is the wider glow of the two. */
    const R_WorldLightProfile *range = R_WorldLightProfileFor(R_WORLD_LIGHT_PLAYER_RANGE);
    const R_WorldLightProfile *mode = R_WorldLightProfileFor(R_WORLD_LIGHT_PLAYER_MODE);
    REQUIRE(range != NULL && mode != NULL);
    CHECK(range->flags == (R_LIGHT_WORLD | R_LIGHT_SHADOW));
    CHECK(mode->flags == (R_LIGHT_WORLD | R_LIGHT_SHADOW));
    CHECK(range->falloff < effect->falloff && mode->falloff < range->falloff);
    CHECK(mode->wrap > range->wrap);
}

/* A pool light's shape comes from its kind alone: two lights of one kind and different colours get one shape, and the
 * shape holds nothing that scales the game's radius or intensity. */
static void test_world_light_shape_ignores_colour(void)
{
    const R_WorldLightProfile *p = R_WorldLightProfileFor(R_WORLD_LIGHT_EFFECT);
    REQUIRE(p != NULL);
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    R_LightsAddWorld(0x80203000u, 0.0f, 0.0f, -50.0f, 200.0f, 1.0f, 0.15f, 0.10f, 1.0f,
                          p->falloff, p->wrap, p->spec_scale, p->flags);
    R_LightsAddWorld(0x80203020u, 0.0f, 0.0f, -350.0f, 200.0f, 0.20f, 0.60f, 1.0f, 1.0f,
                          p->falloff, p->wrap, p->spec_scale, p->flags);
    R_LightsCommitFrame();
    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 2);
    for (int i = 0; i < snap.count && i < 2; ++i) {
        CHECK(fabsf(snap.lights[i].radius - 200.0f * R_LIGHT_BOOST_RADIUS) < 1e-3f);
        CHECK(fabsf(snap.lights[i].intensity - R_LIGHT_BOOST_INTENSITY) < 1e-3f);
        CHECK(snap.lights[i].falloff == snap.lights[0].falloff && snap.lights[i].wrap == snap.lights[0].wrap);
        CHECK(snap.lights[i].flags == snap.lights[0].flags);
    }
    CHECK(snap.lights[0].source == 0x80203000u && snap.lights[1].source == 0x80203020u);
}

static void test_held_weapon_descriptors(void)
{
    const R_HeldWeaponLight *hammer = R_HeldWeaponLightFor(0);
    CHECK(hammer != NULL);
    if (hammer == NULL)
        return;
    CHECK(hammer->weapon_id == 0);
    CHECK(hammer->attack_state_first == 3 && hammer->attack_state_last == 5);
    CHECK(hammer->grip_eye_fraction > 0.0f && hammer->grip_eye_fraction <= 1.0f);

    /* The ready, release and reset states rest. Each attack state swings. */
    for (int state = 0; state <= 7; ++state) {
        const int swinging = state >= 3 && state <= 5;
        const R_ParticleLight *view = R_HeldWeaponLightProfile(hammer, state);
        CHECK(view == (swinging ? &hammer->view_swing : &hammer->view_idle));
        /* Every profile of the red hammer glows on the first person viewmodel alone, never on the character. */
        CHECK(view != NULL && (view->flags & R_LIGHT_VIEWMODEL) != 0);
    }
    CHECK(R_HeldWeaponLightProfile(NULL, 4) == NULL);
}

/* The red hammer glow is scoped to the first person weapon viewmodel: the frame keeps its viewmodel flag, so the
 * renderer lights the weapon pass with it and leaves the world and the third person character holding it untouched
 * (test_f3d_dynamic_lights checks the renderer side). No other held weapon light lacks the flag. */
static void test_held_weapon_glow_is_viewmodel_only(void)
{
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, 1.0f});
    const R_HeldWeaponLight *hammer = R_HeldWeaponLightFor(0);
    CHECK(hammer != NULL);
    if (hammer == NULL)
        return;
    const R_ParticleLight *glow = R_HeldWeaponLightProfile(hammer, 1);
    R_LightsAddEx(0.0f, 50.0f, 0.0f, glow->radius, glow->tint[0], glow->tint[1], glow->tint[2], glow->intensity,
                       glow->falloff, glow->wrap, glow->spec_scale, glow->flags);
    R_LightsCommitFrame();
    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 1);
    if (snap.count == 1)
        CHECK((snap.lights[0].flags & R_LIGHT_VIEWMODEL) != 0);
    for (int weapon = -1; weapon < 32; ++weapon) {
        const R_HeldWeaponLight *held = R_HeldWeaponLightFor(weapon);
        if (!held)
            continue;
        CHECK((held->view_idle.flags & R_LIGHT_VIEWMODEL) && (held->view_swing.flags & R_LIGHT_VIEWMODEL));
    }
    R_LightsReset();
}

static void test_flare_lifetime_fade_curve(void)
{
    float i0 = 0.0f, r0 = 0.0f;
    float i_mid = 0.0f, r_mid = 0.0f;
    float i_end = 1.0f, r_end = 1.0f;

    /* At spawn (elapsed = 0), flare shines at full strength and full radius. */
    R_FlareLifetimeDecay(0.0f, 180.0f, &i0, &r0);
    CHECK(near_f(i0, 1.0f) && near_f(r0, 1.0f));

    /* Mid-life (elapsed = 90/180): smoothly attenuated intensity and contracted radius. */
    R_FlareLifetimeDecay(90.0f, 180.0f, &i_mid, &r_mid);
    CHECK(i_mid > 0.40f && i_mid < 0.60f);
    CHECK(r_mid > 0.65f && r_mid < 0.85f);

    /* At expiry (elapsed = 180/180): intensity reaches 0 cleanly (no abrupt cut) and radius contracts. */
    R_FlareLifetimeDecay(180.0f, 180.0f, &i_end, &r_end);
    CHECK(near_f(i_end, 0.0f) && r_end >= 0.20f && r_end <= 0.30f);

    /* Across 100 uniform lifetime steps: strictly monotonic decay and smooth per-step slope (no abrupt jump). */
    float prev_i = 1.01f, prev_r = 1.01f;
    for (int step = 0; step <= 100; ++step) {
        float ic = 0.0f, rc = 0.0f;
        R_FlareLifetimeDecay((float)step, 100.0f, &ic, &rc);
        CHECK(ic <= prev_i && rc <= prev_r);
        if (step > 0) {
            CHECK((prev_i - ic) < 0.02f);
            CHECK((prev_r - rc) < 0.03f);
        }
        prev_i = ic;
        prev_r = rc;
    }

    /* Degenerate total <= 1 frame returns safe 1.0/1.0 passthrough. */
    float id = 0.0f, rd = 0.0f;
    R_FlareLifetimeDecay(0.0f, 1.0f, &id, &rd);
    CHECK(near_f(id, 1.0f) && near_f(rd, 1.0f));

    /* End-to-end flare lifetime fade through the sidecar: intensity and radius fall smoothly to 0. */
    const R_ParticleLight *flare = R_ParticleLightFor(1025);
    REQUIRE(flare != NULL);
    R_LightsReset();
    float last_int = 1e9f, last_rad = 1e9f;
    const float sample_fracs[4] = {0.0f, 0.35f, 0.70f, 0.92f};
    for (int k = 0; k < 4; ++k) {
        float isc = 1.0f, rsc = 1.0f;
        R_FlareLifetimeDecay(sample_fracs[k] * 180.0f, 180.0f, &isc, &rsc);
        R_LightsReset();
        R_LightsBeginFrame();
        R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
        R_LightsAddEx(0.0f, 0.0f, -60.0f, flare->radius * rsc,
                           flare->tint[0], flare->tint[1], flare->tint[2],
                           flare->intensity * isc, flare->falloff, flare->wrap, flare->spec_scale, flare->flags);
        R_LightsCommitFrame();
        R_LightFrame snap;
        R_LightsSnapshot(&snap);
        CHECK(snap.count == 1);
        CHECK(snap.lights[0].intensity < last_int && snap.lights[0].radius < last_rad);
        last_int = snap.lights[0].intensity;
        last_rad = snap.lights[0].radius;
    }
    /* At expiry (u = 1.0), the flare light smoothly drops to invisible with zero abrupt pop. */
    float end_isc = 1.0f, end_rsc = 1.0f;
    R_FlareLifetimeDecay(180.0f, 180.0f, &end_isc, &end_rsc);
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    R_LightsAddEx(0.0f, 0.0f, -60.0f, flare->radius * end_rsc,
                       flare->tint[0], flare->tint[1], flare->tint[2],
                       flare->intensity * end_isc, flare->falloff, flare->wrap, flare->spec_scale, flare->flags);
    R_LightsCommitFrame();
    R_LightFrame snap_end;
    R_LightsSnapshot(&snap_end);
    CHECK(snap_end.count == 0);
}

/* Each row, shone for ten frames through the sidecar the way the particle pass adds it. */
static void shine_row(const R_ParticleLight *row, int frames)
{
    for (int f = 0; f < frames; ++f) {
        R_LightsBeginFrame();
        R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
        R_LightsAddEx(0.0f, 0.0f, -50.0f, row->radius,
                           row->tint[0], row->tint[1], row->tint[2],
                           row->intensity, row->falloff, row->wrap, row->spec_scale, row->flags);
        R_LightsCommitFrame();
    }
}

static void test_on_versus_off(void)
{
    unsigned count = 0;
    const R_ParticleLight *table = R_ParticleLightTable(&count);
    for (unsigned i = 0; i < count; ++i) {
        const R_ParticleLight *row = &table[i];
        R_LightFrame snap;

        /* OFF: the original look, nothing is added to the frame. */
        R_LightsReset();
        R_LightsSetWeaponLighting(0);
        R_LightsSetPropLighting(0);
        shine_row(row, 10);
        R_LightsSnapshot(&snap);
        CHECK(snap.count == 0);

        /* ON: wider and brighter by the boost, clamped to the renderer's span, preserving bespoke shaping. Every
         * particle light is a weapon's, so the prop switch stays off. */
        R_LightsReset();
        R_LightsSetPropLighting(0);
        shine_row(row, 10);
        R_LightsSnapshot(&snap);
        CHECK(snap.count == 1);
        float want_radius = row->radius * R_LIGHT_BOOST_RADIUS;
        float want_intensity = row->intensity * R_LIGHT_BOOST_INTENSITY;
        if (want_radius > R_LIGHT_RADIUS_MAX) want_radius = R_LIGHT_RADIUS_MAX;
        if (want_intensity > R_LIGHT_INTENSITY_MAX) want_intensity = R_LIGHT_INTENSITY_MAX;
        CHECK(snap.lights[0].radius > row->radius && near_f(snap.lights[0].radius, want_radius));
        CHECK(snap.lights[0].intensity > row->intensity && near_f(snap.lights[0].intensity, want_intensity));
        CHECK(near_f(snap.lights[0].falloff, row->falloff));
        CHECK(near_f(snap.lights[0].wrap, row->wrap));
        CHECK(near_f(snap.lights[0].spec_scale, row->spec_scale));

        /* ON lasts longer: after the effect ends the light holds on, fading, for the afterglow. */
        int tail = 0;
        for (int f = 0; f < R_LIGHT_TAIL_MAX_FRAMES + 2; ++f) {
            R_LightsBeginFrame();
            R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
            R_LightsCommitFrame();
            R_LightsSnapshot(&snap);
            if (snap.count == 0) break;
            ++tail;
        }
        CHECK(tail == R_LightsTailFrames(10) && tail > 0);
    }
}

/* Deployed mines, traps, turrets and untriggered napalm shine no dynamic light: no row, marked dark, and the pool light
 * the game allocated for one leaves the frame. Their triggered forms and every flare still shine. */
static void test_deployed_ordnance_is_dark(void)
{
    unsigned count = 0;
    const unsigned *dark = R_ParticleLightDarkTable(&count);
    CHECK(count == sizeof k_dark_kinds / sizeof k_dark_kinds[0]);
    for (unsigned i = 1; i < count; ++i)
        CHECK(dark[i - 1] < dark[i]);
    for (unsigned i = 0; i < sizeof k_dark_kinds / sizeof k_dark_kinds[0]; ++i) {
        CHECK(R_ParticleLightDark(k_dark_kinds[i]));
        CHECK(R_ParticleLightFor(k_dark_kinds[i]) == NULL);
        CHECK(R_ViewmodelFlashLight(k_dark_kinds[i]) == NULL);
    }
    for (unsigned i = 0; i < sizeof k_triggered_and_flare_kinds / sizeof k_triggered_and_flare_kinds[0]; ++i) {
        const R_ParticleLight *r = R_ParticleLightFor(k_triggered_and_flare_kinds[i]);
        CHECK(!R_ParticleLightDark(k_triggered_and_flare_kinds[i]));
        CHECK(r != NULL && r->intensity >= 1.9f && r->radius >= 280.0f);
    }
    /* No row left in the catalog is a deployed mine light. */
    unsigned rows = 0;
    const R_ParticleLight *table = R_ParticleLightTable(&rows);
    for (unsigned i = 0; i < rows; ++i) {
        CHECK(!R_ParticleLightDark(table[i].type));
        if (table[i].flags & R_LIGHT_MINE)
            CHECK(table[i].type == 1039); /* the discharge alone keeps the trap kind */
    }
    /* Flares stay cleanly lit and keep their lifetime fade. */
    const unsigned flares[] = {86, 294, 1025, 1027};
    for (unsigned i = 0; i < 4; ++i) {
        const R_ParticleLight *f = R_ParticleLightFor(flares[i]);
        CHECK(f != NULL && (f->flags & R_LIGHT_FLARE) != 0 && f->tint[1] >= f->tint[0]);
    }
    CHECK(!R_ParticleLightDark(0) && !R_ParticleLightDark(0xFFFFFFFFu));

    /* Through the sidecar: a dark particle's pool light is added by Defs_SetupPointLights, then dropped by the
     * particle pass. The flare's and the blast's pool lights stay. */
    const R_WorldLightProfile *p = R_WorldLightProfileFor(R_WORLD_LIGHT_EFFECT);
    const R_ParticleLight *blast = R_ParticleLightFor(1006);
    REQUIRE(p != NULL && blast != NULL);
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    R_LightsAddWorld(0x80201000u, 0.0f, 0.0f, -60.0f, 180.0f, 1.0f, 0.2f, 0.1f, 1.0f,
                          p->falloff, p->wrap, p->spec_scale, p->flags); /* a PFM mine's pool light */
    R_LightsAddWorld(0x80201020u, 90.0f, 0.0f, -60.0f, 180.0f, 1.0f, 0.4f, 0.1f, 1.0f,
                          p->falloff, p->wrap, p->spec_scale, p->flags); /* napalm gel 1054 */
    R_LightsAddWorld(0x80201040u, -90.0f, 0.0f, -60.0f, 180.0f, 0.6f, 1.0f, 0.3f, 1.0f,
                          p->falloff, p->wrap, p->spec_scale, p->flags); /* a flare's pool light */
    R_LightsUpgradeSource(0x80201060u, 0.0f, 50.0f, -60.0f, blast->radius, blast->tint[0], blast->tint[1],
                               blast->tint[2], blast->intensity, blast->falloff, blast->wrap, blast->spec_scale,
                               blast->flags);
    R_LightsDropSource(0x80201000u);
    R_LightsDropSource(0x80201020u);
    R_LightsDropSource(0u); /* a particle with no pool light drops nothing */
    R_LightsCommitFrame();
    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 2);
    bool flare_seen = false, blast_seen = false;
    for (int i = 0; i < snap.count; ++i) {
        CHECK(snap.lights[i].source != 0x80201000u && snap.lights[i].source != 0x80201020u);
        flare_seen = flare_seen || snap.lights[i].source == 0x80201040u;
        blast_seen = blast_seen || snap.lights[i].source == 0x80201060u;
    }
    CHECK(flare_seen && blast_seen);
    /* A dropped mine leaves no afterglow either: it never reached a committed frame. */
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    R_LightsCommitFrame();
    R_LightsSnapshot(&snap);
    for (int i = 0; i < snap.count; ++i)
        CHECK(fabsf(snap.lights[i].pos[0]) > 1.0f || fabsf(snap.lights[i].pos[1]) > 1.0f);
    R_LightsReset();
}

/* The Mag 60 shot lights its own first person gun with a strong close flash (viewmodel only), far brighter on the gun
 * than the world flash alone, while the room takes the same world flash as before. */
static void test_mag60_viewmodel_flash(void)
{
    unsigned count = 0;
    const R_ParticleLight *table = R_ViewmodelFlashLightTable(&count);
    CHECK(count == 2);
    for (unsigned i = 1; i < count; ++i)
        CHECK(table[i - 1].type < table[i].type);
    const unsigned shots[2] = {1009, 1073};
    for (unsigned i = 0; i < 2; ++i) {
        const R_ParticleLight *world = R_ParticleLightFor(shots[i]);
        const R_ParticleLight *flash = R_ViewmodelFlashLight(shots[i]);
        CHECK(world != NULL && flash != NULL);
        if (!world || !flash)
            continue;
        CHECK((flash->flags & R_LIGHT_VIEWMODEL) != 0 && (flash->flags & R_LIGHT_MUZZLE) != 0);
        CHECK((flash->flags & R_LIGHT_SHADOW) == 0);
        CHECK((world->flags & R_LIGHT_VIEWMODEL) == 0); /* the room's flash is unchanged */
        CHECK(flash->intensity >= world->intensity * 1.8f);
        CHECK(flash->radius < world->radius); /* tight: the gun, not the room */
        CHECK(flash->tint[0] >= flash->tint[1] && flash->tint[1] > flash->tint[2]); /* warm white */
        CHECK(flash->spec_scale > world->spec_scale);
    }
    /* Bots have no first person gun, and no other weapon gains a viewmodel flash. */
    CHECK(R_ViewmodelFlashLight(1211) == NULL && R_ViewmodelFlashLight(1212) == NULL);
    CHECK(R_ViewmodelFlashLight(1017) == NULL && R_ViewmodelFlashLight(1065) == NULL);

    /* The frame carries both: the world flash for every draw and the viewmodel flash for the gun alone. */
    const R_ParticleLight *world = R_ParticleLightFor(1009);
    const R_ParticleLight *flash = R_ViewmodelFlashLight(1009);
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    R_LightsAddEx(6.0f, -4.0f, -24.0f, world->radius, world->tint[0], world->tint[1], world->tint[2],
                       world->intensity, world->falloff, world->wrap, world->spec_scale, world->flags);
    R_LightsAddEx(6.0f, -4.0f, -24.0f, flash->radius, flash->tint[0], flash->tint[1], flash->tint[2],
                       flash->intensity, flash->falloff, flash->wrap, flash->spec_scale, flash->flags);
    R_LightsCommitFrame();
    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 2);
    int viewmodel = 0;
    for (int i = 0; i < snap.count; ++i)
        viewmodel += (snap.lights[i].flags & R_LIGHT_VIEWMODEL) != 0;
    CHECK(viewmodel == 1);
    R_LightsReset();
}

/* The third person Minigun flash is slightly lower than it was: 8 to 16 percent less intensity and less wall wrap, so
 * the model and its holder stop blowing out, while it stays the brightest rapid fire flash. The first person flash
 * (1065) keeps its strength. */
static void test_minigun_third_person_slightly_lower(void)
{
    const R_ParticleLight *minigun = R_ParticleLightFor(1017);
    const R_ParticleLight *minigun_ai = R_ParticleLightFor(1227);
    const R_ParticleLight *assault = R_ParticleLightFor(1075);
    const R_ParticleLight *fp = R_ParticleLightFor(1065);
    CHECK(minigun && minigun_ai && assault && fp);
    if (!minigun || !minigun_ai || !assault || !fp)
        return;
    const float ratio = minigun->intensity / MINIGUN_PRIOR_INTENSITY;
    const float ratio_ai = minigun_ai->intensity / MINIGUN_AI_PRIOR_INTENSITY;
    CHECK(ratio >= 0.84f && ratio <= 0.92f);
    CHECK(ratio_ai >= 0.84f && ratio_ai <= 0.92f);
    CHECK(minigun->wrap < MINIGUN_PRIOR_WRAP && minigun_ai->wrap < MINIGUN_PRIOR_WRAP);
    CHECK(minigun->radius >= 300.0f); /* the room still sees a big flash */
    CHECK(minigun->intensity > assault->intensity);
    CHECK(fabsf(fp->intensity - 2.18f) < 1e-3f && fabsf(fp->radius - 272.0f) < 1e-3f);
}

/* A table asked for without a count is still the table, and the flare decay reaches the same curve at 37 Hz and 984 Hz
 * and refuses a time that is not finite. */
static void test_refusals_and_decay_rates(void)
{
    CHECK(R_ParticleLightTable(NULL) != NULL && R_ParticleLightDarkTable(NULL) != NULL);
    CHECK(R_ViewmodelFlashLightTable(NULL) != NULL && R_PickupLightTable(NULL) != NULL);
    R_FlareLifetimeDecay(0.0f, 180.0f, NULL, NULL);

    float scale = 0.0f, radius = 0.0f;
    R_FlareLifetimeDecay(NAN, 180.0f, &scale, &radius);
    CHECK(near_f(scale, 1.0f) && near_f(radius, 1.0f));
    R_FlareLifetimeDecay(1.0f, INFINITY, &scale, &radius);
    CHECK(near_f(scale, 1.0f) && near_f(radius, 1.0f));

    const int rates[] = {37, 984};
    float half[2] = {0.0f, 0.0f};
    for (int r = 0; r < 2; ++r) {
        const float total = (float)(rates[r] * 2);
        float last = 2.0f;
        for (int frame = 0; frame <= rates[r] * 2; ++frame) {
            R_FlareLifetimeDecay((float)frame, total, &scale, &radius);
            CHECK(scale <= last);
            last = scale;
            if (frame == rates[r])
                half[r] = scale;
        }
        CHECK(near_f(last, 0.0f));
    }
    CHECK(near_f(half[0], half[1]));
}

int main(void)
{
    test_refusals_and_decay_rates();
    test_deployed_ordnance_is_dark();
    test_mag60_viewmodel_flash();
    test_minigun_third_person_slightly_lower();
    test_table_shape_and_bounds();
    test_zero_flat_uniform_weapon_defaults();
    test_artistic_benchmarks();
    test_rows_by_identity();
    test_world_light_kinds();
    test_world_light_shape_ignores_colour();
    test_held_weapon_descriptors();
    test_held_weapon_glow_is_viewmodel_only();
    test_flare_lifetime_fade_curve();
    test_on_versus_off();
    if (failures) return 1;
    (void)printf("test_particle_lights: PASS\n");
    return 0;
}
