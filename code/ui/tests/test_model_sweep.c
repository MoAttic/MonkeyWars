/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_model_sweep.c
 * @brief The box of a turning model holds every point of it at every turn, stands still while it turns, and lies close around it.
 */
#include <math.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../model_sweep.h"

/** The corners of a lopsided model around its axis, and where that axis stands before the camera. */
static const float k_model[][3] = {{4.0f, -6.0f, 1.0f}, {-2.0f, 9.0f, 3.0f}, {1.0f, 2.0f, -5.0f}, {0.5f, -7.0f, -0.5f}};
static const float k_stand[3] = {6.0f, 3.0f, -50.0f};
enum { POINTS = sizeof k_model / sizeof k_model[0], TURNS = 360 };

/**
 * Builds a camera that looks down the negative z axis.
 * @param aspect the width of its picture over the height
 * @param out receives the projection
 */
static void look(float aspect, float out[16])
{
    static constexpr float LENS = 2.4f, NEAREST = 1.0f, FARTHEST = 500.0f;
    memset(out, 0, 16 * sizeof out[0]);
    out[0] = LENS / aspect;
    out[5] = LENS;
    out[10] = (FARTHEST + NEAREST) / (NEAREST - FARTHEST);
    out[11] = -1.0f;
    out[14] = 2.0f * FARTHEST * NEAREST / (NEAREST - FARTHEST);
}

/**
 * Finds where a point of the model stands once it has turned.
 * @param point the point
 * @param turn the turn in radians
 * @param out receives the place
 */
static void turned(const float point[3], float turn, float out[3])
{
    const float c = cosf(turn), s = sinf(turn);
    out[0] = k_stand[0] + c * point[0] + s * point[2];
    out[1] = k_stand[1] + point[1];
    out[2] = k_stand[2] + c * point[2] - s * point[0];
}

/**
 * Measures the model from one turn.
 * @param turn the turn in radians
 * @return the cylinder
 */
static ModelSweep sweep_from(float turn)
{
    ModelSweep sweep = ModelSweep_Open(k_stand[0], k_stand[2]);
    for (int i = 0; i < POINTS; ++i) {
        float at[3];
        turned(k_model[i], turn, at);
        ModelSweep_Take(&sweep, at);
    }
    return sweep;
}

int main(void)
{
    static const float aspects[] = {0.5f, 4.0f / 3.0f, 16.0f / 9.0f, 32.0f / 9.0f};
    for (size_t a = 0; a < sizeof aspects / sizeof aspects[0]; ++a) {
        float camera[16];
        look(aspects[a], camera);
        const ModelSweep first = sweep_from(0.0f);
        MwuiRect box, seen = {INFINITY, INFINITY, -INFINITY, -INFINITY};
        Test_Check(ModelSweep_Project(&first, camera, &box), "a model before the camera has a box");
        for (int t = 0; t < TURNS; ++t) {
            const float turn = 6.2831853f * (float)t / (float)TURNS;
            const ModelSweep sweep = sweep_from(turn);
            MwuiRect again;
            Test_Check(ModelSweep_Project(&sweep, camera, &again) && fabsf(again.x0 - box.x0) < 1e-4f && fabsf(again.y0 - box.y0) < 1e-4f &&
                           fabsf(again.x1 - box.x1) < 1e-4f && fabsf(again.y1 - box.y1) < 1e-4f,
                       "the box stands still while the model turns");
            for (int i = 0; i < POINTS; ++i) {
                float at[3];
                turned(k_model[i], turn, at);
                const float w = -at[2];
                const float x = 0.5f + 0.5f * camera[0] * at[0] / w, y = 0.5f - 0.5f * camera[5] * at[1] / w;
                Test_Check(x >= box.x0 - 1e-5f && x <= box.x1 + 1e-5f && y >= box.y0 - 1e-5f && y <= box.y1 + 1e-5f,
                           "every point stays in the box at every turn");
                seen = (MwuiRect){fminf(seen.x0, x), fminf(seen.y0, y), fmaxf(seen.x1, x), fmaxf(seen.y1, y)};
            }
        }
        const float wide = seen.x1 - seen.x0, tall = seen.y1 - seen.y0;
        Test_Check(box.x1 - box.x0 < 1.03f * wide && box.y1 - box.y0 < 1.10f * tall, "and the box lies close around what the model sweeps");
    }

    float camera[16];
    look(1.0f, camera);
    MwuiRect kept = {1.0f, 2.0f, 3.0f, 4.0f};
    const ModelSweep empty = ModelSweep_Open(0.0f, -50.0f);
    Test_Check(!ModelSweep_Project(&empty, camera, &kept), "a model with no point has no box");
    ModelSweep behind = ModelSweep_Open(0.0f, 50.0f);
    ModelSweep_Take(&behind, (const float[3]){1.0f, 1.0f, 50.0f});
    Test_Check(!ModelSweep_Project(&behind, camera, &kept), "nor has one behind the camera");
    ModelSweep around = ModelSweep_Open(0.0f, -5.0f);
    ModelSweep_Take(&around, (const float[3]){6.0f, 1.0f, -5.0f});
    Test_Check(!ModelSweep_Project(&around, camera, &kept), "nor one the camera stands in");
    ModelSweep broken = ModelSweep_Open(0.0f, -50.0f);
    ModelSweep_Take(&broken, (const float[3]){0.0f, 0.0f, -50.0f});
    camera[0] = NAN;
    Test_Check(!ModelSweep_Project(&broken, camera, &kept), "nor any through a camera that is no number");
    Test_Check(kept.x0 == 1.0f && kept.y0 == 2.0f && kept.x1 == 3.0f && kept.y1 == 4.0f, "and a refusal leaves the box alone");
    return 0;
}
