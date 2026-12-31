/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real match clock and the real Frag Tag and flag icons draw with the constants the game ships. The draws are recorded in
 * place of the renderer. The clock stands at its native place, reads the round time as minutes and seconds, steps once a
 * second, blinks in the last half minute and shows at the HUD fade of the options. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/HUD_FIT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/HUD_ANCHOR.H"
#include "qcommon/com_format.h"
#include "split_combos.h"

int Runner_BotPilot(void);
int Runner_BotPilot(void) { return 0; }

extern void Playerai_DrawHudSprite1FB(void *unusedPlayer, GameplayCamera *view);
extern void Playerai_DrawHudSprite1FC(char *player, char *view);
extern void Playerai_DrawHudSprite201(char *player, char *view);

enum { RECORDS = 4, UNITS_PER_SECOND = 15, FADE = 180 };
/** White at the HUD fade of the options. */
static const u32 k_tint = 0xffffffb4u;

/* The state the units read. */
s32 g_hudReferenceViewportWidth;
s32 g_hudReferenceViewportHeight;
struct Shared_Game g_gameSettings;
GameSession g_gameSession;
u32 g_gameLoopFrameCount;

static GameplayCamera s_camera;
static float s_square;
static s32 s_cinema, s_cinema_window;

typedef struct Number {
    s32 value, right, digits;
    f32 x, y, scaleX, scaleY;
    u32 tint;
} Number;

typedef struct Colon {
    char text[4];
    f32 x, y, scaleX, scaleY;
    s32 alpha;
} Colon;

static Number s_numbers[RECORDS];
static Colon s_colon;
static int s_number_count, s_colon_count;
static Number s_icon; /* the last icon, its sprite as the value */
static int s_icon_count;

float Hud_TextAspectScale(void) { return s_square; }

/** The row edge the clock names, and whether its element is open. */
static int s_row;
static bool s_anchored;
void Hud_AnchorBegin(int column, int row) {
    Test_Check(!s_anchored && column == HUD_ANCHOR_CENTRE, "the clock is one element about the middle column");
    s_anchored = true;
    s_row = row;
}
void Hud_AnchorEnd(void) {
    Test_Check(s_anchored, "the clock closes the element it opened");
    s_anchored = false;
}
s32 Cinema_IsSequenceActive(void) { return s_cinema; }
s32 Cinema_IsSequenceInWindow(void) { return s_cinema_window; }
void OnScreen_SetupTextRendering(void) {}

/** The screen on top of the menu layer, negative for none. */
static int s_top = -1;
int UI_ScreenTop(int layer);
int UI_ScreenTop(int layer) {
    (void)layer;
    return s_top;
}

void OnScreen_DrawSpriteNumber(s32 value, f32 x, f32 y, f32 size, f32 scaleY, s32 scaled, s32 rightAlign, s32 minDigits,
                               u32 rgba) {
    Test_Check(scaled == 1, "the clock digits are scaled");
    Test_Check(s_number_count < RECORDS, "the recorder holds every number");
    s_numbers[s_number_count++] = (Number){value, rightAlign, minDigits, x, y, size, scaleY, rgba};
}

void Onscrn_DrawTextF(void *text, f32 x, f32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX, f32 scaleY) {
    Test_Check(centred == 0 && shadow == 0, "the colon is placed by its left edge without a shadow");
    s_colon = (Colon){.x = x, .y = y, .scaleX = scaleX, .scaleY = scaleY, .alpha = alpha};
    Com_Text(s_colon.text, sizeof s_colon.text, "%s", (const char *)text);
    ++s_colon_count;
}

void OnScreen_DrawSpriteResource(s32 id, s32 frame, f32 x, f32 y, f32 scaleX, f32 scaleY, s32 scaled, u32 rgba) {
    s_icon = (Number){id, frame, scaled, x, y, scaleX, scaleY, rgba};
    ++s_icon_count;
}

static bool near_to(float a, float b, float slack) {
    return fabsf(a - b) <= slack;
}

/** Sets the reference grid, the frame and the first view of a combo. */
static void set_screen(const SplitCombo *combo, const SplitGrid *grid, const SplitFrame *frame) {
    Com_ViewRect rects[SPLIT_COMBO_MAX_VIEWS];
    Split_ComboRects(combo, grid, rects);
    memset(&s_camera, 0, sizeof s_camera);
    s_camera.viewLeft = rects[0].left;
    s_camera.viewTop = rects[0].top;
    s_camera.viewWidth = rects[0].width;
    s_camera.viewHeight = rects[0].height;
    g_gameSession.players->active.count = combo->views;
    g_hudReferenceViewportWidth = (s32)grid->width;
    g_hudReferenceViewportHeight = (s32)grid->height;
    s_square = Hud_FitSquareWidth(frame->width / grid->width, frame->height / grid->height);
}

/** Draws one frame of the clock at a round time in seconds. Answers whether it showed. */
static bool draw_clock(float seconds) {
    g_gameSettings.counters.timeLimit = seconds * UNITS_PER_SECOND;
    s_number_count = s_colon_count = 0;
    Playerai_DrawViewMatchCountdown(NULL, &s_camera);
    Test_Check((s_number_count == 2 && s_colon_count == 1) || (s_number_count == 0 && s_colon_count == 0),
               "the clock draws whole or not at all");
    Test_Check(!s_anchored, "the clock leaves no element open");
    return s_number_count == 2;
}

/**
 * The clock of one full view against the pixels of a native frame of 1080 lines, the same on either reference grid. A
 * frame of another height scales every one of them by its height, whatever its width.
 */
static void check_place(const SplitGrid *grid, const SplitFrame *frame) {
    const float k = frame->height / 1080.0f;
    set_screen(&split_combos[0], grid, frame);
    Test_Check(draw_clock(296.5f), "a timed match draws its clock");
    Test_Check(s_row == HUD_ANCHOR_TOP, "the clock of one view hangs from the top edge");
    const float px = frame->width / grid->width, py = frame->height / grid->height, middle = frame->width * 0.5f;
    const Number *minutes = &s_numbers[0], *seconds = &s_numbers[1];
    Test_Check(minutes->value == 4 && minutes->right == 1 && minutes->digits == 0, "4 minutes end at the colon");
    Test_Check(seconds->value == 56 && seconds->right == 0 && seconds->digits == 2, "56 seconds start at the colon");
    Test_Check(strcmp(s_colon.text, ":") == 0 && s_colon.alpha == 255, "a colon stands between them");
    Test_Check(near_to(minutes->x * px, middle - 21.0f * k, 0.1f), "the minutes end 21 pixels left of the middle");
    Test_Check(near_to(seconds->x * px, middle + 6.0f * k, 0.1f), "the seconds start 6 pixels right of the middle");
    Test_Check(near_to(s_colon.x * px, middle - 18.0f * k, 0.1f), "the colon starts 18 pixels left of the middle");
    Test_Check(near_to(minutes->y * py, 60.0f * k, 0.1f) && near_to(seconds->y * py, 60.0f * k, 0.1f),
               "the digits start on line 60");
    Test_Check(near_to(s_colon.y * py, 24.0f * k, 0.1f), "the cell of the colon starts on line 24");
    Test_Check(near_to(minutes->scaleY * py, 3.0f * k, 0.01f) && near_to(minutes->scaleX * s_square * px, 3.0f * k, 0.01f),
               "a digit texel covers 3 by 3 pixels");
    Test_Check(minutes->tint == k_tint && seconds->tint == k_tint,
               "the digits show at the HUD fade");
}

/** The clock of a split screen stands across the middle of the screen in the scale of one view, never stretched. */
static void check_split(const SplitCombo *combo, const SplitGrid *grid, const SplitFrame *frame) {
    set_screen(combo, grid, frame);
    Test_Check(draw_clock(296.5f), "a split screen draws the clock");
    Test_Check(s_row == HUD_ANCHOR_CENTRE, "the clock of a split screen stands where the views meet");
    const float px = frame->width / grid->width, py = frame->height / grid->height, middle = frame->width * 0.5f;
    const float k = frame->height / 1080.0f;
    const float texel = 3.0f * k * fminf(s_camera.viewWidth / grid->width, s_camera.viewHeight / grid->height);
    for (int i = 0; i < 2; ++i) {
        Test_Check(near_to(s_numbers[i].scaleX * s_square * px, texel, 0.01f) && near_to(s_numbers[i].scaleY * py, texel, 0.01f),
                   "the digits take one scale");
        Test_Check(near_to(s_numbers[i].y * py, 525.0f * k, 0.1f), "the clock starts on line 525 of 1080");
    }
    Test_Check(near_to(s_numbers[0].x * px, middle - 7.0f * texel, 0.1f) &&
                   near_to(s_numbers[1].x * px, middle + 2.0f * texel, 0.1f),
               "the clock stands in the middle");
}

/** A 10 minute round counts down one second for each 15 units of round time and blinks only in the last half minute. */
static void check_cadence(void) {
    set_screen(&split_combos[0], &split_grids[0], &split_frames[0]);
    for (int unit = 600 * UNITS_PER_SECOND - 1; unit > 0; --unit) {
        const int left = unit / UNITS_PER_SECOND;
        g_gameLoopFrameCount = (u32)unit;
        const bool shows = draw_clock(((float)unit + 0.5f) / UNITS_PER_SECOND);
        Test_Check(shows == (left >= 30 || unit % 15 >= 5), "the clock blinks 5 frames of 15 under 30 seconds only");
        if (shows) {
            Test_Check(s_numbers[0].value == left / 60 && s_numbers[1].value == left % 60, "the clock reads the seconds left");
        }
    }
    g_gameLoopFrameCount = 7;
}

/** The icons of the Frag Tag and flag modes show at the same fade. */
static void check_icons(void) {
    static SharedPlayer player;
    s_icon_count = 0;
    Playerai_DrawHudSprite1FB(NULL, &s_camera);
    Test_Check(s_icon_count == 1 && s_icon.value == 507 && s_icon.tint == k_tint, "the assignment icon shows at the HUD fade");
    Playerai_DrawHudSprite1FC((char *)&player, (char *)&s_camera);
    Test_Check(s_icon_count == 2 && s_icon.value == 508 && s_icon.tint == k_tint, "the Frag Tag icon shows at the HUD fade");
    Playerai_DrawHudSprite201((char *)&player, (char *)&s_camera);
    Test_Check(s_icon_count == 3 && s_icon.value == 513 && s_icon.tint == k_tint, "the flag icon shows at the HUD fade");
}

int main(void) {
    g_gameSettings.hudFade = FADE;
    g_gameLoopFrameCount = 7;
    const size_t dynamic = sizeof split_dynamic_frames / sizeof split_dynamic_frames[0];
    for (size_t f = 0; f < SPLIT_FRAME_COUNT + dynamic; ++f) {
        const SplitFrame *frame = f < SPLIT_FRAME_COUNT ? &split_frames[f] : &split_dynamic_frames[f - SPLIT_FRAME_COUNT];
        for (size_t g = 0; g < SPLIT_GRID_COUNT; ++g) {
            check_place(&split_grids[g], frame);
            for (size_t c = 1; c < SPLIT_COMBO_COUNT; ++c) {
                check_split(&split_combos[c], &split_grids[g], frame);
            }
        }
    }
    check_cadence();
    check_icons();

    Test_Check(!draw_clock(0.0f) && !draw_clock(-1.0f), "a match with no time limit draws no clock");
    s_cinema = 1;
    Test_Check(!draw_clock(296.5f), "a cinema hides the clock");
    s_cinema = 0;
    s_cinema_window = 1;
    Test_Check(!draw_clock(296.5f), "a cinema window hides the clock");
    s_cinema_window = 0;
    g_gameSession.simFrozen = 1;
    Test_Check(draw_clock(296.5f), "a paused match with no page up keeps its clock");
    s_top = 20001; /* a page that is not part of the pause bay */
    Test_Check(!draw_clock(296.5f), "a paused match under another page hides the clock");
    (void)printf("match_clock: place, split screens, cadence, fade and icons hold\n");
    return 0;
}
