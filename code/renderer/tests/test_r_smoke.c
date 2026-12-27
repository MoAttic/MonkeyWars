/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verify the blast smoke: the alpha of a puff starts and ends at zero with no jump, a plume still shows at two and a
 * half seconds and is gone by four, it rises, a full pool cuts no plume off and the puff image is clear along its
 * border. */
#include "renderer/r_shots.h"
#include "renderer/r_smoke.h"
#include "test_check.h"

#include <math.h>

static constexpr float STEP = 1.0f / 30.0f;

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
        Test_Check(R_Smoke_Alpha(life - 0.01f, life) < 0.001f, "the end is smooth");
    }
    Test_Check(R_Smoke_Alpha(0.0f, 3.0f) == 0.0f && R_Smoke_Alpha(NAN, 3.0f) == 0.0f, "nothing at the start");
}

static float height(const R_SmokePuff *puffs, size_t count) {
    float sum = 0.0f;
    for (size_t i = 0; i < count; ++i)
        sum += puffs[i].position[1];
    return sum / (float)count;
}

static void check_lifetime(void) {
    R_SmokePuff puffs[R_SMOKE_PUFFS];
    const float at[3] = {10.0f, 0.0f, 20.0f};
    R_Smoke_Reset();
    for (int blast = 0; blast < 20; ++blast) {
        Test_Check(R_Smoke_Spawn(at, 1.0f), "a plume");
        Test_Check(!R_Smoke_Spawn(at, 1.0f), "one blast, one plume");
        float age = 0.0f, gone_at = 0.0f, low = 0.0f;
        while (age < 5.0f) {
            R_Smoke_Advance(STEP);
            age += STEP;
            const size_t count = R_Smoke_Puffs(puffs, R_SMOKE_PUFFS);
            if (!count) {
                gone_at = age;
                break;
            }
            Test_Check(height(puffs, count) > -1.0f, "above the blast");
            if (age < 0.5f)
                low = height(puffs, count);
            if (age > 2.0f && age < 2.0f + STEP)
                Test_Check(height(puffs, count) > low, "it rises");
        }
        Test_Check(gone_at >= 2.4f && gone_at <= 4.0f + STEP, "gone between two and a half and four seconds");
    }
}

static void check_pool(void) {
    R_Smoke_Reset();
    for (int i = 0; i < R_SMOKE_PLUMES; ++i) {
        const float at[3] = {(float)i * 1000.0f, 0.0f, 0.0f};
        Test_Check(R_Smoke_Spawn(at, 1.0f), "room");
    }
    const float far[3] = {-5000.0f, 0.0f, 0.0f}, broken[3] = {INFINITY, 0.0f, 0.0f};
    Test_Check(!R_Smoke_Spawn(far, 1.0f), "a full pool cuts no plume off");
    Test_Check(!R_Smoke_Spawn(broken, 1.0f) && !R_Smoke_Spawn(far, 0.0f) && !R_Smoke_Spawn(far, NAN), "refusals");
    R_Smoke_Advance(4.1f);
    Test_Check(R_Smoke_Spawn(far, 1.0f), "room again");
}

static void check_shape(void) {
    const R_SmokePuff puff = {.position = {1.0f, 2.0f, 3.0f}, .radius = 2.0f, .alpha = 1.0f};
    const float right[3] = {1.0f, 0.0f, 0.0f}, up[3] = {0.0f, 1.0f, 0.0f};
    float corners[4][3];
    R_Smoke_Corners(&puff, right, up, corners);
    Test_Check(corners[0][0] == -1.0f && corners[0][1] == 4.0f && corners[2][0] == 3.0f && corners[2][1] == 0.0f,
               "a square that faces the view");
    const uint8_t *mask = R_Smoke_Mask();
    const size_t side = R_SMOKE_MASK_SIZE;
    for (size_t i = 0; i < side; ++i)
        Test_Check(!mask[i] && !mask[i * side] && !mask[i * side + side - 1] && !mask[(side - 1) * side + i],
                   "no hard edge");
    Test_Check(mask[(side / 2) * (side + 1)] > 128, "a thick middle");
}

/* Every explosion of the shot table smokes. Energy bursts, shells and flashes do not. */
static void check_blast_types(void) {
    static const unsigned blasts[] = {100, 1001, 1002, 1006, 1070, 1072};
    size_t found = 0;
    for (unsigned type = 0; type < 4096; ++type) {
        if (!R_ShotIsBlast(type))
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
    check_pool();
    check_shape();
    return 0;
}
