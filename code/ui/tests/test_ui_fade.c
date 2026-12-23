/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_fade.c
 * @brief The fade into the first boot screen: the veil is drawn at the render rate, from the alphas of the built frames,
 *        over the whole target and so over a picture that keeps its own aspect. It never steps at the built frame rate.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../ui_fade.h"
#include "../ui_scene.h"

enum { MAX_QUADS = 256 };

typedef struct Recorder {
    int quads;
    MoTechQuad quad[MAX_QUADS];
} Recorder;

/**
 * Records one veil quad.
 * @param self the recorder
 * @param quad the quad
 * @return MOTECH_OK
 */
static int record_quad(void *self, const MoTechQuad *quad)
{
    Recorder *rec = self;
    if (rec->quads < MAX_QUADS)
        rec->quad[rec->quads] = *quad;
    rec->quads++;
    return MOTECH_OK;
}

/**
 * Draws the veil of a render at a phase of the built frame and returns its alpha, or -1 for no veil.
 * @param phase the phase
 * @param w the target width
 * @param h the target height
 * @param quad receives the quad when one was drawn
 * @return the alpha or -1
 */
static int veil_at(double phase, float w, float h, MoTechQuad *quad)
{
    Recorder rec = {0};
    MoTechRendererApi api = {.self = &rec, .draw_quad = record_quad};
    UI_FadePhaseSet(phase);
    Test_Check(UI_FadeEmit(&api, w, h) == MOTECH_OK, "the veil draws");
    if (rec.quads == 0)
        return -1;
    Test_Check(rec.quads == 1, "the veil is one quad");
    if (quad)
        *quad = rec.quad[0];
    return rec.quad[0].color.a;
}

/** The ends of the ramp are exact and its middle is rounded, with a phase outside 0 to 1 held to the ends. */
static void check_alpha_math(void)
{
    Test_Check(UI_FadeAlphaAt(255, 238, 0.0) == 255 && UI_FadeAlphaAt(255, 238, 1.0) == 238, "the ends are exact");
    Test_Check(UI_FadeAlphaAt(255, 238, -3.0) == 255 && UI_FadeAlphaAt(255, 238, 7.0) == 238, "the phase is clamped");
    Test_Check(UI_FadeAlphaAt(255, 238, NAN) == 255, "a phase that is not a number counts as 0");
    Test_Check(UI_FadeAlphaAt(0, 100, 0.5) == 50, "the middle of the ramp is the middle alpha");
    Test_Check(UI_FadeAlphaAt(200, 100, 0.25) == 175, "a ramp downward is blended too");
    Test_Check(UI_SceneFadeAt(0.0f, 1.0f, 0.0) == 0.0f && UI_SceneFadeAt(0.0f, 1.0f, 1.0) == 1.0f &&
                   fabsf(UI_SceneFadeAt(0.0f, 1.0f, 0.25) - 0.25f) < 1e-6f,
               "the title cover level blends the same way");
}

/**
 * The first screen fades in from black. The cartridge builds a frame every second retrace, so its alpha steps 30 times a
 * second, and the renders at 60 a second must show a new alpha every render: no pair of renders shows the same step.
 */
static void check_fade_in_at_full_rate(void)
{
    UI_FadeReset();
    enum { STEP = 17, BUILT = 15 };
    int alpha = 255;
    int last = 256;
    int renders = 0;
    int distinct = 0;
    UI_FadeBuilt((uint8_t)alpha);
    for (int built = 0; built < BUILT; built++) {
        const int before = alpha;
        alpha -= STEP;
        if (alpha < 0)
            alpha = 0;
        UI_FadeBuilt((uint8_t)alpha);
        /* two retraces a built frame: renders at 60 a second land at phase 0.5 and 1.0 of its step */
        for (int r = 1; r <= 2; r++) {
            const double phase = (double)r / 2.0;
            const int shown = veil_at(phase, 1920.0f, 1080.0f, nullptr);
            const int value = shown < 0 ? 0 : shown;
            Test_Check(value <= last, "the veil only clears: the fade in never steps back");
            Test_Check(value >= alpha && value <= before, "a render shows an alpha between the two built frames");
            distinct += value != last;
            last = value;
            renders++;
        }
    }
    Test_Check(renders == 2 * BUILT, "every render of the fade is seen");
    Test_Check(distinct == renders, "every render at 60 a second shows a new alpha, the fade is not capped at 30");
    Test_Check(last == 0, "the fade ends fully clear");
    Test_Check(veil_at(1.0, 1920.0f, 1080.0f, nullptr) == -1, "a clear veil draws nothing");
}

/** The veil covers the whole target at any shape, so a boot picture of its own aspect is never stretched or cropped by it. */
static void check_veil_covers_any_aspect(void)
{
    static const float shapes[][2] = {{640, 480}, {1920, 1080}, {1920, 1200}, {2560, 1080}, {1080, 1920}};
    for (size_t i = 0; i < sizeof shapes / sizeof shapes[0]; i++) {
        UI_FadeReset();
        UI_FadeBuilt(255);
        UI_FadeBuilt(200);
        MoTechQuad quad;
        Test_Check(veil_at(1.0, shapes[i][0], shapes[i][1], &quad) == 200, "the veil reads the built alpha");
        Test_Check(quad.dst.x == 0.0f && quad.dst.y == 0.0f && quad.dst.w == shapes[i][0] && quad.dst.h == shapes[i][1],
                   "the veil covers the whole target, whatever its shape");
        Test_Check(quad.image == nullptr && quad.color.r == 0 && quad.color.g == 0 && quad.color.b == 0,
                   "the veil is flat black");
    }
}

/** Before any built frame there is no veil, and a reset forgets the ramp so the next frame starts where it stands. */
static void check_reset_and_first_frame(void)
{
    UI_FadeReset();
    Test_Check(veil_at(1.0, 640.0f, 480.0f, nullptr) == -1, "no built frame, no veil");
    UI_FadeBuilt(255);
    Test_Check(veil_at(0.0, 640.0f, 480.0f, nullptr) == 255, "the first built frame starts the ramp where it stands");
    UI_FadeBuilt(238);
    Test_Check(veil_at(0.0, 640.0f, 480.0f, nullptr) == 255, "a render at the build of the next frame shows the last one");
    UI_FadeReset();
    Test_Check(veil_at(1.0, 640.0f, 480.0f, nullptr) == -1, "a reset forgets every built frame");
    MoTechRendererApi none = {0};
    Test_Check(UI_FadeEmit(&none, 640.0f, 480.0f) == MOTECH_ERR_INVALID, "a renderer with no quad call is refused");
}

/**
 * Runs the boot fade checks.
 * @return 0 when every check passes
 */
int main(void)
{
    check_alpha_math();
    check_fade_in_at_full_rate();
    check_veil_covers_any_aspect();
    check_reset_and_first_frame();
    return 0;
}
