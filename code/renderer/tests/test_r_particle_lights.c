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
    1044, 1046, 1049, 1051, 1061, 1069, 1070, 1072, 1073, 1074, 1075, 1079, 1081,
    1200, 1201, 1204, 1211, 1212, 1217, 1218, 1220, 1221, 1225, 1226, 1227, 1229, 1232,
    1233, 1235, 1242, 1245, 1248, 1251,
};

/* Own-light kinds that carry a legacy pool handle and must upgrade in place (upgrades_own == 1). */
static const unsigned k_own_light_kinds[] = {1000, 1001, 1002, 1006, 1019, 1022, 1027, 1032, 1044, 1070, 1072};

/* Deployed mines, traps, turrets and waiting napalm gel: no dynamic light, not even their own pool light. */
static const unsigned k_dark_kinds[] = {12, 15, 34, 205, 1007, 1026, 1028, 1034, 1035, 1036, 1038, 1054, 1078, 1084};

/* What those turn into when set off, and the flares, all stay lit: shock discharge, mine clearing pulse, blast flashes,
 * flare shots and stuck flares. */
static const unsigned k_triggered_and_flare_kinds[] = {1039, 87, 100, 1001, 1002, 1006, 1070, 1072, 1025, 1027, 86, 294};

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

/* Every effect of the table has its row in the spec but those the artist left dark, and a burst fades as the spec says. */
static void test_shots_of_the_spec(void)
{
    unsigned count = 0, dark = 0;
    const R_ParticleLight *table = R_ParticleLightTable(&count);
    for (unsigned i = 0; i < count; ++i)
        dark += R_ShotFor(table[i].type) == NULL;
    CHECK(dark == 3); /* dust 1010 and gas 1061 and 1226 */
    CHECK(R_ShotFor(1010) == NULL && R_ShotFor(1061) == NULL && R_ShotFor(1226) == NULL && R_ShotFor(0) == NULL);
    CHECK(R_ShotFor(1009) == R_ShotFor(1211) && near_f(R_ShotFor(1009)->strength, 1.8f) &&
          near_f(R_ShotFor(1009)->size, 0.5f) && near_f(R_ShotFor(7)->strength, 2.8f));
    /* A flash is a pale gold white, and no gun lights a room as a lamp does. */
    static const unsigned powder[] = {7, 1009, 1017, 1283};
    for (size_t i = 0; i < sizeof powder / sizeof powder[0]; ++i)
        CHECK(R_ShotFor(powder[i])->color[2] >= 0.55f && R_ShotFor(powder[i])->color[2] < R_ShotFor(powder[i])->color[0]);
    CHECK(near_f(R_ShotFor(1004)->strength, 3.0f) && near_f(R_ShotFor(1004)->size, 0.6f));
    CHECK(near_f(R_ShotFor(1025)->strength, 3.0f) && !R_ShotFor(1025)->own_color);
    CHECK(near_f(R_ShotFor(1015)->range, 4.0f) && (R_ShotFor(1283)->flags & R_LIGHT_SHADOW) == 0);
    const R_Shot *blast = R_ShotFor(1002);
    /* These two kept the light of the cartridge, pale and 160 metres wide, and it took the colour of a whole room. */
    CHECK(R_ShotFor(1070) == blast && R_ShotFor(1072) == blast && blast->burst && blast->range < 8.0f);
    CHECK(blast->own_color && blast->color[0] > 4.0f * blast->color[2]);
    CHECK(near_f(R_ShotShare(blast, 0.05f), 1.0f) && near_f(R_ShotShare(blast, 0.23f), 0.5f));
    CHECK(R_ShotShare(blast, 0.4f) == 0.0f && R_ShotShare(R_ShotFor(1009), 9.0f) == 0.0f &&
          near_f(R_ShotShare(R_ShotFor(1009), 0.025f), 0.5f) && R_ShotShare(R_ShotFor(1004), 9.0f) == 1.0f && R_ShotShare(NULL, 0.0f) == 0.0f);

    R_LightFrame snap;
    const float at[3] = {1.0f, 2.0f, 3.0f}, white[3] = {1.0f, 1.0f, 1.0f};
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsAddShot(0x80203000u, 0u, at, blast, white, 1.0f);
    R_LightsAddShot(0x80203000u, 0u, at, blast, white, 0.5f); /* the same source shines once */
    R_LightsAddShot(0u, 0u, at, R_ShotFor(1283), white, 1.0f);
    R_LightsAddShot(0u, 0u, (const float[3]){NAN, 0.0f, 0.0f}, blast, white, 1.0f);
    R_LightsCommitFrame();
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 2);
    CHECK(near_f(snap.lights[0].intensity, 10.0f) && near_f(snap.lights[0].radius, 350.0f) && near_f(snap.lights[0].size, 30.0f));
    CHECK(near_f(snap.lights[0].color[1], 0.55f) && (snap.lights[0].flags & R_LIGHT_SPEC) != 0);
    R_LightsReset();

    /* One blast is made of several effects in one place and shines once, as its brightest. Another blast shines too. */
    const float beside[3] = {21.0f, 2.0f, 3.0f}, away[3] = {201.0f, 2.0f, 3.0f};
    R_LightsBeginFrame();
    R_LightsAddShot(0x80203000u, 0u, at, blast, white, 0.5f);
    R_LightsAddShot(0x80203100u, 0u, beside, blast, white, 1.0f);
    R_LightsAddShot(0x80203200u, 0u, at, blast, white, 0.25f);
    R_LightsAddShot(0x80203300u, 0u, away, blast, white, 0.125f);
    R_LightsCommitFrame();
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 2 && near_f(snap.lights[0].intensity + snap.lights[1].intensity, 22.5f));
    R_LightsReset();
}

/* What a light of one row gives a surface that faces it, some metres away. */
static float light_at(const R_Shot *shot, float metres)
{
    return shot->strength / (metres * metres + shot->size * shot->size);
}

/* A flash stands ahead of the barrel, and never in the wall that it aims at. */
static void test_flash_leaves_the_barrel(void)
{
    const R_Shot *gun = R_ShotFor(1017);
    REQUIRE(gun != NULL);
    CHECK(R_ShotFor(1065) == gun && R_ShotFor(1227) == gun && gun != R_ShotFor(1009));
    CHECK(gun->lead > R_ShotFor(1009)->lead && R_ShotFor(1009)->lead > 0.0f);

    const float at[3] = {10.0f, 20.0f, 30.0f};
    float out[3];
    R_ShotPlace(gun, at, (const float[3]){10.0f, 20.0f, 1030.0f}, out);
    CHECK(near_f(out[0], 10.0f) && near_f(out[1], 20.0f) && near_f(out[2], 30.0f + gun->lead * R_SHOT_METRE));
    R_ShotPlace(gun, at, (const float[3]){10.0f, 20.0f, 50.0f}, out);
    CHECK(near_f(out[2], 40.0f)); /* half the way to a wall in front of the barrel */
    R_ShotPlace(gun, at, at, out);
    CHECK(near_f(out[0], 10.0f) && near_f(out[1], 20.0f) && near_f(out[2], 30.0f));
    R_ShotPlace(gun, at, (const float[3]){NAN, 0.0f, 0.0f}, out);
    CHECK(near_f(out[0], 10.0f) && near_f(out[1], 20.0f) && near_f(out[2], 30.0f));
}

/* The chest of a big fighter is taken as 1.2 metres behind the barrel. It would take 1.2 of a machine gun flash there, over
 * white, and takes under a tenth. */
static void test_shooter_is_not_washed_out(void)
{
    static const unsigned flashes[] = {7, 1009, 1017, 1065, 1073, 1075, 1079, 1081, 1211, 1212, 1217, 1218, 1220, 1227};
    static const float CHEST = 1.2f;
    for (size_t i = 0; i < sizeof flashes / sizeof flashes[0]; ++i) {
        const R_Shot *shot = R_ShotFor(flashes[i]);
        REQUIRE(shot != NULL);
        const float before = light_at(shot, CHEST), now = light_at(shot, CHEST + shot->lead) * R_SHOT_SELF_SHARE;
        CHECK(shot->held && now < before * 0.12f && now < 0.4f);
    }
    const R_Shot *gun = R_ShotFor(1017);
    CHECK(light_at(gun, CHEST + gun->lead) * R_SHOT_SELF_SHARE < 0.1f);
    /* A blast lights all alike, its owner too. */
    CHECK(!R_ShotFor(1002)->held && !R_ShotFor(1025)->held && !R_ShotCarriedLamp()->held);
}

/* A light knows who fired it, and two shooters side by side keep a flash each. */
static void test_shooter_travels_with_the_light(void)
{
    const float at[3] = {1.0f, 2.0f, 3.0f}, beside[3] = {21.0f, 2.0f, 3.0f}, white[3] = {1.0f, 1.0f, 1.0f};
    const R_Shot *gun = R_ShotFor(1017);
    R_LightFrame snap;
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsAddShot(0x1000u, 7u, at, gun, white, 0.5f);
    R_LightsAddShot(0x2000u, 7u, beside, gun, white, 1.0f); /* the same gun flashes once */
    R_LightsAddShot(0x3000u, 8u, beside, gun, white, 1.0f);
    R_LightsAddShot(0x4000u, 7u, at, R_ShotFor(1002), white, 1.0f);
    R_LightsCommitFrame();
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 3 && snap.lights[0].shooter == 7u && near_f(snap.lights[0].intensity, 2.0f));
    CHECK(snap.lights[1].shooter == 8u && snap.lights[2].shooter == 0u);
    R_LightsReset();
}

/* Every flash adds a light on the weapon in the hand, rapid fire the most, and that light shines on nothing else. */
static void test_flash_lights_the_hand(void)
{
    R_Shot hand = {0};
    CHECK(!R_ShotInHand(NULL, &hand) && !R_ShotInHand(R_ShotFor(1013), &hand) && !R_ShotInHand(R_ShotFor(1002), &hand));
    REQUIRE(R_ShotInHand(R_ShotFor(1009), &hand));
    const float single = hand.strength;
    const R_Shot *gun = R_ShotFor(1065);
    REQUIRE(R_ShotInHand(gun, &hand));
    CHECK(hand.strength > gun->strength && hand.strength > single && !hand.held && hand.lead > 0.0f && near_f(hand.life, gun->life));
    CHECK((hand.flags & R_LIGHT_VIEWMODEL) != 0 && (hand.flags & R_LIGHT_SHADOW) == 0);
}

/* The sprite of a flash is lifted and keeps its hue. Smoke of the same effect, which lives longer, is not. */
static void test_flash_sprite_glows(void)
{
    CHECK(near_f(R_ShotGlow(R_ShotFor(1017), 3), 1.0f) && R_ShotGlow(R_ShotFor(1009), 3) > 0.5f);
    CHECK(R_ShotGlow(R_ShotFor(1017), 30) == 0.0f && R_ShotGlow(R_ShotFor(1013), 3) == 0.0f && R_ShotGlow(NULL, 3) == 0.0f);
    CHECK(R_ShotLift(0, 1.0f) == 0 && R_ShotLift(255, 1.0f) == 255 && R_ShotLift(128, 0.0f) == 128);
    CHECK(R_ShotLift(128, 1.0f) == 192 && R_ShotLift(200, 1.0f) > R_ShotLift(100, 1.0f));
    CHECK(R_ShotLift(100, 9.0f) == R_ShotLift(100, 1.0f));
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
    CHECK(R_PickupLightTable(NULL) != NULL);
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
    test_minigun_third_person_slightly_lower();
    test_table_shape_and_bounds();
    test_zero_flat_uniform_weapon_defaults();
    test_artistic_benchmarks();
    test_rows_by_identity();
    test_shots_of_the_spec();
    test_flash_leaves_the_barrel();
    test_shooter_is_not_washed_out();
    test_shooter_travels_with_the_light();
    test_flash_lights_the_hand();
    test_flash_sprite_glows();
    test_world_light_kinds();
    test_world_light_shape_ignores_colour();
    test_flare_lifetime_fade_curve();
    test_on_versus_off();
    if (failures) return 1;
    (void)printf("test_particle_lights: PASS\n");
    return 0;
}
