/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The animator script that fades a value and a colour over time, and the fill mode the faded colour selects.
 */
#include "include_asm.h"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/ANIMATION_FRAME_AND_RIBBON_VIEWS.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "PORT/GAME_FAIL.H"

/* The words of a script: one opcode, then its operands, each a float. */
enum {
    FX_SCRIPT_STOP = 0,
    FX_SCRIPT_WAIT = 1,
    FX_SCRIPT_WAIT_RANDOM = 2,
    FX_SCRIPT_SET_VALUE = 3,
    FX_SCRIPT_FADE_VALUE = 4,
    FX_SCRIPT_SET_COLOUR = 5,
    FX_SCRIPT_FADE_COLOUR = 6,
    FX_SCRIPT_SKIP = 7,
    FX_SCRIPT_REPEAT = 8,
    FX_SCRIPT_LAST = FX_SCRIPT_REPEAT,
    /* The most opcodes one update runs. A script that loops without ever waiting would otherwise hang the frame. */
    FX_SCRIPT_STEP_LIMIT = 256
};

static f32 Fx_ReadScriptWord(Animator *a) {
    return *(const f32 *)ptr_postinc(&a->script, (long)sizeof(f32));
}

/* Advances a timer and returns its share of a duration. A fade with no duration is finished at once. */
static f32 Fx_AdvanceFade(Animator *a, f32 duration, s32 *finished) {
    a->time += g_frameElapsedTime;
    if (duration <= a->time) {
        a->time = duration;
        *finished = 1;
    }
    return duration > 0.0f ? a->time / duration : 1.0f;
}

/* Runs one opcode and returns nonzero when the next one runs in the same update. */
static s32 Fx_RunScriptStep(Animator *a) {
    const f32 word = Fx_ReadScriptWord(a);
    f32 first;
    f32 second;

    if (!(word >= (f32)FX_SCRIPT_STOP && word <= (f32)FX_SCRIPT_LAST)) {
        G_Fatal("the animator script holds no opcode %f", (double)word);
    }
    a->mode = (s32)word;
    switch (a->mode) {
    case FX_SCRIPT_STOP:
        a->script = 0;
        a->loop = 0;
        break;
    case FX_SCRIPT_WAIT:
        a->time = Fx_ReadScriptWord(a);
        break;
    case FX_SCRIPT_WAIT_RANDOM:
        first = Fx_ReadScriptWord(a);
        second = Fx_ReadScriptWord(a);
        a->mode = FX_SCRIPT_WAIT;
        a->time = Graphu64_RandomBetween(first, second);
        break;
    case FX_SCRIPT_SET_VALUE:
        a->value = Fx_ReadScriptWord(a);
        return 1;
    case FX_SCRIPT_FADE_VALUE:
        first = Fx_ReadScriptWord(a);
        second = Fx_ReadScriptWord(a);
        a->valueFrom = a->value;
        a->time = 0.0f;
        a->valueTo = first;
        a->valueDuration = second;
        break;
    case FX_SCRIPT_SET_COLOUR:
        for (s32 i = 0; i < 3; ++i) {
            a->rgb[i] = Fx_ReadScriptWord(a);
        }
        a->alpha = Fx_ReadScriptWord(a);
        return 1;
    case FX_SCRIPT_FADE_COLOUR:
        for (s32 i = 0; i < 3; ++i) {
            a->rgbFrom[i] = a->rgb[i];
            a->rgbTo[i] = Fx_ReadScriptWord(a);
        }
        a->alphaFrom = a->alpha;
        a->alphaTo = Fx_ReadScriptWord(a);
        a->colourDuration = Fx_ReadScriptWord(a);
        a->time = 0.0f;
        break;
    case FX_SCRIPT_SKIP:
        (void)Fx_ReadScriptWord(a);
        return 1;
    case FX_SCRIPT_REPEAT:
        a->script = a->loop;
        return 1;
    default:
        break;
    }
    return 0;
}

void Fx_UpdateAnimatorScript(Animator *a) {
    s32 next = 0;
    f32 share;

    if (a == 0) {
        return;
    }
    switch (a->mode) {
    case FX_SCRIPT_STOP:
        next = a->loop != 0;
        break;
    case FX_SCRIPT_WAIT:
        a->time -= g_frameElapsedTime;
        if (a->time < 0.0f) {
            next = 1;
        }
        break;
    case FX_SCRIPT_FADE_VALUE:
        share = Fx_AdvanceFade(a, a->valueDuration, &next);
        a->value = (1.0f - share) * a->valueFrom + share * a->valueTo;
        break;
    case FX_SCRIPT_FADE_COLOUR:
        share = Fx_AdvanceFade(a, a->colourDuration, &next);
        for (s32 i = 0; i < 3; ++i) {
            a->rgb[i] = (1.0f - share) * a->rgbFrom[i] + share * a->rgbTo[i];
        }
        a->alpha = (1.0f - share) * a->alphaFrom + share * a->alphaTo;
        break;
    default:
        break;
    }
    for (s32 step = 0; next && a->script != 0; ++step) {
        if (step == FX_SCRIPT_STEP_LIMIT) {
            G_Fatal("the animator script runs %d opcodes without waiting", FX_SCRIPT_STEP_LIMIT);
        }
        next = Fx_RunScriptStep(a);
    }
}

/* Holds one fill channel in the range of a colour byte. A value that is not a number becomes zero. */
static f32 Fx_ClampFillChannel(f32 channel) {
    if (!(channel >= 0.0f)) {
        return 0.0f;
    }
    return channel > 255.0f ? 255.0f : channel;
}

/* Picks the fill mode from the fill alpha, g_menuModelFillColor[3], and the fade target alpha, [4]. */
void Fx_UpdateFillMode(void) {
    for (s32 i = 0; i < 5; ++i) {
        g_menuModelFillColor[i] = Fx_ClampFillChannel(g_menuModelFillColor[i]);
    }
    const f32 alpha = g_menuModelFillColor[3];
    const f32 target = g_menuModelFillColor[4];

    if (alpha == 0.0f) {
        if (target == 255.0f) {
            g_menuModelFillEnabled = 0;
        } else {
            g_menuModelFillEnabled = 1;
            g_menuModelFillColor[3] = target;
        }
    } else {
        g_menuModelFillEnabled = target == 255.0f ? 3 : 6;
    }
}
