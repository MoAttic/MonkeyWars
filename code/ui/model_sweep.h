/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_MODEL_SWEEP_H
#define UI_MODEL_SWEEP_H
/* The room a 3D model of the menus turns in: the upright cylinder its points sweep, and the box of that in the picture. The box is the
 * same whatever way the model has turned, so what the pointer takes stands still under a model that spins.
 * Pure C: no renderer, no clock and no state. */
#include <stdbool.h>

#include "mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** An upright cylinder in the space of the camera, whose y runs up. */
typedef struct ModelSweep {
    float x, z;      /* its axis */
    float radius;
    float low, high; /* its two ends. The low one is over the high one while it holds no point */
} ModelSweep;

/**
 * Opens a cylinder that holds no point yet.
 * @param x Where the model turns about, across.
 * @param z The same in depth.
 * @return The cylinder.
 */
[[nodiscard]] ModelSweep ModelSweep_Open(float x, float z);

/**
 * Widens a cylinder until it holds a point of the model at every turn.
 * @param sweep The cylinder.
 * @param at The point.
 */
void ModelSweep_Take(ModelSweep *sweep, const float at[3]);

/**
 * Finds the box of a cylinder in the picture of a camera.
 * @param sweep The cylinder.
 * @param projection The camera as 16 floats in column major order.
 * @param out Receives the box as shares of the target from its top left, which may reach past it. A refusal leaves it unchanged.
 * @return False for a cylinder with no point, or with a part that is not before the camera.
 */
[[nodiscard]] bool ModelSweep_Project(const ModelSweep *sweep, const float projection[16], MwuiRect *out);

#ifdef __cplusplus
}
#endif
#endif
