/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The light and the spin of every 3D preview in the records of this game.
 */
#include "PORT/PREVIEW_STAGE.H"

#include <math.h>

#include "PORT/GAME_FAIL.H"

/** The length of the direction in a light record, whose parts are signed bytes. */
static constexpr float DIRECTION_LENGTH = 120.0f;

Shared_ParticleLighting *Preview_StageLight(void) {
    static Shared_ParticleLighting record;
    static const MoTechPreviewBasis screen = {
        .right = {-1.0f, 0.0f, 0.0f}, .up = {0.0f, 1.0f, 0.0f}, .front = {0.0f, 0.0f, 1.0f}};
    MoTechPreviewLight light;
    if (!motech_preview_light(&screen, &light))
        G_Fatal("Preview_StageLight: MoTech refuses the view of the menus");
    for (int i = 0; i < 3; ++i) {
        record.ambient[i] = record.ambientCopy[i] = light.ambient[i];
        record.diffuse[i] = record.diffuseCopy[i] = light.diffuse[i];
    }
    record.direction[0] = (s8)lroundf(light.to_light.x * DIRECTION_LENGTH);
    record.direction[1] = (s8)lroundf(light.to_light.y * DIRECTION_LENGTH);
    record.direction[2] = (s8)lroundf(light.to_light.z * DIRECTION_LENGTH);
    return &record;
}

Shared_ParticleLighting *Preview_BayLight(void) {
    static Shared_ParticleLighting record;
    record = *Preview_StageLight();
    record.rim = 255;
    record.rimDirection[0] = 42; /* the left of the picture */
    record.rimDirection[1] = 74;
    record.rimDirection[2] = -84;
    return &record;
}

PreviewSpinPose Preview_StageSpin(PreviewSpinRate rate, double time) {
    PreviewSpinState state = {0};
    PreviewSpinPose pose = {0};
    if (!preview_spin_step(&state, &rate, time) || !preview_spin_sample(&state, &state, 1.0, &pose))
        G_Fatal("Preview_StageSpin: a turn of %f and a wobble of %f after %f is no spin", rate.turn, rate.wobble, time);
    return pose;
}
