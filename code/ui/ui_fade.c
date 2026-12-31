/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_fade.c
 * @brief The session fade veil, interpolated between built frames at the render rate. See ui_fade.h.
 */
#include "ui_fade.h"

#include <math.h>
#include <pthread.h>
#include <stdbool.h>

#include "motech/status.h"

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static uint8_t g_before;
static uint8_t g_now;
static double g_phase = 1.0;
static bool g_seen;

void UI_FadeBuilt(uint8_t alpha)
{
    pthread_mutex_lock(&g_lock);
    const bool cut = g_now == 0 && alpha == 255; /* clear to black in one built frame is a cut, not a fade */
    g_before = g_seen && !cut ? g_now : alpha;
    g_now = alpha;
    g_seen = true;
    pthread_mutex_unlock(&g_lock);
}

void UI_FadePhaseSet(double phase)
{
    if (!(phase > 0.0))
        phase = 0.0;
    else if (phase > 1.0)
        phase = 1.0;
    pthread_mutex_lock(&g_lock);
    g_phase = phase;
    pthread_mutex_unlock(&g_lock);
}

void UI_FadeReset(void)
{
    pthread_mutex_lock(&g_lock);
    g_before = 0;
    g_now = 0;
    g_phase = 1.0;
    g_seen = false;
    pthread_mutex_unlock(&g_lock);
}

uint8_t UI_FadeAlphaAt(uint8_t before, uint8_t now, double phase)
{
    if (!(phase > 0.0))
        phase = 0.0;
    else if (phase > 1.0)
        phase = 1.0;
    const double value = (double)before + ((double)now - (double)before) * phase;
    return (uint8_t)lround(value);
}

int UI_FadeEmit(const MoTechRendererApi *renderer, float target_w, float target_h)
{
    const bool drawing = renderer && renderer->draw_quad;
    const bool sized = target_w > 0.0f && target_h > 0.0f;
    const bool finite = isfinite(target_w) && isfinite(target_h);
    if (!drawing || !sized || !finite)
        return MOTECH_ERR_INVALID;
    pthread_mutex_lock(&g_lock);
    const bool seen = g_seen;
    const uint8_t alpha = UI_FadeAlphaAt(g_before, g_now, g_phase);
    pthread_mutex_unlock(&g_lock);
    if (!seen || alpha == 0)
        return MOTECH_OK;
    const MoTechQuad veil = {
        .dst = {0.0f, 0.0f, target_w, target_h},
        .color = {0, 0, 0, alpha},
    };
    return renderer->draw_quad(renderer->self, &veil);
}
