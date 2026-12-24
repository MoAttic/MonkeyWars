/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The overlay of a cinema track fills the view with the colour and the opacity of the track. Red, green, blue and alpha
 * each have their own scale in the table the game ships, so a sanitizer build reports a table that is too short. */
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/TRACK_OVERLAY_SCALES.H"
#include "MENU/TRACK_DRAWLETTERBOXBANDS.H"
#include "MENU/TRACK_EVALUATETRACKCOLOR.H"
#include "MENU/TRACK_EVALUATETRACKOPACITY.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

_Static_assert(sizeof g_trackOverlayAlphaAndColorScales == 9 * sizeof(float), "the scale table has nine entries");

static struct Shared_MenuContext cinema;
void *g_cinemaSequenceState = &cinema;
GameSession g_gameSession;

static CVector3 track_color;
static f32 track_opacity;
static u8 drawn[4];
static int fills;
static int message_draws;

CVector3 Track_EvaluateTrackColor(f32 time)
{
    (void)time;
    return track_color;
}

f32 Track_EvaluateTrackOpacity(f32 time)
{
    (void)time;
    return track_opacity;
}

s32 Cinema_IsSequenceInWindow(void)
{
    return 1;
}

void CCinema_DrawMessages(void)
{
    ++message_draws;
}

void Track_DrawLetterboxBands(void)
{
    Test_Check(false, "no letterbox is drawn while it is off");
}

void DrawColorRectangle(void *session, u8 *color, s32 left, s32 top, s32 right, s32 bottom)
{
    Test_Check(session == &g_gameSession, "the overlay belongs to the session");
    Test_Check(left == 10 && top == 20 && right == 310 && bottom == 220, "the overlay covers the view");
    memcpy(drawn, color, sizeof drawn);
    ++fills;
}

/* Draws the overlay with this track colour and opacity and tells whether the fill has these bytes. */
static bool draws(CVector3 color, f32 opacity, const u8 expected[4])
{
    static GameplayCamera camera;

    camera.viewLeft = 10.0f;
    camera.viewTop = 20.0f;
    camera.viewWidth = 300.0f;
    camera.viewHeight = 200.0f;
    track_color = color;
    track_opacity = opacity;
    fills = 0;
    Track_DrawTrackOverlay(&camera);
    return fills == 1 && memcmp(drawn, expected, sizeof drawn) == 0;
}

static void check_table(void)
{
    static const float expected[] = {1.0f, 255.0f, 0x1p31f, 255.0f, 0x1p31f, 255.0f, 0x1p31f, 255.0f, 0x1p31f};

    for (size_t i = 0; i < sizeof expected / sizeof expected[0]; ++i) {
        Test_Check(g_trackOverlayAlphaAndColorScales[i] == expected[i], "every entry has its original value");
    }
}

static void check_fade(void)
{
    const CVector3 color = {1.0f, 0.8f, 0.4f};

    cinema.fadeRequested = 1;
    cinema.fade = 0.5f;
    Test_Check(draws(color, 0.25f, (const u8[4]){127, 102, 51, 191}), "a half fade halves the colour and adds opacity");
    cinema.fade = 1.0f;
    Test_Check(draws(color, 0.0f, (const u8[4]){255, 204, 102, 0}), "a fade that has not begun keeps the track");
    cinema.fade = -1.0f;
    Test_Check(draws(color, 0.0f, (const u8[4]){0, 0, 0, 255}), "a finished fade is opaque black");
    cinema.fadeRequested = 0;
}

int main(void)
{
    static GameplayCamera idle;

    check_table();

    Track_DrawTrackOverlay(&idle);
    Test_Check(fills == 0, "no overlay is drawn without a sequence");

    cinema.active = 1;
    Test_Check(draws((CVector3){0.2f, 0.4f, 0.6f}, 0.8f, (const u8[4]){51, 102, 153, 204}),
               "each channel is scaled to its own byte");
    Test_Check(draws((CVector3){0.0f, 0.0f, 0.0f}, 0.0f, (const u8[4]){0, 0, 0, 0}), "zero is the low end of a channel");
    Test_Check(draws((CVector3){1.0f, 1.0f, 1.0f}, 1.0f, (const u8[4]){255, 255, 255, 255}),
               "one is the high end of a channel");
    Test_Check(draws((CVector3){-1.0f, 2.0f, -0.5f}, 9.0f, (const u8[4]){0, 255, 0, 255}),
               "a channel out of range stays at its end");
    Test_Check(draws((CVector3){NAN, 0.0f, 0.0f}, 0.0f, (const u8[4]){255, 0, 0, 0}), "a channel that is no number is full");
    check_fade();

    Test_Check(message_draws == 0, "no message is drawn without one");
    cinema.messageCount = 1;
    Test_Check(draws((CVector3){0.0f, 0.0f, 0.0f}, 0.0f, (const u8[4]){0, 0, 0, 0}) && message_draws == 1,
               "the messages are drawn with the overlay");
    puts("track_overlay: ok");
    return 0;
}
