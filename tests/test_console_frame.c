/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Machine Console Frame layout (code/ui/n64c_console_frame.c) over every window shape: 4:3, 16:9, 16:10, 20:9,
 * 21:9, 32:9, square, portrait, odd sizes, and 100000 pixel windows (Ruling 2409). The checks name the regressions the
 * frame had: a bottom label clipped at the frame's lower edge, strap wings running past the console toward the window
 * edges, and a preview bay that left its opening. */
#include "ui/n64c_console_frame.h"
#include "ui/n64c_screens.h"
#include "test_check.h"
#include <math.h>
#include <stdio.h>

typedef struct {
    const char *name;
    double w, h;
} Shape;

static const Shape shapes[] = {
    {"4:3", 1440, 1080},       {"4:3 small", 640, 480},      {"16:9", 1920, 1080},     {"16:10", 1920, 1200},
    {"20:9", 2400, 1080},      {"21:9", 2520, 1080},         {"32:9", 5120, 1440},     {"5:4", 1280, 1024},
    {"square", 1000, 1000},    {"portrait 9:16", 1080, 1920}, {"odd 1001x777", 1001, 777}, {"odd 1280x1000", 1280, 1000},
    {"odd 1700x900", 1700, 900}, {"tiny 7x5", 7, 5},         {"strip 3x1000", 3, 1000},  {"8K", 7680, 4320},
    {"100K wide", 100000, 1080}, {"100K square", 100000, 100000}, {"100K tall", 1080, 100000},
    {"100K by 1", 100000, 1},    {"1 by 100K", 1, 100000},
};
#define SHAPES ((int)(sizeof shapes / sizeof *shapes))

static bool inside(N64cConsoleBox inner, N64cConsoleBox outer)
{
    return inner.x0 >= outer.x0 && inner.y0 >= outer.y0 && inner.x1 <= outer.x1 && inner.y1 <= outer.y1;
}

static bool disjoint(N64cConsoleBox a, N64cConsoleBox b)
{
    return a.x1 <= b.x0 || b.x1 <= a.x0 || a.y1 <= b.y0 || b.y1 <= a.y0;
}

static void say(const char *shape, const char *what, char *out, size_t size)
{
    snprintf(out, size, "%s: %s", shape, what);
}

static void check_shape(const Shape *s, bool symmetric)
{
    char msg[160];
    N64cConsoleFrame f;
    n64c_console_frame_init(&f, s->w, s->h, symmetric);
    say(s->name, "layout is valid", msg, sizeof msg);
    Test_Check(f.valid, msg);

    /* The fit is one 4:3 rect, centred, inside the window, with the pillar or the bar the shape leaves. */
    say(s->name, "fit is 4:3", msg, sizeof msg);
    Test_Check(fabs(f.fit_w * 3.0 - f.fit_h * 4.0) <= 1e-6 * f.fit_w + 1e-9, msg);
    say(s->name, "fit is inside the window", msg, sizeof msg);
    Test_Check(f.fit_x >= -1e-9 && f.fit_y >= -1e-9 && f.fit_x + f.fit_w <= s->w * (1 + 1e-12) + 1e-9 &&
                   f.fit_y + f.fit_h <= s->h * (1 + 1e-12) + 1e-9,
               msg);
    say(s->name, "fit is centred", msg, sizeof msg);
    Test_Check(fabs(f.fit_x - (s->w - f.fit_x - f.fit_w)) <= 1e-6 * s->w + 1e-9 &&
                   fabs(f.fit_y - (s->h - f.fit_y - f.fit_h)) <= 1e-6 * s->h + 1e-9,
               msg);
    say(s->name, "the pillar or the bar is zero", msg, sizeof msg);
    Test_Check(n64c_console_frame_pillar(&f) < 1e-6 * s->w + 1e-9 || n64c_console_frame_letterbox(&f) < 1e-6 * s->h + 1e-9,
               msg);

    const N64cConsoleBox window = {0, 0, (int64_t)s->w, (int64_t)s->h};
    const N64cConsoleBox fit = n64c_console_frame_cells_box(
        &f, (N64cConsoleCells){0, 0, N64C_CONSOLE_FRAME_COLUMNS, N64C_CONSOLE_FRAME_ROWS});
    const N64cConsoleBox frame = n64c_console_frame_box(&f, N64C_CONSOLE_PART_FRAME);
    const N64cConsoleBox left = n64c_console_frame_box(&f, N64C_CONSOLE_PART_LEFT_CONSOLE);
    const N64cConsoleBox right = n64c_console_frame_box(&f, N64C_CONSOLE_PART_RIGHT_CONSOLE);
    const N64cConsoleBox screen = n64c_console_frame_box(&f, N64C_CONSOLE_PART_SCREEN);
    const N64cConsoleBox upper = n64c_console_frame_box(&f, N64C_CONSOLE_PART_UPPER_BAY);
    const N64cConsoleBox strap = n64c_console_frame_box(&f, N64C_CONSOLE_PART_STRAP);
    const N64cConsoleBox lower = n64c_console_frame_box(&f, N64C_CONSOLE_PART_LOWER_BAY);
    const N64cConsoleBox title = n64c_console_frame_box(&f, N64C_CONSOLE_PART_TITLE);
    const N64cConsoleBox label = n64c_console_frame_box(&f, N64C_CONSOLE_PART_LABEL);

    say(s->name, "the fit box is inside the window", msg, sizeof msg);
    Test_Check(inside(fit, window), msg);
    const N64cConsoleBox parts[] = {frame, left, right, screen, upper, strap, lower, title, label};
    for (unsigned i = 0; i < sizeof parts / sizeof *parts; ++i) {
        if (parts[i].x1 <= parts[i].x0 || parts[i].y1 <= parts[i].y0)
            continue; /* a part thinner than a pixel at a window this thin */
        say(s->name, "a part stays inside the fit and so inside the window", msg, sizeof msg);
        Test_Check(inside(parts[i], fit) && inside(parts[i], window), msg);
    }
    /* Below two pixels per grid cell a part is not a shape any more, so the shape checks below need real area. */
    if (f.pitch_x < 2.0 || f.pitch_y < 2.0)
        return;

    say(s->name, "the consoles and the screen tile the frame with no overlap", msg, sizeof msg);
    Test_Check(disjoint(left, right) && disjoint(left, screen) && disjoint(right, screen), msg);
    say(s->name, "the screen sits between the consoles and shares their edges", msg, sizeof msg);
    Test_Check(screen.x0 == left.x1 && screen.x1 == right.x0, msg);

    /* The bays stay in their openings and never meet each other or the strap. */
    say(s->name, "the bays and strap are inside the left console", msg, sizeof msg);
    Test_Check(inside(upper, left) && inside(strap, left) && inside(lower, left), msg);
    say(s->name, "upper bay, strap and lower bay stack in order without overlap", msg, sizeof msg);
    Test_Check(upper.y1 <= strap.y0 && strap.y1 <= lower.y0 && disjoint(upper, lower) && disjoint(upper, strap) &&
                   disjoint(strap, lower),
               msg);
    /* gh7: the strap's wings reached the window edges. The strap ends in the console and never enters the screen. */
    say(s->name, "the strap does not run past its console toward the window edge", msg, sizeof msg);
    Test_Check(strap.x0 >= left.x0 && strap.x1 <= left.x1 && strap.x1 <= screen.x0, msg);
    /* gh6: the label was cut at the frame's bottom edge. It ends a margin of rows above it. */
    say(s->name, "the label ends above the frame's bottom edge by the margin", msg, sizeof msg);
    {
        const double room = (double)(frame.y1 - label.y1) / f.pitch_y;
        Test_Check(room >= N64C_CONSOLE_LABEL_BOTTOM_MARGIN_ROWS - 1.0 / f.pitch_y, msg);
    }
    say(s->name, "title and label sit inside the screen columns", msg, sizeof msg);
    Test_Check(title.x0 >= screen.x0 && title.x1 <= screen.x1 && label.x0 >= screen.x0 && label.x1 <= screen.x1, msg);
    say(s->name, "title and label keep the text margin from the screen edge", msg, sizeof msg);
    {
        const double margin = (double)(title.x0 - screen.x0) / f.pitch_x;
        Test_Check(fabs(margin - N64C_CONSOLE_TEXT_MARGIN_COLUMNS) <= 1.0 / f.pitch_x + 1e-9, msg);
        const double lmargin = (double)(label.x0 - screen.x0) / f.pitch_x;
        Test_Check(fabs(lmargin - N64C_CONSOLE_TEXT_MARGIN_COLUMNS) <= 1.0 / f.pitch_x + 1e-9, msg);
    }
    say(s->name, "title is above the label", msg, sizeof msg);
    Test_Check(title.y1 <= label.y0, msg);

    /* The kinds. */
    if (symmetric) {
        const N64cConsoleBox rupper = n64c_console_frame_box(&f, N64C_CONSOLE_PART_RIGHT_UPPER_BAY);
        const N64cConsoleBox rstrap = n64c_console_frame_box(&f, N64C_CONSOLE_PART_RIGHT_STRAP);
        const N64cConsoleBox rlower = n64c_console_frame_box(&f, N64C_CONSOLE_PART_RIGHT_LOWER_BAY);
        say(s->name, "the right console mirrors the left about the window centre", msg, sizeof msg);
        const int64_t axis2 = (int64_t)(2.0 * (f.fit_x + f.fit_w / 2.0) + 0.5);
        Test_Check(llabs((left.x0 + right.x1) - axis2) <= 1 && llabs((left.x1 + right.x0) - axis2) <= 1, msg);
        say(s->name, "the mirrored bays mirror the left bays", msg, sizeof msg);
        Test_Check(llabs((upper.x0 + rupper.x1) - axis2) <= 1 && llabs((strap.x0 + rstrap.x1) - axis2) <= 1 &&
                       llabs((lower.x0 + rlower.x1) - axis2) <= 1 && upper.y0 == rupper.y0 && lower.y1 == rlower.y1,
                   msg);
        say(s->name, "the mirrored strap stays in the right console", msg, sizeof msg);
        Test_Check(inside(rupper, right) && inside(rstrap, right) && inside(rlower, right) && rstrap.x0 >= screen.x1, msg);
    } else {
        say(s->name, "the right bar is narrower than the left console", msg, sizeof msg);
        Test_Check((right.x1 - right.x0) < (left.x1 - left.x0), msg);
        say(s->name, "an asymmetric frame has no right bays", msg, sizeof msg);
        const N64cConsoleBox none = n64c_console_frame_box(&f, N64C_CONSOLE_PART_RIGHT_UPPER_BAY);
        Test_Check(none.x1 <= none.x0 || none.y1 <= none.y0, msg);
    }

    /* The cover always reaches every window edge at one scale and does not move the fit. */
    const N64cConsoleCover cover = n64c_console_frame_cover(&f);
    say(s->name, "the cover reaches every window edge", msg, sizeof msg);
    Test_Check(cover.x <= 1e-6 * s->w && cover.y <= 1e-6 * s->h && cover.x + cover.w >= s->w * (1 - 1e-9) &&
                   cover.y + cover.h >= s->h * (1 - 1e-9),
               msg);
    say(s->name, "the cover scale is uniform, a 4:3 rect centred on the fit", msg, sizeof msg);
    Test_Check(fabs(cover.w * 3.0 - cover.h * 4.0) <= 1e-6 * cover.w * 3.0 + 1e-9 &&
                   fabs((cover.x + cover.w / 2.0) - (f.fit_x + f.fit_w / 2.0)) <= 1e-6 * s->w + 1e-9 &&
                   fabs((cover.y + cover.h / 2.0) - (f.fit_y + f.fit_h / 2.0)) <= 1e-6 * s->h + 1e-9 &&
                   cover.w + 1e-9 >= f.fit_w && cover.h + 1e-9 >= f.fit_h,
               msg);
}

/* Resolution independence: a window k times larger lays out as k times the pixels, to a pixel of rounding. */
static void check_scaling(bool symmetric)
{
    for (int part = 0; part < N64C_CONSOLE_PART_COUNT; ++part) {
        for (int i = 0; i < SHAPES; ++i) {
            const Shape *s = &shapes[i];
            if (s->w > 20000 || s->h > 20000 || s->w < 100 || s->h < 100)
                continue;
            N64cConsoleFrame a, b;
            n64c_console_frame_init(&a, s->w, s->h, symmetric);
            n64c_console_frame_init(&b, s->w * 4.0, s->h * 4.0, symmetric);
            const N64cConsoleBox ba = n64c_console_frame_box(&a, (N64cConsolePart)part);
            const N64cConsoleBox bb = n64c_console_frame_box(&b, (N64cConsolePart)part);
            Test_Check(llabs(bb.x0 - ba.x0 * 4) <= 4 && llabs(bb.y0 - ba.y0 * 4) <= 4 && llabs(bb.x1 - ba.x1 * 4) <= 4 &&
                           llabs(bb.y1 - ba.y1 * 4) <= 4,
                       "a window four times larger lays every part out at four times the pixels");
        }
    }
}

static void check_degenerate(void)
{
    const double bad[][2] = {{0, 0}, {-5, 100}, {100, -5}, {0, 1080}, {1920, 0}, {NAN, 100}, {100, INFINITY}};
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; ++i) {
        N64cConsoleFrame f;
        n64c_console_frame_init(&f, bad[i][0], bad[i][1], false);
        Test_Check(!f.valid, "a window with no usable area is invalid");
        for (int part = 0; part < N64C_CONSOLE_PART_COUNT; ++part) {
            const N64cConsoleBox box = n64c_console_frame_box(&f, (N64cConsolePart)part);
            Test_Check(box.x1 <= box.x0 && box.y1 <= box.y0, "an invalid layout answers empty boxes");
        }
        float rect[4] = {1, 1, 1, 1};
        n64c_console_frame_fit_rect(bad[i][0], bad[i][1], rect);
        Test_Check(rect[0] == 0 && rect[1] == 0 && rect[2] == 0 && rect[3] == 0, "an unusable surface has a zero fit rect");
    }
}

static void check_fit_rect(void)
{
    float r[4];
    n64c_console_frame_fit_rect(1920, 1080, r);
    Test_Check(fabsf(r[0] - 240.0f) < 0.01f && fabsf(r[1]) < 0.01f && fabsf(r[2] - 1440.0f) < 0.01f &&
                   fabsf(r[3] - 1080.0f) < 0.01f,
               "16:9 fits 1440x1080 with a 240 pixel pillar each side");
    n64c_console_frame_fit_rect(1440, 1080, r);
    Test_Check(fabsf(r[0]) < 0.01f && fabsf(r[2] - 1440.0f) < 0.01f, "4:3 fits the whole window");
    n64c_console_frame_fit_rect(1000, 1000, r);
    Test_Check(fabsf(r[0]) < 0.01f && fabsf(r[1] - 125.0f) < 0.01f && fabsf(r[2] - 1000.0f) < 0.01f &&
                   fabsf(r[3] - 750.0f) < 0.01f,
               "a square window fits 1000x750 with 125 pixel bars above and below");
}

static void check_kinds(void)
{
    Test_Check(n64c_console_frame_symmetric_for_needs(N64C_NEEDS_WIDE_RIGHT_BAR), "wide right bar means symmetric");
    Test_Check(!n64c_console_frame_symmetric_for_needs(0), "no flag means asymmetric");
    Test_Check(!n64c_console_frame_symmetric_for_needs(N64C_NEEDS_SOLID_BACKDROP | N64C_NEEDS_PAK_QUARTERS),
               "other flags do not make a frame symmetric");
    const N64cScreen *charsel = n64c_screen_find(7);
    const N64cScreen *weapon = n64c_screen_find(8);
    const N64cScreen *trials = n64c_screen_find(10);
    Test_Check(charsel && n64c_console_frame_symmetric_for_needs(charsel->needs), "Character Select is symmetric");
    Test_Check(weapon && n64c_console_frame_symmetric_for_needs(weapon->needs), "Weapon Loadout is symmetric");
    Test_Check(trials && !n64c_console_frame_symmetric_for_needs(trials->needs), "Trials Level Select is asymmetric");
}

int main(void)
{
    check_kinds();
    check_degenerate();
    check_fit_rect();
    for (int i = 0; i < SHAPES; ++i) {
        check_shape(&shapes[i], false);
        check_shape(&shapes[i], true);
    }
    check_scaling(false);
    check_scaling(true);
    puts("console frame layout: ok");
    return 0;
}
