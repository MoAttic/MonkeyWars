/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Starts an animator script and writes an effect contribution into the fill colour.
 */
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "RENDER/ANIMATION_FRAME_AND_RIBBON_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "RENDER/FX_APPLYEFFECTCONTRIBUTION.H"

void Fx_SetAnimatorScript(void *animator, f32 *script) {
    Animator *animation = animator;
    if (animation == 0) {
        return;
    }
    animation->mode = 0;
    animation->loop = script;
    animation->script = script;
}

void Fx_ApplyEffectContribution(EffectContribution *effectContribution) {
    if (effectContribution == 0) {
        return;
    }
    if (effectContribution->weight != 0.0f) {
        g_menuModelFillColor[0] = effectContribution->x;
        g_menuModelFillColor[1] = effectContribution->y;
        g_menuModelFillColor[2] = effectContribution->z;
    } else {
        g_menuModelFillColor[0] = 0.0f;
        g_menuModelFillColor[1] = 0.0f;
        g_menuModelFillColor[2] = 0.0f;
    }
    g_menuModelFillColor[3] = effectContribution->weight;
    g_menuModelFillColor[4] = effectContribution->scale;
}
