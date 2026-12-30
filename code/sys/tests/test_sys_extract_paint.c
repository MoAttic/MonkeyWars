/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The opening extraction screen as this game draws it: the step texts an import reports read back, and the frame of the
 * screen turns into white and grey rectangles on a black target, which a press leaves black. */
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
    Test_Check(motech_extract_screen_init(&screen, 1u, (MoTechExtractSounds){silent, nullptr}) == MOTECH_OK &&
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
    sys_extract_wordmark_size(&frame, &wide, &high);
    uint8_t *mark = calloc((size_t)wide * high, 4);
    Test_Check(mark && wide > 100 && high > 20, "the wordmark has a size");
    sys_extract_wordmark_draw(mark, wide, high);
    size_t inked = 0;
    for (size_t i = 0; i < (size_t)wide * high; ++i)
        inked += mark[4 * i + 3] > 200;
    Test_Check(inked > (size_t)wide * high / 20 && inked < (size_t)wide * high * 3 / 4 && mark[3] == 0,
               "letters on a clear ground");
    free(mark);

    Test_Check(motech_extract_screen_press(&screen) &&
                   motech_extract_screen_frame(&screen, 1280.0f, 720.0f, &frame) == MOTECH_OK,
               "a press dismisses it");
    sys_extract_paint(&frame, &font, 1280, 720, &paint);
    Test_Check(paint.count == 1u && paint.quad[0].color.a == 1.0f, "only the black is left, at once");
}

int main(void) {
    steps_read_back();
    frames_become_rectangles();
    return 0;
}
