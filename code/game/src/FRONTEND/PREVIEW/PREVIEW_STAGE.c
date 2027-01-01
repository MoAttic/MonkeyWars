/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The light and the spin of every 3D preview in the records of this game.
 */
#include "PORT/PREVIEW_STAGE.H"

#include <math.h>

#include "PORT/GAME_FAIL.H"

/** The steel light of the previews, 0 to 255: a neutral key, a dark cool fill and the strength of the edge from behind. Every gun and
 * every fighter keeps the colours of its own art under it. The light behind is cool in the shader (behind_light in triangle.frag). */
static constexpr u8 k_key[3] = {186, 189, 194}, k_fill[3] = {62, 68, 79};
/** The fill of an attack of a body, twice that of the steel. */
static constexpr u8 k_attack_fill[3] = {124, 136, 158};
static constexpr u8 EDGE_ITEM = 200, EDGE_FIGHTER = 255;
/** The way to the light behind a preview: above, a little behind and at the left of the picture. */
static constexpr s8 k_edge[3] = {42, 74, -84};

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
        record.ambient[i] = record.ambientCopy[i] = k_fill[i];
        record.diffuse[i] = record.diffuseCopy[i] = k_key[i];
        record.rimDirection[i] = k_edge[i];
    }
    record.rim = EDGE_ITEM;
    record.direction[0] = (s8)lroundf(light.to_light.x * DIRECTION_LENGTH);
    record.direction[1] = (s8)lroundf(light.to_light.y * DIRECTION_LENGTH);
    record.direction[2] = (s8)lroundf(light.to_light.z * DIRECTION_LENGTH);
    return &record;
}

Shared_ParticleLighting *Preview_BayLight(void) {
    static Shared_ParticleLighting record;
    record = *Preview_StageLight();
    record.rim = EDGE_FIGHTER;
    return &record;
}

Shared_ParticleLighting *Preview_AttackLight(void) {
    static Shared_ParticleLighting record;
    record = *Preview_StageLight();
    for (int i = 0; i < 3; ++i) {
        record.ambient[i] = record.ambientCopy[i] = k_attack_fill[i];
    }
    record.rim = EDGE_FIGHTER;
    return &record;
}

PreviewSpinPose Preview_StageSpin(PreviewSpinRate rate, double time) {
    PreviewSpinState state = {0};
    PreviewSpinPose pose = {0};
    if (!preview_spin_step(&state, &rate, time) || !preview_spin_sample(&state, &state, 1.0, &pose))
        G_Fatal("Preview_StageSpin: a turn of %f and a wobble of %f after %f is no spin", rate.turn, rate.wobble, time);
    return pose;
}
