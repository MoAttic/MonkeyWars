/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verify the blast smoke: every blast of the cartridge leaves a plume as wide as its fire, the alpha of a puff starts and
 * ends at zero with no jump, a plume cools from fire to soot, still shows at two and a half seconds and is gone by four, it
 * rises off the floor, a full pool cuts no plume off, a puff at the eye is clear and the pictures are clear along their
 * borders. */
#include "renderer/r_rig.h"
#include "renderer/r_shots.h"
#include "renderer/r_smoke.h"
#include "test_check.h"

#include <math.h>

static constexpr float STEP = 1.0f / 30.0f;
static constexpr float METRE = (float)R_RIG_UNITS_PER_METRE;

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
    R_Smoke_Reset();
    for (int blast = 0; blast < 20; ++blast) {
        Test_Check(R_Smoke_Spawn(at, 1.0f), "a plume");
        Test_Check(!R_Smoke_Spawn(at, 1.0f), "one blast, one plume");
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

/* The colours of the fire at first and of soot at the end. */
static void check_tint(void) {
    R_SmokeCloud cloud;
    const float at[3] = {0.0f, 0.0f, 0.0f};
    R_Smoke_Reset();
    Test_Check(R_Smoke_Spawn(at, 1.0f), "a plume");
    R_Smoke_Advance(0.05f);
    Test_Check(R_Smoke_Clouds(&cloud, 1) == 1 && cloud.light[0] > 1.5f * cloud.light[2] && cloud.dark[0] > 3.0f * cloud.dark[2],
               "lit by the fire");
    R_Smoke_Advance(1.0f);
    Test_Check(R_Smoke_Clouds(&cloud, 1) == 1 && cloud.light[0] < 1.2f * cloud.light[2], "then grey");
    const float grey = brightness(cloud.light);
    R_Smoke_Advance(1.4f);
    Test_Check(R_Smoke_Clouds(&cloud, 1) == 1 && brightness(cloud.light) < 0.85f * grey, "then soot");
}

/* How far the plume of a scale reaches to the side of its blast after a second, in metres, counting the part of each puff
 * that its picture fills. */
static float reach(float scale) {
    static constexpr float FILLED = 0.6f;
    R_SmokeCloud cloud;
    const float at[3] = {0.0f, 0.0f, 0.0f};
    float widest = 0.0f;
    R_Smoke_Reset();
    Test_Check(R_Smoke_Spawn(at, scale), "a plume");
    R_Smoke_Advance(1.0f);
    Test_Check(R_Smoke_Clouds(&cloud, 1) == 1, "it shows");
    for (size_t i = 0; i < cloud.puff_count; ++i) {
        const float *place = cloud.puffs[i].position;
        widest = fmaxf(widest, hypotf(place[0], place[2]) + FILLED * cloud.puffs[i].radius);
    }
    return widest / METRE;
}

/* The end sizes of the blast sprites of the cartridge, in metres from the middle to the edge of the filled part. */
static void check_size(void) {
    Test_Check(reach(R_Smoke_BlastScale(1002)) > 1.9f, "as wide as the fireball");
    Test_Check(reach(R_Smoke_BlastScale(1016)) > 1.9f, "as wide as the blast of a grenade");
    Test_Check(reach(R_Smoke_BlastScale(1006)) > 2.2f, "as wide as the blast of a rocket");
    Test_Check(reach(R_Smoke_BlastScale(1206)) > 2.6f, "as wide as the blast of a rocket of a match");
    Test_Check(reach(R_Smoke_BlastScale(1072)) < 5.0f, "and no wider than a room");
}

static void check_pool(void) {
    static R_SmokeCloud clouds[R_SMOKE_PLUMES];
    R_Smoke_Reset();
    for (int i = 0; i < R_SMOKE_PLUMES; ++i) {
        const float at[3] = {(float)i * 1000.0f, 0.0f, 0.0f};
        Test_Check(R_Smoke_Spawn(at, 1.0f), "room");
    }
    const float far[3] = {-5000.0f, 0.0f, 0.0f}, broken[3] = {INFINITY, 0.0f, 0.0f};
    Test_Check(!R_Smoke_Spawn(far, 1.0f), "a full pool cuts no plume off");
    Test_Check(!R_Smoke_Spawn(broken, 1.0f) && !R_Smoke_Spawn(far, 0.0f) && !R_Smoke_Spawn(far, NAN), "refusals");
    Test_Check(R_Smoke_Clouds(clouds, R_SMOKE_PLUMES) == 0, "nothing at the start");
    R_Smoke_Advance(0.5f);
    Test_Check(R_Smoke_Clouds(clouds, R_SMOKE_PLUMES) == R_SMOKE_PLUMES, "every plume shows");
    Test_Check(R_Smoke_Clouds(clouds, 3) == 3 && R_Smoke_Clouds(nullptr, 3) == 0, "no more than fit");
    R_Smoke_Advance(4.1f);
    Test_Check(R_Smoke_Spawn(far, 1.0f), "room again");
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

/* Every explosion smokes, that of a grenade and of a rocket of a match too, which cast no light of their own. Energy bursts,
 * shells and flashes do not. */
static void check_blast_types(void) {
    static const unsigned blasts[] = {100, 1001, 1002, 1006, 1016, 1070, 1072, 1206};
    size_t found = 0;
    for (unsigned type = 0; type < 4096; ++type) {
        const float scale = R_Smoke_BlastScale(type);
        Test_Check(scale > 0.0f || !R_ShotIsBlast(type), "a blast that shines smokes");
        if (scale == 0.0f)
            continue;
        Test_Check(found < sizeof blasts / sizeof blasts[0] && blasts[found] == type, "a blast type");
        ++found;
    }
    Test_Check(found == sizeof blasts / sizeof blasts[0], "all blast types");
}

int main(void) {
    check_blast_types();
    check_alpha();
    check_lifetime();
    check_tint();
    check_size();
    check_pool();
    check_near();
    check_pull();
    check_shape();
    return 0;
}
