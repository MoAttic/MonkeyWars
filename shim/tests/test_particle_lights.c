/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Validate the art-directed per-use-case dynamic lighting catalog across every weapon, AI variant,
 * flare, wall mine, red hammer, explosion, spark, pickup, and pool light kind. */
#include "../gfx/n64c_lights.h"
#include "../gfx/n64c_particle_lights.h"

#include <math.h>
#include <stdio.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FAIL %s:%d: %s\n", __func__, __LINE__, #cond); ++failures; } } while (0)

/* Complete weapon primary/alternate fire kinds from g_weaponInfoByType[0..21] plus AI variants. */
static const unsigned k_all_weapon_fire_kinds[] = {
    7, 297,
    1000, 1003, 1004, 1007, 1009, 1013, 1015, 1017, 1019, 1022, 1023, 1025, 1027, 1029, 1032,
    1034, 1036, 1038, 1044, 1046, 1049, 1051, 1061, 1069, 1073, 1074, 1075, 1079, 1081,
    1200, 1201, 1204, 1211, 1212, 1217, 1218, 1220, 1221, 1225, 1226, 1227, 1229, 1232,
    1233, 1235, 1242, 1245, 1248, 1251,
};

/* Own-light kinds that carry an N64 pool handle and must upgrade in place (upgrades_own == 1). */
static const unsigned k_own_light_kinds[] = {1000, 1001, 1002, 1006, 1019, 1022, 1027, 1032, 1044};

static int near_f(float a, float b) { return fabsf(a - b) < 1e-3f; }

static void test_table_shape_and_bounds(void)
{
    unsigned count = 0;
    const N64cParticleLight *table = n64c_particle_light_table(&count);
    CHECK(count >= 60);
    for (unsigned i = 1; i < count; ++i)
        CHECK(table[i - 1].type < table[i].type); /* strictly sorted and unique for binary search */
    for (unsigned i = 0; i < count; ++i) {
        const N64cParticleLight *r = &table[i];
        CHECK(n64c_particle_light(r->type) == r);
        CHECK(r->radius >= 80.0f && r->radius <= 650.0f);
        CHECK(r->intensity >= 0.4f && r->intensity <= 4.0f);
        CHECK(r->falloff >= N64C_LIGHT_FALLOFF_MIN && r->falloff <= N64C_LIGHT_FALLOFF_MAX);
        CHECK(r->wrap >= N64C_LIGHT_WRAP_MIN && r->wrap <= N64C_LIGHT_WRAP_MAX);
        CHECK(r->spec_scale >= N64C_LIGHT_SPEC_MIN && r->spec_scale <= N64C_LIGHT_SPEC_MAX);
        CHECK(r->tint[0] >= 0.0f && r->tint[0] <= 1.0f);
        CHECK(r->tint[1] >= 0.0f && r->tint[1] <= 1.0f);
        CHECK(r->tint[2] >= 0.0f && r->tint[2] <= 1.0f);
        CHECK(r->tint[0] + r->tint[1] + r->tint[2] > 0.5f);
        CHECK(r->tint_mix >= 0.0f && r->tint_mix <= 1.0f);
        CHECK(r->flags != 0);
    }

    unsigned pcount = 0;
    const N64cParticleLight *ptable = n64c_pickup_light_table(&pcount);
    CHECK(pcount >= 30);
    for (unsigned i = 1; i < pcount; ++i)
        CHECK(ptable[i - 1].type < ptable[i].type);
    for (unsigned i = 0; i < pcount; ++i) {
        const N64cParticleLight *p = &ptable[i];
        CHECK(n64c_pickup_light(p->type) == p);
        CHECK((p->flags & N64C_LIGHT_PICKUP) != 0);
        CHECK((p->flags & N64C_LIGHT_SHADOW) == 0);
        CHECK(p->radius >= 80.0f && p->radius <= 160.0f);
        CHECK(p->intensity >= 0.50f && p->intensity <= 1.25f);
    }
}

static void test_zero_flat_uniform_weapon_defaults(void)
{
    unsigned count = 0;
    const N64cParticleLight *table = n64c_particle_light_table(&count);
    /* No row may carry the old flat shared FIRE_RADIUS=170.0f / FIRE_INTENSITY=1.15f pair. */
    for (unsigned i = 0; i < count; ++i) {
        CHECK(!(near_f(table[i].radius, 170.0f) && near_f(table[i].intensity, 1.15f)));
    }

    /* Count distinct (radius, intensity) profiles and distinct falloff curves across weapon rows. */
    unsigned distinct_ri = 0;
    unsigned distinct_falloff = 0;
    for (unsigned i = 0; i < sizeof k_all_weapon_fire_kinds / sizeof k_all_weapon_fire_kinds[0]; ++i) {
        const N64cParticleLight *a = n64c_particle_light(k_all_weapon_fire_kinds[i]);
        CHECK(a != NULL);
        if (!a) continue;
        int seen_ri = 0, seen_fo = 0;
        for (unsigned j = 0; j < i; ++j) {
            const N64cParticleLight *b = n64c_particle_light(k_all_weapon_fire_kinds[j]);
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
    /* 1. Minigun (1017 player, 1227 AI, 1065 FP flash): bright, punchy warm-amber, shadow casting. */
    const N64cParticleLight *minigun = n64c_particle_light(1017);
    const N64cParticleLight *minigun_ai = n64c_particle_light(1227);
    const N64cParticleLight *fp_muzzle = n64c_particle_light(1065);
    const N64cParticleLight *mag60 = n64c_particle_light(1009);
    const N64cParticleLight *assault = n64c_particle_light(1075);
    CHECK(minigun != NULL && minigun_ai != NULL && fp_muzzle != NULL && mag60 != NULL && assault != NULL);
    CHECK(minigun->radius >= 300.0f && minigun->intensity >= 2.45f);
    CHECK(minigun->tint[0] > minigun->tint[1] && minigun->tint[1] > minigun->tint[2]); /* warm amber */
    CHECK((minigun->flags & (N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW)) == (N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW));
    CHECK(minigun->intensity > assault->intensity + 0.7f);
    CHECK(minigun->intensity > mag60->intensity + 0.9f);
    CHECK(minigun_ai->radius >= 300.0f && minigun_ai->intensity >= 2.40f);
    CHECK(fp_muzzle->radius >= 260.0f && fp_muzzle->intensity >= 2.0f);

    /* 2. Flares (1025 primary, 1027 alt super-flare, 86/294 stuck flares):
     * tasteful radioactive glow (brighter and wider than old 170/1.15, never overdone/blinding). */
    const N64cParticleLight *flare_p = n64c_particle_light(1025);
    const N64cParticleLight *flare_a = n64c_particle_light(1027);
    const N64cParticleLight *flare_wall_86 = n64c_particle_light(86);
    const N64cParticleLight *flare_wall_294 = n64c_particle_light(294);
    CHECK(flare_p != NULL && flare_a != NULL && flare_wall_86 != NULL && flare_wall_294 != NULL);
    CHECK(flare_p->radius >= 320.0f && flare_p->radius <= 380.0f);
    CHECK(flare_p->intensity >= 1.85f && flare_p->intensity <= 2.30f);
    CHECK(flare_p->falloff <= 1.42f && flare_p->wrap >= 0.50f);
    CHECK(flare_a->radius > flare_p->radius && flare_a->intensity > flare_p->intensity);
    CHECK(flare_a->radius <= 430.0f && flare_a->intensity <= 2.60f);
    /* Tasteful radioactive yellow-green tint: green dominant over red and blue. */
    CHECK(flare_p->tint[1] > flare_p->tint[0] && flare_p->tint[0] > flare_p->tint[2]);
    CHECK(flare_a->tint[1] > flare_a->tint[0] && flare_a->tint[0] > flare_a->tint[2]);
    CHECK((flare_p->flags & (N64C_LIGHT_FLARE | N64C_LIGHT_SHADOW)) == (N64C_LIGHT_FLARE | N64C_LIGHT_SHADOW));
    CHECK(flare_wall_86->wrap >= 0.54f && flare_wall_294->wrap >= 0.56f);

    /* 3. Wall Mines (1034 PFM Mine, 34 armed collider, 15/205 wall-stuck, 1038 Iron Claw/Teleport, 1039 shock):
     * dramatically brighter with strong grazing wall-wrap so wall surfaces light up unmistakably. */
    const N64cParticleLight *pfm_mine = n64c_particle_light(1034);
    const N64cParticleLight *armed_mine = n64c_particle_light(34);
    const N64cParticleLight *stuck_mine_15 = n64c_particle_light(15);
    const N64cParticleLight *stuck_mine_205 = n64c_particle_light(205);
    const N64cParticleLight *claw_mine = n64c_particle_light(1038);
    const N64cParticleLight *shock_trap = n64c_particle_light(1039);
    CHECK(pfm_mine && armed_mine && stuck_mine_15 && stuck_mine_205 && claw_mine && shock_trap);
    CHECK(pfm_mine->radius >= 340.0f && pfm_mine->intensity >= 2.70f && pfm_mine->wrap >= 0.68f && pfm_mine->falloff <= 1.30f);
    CHECK(armed_mine->radius >= 335.0f && armed_mine->intensity >= 2.65f && armed_mine->wrap >= 0.68f);
    CHECK(stuck_mine_15->wrap >= 0.68f && stuck_mine_205->wrap >= 0.68f);
    CHECK(claw_mine->radius >= 320.0f && claw_mine->intensity >= 2.45f && claw_mine->wrap >= 0.65f);
    CHECK(claw_mine->tint[2] > claw_mine->tint[0]); /* electric blue trap vs crimson PFM */
    CHECK(pfm_mine->tint[0] > 0.90f && pfm_mine->tint[1] < 0.25f); /* unmistakable vivid red wall mine */
    CHECK((pfm_mine->flags & (N64C_LIGHT_MINE | N64C_LIGHT_SHADOW)) == (N64C_LIGHT_MINE | N64C_LIGHT_SHADOW));

    /* 4. Red Hammer (Warhammer, weapon 0): vivid rich red idle glow and stronger swing surge. */
    const N64cHeldWeaponLight *hammer = n64c_held_weapon_light(0);
    CHECK(hammer != NULL);
    const N64cParticleLight *hammer_idle = n64c_held_weapon_light_profile(hammer, 1);
    const N64cParticleLight *hammer_swing = n64c_held_weapon_light_profile(hammer, 4);
    CHECK(hammer_idle != NULL && hammer_swing != NULL);
    CHECK(n64c_held_weapon_light(5) == NULL && n64c_held_weapon_light(6) == NULL && n64c_held_weapon_light(-1) == NULL);
    CHECK(hammer_idle->tint[0] >= 0.95f && hammer_idle->tint[1] <= 0.15f && hammer_idle->tint[2] <= 0.10f);
    CHECK(hammer_swing->tint[0] >= 0.95f && hammer_swing->tint[1] <= 0.16f && hammer_swing->tint[2] <= 0.10f);
    CHECK(hammer_swing->intensity > hammer_idle->intensity + 0.75f);
    CHECK(hammer_swing->radius > hammer_idle->radius + 80.0f);
    CHECK((hammer_swing->flags & (N64C_LIGHT_MELEE | N64C_LIGHT_SHADOW)) == (N64C_LIGHT_MELEE | N64C_LIGHT_SHADOW));

    /* 5. Chromatic identity across all other weapon families. */
    const N64cParticleLight *shotgun_p = n64c_particle_light(7);
    const N64cParticleLight *shotgun_a = n64c_particle_light(1081);
    const N64cParticleLight *plasma_p = n64c_particle_light(1013);
    const N64cParticleLight *freeze_p = n64c_particle_light(1029);
    const N64cParticleLight *freeze_a = n64c_particle_light(1051);
    const N64cParticleLight *inflator_p = n64c_particle_light(1032);
    const N64cParticleLight *chest_p = n64c_particle_light(1023);
    const N64cParticleLight *scorpion = n64c_particle_light(1004);
    const N64cParticleLight *napalm = n64c_particle_light(1007);
    const N64cParticleLight *emaciator_a = n64c_particle_light(1022);
    const N64cParticleLight *tek_p = n64c_particle_light(1000);
    const N64cParticleLight *tek_a = n64c_particle_light(1003);
    const N64cParticleLight *tranq = n64c_particle_light(1061);
    const N64cParticleLight *razor_p = n64c_particle_light(1044);
    const N64cParticleLight *razor_a = n64c_particle_light(1069);
    const N64cParticleLight *bore = n64c_particle_light(297);
    const N64cParticleLight *spark = n64c_particle_light(1283);
    const N64cParticleLight *ricochet = n64c_particle_light(1010);
    CHECK(shotgun_p && shotgun_a && plasma_p && freeze_p && freeze_a && inflator_p && chest_p);
    CHECK(scorpion && napalm && emaciator_a && tek_p && tek_a && tranq && razor_p && razor_a && bore && spark && ricochet);
    CHECK(shotgun_a->intensity > shotgun_p->intensity);
    CHECK(plasma_p->tint[2] > plasma_p->tint[0]);       /* electric cyan-blue */
    CHECK(freeze_p->tint[2] > freeze_p->tint[0]);       /* glacial blue */
    CHECK(freeze_a->radius > freeze_p->radius);         /* cryo-nova wider than frost beam */
    CHECK(inflator_p->tint[1] > inflator_p->tint[0]);   /* bio-lime green */
    CHECK(chest_p->tint[0] > chest_p->tint[1]);         /* visceral crimson-amber */
    CHECK(scorpion->radius >= 330.0f);                  /* heavy rocket backblast */
    CHECK(napalm->tint[0] > napalm->tint[1] && napalm->tint[1] > napalm->tint[2]); /* molten orange */
    CHECK(emaciator_a->tint[2] > emaciator_a->tint[1]); /* ultraviolet-magenta */
    CHECK(tek_p->tint[1] > tek_p->tint[0]);             /* emerald-cyan tek bolt */
    CHECK(tek_a->tint[0] > tek_a->tint[2]);             /* orange explosive tek bolt */
    CHECK(tranq->tint[1] > tranq->tint[0]);             /* toxic-teal tranquilizer */
    CHECK(bore->tint[1] > bore->tint[0]);               /* emerald lock-on */
    CHECK((spark->flags & N64C_LIGHT_SHADOW) == 0);     /* sparks do not cast hard shadows */
    CHECK(ricochet->intensity < spark->intensity);      /* subtle grey ricochet puff */
}

static void test_rows_by_identity(void)
{
    for (unsigned i = 0; i < sizeof k_all_weapon_fire_kinds / sizeof k_all_weapon_fire_kinds[0]; ++i)
        CHECK(n64c_particle_light(k_all_weapon_fire_kinds[i]) != NULL);
    for (unsigned i = 0; i < sizeof k_own_light_kinds / sizeof k_own_light_kinds[0]; ++i) {
        const N64cParticleLight *r = n64c_particle_light(k_own_light_kinds[i]);
        CHECK(r != NULL && r->upgrades_own == 1);
    }
    /* The damage effect (233) is dark red and a held weapon effect: not a light. */
    CHECK(n64c_particle_light(233) == NULL);
    CHECK(n64c_particle_light(0) == NULL);
    CHECK(n64c_particle_light(0xFFFFFFFFu) == NULL);

    /* Pickups: health, ultra health, ammo, powerup, special all distinct and dimmer than combat flashes. */
    const N64cParticleLight *hp = n64c_pickup_light(0x06A6u);
    const N64cParticleLight *ultra = n64c_pickup_light(0x06A8u);
    const N64cParticleLight *ammo = n64c_pickup_light(0x0BC6u);
    const N64cParticleLight *mine_pu = n64c_pickup_light(0x084Cu);
    const N64cParticleLight *core = n64c_pickup_light(0x0BD7u);
    CHECK(hp && ultra && ammo && mine_pu && core);
    CHECK(hp->tint[1] > hp->tint[0]);
    CHECK(ultra->intensity > hp->intensity);
    CHECK(ammo->tint[0] > ammo->tint[2]);
    CHECK(mine_pu->tint[0] > mine_pu->tint[1]);
    CHECK(core->intensity < n64c_particle_light(1017)->intensity);
    CHECK(n64c_pickup_light(0) == NULL);
}

static void test_world_light_kinds(void)
{
    /* Every kind has a profile, and nothing outside the kinds does. */
    for (unsigned k = 0; k < N64C_WORLD_LIGHT_KIND_COUNT; ++k) {
        const N64cWorldLightProfile *p = n64c_world_light_profile(k);
        CHECK(p != NULL);
        CHECK(p != NULL && (p->flags & N64C_LIGHT_WORLD) != 0);
        CHECK(p != NULL && p->falloff >= N64C_LIGHT_FALLOFF_MIN && p->falloff <= N64C_LIGHT_FALLOFF_MAX);
        CHECK(p != NULL && p->wrap >= N64C_LIGHT_WRAP_MIN && p->wrap <= N64C_LIGHT_WRAP_MAX);
        CHECK(p != NULL && p->spec_scale >= N64C_LIGHT_SPEC_MIN && p->spec_scale <= N64C_LIGHT_SPEC_MAX);
    }
    CHECK(n64c_world_light_profile(N64C_WORLD_LIGHT_KIND_COUNT) == NULL);
    CHECK(n64c_world_light_profile(0xFFFFFFFFu) == NULL);

    /* An effect light keeps the renderer defaults. */
    const N64cWorldLightProfile *effect = n64c_world_light_profile(N64C_WORLD_LIGHT_EFFECT);
    CHECK(effect->falloff == N64C_LIGHT_FALLOFF_DEFAULT && effect->wrap == N64C_LIGHT_WRAP_DEFAULT &&
          effect->spec_scale == N64C_LIGHT_SPEC_DEFAULT);
    CHECK(effect->flags == (N64C_LIGHT_WORLD | N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW));

    /* The player's lamps cast shadows and are no blast. The mode light is the wider glow of the two. */
    const N64cWorldLightProfile *range = n64c_world_light_profile(N64C_WORLD_LIGHT_PLAYER_RANGE);
    const N64cWorldLightProfile *mode = n64c_world_light_profile(N64C_WORLD_LIGHT_PLAYER_MODE);
    CHECK(range->flags == (N64C_LIGHT_WORLD | N64C_LIGHT_SHADOW));
    CHECK(mode->flags == (N64C_LIGHT_WORLD | N64C_LIGHT_SHADOW));
    CHECK(range->falloff < effect->falloff && mode->falloff < range->falloff);
    CHECK(mode->wrap > range->wrap);
}

/* A pool light's shape comes from its kind alone: two lights of one kind and different colours get one shape, and the
 * shape holds nothing that scales the game's radius or intensity. */
static void test_world_light_shape_ignores_colour(void)
{
    const N64cWorldLightProfile *p = n64c_world_light_profile(N64C_WORLD_LIGHT_EFFECT);
    n64c_lights_reset();
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    n64c_lights_add_world(0x80203000u, 0.0f, 0.0f, -50.0f, 200.0f, 1.0f, 0.15f, 0.10f, 1.0f,
                          p->falloff, p->wrap, p->spec_scale, p->flags);
    n64c_lights_add_world(0x80203020u, 0.0f, 0.0f, -350.0f, 200.0f, 0.20f, 0.60f, 1.0f, 1.0f,
                          p->falloff, p->wrap, p->spec_scale, p->flags);
    n64c_lights_commit_frame();
    N64cLightFrame snap;
    n64c_lights_snapshot(&snap);
    CHECK(snap.count == 2);
    for (int i = 0; i < snap.count && i < 2; ++i) {
        CHECK(fabsf(snap.lights[i].radius - 200.0f * N64C_LIGHT_BOOST_RADIUS) < 1e-3f);
        CHECK(fabsf(snap.lights[i].intensity - N64C_LIGHT_BOOST_INTENSITY) < 1e-3f);
        CHECK(snap.lights[i].falloff == snap.lights[0].falloff && snap.lights[i].wrap == snap.lights[0].wrap);
        CHECK(snap.lights[i].flags == snap.lights[0].flags);
    }
    CHECK(snap.lights[0].source == 0x80203000u && snap.lights[1].source == 0x80203020u);
}

static void test_held_weapon_descriptors(void)
{
    const N64cHeldWeaponLight *hammer = n64c_held_weapon_light(0);
    CHECK(hammer != NULL);
    if (hammer == NULL)
        return;
    CHECK(hammer->weapon_id == 0);
    CHECK(hammer->attack_state_first == 3 && hammer->attack_state_last == 5);
    CHECK(hammer->grip_eye_fraction > 0.0f && hammer->grip_eye_fraction <= 1.0f);

    /* The ready, release and reset states rest. Each attack state swings. */
    for (int state = 0; state <= 7; ++state) {
        const int swinging = state >= 3 && state <= 5;
        const N64cParticleLight *view = n64c_held_weapon_light_profile(hammer, state);
        CHECK(view == (swinging ? &hammer->view_swing : &hammer->view_idle));
        /* Every profile of the red hammer glows on the first person viewmodel alone, never on the character. */
        CHECK(view != NULL && (view->flags & N64C_LIGHT_VIEWMODEL) != 0);
    }
    CHECK(n64c_held_weapon_light_profile(NULL, 4) == NULL);
}

/* The red hammer glow is scoped to the first person weapon viewmodel: the frame keeps its viewmodel flag, so the
 * renderer lights the weapon pass with it and leaves the world and the third person character holding it untouched
 * (test_f3d_dynamic_lights checks the renderer side). No other held weapon light lacks the flag. */
static void test_held_weapon_glow_is_viewmodel_only(void)
{
    n64c_lights_reset();
    n64c_lights_set_enabled(1);
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    const N64cHeldWeaponLight *hammer = n64c_held_weapon_light(0);
    CHECK(hammer != NULL);
    if (hammer == NULL)
        return;
    const N64cParticleLight *glow = n64c_held_weapon_light_profile(hammer, 1);
    n64c_lights_add_ex(0.0f, 50.0f, 0.0f, glow->radius, glow->tint[0], glow->tint[1], glow->tint[2], glow->intensity,
                       glow->falloff, glow->wrap, glow->spec_scale, glow->flags);
    n64c_lights_commit_frame();
    N64cLightFrame snap;
    n64c_lights_snapshot(&snap);
    CHECK(snap.count == 1);
    if (snap.count == 1)
        CHECK((snap.lights[0].flags & N64C_LIGHT_VIEWMODEL) != 0);
    for (int weapon = -1; weapon < 32; ++weapon) {
        const N64cHeldWeaponLight *held = n64c_held_weapon_light(weapon);
        if (!held)
            continue;
        CHECK((held->view_idle.flags & N64C_LIGHT_VIEWMODEL) && (held->view_swing.flags & N64C_LIGHT_VIEWMODEL));
    }
    n64c_lights_reset();
}

static void test_flare_lifetime_fade_curve(void)
{
    float i0 = 0.0f, r0 = 0.0f;
    float i_mid = 0.0f, r_mid = 0.0f;
    float i_end = 1.0f, r_end = 1.0f;

    /* At spawn (elapsed = 0), flare shines at full strength and full radius. */
    n64c_flare_lifetime_decay(0.0f, 180.0f, &i0, &r0);
    CHECK(near_f(i0, 1.0f) && near_f(r0, 1.0f));

    /* Mid-life (elapsed = 90/180): smoothly attenuated intensity and contracted radius. */
    n64c_flare_lifetime_decay(90.0f, 180.0f, &i_mid, &r_mid);
    CHECK(i_mid > 0.40f && i_mid < 0.60f);
    CHECK(r_mid > 0.65f && r_mid < 0.85f);

    /* At expiry (elapsed = 180/180): intensity reaches 0 cleanly (no abrupt cut) and radius contracts. */
    n64c_flare_lifetime_decay(180.0f, 180.0f, &i_end, &r_end);
    CHECK(near_f(i_end, 0.0f) && r_end >= 0.20f && r_end <= 0.30f);

    /* Across 100 uniform lifetime steps: strictly monotonic decay and smooth per-step slope (no abrupt jump). */
    float prev_i = 1.01f, prev_r = 1.01f;
    for (int step = 0; step <= 100; ++step) {
        float ic = 0.0f, rc = 0.0f;
        n64c_flare_lifetime_decay((float)step, 100.0f, &ic, &rc);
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
    n64c_flare_lifetime_decay(0.0f, 1.0f, &id, &rd);
    CHECK(near_f(id, 1.0f) && near_f(rd, 1.0f));

    /* End-to-end flare lifetime fade through the sidecar: intensity and radius fall smoothly to 0. */
    const N64cParticleLight *flare = n64c_particle_light(1025);
    CHECK(flare != NULL);
    n64c_lights_reset();
    float last_int = 1e9f, last_rad = 1e9f;
    const float sample_fracs[4] = {0.0f, 0.35f, 0.70f, 0.92f};
    for (int k = 0; k < 4; ++k) {
        float isc = 1.0f, rsc = 1.0f;
        n64c_flare_lifetime_decay(sample_fracs[k] * 180.0f, 180.0f, &isc, &rsc);
        n64c_lights_reset();
        n64c_lights_begin_frame();
        n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
        n64c_lights_add_ex(0.0f, 0.0f, -60.0f, flare->radius * rsc,
                           flare->tint[0], flare->tint[1], flare->tint[2],
                           flare->intensity * isc, flare->falloff, flare->wrap, flare->spec_scale, flare->flags);
        n64c_lights_commit_frame();
        N64cLightFrame snap;
        n64c_lights_snapshot(&snap);
        CHECK(snap.count == 1);
        CHECK(snap.lights[0].intensity < last_int && snap.lights[0].radius < last_rad);
        last_int = snap.lights[0].intensity;
        last_rad = snap.lights[0].radius;
    }
    /* At expiry (u = 1.0), the flare light smoothly drops to invisible with zero abrupt pop. */
    float end_isc = 1.0f, end_rsc = 1.0f;
    n64c_flare_lifetime_decay(180.0f, 180.0f, &end_isc, &end_rsc);
    n64c_lights_reset();
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    n64c_lights_add_ex(0.0f, 0.0f, -60.0f, flare->radius * end_rsc,
                       flare->tint[0], flare->tint[1], flare->tint[2],
                       flare->intensity * end_isc, flare->falloff, flare->wrap, flare->spec_scale, flare->flags);
    n64c_lights_commit_frame();
    N64cLightFrame snap_end;
    n64c_lights_snapshot(&snap_end);
    CHECK(snap_end.count == 0);
}

/* Each row, shone for ten frames through the sidecar the way the particle pass adds it. */
static void shine_row(const N64cParticleLight *row, int frames)
{
    for (int f = 0; f < frames; ++f) {
        n64c_lights_begin_frame();
        n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
        n64c_lights_add_ex(0.0f, 0.0f, -50.0f, row->radius,
                           row->tint[0], row->tint[1], row->tint[2],
                           row->intensity, row->falloff, row->wrap, row->spec_scale, row->flags);
        n64c_lights_commit_frame();
    }
}

static void test_on_versus_off(void)
{
    unsigned count = 0;
    const N64cParticleLight *table = n64c_particle_light_table(&count);
    for (unsigned i = 0; i < count; ++i) {
        const N64cParticleLight *row = &table[i];
        N64cLightFrame snap;

        /* OFF: the original look, nothing is added to the frame. */
        n64c_lights_reset();
        n64c_lights_set_enabled(0);
        shine_row(row, 10);
        n64c_lights_snapshot(&snap);
        CHECK(snap.enabled == 0 && snap.count == 0);

        /* ON: wider and brighter by the boost, clamped to the renderer's span, preserving bespoke shaping. */
        n64c_lights_reset();
        n64c_lights_set_enabled(1);
        shine_row(row, 10);
        n64c_lights_snapshot(&snap);
        CHECK(snap.enabled == 1 && snap.count == 1);
        float want_radius = row->radius * N64C_LIGHT_BOOST_RADIUS;
        float want_intensity = row->intensity * N64C_LIGHT_BOOST_INTENSITY;
        if (want_radius > N64C_LIGHT_RADIUS_MAX) want_radius = N64C_LIGHT_RADIUS_MAX;
        if (want_intensity > N64C_LIGHT_INTENSITY_MAX) want_intensity = N64C_LIGHT_INTENSITY_MAX;
        CHECK(snap.lights[0].radius > row->radius && near_f(snap.lights[0].radius, want_radius));
        CHECK(snap.lights[0].intensity > row->intensity && near_f(snap.lights[0].intensity, want_intensity));
        CHECK(near_f(snap.lights[0].falloff, row->falloff));
        CHECK(near_f(snap.lights[0].wrap, row->wrap));
        CHECK(near_f(snap.lights[0].spec_scale, row->spec_scale));

        /* ON lasts longer: after the effect ends the light holds on, fading, for the afterglow. */
        int tail = 0;
        for (int f = 0; f < N64C_LIGHT_TAIL_MAX_FRAMES + 2; ++f) {
            n64c_lights_begin_frame();
            n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
            n64c_lights_commit_frame();
            n64c_lights_snapshot(&snap);
            if (snap.count == 0) break;
            ++tail;
        }
        CHECK(tail == n64c_lights_tail_frames(10) && tail > 0);
    }
}

int main(void)
{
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
    printf("test_particle_lights: PASS\n");
    return 0;
}
