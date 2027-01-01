/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The opening extraction screen as this game draws it: the step texts an import reports read back, and the frame of the
 * screen turns into white and grey rectangles on a black target, which a press leaves black. The swap to the menu font
 * changes the letters alone. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "packaging/native/inst_step.h"
#include "sys/sys_extract_paint.h"
#include "test_check.h"

enum { CELL = 8, PITCH = CELL + 2, ATLAS_W = 16 * PITCH, ATLAS_H = 6 * PITCH };

static void steps_read_back(void) {
    char text[INST_STEP_TEXT_CAP];
    InstStep step;
    inst_step_counted(text, INST_STEP_CHECKING, "textures/a.png", 3, 9);
    Test_Check(!strcmp(text, "Checking textures/a.png  (3 / 9)"), "a counted step");
    Test_Check(inst_step_parse(text, &step) && step.activity == INST_STEP_CHECKING && step.done == 3 && step.total == 9 &&
                   !strcmp(step.file, "textures/a.png"),
               "a counted step reads back");
    inst_step_written(text, "audio/sfx.pak", 24.6);
    Test_Check(!strcmp(text, "Writing audio/sfx.pak  24.6 MB/s"), "a written step");
    Test_Check(inst_step_parse(text, &step) && step.activity == INST_STEP_WRITING && fabs(step.rate - 24.6) < 1e-9 &&
                   step.total == 0,
               "a written step has a rate and no count");
    inst_step_counted(text, INST_STEP_INDEXING, nullptr, 9, 4);
    Test_Check(!strcmp(text, "Building index  (4 / 4)") && inst_step_parse(text, &step) && !step.file[0],
               "an index step has no file and holds done to the total");
    inst_step_counted(text, INST_STEP_READING,
                      "a/very/long/folder/name/that/goes/on/and/on/and/on/to/the/file.bin", 0, 0);
    Test_Check(inst_step_parse(text, &step) && !strncmp(step.file, "...", 3) && step.total == 1,
               "a long name keeps its end");
    static const char *const bad[] = {"Installed a.pk3", "Reading a", "Reading a  (2 / 1)", "Writing a  fast",
                                      "Reading   (1 / 2)"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(!inst_step_parse(bad[i], &step), bad[i]);
}

static void silent(void *user) {
    (void)user;
}

/* Checks that every rectangle is on a 1280 by 720 target and white, grey or black. */
static void rectangles_fit(const SysExtractPaint *paint) {
    for (uint32_t i = 0; i < paint->count; ++i) {
        const SysExtractQuad *q = &paint->quad[i];
        Test_Check(q->x >= -0.5f && q->y >= -0.5f && q->x + q->w <= 1280.5f && q->y + q->h <= 720.5f, "on the target");
        Test_Check(q->color.r == q->color.g && q->color.g == q->color.b, "white, grey or black");
    }
}

static void frames_become_rectangles(void) {
    static uint8_t rgba[ATLAS_W * ATLAS_H * 4];
    uint8_t widths[SYS_BOOT_FONT_COUNT];
    memset(rgba, 255, sizeof rgba);
    memset(widths, CELL, sizeof widths);
    SysBootFont font;
    Test_Check(sys_boot_font_init(&font, rgba, ATLAS_W, ATLAS_H, 1, widths, 0), "a font");

    static MoTechExtractScreen screen;
    const MoTechExtractTheme theme = sys_extract_theme();
    const MoTechExtractSummary summary = {.assets = 2u, .bytes = 1u, .seconds = 0.5};
    static const char longest[] = "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW";
    static_assert(sizeof longest == INST_STEP_FILE_CAP, "the longest name of a step");
    const MoTechExtractProgress work = {
        .activity = MOTECH_EXTRACT_UNPACKING, .file = longest, .done = 1u, .total = 2u, .fraction = 0.5f};
    Test_Check(motech_extract_screen_init(&screen, 1u, (MoTechExtractSounds){silent, nullptr}, "1.1.0") == MOTECH_OK &&
                   motech_extract_screen_fonts_ready(&screen, &theme) == MOTECH_OK &&
                   motech_extract_screen_advance(&screen, MOTECH_EXTRACT_PAUSE_SECONDS) == MOTECH_OK &&
                   motech_extract_screen_add_rom(&screen, "NUS-NRWE-USA") == MOTECH_OK &&
                   motech_extract_screen_progress(&screen, &work) == MOTECH_OK,
               "a screen at work");
    static MoTechExtractFrame frame;
    static SysExtractPaint paint;
    Test_Check(motech_extract_screen_frame(&screen, 1280.0f, 720.0f, &frame) == MOTECH_OK, "the frame of its work");
    sys_extract_paint(&frame, &font, 1280, 720, &paint);
    rectangles_fit(&paint); /* the longest file name shrinks to the target */

    Test_Check(motech_extract_screen_complete(&screen, &summary) == MOTECH_OK, "a completed screen");
    Test_Check(motech_extract_screen_frame(&screen, 1280.0f, 720.0f, &frame) == MOTECH_OK, "its frame");
    sys_extract_paint(&frame, &font, 1280, 720, &paint);
    const SysExtractQuad *under = &paint.quad[0];
    Test_Check(under->skin == SYS_EXTRACT_FLAT && under->w == 1280.0f && under->h == 720.0f &&
                   under->color.r + under->color.g + under->color.b == 0.0f && under->color.a == 1.0f,
               "the black comes first");
    int text = 0, wordmark = 0;
    for (uint32_t i = 0; i < paint.count; ++i) {
        const SysExtractQuad *q = &paint.quad[i];
        text += q->skin == SYS_EXTRACT_TEXT;
        wordmark += q->skin == SYS_EXTRACT_WORDMARK;
    }
    rectangles_fit(&paint);
    Test_Check(text > 0 && wordmark == MOTECH_EXTRACT_WORDMARK_PARTS, "text and the wordmark");
    const SysExtractQuad *m = &paint.quad[paint.count - 2u], *rest = &paint.quad[paint.count - 1u];
    Test_Check(m->color.r < 0.5f && m->color.a == 1.0f && rest->color.r == 1.0f && rest->color.a < 1.0f,
               "a grey m, then translucent white letters");
    Test_Check(m->x > 640.0f && m->y + m->h < 180.0f, "the wordmark is at the top right");

    uint32_t wide = 0, high = 0;
    sys_extract_wordmark_size(frame.wordmark, &wide, &high);
    uint8_t *mark = calloc((size_t)wide * high, 4);
    Test_Check(mark && wide > 100 && high > 20, "the wordmark has a size");
    sys_extract_wordmark_draw(mark, wide, high);
    size_t inked = 0;
    for (size_t i = 0; i < (size_t)wide * high; ++i)
        inked += mark[4 * i + 3] > 200;
    Test_Check(inked > (size_t)wide * high / 20 && inked < (size_t)wide * high * 3 / 4 && mark[3] == 0,
               "letters on a clear ground");
    free(mark);

    Test_Check(motech_extract_screen_press(&screen) == MOTECH_EXTRACT_PRESS_CONTINUE &&
                   motech_extract_screen_frame(&screen, 1280.0f, 720.0f, &frame) == MOTECH_OK,
               "a press dismisses it");
    sys_extract_paint(&frame, &font, 1280, 720, &paint);
    Test_Check(paint.count == 1u && paint.quad[0].color.a == 1.0f, "only the black is left, at once");
}

static bool same_rect(MoTechRect a, MoTechRect b) {
    const bool placed = a.x == b.x && a.y == b.y;
    const bool sized = a.w == b.w && a.h == b.h;
    return placed && sized;
}

static bool same_color(MoTechExtractColor a, MoTechExtractColor b) {
    const bool tinted = a.r == b.r && a.g == b.g && a.b == b.b;
    return tinted && a.a == b.a;
}

/* Checks that two frames differ in their font and the case of their letters at most. */
static void same_layout(const MoTechExtractFrame *a, const MoTechExtractFrame *b) {
    Test_Check(same_rect(a->track, b->track) && same_rect(a->fill, b->fill), "the bar keeps its place and size");
    for (int i = 0; i < MOTECH_EXTRACT_WORDMARK_PARTS; ++i)
        Test_Check(same_rect(a->wordmark[i].dst, b->wordmark[i].dst), "the wordmark keeps its place");
    Test_Check(a->line_count == 4 && b->line_count == 4,
               "the row, the line under the bar, the label of the wordmark and the release, before and after");
    for (size_t i = 0; i < a->line_count; ++i) {
        const MoTechExtractLine *one = &a->lines[i], *two = &b->lines[i];
        Test_Check(one->x == two->x && one->baseline_y == two->baseline_y && one->size == two->size, "a line keeps its place");
        Test_Check(one->align == two->align && one->checked == two->checked && same_color(one->color, two->color),
                   "a line keeps its look");
    }
}

/* Checks that two pictures have the same rectangles, where a letter may differ in its width and place on the line. */
static void same_picture(const SysExtractPaint *a, const SysExtractPaint *b) {
    Test_Check(a->count == b->count, "as many rectangles");
    for (uint32_t i = 0; i < a->count; ++i) {
        const SysExtractQuad *one = &a->quad[i], *two = &b->quad[i];
        Test_Check(one->skin == two->skin && same_color(one->color, two->color), "of the same kind and color");
        const bool rows = fabsf(one->y - two->y) <= 1.0f && fabsf(one->h - two->h) <= 0.01f;
        const bool columns = one->x == two->x && one->w == two->w;
        Test_Check(rows, "in the same rows");
        Test_Check(columns || one->skin == SYS_EXTRACT_TEXT, "in the same columns");
    }
}

/* The font swap in place: the built in font and the menu font set one screen, from the font step past the pause. */
static void the_font_swaps_in_place(void) {
    enum { WIDE = CELL + 5, WIDE_W = 16 * (WIDE + 2), WIDE_H = 6 * (WIDE + 2) };
    static uint8_t narrow_rgba[ATLAS_W * ATLAS_H * 4], wide_rgba[WIDE_W * WIDE_H * 4];
    uint8_t narrow_widths[SYS_BOOT_FONT_COUNT], wide_widths[SYS_BOOT_FONT_COUNT];
    memset(narrow_rgba, 255, sizeof narrow_rgba);
    memset(wide_rgba, 255, sizeof wide_rgba);
    memset(narrow_widths, CELL - 3, sizeof narrow_widths);
    memset(wide_widths, WIDE, sizeof wide_widths);
    SysBootFont builtin, menu;
    Test_Check(sys_boot_font_init(&builtin, narrow_rgba, ATLAS_W, ATLAS_H, 1, narrow_widths, 0) &&
                   sys_boot_font_init(&menu, wide_rgba, WIDE_W, WIDE_H, 1, wide_widths, 2),
               "two fonts of other cells and widths");
    static const float sizes[][2] = {{640.0f, 480.0f}, {1280.0f, 720.0f}, {1920.0f, 1080.0f}, {3440.0f, 1440.0f}};
    const MoTechExtractTheme theme = sys_extract_theme();
    const MoTechExtractProgress work = {
        .activity = MOTECH_EXTRACT_READING, .file = "a.z64", .done = 0u, .total = 1u, .fraction = 0.25f};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        const float w = sizes[s][0], h = sizes[s][1];
        static MoTechExtractScreen screen;
        static MoTechExtractFrame before, paused, after;
        static SysExtractPaint first, last;
        Test_Check(motech_extract_screen_init(&screen, 2u, (MoTechExtractSounds){silent, nullptr}, "1.1.0") == MOTECH_OK &&
                       motech_extract_screen_progress(&screen, &work) == MOTECH_OK,
                   "a screen at its font step");
        Test_Check(motech_extract_screen_add_rom(&screen, "NUS-NRWE-USA") == MOTECH_OK &&
                       motech_extract_screen_frame(&screen, w, h, &before) == MOTECH_OK,
                   "the row stands at the font step");
        Test_Check(motech_extract_screen_fonts_ready(&screen, &theme) == MOTECH_OK &&
                       motech_extract_screen_frame(&screen, w, h, &paused) == MOTECH_OK,
                   "the pause");
        Test_Check(motech_extract_screen_advance(&screen, MOTECH_EXTRACT_PAUSE_SECONDS) == MOTECH_OK &&
                       motech_extract_screen_frame(&screen, w, h, &after) == MOTECH_OK,
                   "the swap");
        Test_Check(before.font == MOTECH_EXTRACT_BUILTIN_FONT && paused.font == before.font &&
                       after.font == SYS_EXTRACT_MENU_FONT,
                   "the font changes after the pause");
        same_layout(&before, &paused);
        same_layout(&before, &after);
        sys_extract_paint(&before, &builtin, (uint32_t)w, (uint32_t)h, &first);
        sys_extract_paint(&after, &menu, (uint32_t)w, (uint32_t)h, &last);
        same_picture(&first, &last);
    }
}

/* The line of a frame that holds a text, whatever the case of its letters. */
static const MoTechExtractLine *line_of(const MoTechExtractFrame *frame, const char *text) {
    const MoTechExtractLine *found = nullptr;
    for (size_t i = 0; i < frame->line_count; ++i)
        if (strcmp(frame->lines[i].text, text) == 0) {
            Test_Check(!found, "a line stands once");
            found = &frame->lines[i];
        }
    Test_Check(found != nullptr, "the frame has the line");
    return found;
}

/* POWERED BY and the wordmark hang in the top right corner, the bar runs across the bottom edge with the small line centered
 * under it and the prompt stands in the middle, in every shape of window. A full list of ROMs draws every line of its frame. */
static void the_layout_hangs_on_the_edges(void) {
    static uint8_t rgba[ATLAS_W * ATLAS_H * 4];
    uint8_t widths[SYS_BOOT_FONT_COUNT];
    memset(rgba, 255, sizeof rgba);
    memset(widths, CELL, sizeof widths);
    SysBootFont font;
    Test_Check(sys_boot_font_init(&font, rgba, ATLAS_W, ATLAS_H, 1, widths, 0), "a font");
    static const float sizes[][2] = {{640.0f, 480.0f}, {1280.0f, 720.0f}, {3440.0f, 1440.0f}, {720.0f, 1280.0f}};
    static MoTechExtractScreen screen;
    const MoTechExtractTheme theme = sys_extract_theme();
    const MoTechExtractProgress work = {
        .activity = MOTECH_EXTRACT_READING, .file = "a.z64", .done = 0u, .total = 1u, .fraction = 0.5f};
    const MoTechExtractSummary summary = {.assets = 2u, .bytes = 1u, .seconds = 0.5};
    Test_Check(motech_extract_screen_init(&screen, MOTECH_EXTRACT_MAX_ROMS, (MoTechExtractSounds){silent, nullptr}, "1.1.0") == MOTECH_OK &&
                   motech_extract_screen_fonts_ready(&screen, &theme) == MOTECH_OK &&
                   motech_extract_screen_advance(&screen, MOTECH_EXTRACT_PAUSE_SECONDS) == MOTECH_OK &&
                   motech_extract_screen_progress(&screen, &work) == MOTECH_OK,
               "a screen at work");
    for (int i = 0; i < MOTECH_EXTRACT_MAX_ROMS; ++i)
        Test_Check(motech_extract_screen_add_rom(&screen, "NUS-NRWE-USA") == MOTECH_OK, "a full list");
    Test_Check(motech_extract_screen_complete(&screen, &summary) == MOTECH_OK, "a completed screen");
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        const float w = sizes[s][0], h = sizes[s][1];
        static MoTechExtractFrame frame;
        static SysExtractPaint paint;
        Test_Check(motech_extract_screen_frame(&screen, w, h, &frame) == MOTECH_OK, "its frame");
        Test_Check(frame.line_count == MOTECH_EXTRACT_MAX_LINES, "every line of the frame is taken");
        const MoTechExtractLine *label = line_of(&frame, "POWERED BY"), *prompt = line_of(&frame, "PRESS ANY BUTTON");
        const MoTechExtractLine *status = &frame.lines[MOTECH_EXTRACT_MAX_ROMS];
        const MoTechRect mark = frame.wordmark[0].dst;
        Test_Check(label->x > w * 0.5f && label->x < mark.x + mark.w && label->baseline_y < h * 0.25f && label->size < prompt->size * 0.5f,
                   "the small label stands left of the wordmark at the top right");
        const float left = frame.track.x, right = w - frame.track.x - frame.track.w;
        /* the screen's design surface is 1280 by 720, turned for a tall window, and the bar's margin is 40 of its pixels */
        const float scale = h > w ? fminf(w / 720.0f, h / 1280.0f) : fminf(w / 1280.0f, h / 720.0f);
        Test_Check(fabsf(left - right) < 0.01f * w && fabsf(left - 40.0f * scale) < 0.5f && frame.track.y > h * 0.8f,
                   "the bar spans the bottom edge");
        Test_Check(frame.fill.w == frame.track.w, "and is full");
        Test_Check(status->align == MOTECH_EXTRACT_ALIGN_CENTER && fabsf(status->x - w * 0.5f) < 0.5f &&
                       status->size < prompt->size * 0.5f &&
                       status->baseline_y > frame.track.y + frame.track.h && status->baseline_y < h,
                   "the small line is centered under the bar");
        Test_Check(prompt->align == MOTECH_EXTRACT_ALIGN_CENTER && fabsf(prompt->x - w * 0.5f) < 0.5f &&
                       fabsf(prompt->baseline_y - 0.35f * prompt->size - h * 0.5f) < 0.02f * h,
                   "the prompt stands in the middle");
        sys_extract_paint(&frame, &font, (uint32_t)w, (uint32_t)h, &paint);
        for (uint32_t i = 0; i < paint.count; ++i) {
            const SysExtractQuad *q = &paint.quad[i];
            Test_Check(q->x >= -0.5f && q->y >= -0.5f && q->x + q->w <= w + 0.5f && q->y + q->h <= h + 0.5f, "on the target");
        }
        size_t letters = 0;
        for (size_t i = 0; i < frame.line_count; ++i)
            for (const char *c = frame.lines[i].text; *c; ++c)
                letters += *c != ' ';
        size_t drawn = 0;
        for (uint32_t i = 0; i < paint.count; ++i)
            drawn += paint.quad[i].skin == SYS_EXTRACT_TEXT;
        Test_Check(drawn >= letters, "every line of the frame is drawn, the last one too");
    }
}

/* The left and right end of the rectangles of one skin and color in a picture, between two rows of pixels. */
typedef struct {
    float left, right;
    int count;
} Ends;

static Ends ends_of(const SysExtractPaint *paint, SysExtractSkin skin, float top, float bottom) {
    Ends ends = {.left = INFINITY, .right = -INFINITY};
    for (uint32_t i = 0; i < paint->count; ++i) {
        const SysExtractQuad *q = &paint->quad[i];
        if (q->skin != skin || q->y + q->h * 0.5f < top || q->y + q->h * 0.5f > bottom)
            continue;
        ends.left = fminf(ends.left, q->x);
        ends.right = fmaxf(ends.right, q->x + q->w);
        ++ends.count;
    }
    return ends;
}

/* POWERED BY ends at its place beside the wordmark and a finished row ends on a check mark, in a narrow font as in a wide one. */
static void labels_and_checks_stand_in_every_font(void) {
    static uint8_t rgba[ATLAS_W * ATLAS_H * 4];
    memset(rgba, 255, sizeof rgba);
    static const uint8_t cells[] = {CELL - 5, CELL};
    static MoTechExtractScreen screen;
    const MoTechExtractTheme theme = sys_extract_theme();
    const MoTechExtractSummary summary = {.assets = 2u, .bytes = 1u, .seconds = 0.5};
    Test_Check(motech_extract_screen_init(&screen, 2u, (MoTechExtractSounds){silent, nullptr}, "1.1.0") == MOTECH_OK &&
                   motech_extract_screen_fonts_ready(&screen, &theme) == MOTECH_OK &&
                   motech_extract_screen_advance(&screen, MOTECH_EXTRACT_PAUSE_SECONDS) == MOTECH_OK &&
                   motech_extract_screen_add_rom(&screen, "NUS-NRWE-USA") == MOTECH_OK &&
                   motech_extract_screen_add_rom(&screen, "NUS-NTUP-EUR") == MOTECH_OK,
               "a screen on its second ROM");
    static MoTechExtractFrame work, done;
    Test_Check(motech_extract_screen_frame(&screen, 1280.0f, 720.0f, &work) == MOTECH_OK &&
                   motech_extract_screen_complete(&screen, &summary) == MOTECH_OK &&
                   motech_extract_screen_frame(&screen, 1280.0f, 720.0f, &done) == MOTECH_OK,
               "its frame at work and its last one");
    for (size_t f = 0; f < sizeof cells; ++f) {
        uint8_t widths[SYS_BOOT_FONT_COUNT];
        memset(widths, cells[f], sizeof widths);
        SysBootFont font;
        static SysExtractPaint paint;
        Test_Check(sys_boot_font_init(&font, rgba, ATLAS_W, ATLAS_H, 1, widths, 1), "a font");
        sys_extract_paint(&work, &font, 1280, 720, &paint);
        const MoTechExtractLine *label = line_of(&work, "POWERED BY");
        const Ends powered = ends_of(&paint, SYS_EXTRACT_TEXT, label->baseline_y - label->size, label->baseline_y);
        Test_Check(powered.count == 14 && fabsf(powered.right - label->x) <= 1.0f,
                   "the 5 letters of the release and the 9 of POWERED BY share a baseline, and POWERED BY ends at its place");
        const MoTechExtractLine *release = line_of(&work, "1.1.0");
        Test_Check(release->align == MOTECH_EXTRACT_ALIGN_LEFT && fabsf(powered.left - release->x) <= 1.0f,
                   "the release starts at the top left");
        Test_Check(ends_of(&paint, SYS_EXTRACT_CHECK, 0.0f, 720.0f).count == 1, "one row is finished");

        sys_extract_paint(&done, &font, 1280, 720, &paint);
        Test_Check(ends_of(&paint, SYS_EXTRACT_CHECK, 0.0f, 720.0f).count == 2, "both rows are finished");
        for (size_t i = 0; i < 2u; ++i) {
            const MoTechExtractLine *row = &done.lines[i];
            const float top = row->baseline_y - row->size, bottom = row->baseline_y;
            const Ends text = ends_of(&paint, SYS_EXTRACT_TEXT, top, bottom);
            const Ends check = ends_of(&paint, SYS_EXTRACT_CHECK, top, bottom);
            Test_Check(row->checked && check.count == 1 && text.count > 0, "a row and its check mark");
            Test_Check(check.left < text.right + row->size * 0.3f && check.right > text.right + row->size * 0.5f,
                       "the check mark follows the text");
            Test_Check(text.left + check.right < 1280.0f + row->size * 0.4f && text.left + check.right > 1280.0f,
                       "both are centered as one piece");
        }
        rectangles_fit(&paint);
    }

    /* The picture of the check mark is a shape on a clear ground, and one clear pixel where no row is finished. */
    uint32_t wide = 0, high = 0;
    sys_extract_check_size(&done, &wide, &high);
    static uint8_t mark[SYS_EXTRACT_CHECK_MAX * SYS_EXTRACT_CHECK_MAX * 4];
    Test_Check(wide > 20 && wide <= SYS_EXTRACT_CHECK_MAX && high > 20 && high <= SYS_EXTRACT_CHECK_MAX, "the mark has a size");
    sys_extract_check_draw(mark, wide, high);
    size_t inked = 0;
    for (size_t i = 0; i < (size_t)wide * high; ++i)
        inked += mark[4 * i + 3] > 200;
    Test_Check(inked > (size_t)wide * high / 20 && inked < (size_t)wide * high / 2 && mark[3] == 0, "a shape on a clear ground");
    static MoTechExtractFrame huge;
    Test_Check(motech_extract_screen_frame(&screen, 16000.0f, 9000.0f, &huge) == MOTECH_OK, "a huge target");
    sys_extract_check_size(&huge, &wide, &high);
    Test_Check(wide <= SYS_EXTRACT_CHECK_MAX && high <= SYS_EXTRACT_CHECK_MAX, "the picture stays in its bounds");
    Test_Check(motech_extract_screen_press(&screen) == MOTECH_EXTRACT_PRESS_CONTINUE &&
                   motech_extract_screen_frame(&screen, 1280.0f, 720.0f, &done) == MOTECH_OK,
               "a dismissed screen");
    sys_extract_check_size(&done, &wide, &high);
    Test_Check(wide == 1u && high == 1u, "no check mark, one pixel");
}

int main(void) {
    the_layout_hangs_on_the_edges();
    labels_and_checks_stand_in_every_font();
    steps_read_back();
    frames_become_rectangles();
    the_font_swaps_in_place();
    return 0;
}
