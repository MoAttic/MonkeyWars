/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verify per-weapon smoke profiles and the PARTICLES setting: Original suppresses enhanced smoke immediately, Enhanced
 * emits distinct profiles for Tek Bow, Rocket, Grenade, Mag 60, energy weapons and wall impacts, every blast of the
 * cartridge smokes, plumes evolve smoothly with no jump, a full pool cuts no plume off, a puff at the eye is clear and the
 * masks are soft along their borders. */
#include "renderer/r_rig.h"
#include "renderer/r_shots.h"
#include "renderer/r_smoke.h"
#include "test_check.h"

#include <math.h>

static constexpr float STEP = 1.0f / 30.0f;
static constexpr float METRE = (float)R_RIG_UNITS_PER_METRE;

static void check_particles_toggle(void) {
    R_SmokeCloud cloud;
    const float at[3] = {10.0f, 0.0f, 20.0f};
    const R_SmokeProfile *rocket = R_Smoke_ProfileFor(1006);
    Test_Check(rocket != nullptr, "rocket profile exists");
    Test_Check(R_Smoke_GetLevel() == R_PARTICLES_ENHANCED, "particles default to Enhanced");
    Test_Check(!R_Smoke_SetLevel(-1) && !R_Smoke_SetLevel(2) && R_Smoke_GetLevel() == R_PARTICLES_ENHANCED,
               "invalid particles levels are refused");

    R_Smoke_Reset();
    Test_Check(R_Smoke_SpawnProfile(at, rocket), "Enhanced spawns a plume");
    R_Smoke_Advance(0.5f);
    Test_Check(R_Smoke_Clouds(&cloud, 1) == 1, "Enhanced shows live plumes");

    Test_Check(R_Smoke_SetLevel(R_PARTICLES_ORIGINAL) && R_Smoke_GetLevel() == R_PARTICLES_ORIGINAL, "switch to Original");
    Test_Check(R_Smoke_Clouds(&cloud, 1) == 0, "Original hides enhanced plumes immediately with no restart");
    const float elsewhere[3] = {500.0f, 0.0f, 0.0f};
    Test_Check(!R_Smoke_SpawnProfile(elsewhere, rocket), "Original refuses new enhanced plumes");

    Test_Check(R_Smoke_SetLevel(R_PARTICLES_ENHANCED), "restore Enhanced");
}

static void check_alpha(void) {
    for (int tenths = 21; tenths <= 40; ++tenths) {
        const float life = (float)tenths * 0.1f;
        const int ticks = (int)(life / STEP) + 1;
        float last = 0.0f, peak = 0.0f;
        bool falling = false;
        for (int tick = 0; tick <= ticks; ++tick) {
            const float age = (float)tick * STEP;
            const float alpha = R_Smoke_Alpha(age, life);
            Test_Check(alpha >= 0.0f && alpha <= 1.0f && fabsf(alpha - last) < 0.1f, "no pop");
            Test_Check(!falling || alpha <= last, "once it falls it keeps falling");
            falling = falling || alpha < last;
            peak = fmaxf(peak, alpha);
            last = alpha;
        }
        Test_Check(peak > 0.25f && last == 0.0f, "it shows and ends at nothing");
        Test_Check(R_Smoke_Alpha(life * 0.5f, life) > 0.25f, "it still reads at half its life");
        Test_Check(R_Smoke_Alpha(life * 0.6f, life) > 0.25f, "and past it");
        Test_Check(R_Smoke_Alpha(life - 0.01f, life) < 0.001f, "the end is smooth");
    }
    Test_Check(R_Smoke_Alpha(0.0f, 3.0f) == 0.0f && R_Smoke_Alpha(NAN, 3.0f) == 0.0f, "nothing at the start");
}

static float height(const R_SmokeCloud *cloud) {
    float sum = 0.0f;
    for (size_t i = 0; i < cloud->puff_count; ++i)
        sum += cloud->puffs[i].position[1];
    return sum / (float)cloud->puff_count;
}

static float brightness(const float color[3]) { return color[0] + color[1] + color[2]; }

static void check_lifetime(void) {
    R_SmokeCloud cloud;
    const float at[3] = {10.0f, 0.0f, 20.0f};
    const R_SmokeProfile *rocket = R_Smoke_ProfileFor(1006);
    R_Smoke_Reset();
    for (int blast = 0; blast < 20; ++blast) {
        Test_Check(R_Smoke_SpawnProfile(at, rocket), "a plume");
        Test_Check(!R_Smoke_SpawnProfile(at, rocket), "one blast, one plume");
        float age = 0.0f, gone_at = 0.0f, low = 0.0f, last = 3.0f;
        while (age < 5.0f) {
            R_Smoke_Advance(STEP);
            age += STEP;
            if (!R_Smoke_Clouds(&cloud, 1)) {
                gone_at = age;
                break;
            }
            Test_Check(cloud.puff_count >= 1 && cloud.puff_count <= R_SMOKE_PUFFS, "a plume that shows has puffs");
            Test_Check(cloud.origin[0] == at[0] && cloud.origin[2] == at[2], "at its blast");
            Test_Check(brightness(cloud.light) > brightness(cloud.dark), "its lumps are the bright part");
            Test_Check(brightness(cloud.light) <= last + 1e-4f, "it only darkens");
            last = brightness(cloud.light);
            for (size_t i = 0; i < cloud.puff_count; ++i)
                Test_Check(cloud.puffs[i].position[1] >= 0.35f * cloud.puffs[i].radius, "a puff stands off the floor");
            if (age < 0.5f)
                low = height(&cloud);
            if (age > 2.0f && age < 2.0f + STEP)
                Test_Check(height(&cloud) > low, "it rises");
        }
        Test_Check(gone_at >= 2.4f && gone_at <= 4.0f + STEP, "gone between two and a half and four seconds");
    }
}

/* The colours of the fire at first and of soot at the end for a heavy rocket blast. */
static void check_tint(void) {
    R_SmokeCloud cloud;
    const float at[3] = {0.0f, 0.0f, 0.0f};
    const R_SmokeProfile *rocket = R_Smoke_ProfileFor(1006);
    R_Smoke_Reset();
    Test_Check(R_Smoke_SpawnProfile(at, rocket), "a plume");
    R_Smoke_Advance(0.05f);
    Test_Check(R_Smoke_Clouds(&cloud, 1) == 1 && cloud.light[0] > 1.5f * cloud.light[2] && cloud.dark[0] > 3.0f * cloud.dark[2],
               "lit by the fire");
    R_Smoke_Advance(1.0f);
    Test_Check(R_Smoke_Clouds(&cloud, 1) == 1 && cloud.light[0] < 1.2f * cloud.light[2], "then grey");
    const float grey = brightness(cloud.light);
    R_Smoke_Advance(1.4f);
    Test_Check(R_Smoke_Clouds(&cloud, 1) == 1 && brightness(cloud.light) < 0.85f * grey, "then soot");
}

/* How far the plume of a profile reaches to the side after a fraction of its life, in metres. */
static float reach(const R_SmokeProfile *profile, float sample_age) {
    static constexpr float FILLED = 0.6f;
    R_SmokeCloud cloud;
    const float at[3] = {0.0f, 0.0f, 0.0f};
    float widest = 0.0f;
    R_Smoke_Reset();
    Test_Check(R_Smoke_SpawnProfile(at, profile), "a plume");
    R_Smoke_Advance(sample_age);
    Test_Check(R_Smoke_Clouds(&cloud, 1) == 1, "it shows");
    for (size_t i = 0; i < cloud.puff_count; ++i) {
        const float *place = cloud.puffs[i].position;
        widest = fmaxf(widest, hypotf(place[0], place[2]) + FILLED * cloud.puffs[i].radius);
    }
    return widest / METRE;
}

/* Distinct signatures across Tek Bow, Rocket, Grenade, Mag 60, energy weapons and wall impact dust. */
static void check_weapon_signatures(void) {
    const R_SmokeProfile *tek_bolt = R_Smoke_ProfileFor(1000);
    const R_SmokeProfile *tek_blast = R_Smoke_ProfileFor(1001);
    const R_SmokeProfile *grenade = R_Smoke_ProfileFor(1016);
    const R_SmokeProfile *rocket = R_Smoke_ProfileFor(1006);
    const R_SmokeProfile *mag60 = R_Smoke_ProfileFor(1009);
    const R_SmokeProfile *mag60_impact = R_Smoke_ImpactProfileFor(1009);
    const R_SmokeProfile *plasma = R_Smoke_ProfileFor(1013);
    const R_SmokeProfile *freeze = R_Smoke_ProfileFor(1051);
    const R_SmokeProfile *spark = R_Smoke_ProfileFor(1283);

    Test_Check(tek_bolt && tek_blast && grenade && rocket && mag60 && mag60_impact && plasma && freeze && spark,
               "every featured weapon family has a profile");
    /* Tek Bow blast is much smaller, faster-clearing and cleaner than Rocket Launcher. */
    Test_Check(tek_blast->style == R_SMOKE_STYLE_BLAST && rocket->style == R_SMOKE_STYLE_BLAST, "both are blasts");
    Test_Check(tek_blast->scale < grenade->scale && grenade->scale < rocket->scale, "blast scale rises Tek Bow < Grenade < Rocket");
    Test_Check(tek_blast->puffs < rocket->puffs && tek_blast->life_max < rocket->life_min,
               "Tek Bow blast has fewer puffs and clears faster than Rocket");
    Test_Check(brightness(tek_blast->end_dark) > brightness(rocket->end_dark),
               "Tek Bow blast settles to pale ash instead of heavy rocket soot");

    /* Mag 60 emits a delicate ballistic muzzle wisp and crisp wall impact dust. */
    Test_Check(mag60->style == R_SMOKE_STYLE_WISP && mag60->scale < 0.35f && mag60->alpha < 0.4f,
               "Mag 60 emits a subtle cordite muzzle wisp");
    Test_Check(mag60_impact->style == R_SMOKE_STYLE_DUST && spark->style == R_SMOKE_STYLE_DUST,
               "Mag 60 impacts and bullet sparks emit crisp impact dust");
    Test_Check(R_Smoke_ImpactProfileFor(1006) == nullptr, "heavy blast types do not double-spawn wall impact dust");

    /* Energy and cryo weapons emit tinted vapors. */
    Test_Check(tek_bolt->style == R_SMOKE_STYLE_VAPOR && tek_bolt->start_light[1] > tek_bolt->start_light[0],
               "Tek Bow primary bolt emits emerald-cyan vapor");
    Test_Check(plasma->style == R_SMOKE_STYLE_VAPOR && plasma->start_light[2] > plasma->start_light[0],
               "Plasma Rifle emits cool blue vapor");
    Test_Check(freeze->style == R_SMOKE_STYLE_VAPOR && freeze->rise < 0.0f, "Freeze Gun cryo-nova mist hangs low");

    /* Blast reach fits the arena without flooding a room, and Mag 60 wisp stays compact. */
    Test_Check(reach(tek_blast, 0.5f) < reach(rocket, 1.0f), "Tek Bow blast is narrower than Rocket blast");
    Test_Check(reach(mag60, 0.2f) < 0.8f, "Mag 60 muzzle wisp stays compact");
    Test_Check(reach(grenade, 1.0f) > 1.9f && reach(rocket, 1.0f) > 2.2f && reach(rocket, 1.0f) < 5.0f,
               "grenade and rocket plumes fit their blasts");

    /* Distinct styles at the same spot do not suppress each other. */
    const float spot[3] = {0.0f, 0.0f, 0.0f};
    R_Smoke_Reset();
    Test_Check(R_Smoke_SpawnProfile(spot, mag60) && R_Smoke_SpawnProfile(spot, mag60_impact) &&
                   R_Smoke_SpawnProfile(spot, rocket),
               "muzzle wisp, impact dust and blast do not deduplicate across styles");
}

static void check_pool_and_validation(void) {
    static R_SmokeCloud clouds[R_SMOKE_PLUMES];
    const R_SmokeProfile *rocket = R_Smoke_ProfileFor(1006);
    R_Smoke_Reset();
    for (int i = 0; i < R_SMOKE_PLUMES; ++i) {
        const float at[3] = {(float)i * 1000.0f, 0.0f, 0.0f};
        Test_Check(R_Smoke_SpawnProfile(at, rocket), "room");
    }
    const float far[3] = {-5000.0f, 0.0f, 0.0f}, broken[3] = {INFINITY, 0.0f, 0.0f};
    Test_Check(!R_Smoke_SpawnProfile(far, rocket), "a full pool cuts no plume off");
    Test_Check(!R_Smoke_SpawnProfile(broken, rocket) && !R_Smoke_SpawnProfile(far, nullptr), "invalid inputs refused");

    R_SmokeProfile bad = *rocket;
    bad.scale = 0.0f;
    Test_Check(!R_Smoke_ValidateProfile(&bad), "zero scale refused");
    bad = *rocket;
    bad.alpha = 1.5f;
    Test_Check(!R_Smoke_ValidateProfile(&bad), "alpha above 1 refused");
    bad = *rocket;
    bad.puffs = 0;
    Test_Check(!R_Smoke_ValidateProfile(&bad), "zero puffs refused");
    bad = *rocket;
    bad.start_light[0] = NAN;
    Test_Check(!R_Smoke_ValidateProfile(&bad), "non-finite colour refused");

    Test_Check(R_Smoke_Clouds(clouds, R_SMOKE_PLUMES) == 0, "nothing at the start");
    R_Smoke_Advance(0.5f);
    Test_Check(R_Smoke_Clouds(clouds, R_SMOKE_PLUMES) == R_SMOKE_PLUMES, "every plume shows");
    Test_Check(R_Smoke_Clouds(clouds, 3) == 3 && R_Smoke_Clouds(nullptr, 3) == 0, "no more than fit");
    R_Smoke_Advance(4.1f);
    Test_Check(R_Smoke_SpawnProfile(far, rocket), "room again");
}

static void check_near(void) {
    Test_Check(R_Smoke_NearShare(-50.0f) == 0.0f && R_Smoke_NearShare(0.0f) == 0.0f, "clear behind and at the eye");
    Test_Check(R_Smoke_NearShare(2.0f * METRE) == 1.0f, "whole from two metres on");
    float last = 0.0f;
    for (int depth = 0; depth < 2 * R_RIG_UNITS_PER_METRE; ++depth) {
        const float share = R_Smoke_NearShare((float)depth);
        Test_Check(share >= last && share - last < 0.05f, "it clears with no step");
        last = share;
    }
}

/* A wall that faces the view hides no puff of a blast on it. */
static void check_pull(void) {
    const float wall = 20.0f * METRE;
    for (int unit = 17 * R_RIG_UNITS_PER_METRE; unit < 23 * R_RIG_UNITS_PER_METRE; ++unit) {
        const float depth = (float)unit;
        const float shown = depth - R_Smoke_Pull(depth, wall);
        Test_Check(shown < wall && shown <= depth, "before the wall and never pushed away");
        Test_Check(depth > wall - METRE || shown == depth, "one that stands clear stays");
    }
}

static void check_shape(void) {
    const R_SmokePuff puff = {.position = {1.0f, 2.0f, 3.0f}, .radius = 2.0f, .alpha = 1.0f};
    const float right[3] = {1.0f, 0.0f, 0.0f}, up[3] = {0.0f, 1.0f, 0.0f};
    float corners[4][3];
    R_Smoke_Corners(&puff, right, up, corners);
    Test_Check(corners[0][0] == -1.0f && corners[0][1] == 4.0f && corners[2][0] == 3.0f && corners[2][1] == 0.0f,
               "a square that faces the view");
    const size_t side = R_SMOKE_MASK_SIZE;
    for (int kind = 0; kind < R_SMOKE_MASKS; ++kind) {
        const uint8_t *mask = R_Smoke_Mask((R_SmokeMask)kind);
        int steepest = 0;
        for (size_t i = 0; i < side; ++i) {
            Test_Check(!mask[i] && !mask[i * side] && !mask[i * side + side - 1] && !mask[(side - 1) * side + i],
                       "no hard edge");
            Test_Check(mask[side + i] < 16 && mask[i * side + 1] < 16 && mask[i * side + side - 2] < 16 &&
                           mask[(side - 2) * side + i] < 16,
                       "nor one beside the border");
        }
        for (size_t i = 0; i < side * side - 1; ++i) {
            const int step = (int)mask[i + 1] - (int)mask[i];
            steepest = step > steepest ? step : steepest;
        }
        Test_Check(steepest < 48, "soft all over");
        Test_Check(mask[(side / 2) * (side + 1)] > 128, "a thick middle");
    }
}

/* Every explosion that shines emits a valid blast profile, and every cataloged profile validates cleanly. */
static void check_all_profiles_valid(void) {
    size_t blast_count = 0, total_count = 0;
    for (unsigned type = 0; type < 4096; ++type) {
        const R_SmokeProfile *p = R_Smoke_ProfileFor(type);
        if (R_ShotIsBlast(type))
            Test_Check(p != nullptr && p->style == R_SMOKE_STYLE_BLAST, "every shining blast emits a blast profile");
        if (!p)
            continue;
        Test_Check(R_Smoke_ValidateProfile(p), "every cataloged profile is valid");
        ++total_count;
        if (p->style == R_SMOKE_STYLE_BLAST)
            ++blast_count;
    }
    Test_Check(blast_count == 8, "all eight cartridge blast types map to blast profiles");
    Test_Check(total_count >= 50, "all Rage Wars weapon families have smoke profiles");
}

int main(void) {
    check_particles_toggle();
    check_all_profiles_valid();
    check_weapon_signatures();
    check_alpha();
    check_lifetime();
    check_tint();
    check_pool_and_validation();
    check_near();
    check_pull();
    check_shape();
    return 0;
}
