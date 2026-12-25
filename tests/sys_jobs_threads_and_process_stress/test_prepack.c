/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The prepack screen at its edges: odd and impossible frame sizes, empty, blank and overlong
 * strings, NULL arguments, bytes the font lacks and events with coordinates that are no numbers.
 * The buffers are exactly sized, so the sanitizer build sees any write outside them. */
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "sys/sys_prepack.h"
#include "test_check.h"

static const SysPrepackInput idle = {.focus = 0, .hover = -1};

static bool render(uint32_t width, uint32_t height, const SysPrepackScreen *screen,
                   SysPrepackFrame *frame) {
    uint8_t *rgba = malloc((size_t)width * height * 4u);
    Test_Check(rgba != NULL, "frame buffer");
    char err[256];
    const bool ok = Sys_PrepackRender(rgba, width, height, screen, &idle, frame, err, sizeof err);
    Test_Check(ok == (err[0] == '\0'), "a refusal and only a refusal carries a reason");
    free(rgba);
    return ok;
}

static void test_sizes(void) {
    const SysPrepackScreen screen = {
        .title = "Title", .body = "Body text", .primary = "Go", .secondary = "Quit"};
    static const uint32_t drawn[][2] = {{64, 64}, {65, 1999}, {419, 1999}, {1337, 777}};
    for (size_t i = 0; i < sizeof drawn / sizeof *drawn; ++i) {
        SysPrepackFrame frame;
        Test_Check(render(drawn[i][0], drawn[i][1], &screen, &frame), "an odd size renders");
        Test_Check(frame.button_count == 2 && frame.glyphs_drawn == frame.glyphs_expected &&
                       frame.glyphs_drawn == 19,
                   "every glyph is laid out");
    }
    static const uint32_t refused[][2] = {{0, 0},           {1, 1},          {63, 64},
                                          {64, 63},         {32769, 64},     {64, 32769},
                                          {UINT32_MAX, 64}, {64, UINT32_MAX}};
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i) {
        uint8_t pixel[4] = {1, 2, 3, 4};
        SysPrepackFrame frame;
        char err[256];
        Test_Check(!Sys_PrepackRender(pixel, refused[i][0], refused[i][1], &screen, &idle, &frame,
                                      err, sizeof err) &&
                       err[0] && pixel[0] == 1 && pixel[3] == 4,
                   "an impossible size is refused before a pixel");
    }
    /* A huge legal size with a byte the font lacks is refused before the buffer is touched. */
    const SysPrepackScreen bad = {.title = "caf\xc3\xa9", .primary = "Go"};
    uint8_t pixel[4] = {1, 2, 3, 4};
    SysPrepackFrame frame;
    char err[256];
    Test_Check(!Sys_PrepackRender(pixel, 20000, 10984, &bad, &idle, &frame, err, sizeof err) &&
                   strstr(err, "0xc3") && pixel[0] == 1,
               "a byte without a glyph is named");
    char tiny[1] = {'!'};
    Test_Check(!Sys_PrepackRender(pixel, 20000, 10984, &bad, &idle, &frame, tiny, 1) && !tiny[0],
               "a one byte reason stays inside");
    Test_Check(!Sys_PrepackRender(pixel, 1, 1, &bad, &idle, &frame, NULL, 0), "no reason wanted");
}

static void test_strings(void) {
    static char word[601];
    memset(word, 'W', sizeof word - 1);
    const SysPrepackScreen screens[] = {
        {.title = "", .primary = ""},
        {.title = "   ",
         .body = "\n\n\n",
         .detail = "",
         .notice = "  ",
         .primary = " ",
         .secondary = "",
         .hint = "",
         .error = true},
        {.title = "T", .body = word, .primary = "Go"},
    };
    for (size_t i = 0; i < sizeof screens / sizeof *screens; ++i) {
        SysPrepackFrame frame;
        Test_Check(render(64, 64, &screens[i], &frame), "hostile strings render");
        Test_Check(frame.glyphs_drawn == frame.glyphs_expected, "no glyph is lost");
    }
    uint8_t pixel[4];
    SysPrepackFrame frame;
    char err[256];
    const SysPrepackScreen whole = {.title = "T", .primary = "Go"};
    const SysPrepackScreen no_title = {.primary = "Go"};
    const SysPrepackScreen no_primary = {.title = "T"};
    Test_Check(!Sys_PrepackRender(NULL, 64, 64, &whole, &idle, &frame, err, sizeof err) &&
                   !Sys_PrepackRender(pixel, 64, 64, NULL, &idle, &frame, err, sizeof err) &&
                   !Sys_PrepackRender(pixel, 64, 64, &no_title, &idle, &frame, err, sizeof err) &&
                   !Sys_PrepackRender(pixel, 64, 64, &no_primary, &idle, &frame, err, sizeof err) &&
                   !Sys_PrepackRender(pixel, 64, 64, &whole, NULL, &frame, err, sizeof err) &&
                   !Sys_PrepackRender(pixel, 64, 64, &whole, &idle, NULL, err, sizeof err),
               "NULL is refused");
    Test_Check(Sys_PrepackShow(NULL) == SYS_PREPACK_NONE, "no screen, no window");

    char out[4] = {'x', 'x', 'x', 'x'};
    Sys_PrepackAscii(NULL, 4, "a");
    Sys_PrepackAscii(out, 0, "a");
    Test_Check(out[0] == 'x', "no room writes nothing");
    Sys_PrepackAscii(out, 1, "abc");
    Test_Check(out[0] == '\0' && out[1] == 'x', "one byte holds the end alone");
    Sys_PrepackAscii(out, sizeof out, NULL);
    Test_Check(out[0] == '\0', "no text is empty text");
    Sys_PrepackAscii(out, sizeof out, "\x01\x7f\xff");
    Test_Check(!strcmp(out, "???"), "control and high bytes are marked");
    Test_Check(Sys_PrepackSdfAlpha(128.0f, 0.0f) == 1.0f &&
                   Sys_PrepackSdfAlpha(127.0f, -INFINITY) == 0.0f &&
                   Sys_PrepackSdfAlpha(INFINITY, 4.0f) == 1.0f &&
                   Sys_PrepackSdfAlpha(-INFINITY, 4.0f) == 0.0f,
               "coverage stays in range");
}

static void test_events(void) {
    SysPrepackFrame frame = {.button = {{0, 0, 10, 10}, {20, 0, 10, 10}}, .button_count = SIZE_MAX};
    Test_Check(Sys_PrepackHit(NULL, 1, 1) == -1 && Sys_PrepackHit(&frame, NAN, 1) == -1 &&
                   Sys_PrepackHit(&frame, 1, INFINITY) == -1 &&
                   Sys_PrepackHit(&frame, 1000, 1000) == -1 && Sys_PrepackHit(&frame, 25, 5) == 1,
               "only a real point hits");
    SysPrepackInput input = {.focus = INT_MAX, .hover = -1};
    SDL_Event event = {.type = SDL_EVENT_KEY_DOWN};
    event.key.key = SDLK_RETURN;
    Test_Check(Sys_PrepackEvent(NULL, &frame, &input, 1, 1) == SYS_PREPACK_NONE &&
                   Sys_PrepackEvent(&event, NULL, &input, 1, 1) == SYS_PREPACK_NONE &&
                   Sys_PrepackEvent(&event, &frame, NULL, 1, 1) == SYS_PREPACK_NONE,
               "NULL asks for nothing");
    Test_Check(Sys_PrepackEvent(&event, &frame, &input, 1, 1) == SYS_PREPACK_PRIMARY,
               "a focus outside the buttons is the first button");
    event = (SDL_Event){.type = SDL_EVENT_MOUSE_BUTTON_DOWN};
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = NAN;
    Test_Check(Sys_PrepackEvent(&event, &frame, &input, INFINITY, NAN) == SYS_PREPACK_NONE,
               "a click at no number hits nothing");

    frame.button_count = 1;
    input = (SysPrepackInput){.focus = 0, .hover = -1};
    event = (SDL_Event){.type = SDL_EVENT_GAMEPAD_AXIS_MOTION};
    event.gaxis.axis = SDL_GAMEPAD_AXIS_LEFTX;
    event.gaxis.value = INT16_MIN;
    Test_Check(Sys_PrepackEvent(&event, &frame, &input, 1, 1) == SYS_PREPACK_NONE &&
                   input.focus == 0,
               "one button has nowhere to move");
}

int main(void) {
    test_sizes();
    test_strings();
    test_events();
    return 0;
}
