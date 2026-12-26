/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The light and the spin of every 3D preview in the records of this game.
 */
#include "PORT/PREVIEW_STAGE.H"

#include <math.h>

#include "PORT/GAME_FAIL.H"

/** The length of the direction in a light record, whose parts are signed bytes. */
static constexpr float DIRECTION_LENGTH = 120.0f;

/**
 * Writes a colour into both copies a light record keeps of it.
 * @param color Colour from 0 to 1.
 * @param first Receives the three bytes.
 * @param second Receives them again.
 */
static void color_bytes(MoTechVec3 color, u8 first[3], u8 second[3]) {
    const float channels[3] = {color.x, color.y, color.z};
    for (int i = 0; i < 3; ++i)
        first[i] = second[i] = (u8)lroundf(channels[i] * 255.0f);
}

Shared_ParticleLighting *Preview_StageLight(PreviewLightKind kind) {
    static Shared_ParticleLighting records[PREVIEW_LIGHT_COUNT];
    if ((unsigned)kind >= PREVIEW_LIGHT_COUNT)
        G_Fatal("Preview_StageLight: there is no preview light %d", (int)kind);
    Shared_ParticleLighting *record = &records[kind];
    const PreviewLight light = preview_light(kind);
    color_bytes(light.ambient, record->ambient, record->ambientCopy);
    color_bytes(light.diffuse, record->diffuse, record->diffuseCopy);
    record->direction[0] = (s8)lroundf(-light.to_light.x * DIRECTION_LENGTH);
    record->direction[1] = (s8)lroundf(light.to_light.y * DIRECTION_LENGTH);
    record->direction[2] = (s8)lroundf(light.to_light.z * DIRECTION_LENGTH);
    return record;
}

PreviewSpinPose Preview_StageSpin(PreviewSpinRate rate, double time) {
    PreviewSpinState state = {0};
    PreviewSpinPose pose = {0};
    if (!preview_spin_step(&state, &rate, time) || !preview_spin_sample(&state, &state, 1.0, &pose))
        G_Fatal("Preview_StageSpin: a turn of %f and a wobble of %f after %f is no spin", rate.turn, rate.wobble, time);
    return pose;
}
