/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The show of the picture (sys/sys_video_show.h) on the software device of MoTech: 4:3 and
 * 16:9 pictures keep their shape between black bars, split views stay in their corners, one loan
 * serves every show of a texture, a texture given up outlives its loan, and the OLED Care filter
 * moves and dims the picture only when it is on.
 *
 * The device under test is watched: each command of a loan is written down, and each show gets a
 * capture of the output.
 */
#include "sys/sys_video_show.h"

#include "motech/status.h"
#include "motech_crt.h"
#include "sys/sys_local.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

enum { OUTPUT_MOST = 320 * 320, NOTES = 32, SIDE_MOST = 96 };
static constexpr uint32_t BLACK = 0xff000000u;

static MoTechGpuSoft *soft;
static MoTechGpuApi watched;
static uint32_t shot[OUTPUT_MOST];
static int32_t output_w, output_h;
static MoTechGpuShow last_show;
static bool refuse_show;
/* What happened, in order: B for a loan, D for its end, F for a freed texture. */
static char notes[NOTES + 1];
static const void *freed;

static uint64_t now_ns;
uint64_t fake_now(void) __asm__("__wrap_Sys_Nanoseconds");
/**
 * Stands in for the clock.
 *
 * @return The time of the test.
 */
uint64_t fake_now(void) {
    return now_ns;
}

/**
 * Writes down what happened.
 *
 * @param what Its letter.
 */
static void note(char what) {
    const size_t used = strlen(notes);
    Test_Check(used < NOTES, "the notes have room");
    notes[used] = what;
    notes[used + 1] = '\0';
}

/**
 * Checks what happened since the last check.
 *
 * @param wanted The letters in order.
 * @param what The rule.
 */
static void happened(const char *wanted, const char *what) {
    if (strcmp(notes, wanted) != 0)
        (void)fprintf(stderr, "happened \"%s\", wanted \"%s\"\n", notes, wanted);
    Test_Check(!strcmp(notes, wanted), what);
    memset(notes, 0, sizeof notes);
}

/**
 * Notes the commands of a loan and runs them.
 *
 * @param self The device.
 * @param list The commands.
 * @return The status of the device.
 */
static int watched_replay(void *self, const MoTechGpuList *list) {
    for (size_t i = 0; i < list->command_count; ++i)
        note(list->commands[i].kind == MOTECH_GPU_BORROW_TARGET ? 'B' : 'D');
    return motech_gpu_soft_api(soft)->replay(self, list);
}

/**
 * Ends a capture, whose status the show returns too.
 *
 * @param user Unused.
 * @param status Unused.
 */
static void captured(void *user, int status) {
    (void)user;
    (void)status;
}

/**
 * Runs a show with a capture of the whole output.
 *
 * @param self The device.
 * @param show The show.
 * @return The status of the device.
 */
static int watched_show(void *self, const MoTechGpuShow *show) {
    if (refuse_show)
        return MOTECH_ERR_IO;
    last_show = *show;
    const MoTechGpuReadback capture = {.rect = {0, 0, output_w, output_h},
                                       .pixels = shot,
                                       .pixel_count = (size_t)output_w * (size_t)output_h,
                                       .done = captured};
    MoTechGpuShow shown = *show;
    shown.capture = &capture;
    return motech_gpu_soft_api(soft)->show(self, &shown);
}

/**
 * Notes a freed texture.
 *
 * @param texture The texture.
 */
static void free_texture(const SysShowTexture *texture) {
    note('F');
    freed = texture->object;
}

/**
 * Sets the size of the output.
 *
 * @param width Its width.
 * @param height Its height.
 */
static void set_output(int32_t width, int32_t height) {
    Test_Check((size_t)width * (size_t)height <= OUTPUT_MOST, "the output fits the test");
    output_w = width;
    output_h = height;
    Test_Check(motech_gpu_soft_set_output(soft, width, height) == MOTECH_OK,
               "the output has a size");
}

/**
 * Opens the show over a watched software device.
 */
static void begin(void) {
    soft = motech_gpu_soft_create();
    Test_Check(soft != nullptr, "the software device is made");
    watched = *motech_gpu_soft_api(soft);
    watched.replay = watched_replay;
    watched.show = watched_show;
    memset(notes, 0, sizeof notes);
    freed = nullptr;
    refuse_show = false;
    now_ns = 0;
    Test_Check(Sys_SetOledCare(SYS_OLED_CARE_OFF), "the filter is off");
    Sys_SetCrt(false);
    Sys_SetWorldSmooth(false);
    Test_Check(Sys_ShowOpen(&watched, free_texture), "the show opens");
}

/**
 * Closes the show and its device.
 */
static void end(void) {
    Sys_ShowClose();
    motech_gpu_soft_destroy(soft);
    Test_Check(Sys_ShowEdge() == 0, "nothing is open");
}

/**
 * Paints four views, each of one color.
 *
 * @param pixels Receives the pixels.
 * @param width Width.
 * @param height Height.
 * @return The texture of them.
 */
static SysShowTexture four_views(uint32_t *pixels, uint32_t width, uint32_t height) {
    static const uint32_t views[4] = {0xff0000ffu, 0xff00ff00u, 0xffff0000u, 0xff20c0e0u};
    for (uint32_t y = 0; y < height; ++y)
        for (uint32_t x = 0; x < width; ++x)
            pixels[y * width + x] = views[(y >= height / 2 ? 2u : 0u) + (x >= width / 2 ? 1u : 0u)];
    return (SysShowTexture){.object = pixels, .width = width, .height = height};
}

/**
 * Reads a pixel of the output.
 *
 * @param x Column.
 * @param y Row.
 * @return The pixel.
 */
static uint32_t at(int32_t x, int32_t y) {
    return shot[(size_t)y * (size_t)output_w + (size_t)x];
}

/**
 * Checks every pixel of the output against a picture at its place with black around it.
 *
 * @param texture The picture.
 * @param place Its place.
 * @param what The rule.
 */
static void whole_between_bars(const SysShowTexture *texture, Sys_PresentRect place,
                               const char *what) {
    const uint32_t *pixels = texture->object;
    for (int32_t y = 0; y < output_h; ++y)
        for (int32_t x = 0; x < output_w; ++x) {
            const int64_t across = (int64_t)x - place.x, down = (int64_t)y - place.y;
            uint32_t wanted = BLACK;
            if (across >= 0 && down >= 0 && across < place.width && down < place.height)
                wanted = pixels[(2u * (uint64_t)down + 1u) * texture->height / (2u * place.height) *
                                    texture->width +
                                (2u * (uint64_t)across + 1u) * texture->width / (2u * place.width)];
            if (at(x, y) != wanted)
                (void)fprintf(stderr, "pixel %d,%d is %08x, wanted %08x\n", x, y, at(x, y), wanted);
            Test_Check(at(x, y) == wanted, what);
        }
}

/**
 * 4:3 and 16:9 pictures in windows of every shape.
 */
static void the_shape_is_kept(void) {
    static uint32_t pixels[SIDE_MOST * SIDE_MOST];
    static const struct {
        uint32_t width, height;
        int32_t out_w, out_h;
        Sys_PresentRect place;
        const char *what;
    } cases[] = {
        {64, 48, 320, 180, {40, 0, 240, 180}, "4:3 on a 16:9 window has bars at the sides"},
        {96, 54, 320, 240, {0, 30, 320, 180}, "16:9 on a 4:3 window has bars above and below"},
        {64, 48, 256, 192, {0, 0, 256, 192}, "4:3 fills a 4:3 window"},
        {96, 54, 288, 162, {0, 0, 288, 162}, "16:9 fills a 16:9 window"},
        {64, 48, 64, 48, {0, 0, 64, 48}, "a picture of the window's size is copied as it is"},
        {64, 48, 90, 160, {0, 46, 90, 68}, "4:3 on a tall window has bars above and below"}};
    begin();
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        const SysShowTexture texture = four_views(pixels, cases[i].width, cases[i].height);
        set_output(cases[i].out_w, cases[i].out_h);
        Test_Check(Sys_Show(&texture, (uint32_t)output_w, (uint32_t)output_h), cases[i].what);
        whole_between_bars(&texture, cases[i].place, cases[i].what);
        Sys_ShowDrop(&texture);
    }
    end();
}

/**
 * When a texture is lent, given up and freed.
 */
static void one_loan_serves_every_show(void) {
    static uint32_t pixels[64 * 48], larger[96 * 54];
    begin();
    set_output(320, 180);
    const SysShowTexture first = four_views(pixels, 64, 48), second = four_views(larger, 96, 54);
    Test_Check(Sys_Show(&first, 320, 180) && Sys_Show(&first, 320, 180),
               "two shows of one texture");
    happened("B", "the texture is lent once");
    /* The next frame is drawn into the same texture, and the show reads it where it lies. */
    pixels[0] = 0xff123456u;
    Test_Check(Sys_Show(&first, 320, 180) && at(40, 0) == 0xff123456u,
               "a show reads the texture as it is then");
    happened("", "with no copy and no new loan");

    /* A new size: the game gives the old texture up on its render thread, and the next show ends
     * the loan. */
    Sys_ShowDrop(&first);
    happened("", "a lent texture stays while the device borrows it");
    Test_Check(Sys_Show(&second, 320, 180), "the new texture is shown");
    happened("DFB", "the loan ends before the texture is freed, and then the new one is lent");
    Test_Check(freed == pixels, "the old texture is the freed one");
    whole_between_bars(&second, (Sys_PresentRect){0, 0, 320, 180},
                       "the new texture fills the window");

    /* Two new sizes before one show: the one between was never lent. */
    static uint32_t between[16];
    Sys_ShowDrop(&second);
    Sys_ShowDrop(&(SysShowTexture){.object = between, .width = 4, .height = 4});
    happened("F", "a texture that is not lent is freed at once");
    Test_Check(freed == between, "and it is that one");
    Test_Check(Sys_Show(&first, 320, 180), "the show goes on");
    happened("DFB", "the lent one is freed by the next show");

    Sys_ShowDrop(&first);
    Sys_ShowClose();
    happened("DF", "a close ends the loan and frees the texture");
    motech_gpu_soft_destroy(soft);
}

/**
 * A scene of OpenGL has its lowest row first.
 */
static void rows_from_the_bottom(void) {
    static uint32_t pixels[64 * 48];
    begin();
    set_output(64, 48);
    SysShowTexture texture = four_views(pixels, 64, 48);
    texture.bottom_up = true;
    Test_Check(Sys_Show(&texture, 64, 48) && at(0, 0) == pixels[47 * 64] &&
                   at(63, 47) == pixels[63],
               "a scene of OpenGL is shown the right way up");
    end();
}

/**
 * The modes of the OLED Care filter.
 */
static void the_filter_moves_and_dims(void) {
    static uint32_t pixels[64 * 48];
    static uint32_t plain[OUTPUT_MOST];
    constexpr uint64_t STEP_NS = 30000000000ull;
    begin();
    set_output(320, 180);
    const SysShowTexture texture = four_views(pixels, 64, 48);
    now_ns = 5 * STEP_NS;
    Test_Check(Sys_Show(&texture, 320, 180) && last_show.dest.x == 40 && last_show.dest.y == 0 &&
                   last_show.brightness == 1.0f,
               "a filter that is off hands the show through");
    memcpy(plain, shot, sizeof plain);
    Test_Check(Sys_SetOledCare(SYS_OLED_CARE_GENTLE), "gentle is a mode");
    now_ns = 0;
    Test_Check(Sys_Show(&texture, 320, 180), "the filtered show");
    const MoTechGpuRect start = last_show.dest;
    Test_Check(last_show.brightness < 1.0f && last_show.brightness > 0.9f &&
                   at(160 - 60, 45) == 0xff0000f2u,
               "gentle dims the picture to 95 percent");
    Test_Check(start.width == 240 && start.height == 180 && (start.x != 40 || start.y != 0),
               "it moves and is not scaled");
    now_ns = STEP_NS;
    Test_Check(Sys_Show(&texture, 320, 180) &&
                   abs(last_show.dest.x - start.x) + abs(last_show.dest.y - start.y) == 1,
               "and goes one pixel on in each step");
    Test_Check(Sys_SetOledCare(SYS_OLED_CARE_STRONG) && Sys_Show(&texture, 320, 180) &&
                   last_show.brightness < 0.9f,
               "strong dims more");
    Test_Check(Sys_SetOledCare(SYS_OLED_CARE_OFF) && Sys_Show(&texture, 320, 180) &&
                   !memcmp(plain, shot, sizeof plain),
               "off again is the picture as it was");
    Test_Check(!Sys_SetOledCare((Sys_OledCare)3) && !Sys_SetOledCare((Sys_OledCare)-1) &&
                   sys_oled_care == SYS_OLED_CARE_OFF,
               "no other mode is taken");
    happened("B", "the filter needs no loan of its own");
    end();
}

/**
 * Checks the lines over a white picture as large as the output, each row against the rule of
 * MoTech.
 *
 * @param top First row of the picture, which may lie above the output.
 * @param rows Output rows of one line.
 * @param scale What the picture is dimmed by.
 * @param what The rule.
 */
static void lines_over_white(int32_t top, uint32_t rows, double scale, const char *what) {
    for (int32_t y = 0; y < output_h; ++y) {
        double wanted = 0.0;
        if (y >= top && y < top + output_h)
            wanted =
                255.0 * scale * pow(motech_crt_row_light((uint32_t)(y - top), rows, 35), 1.0 / 2.2);
        for (uint32_t channel = 0; channel < 3; ++channel)
            Test_Check(fabs((double)(at(output_w / 2, y) >> channel * 8u & 255u) - wanted) <= 2.0,
                       what);
    }
}

/**
 * The lines of the CRT filter, alone and with OLED Care below it.
 */
static void the_lines_of_a_television(void) {
    static uint32_t pixels[64 * 48], plain[OUTPUT_MOST];
    begin();
    set_output(64, 480);
    SysShowTexture texture = four_views(pixels, 8, 60);
    for (size_t i = 0; i < 8u * 60u; ++i)
        pixels[i] = 0xffffffffu;
    Test_Check(Sys_Show(&texture, 64, 480) && !last_show.overlay_count,
               "no lines while the filter is off");
    memcpy(plain, shot, sizeof plain);
    Sys_SetCrt(true);
    Test_Check(Sys_Show(&texture, 64, 480) && last_show.overlay_count == 1,
               "the lines are one run of the overlay");
    lines_over_white(0, motech_crt_rows(480, 240), 1.0, "each row keeps its share of the light");
    Test_Check(Sys_SetOledCare(SYS_OLED_CARE_GENTLE) && Sys_Show(&texture, 64, 480) &&
                   last_show.overlay_count == 1,
               "both filters at once");
    Test_Check(last_show.dest.y == -1 && last_show.brightness < 1.0f,
               "OLED Care moves and dims the picture with its lines");
    lines_over_white(last_show.dest.y, motech_crt_rows(480, 240), 0.95,
                     "the lines move with the picture");
    Test_Check(Sys_SetOledCare(SYS_OLED_CARE_OFF), "OLED Care turns off");
    Sys_SetCrt(false);
    Test_Check(Sys_Show(&texture, 64, 480) && !memcmp(plain, shot, sizeof plain),
               "off again is the picture as it was");
    end();
}

/**
 * Hard and smooth pixels.
 */
static void the_scale_filter_follows_the_setting(void) {
    static uint32_t pixels[64 * 48];
    begin();
    const SysShowTexture texture = four_views(pixels, 64, 48);
    set_output(320, 180);
    Test_Check(Sys_Show(&texture, 320, 180) && !last_show.linear, "hard pixels");
    Sys_SetWorldSmooth(true);
    Test_Check(Sys_Show(&texture, 320, 180) && last_show.linear, "a scaled picture is smoothed");
    set_output(64, 48);
    Test_Check(Sys_Show(&texture, 64, 48) && !last_show.linear,
               "a picture of the window's size is not");
    end();
}

/**
 * What a failed show says.
 */
static void refusals_reach_the_game(void) {
    static uint32_t pixels[64 * 48];
    char error[512];
    const SysShowTexture texture = four_views(pixels, 64, 48);
    Test_Check(!Sys_Show(&texture, 320, 180), "nothing is shown before a device is open");
    begin();
    set_output(320, 180);
    Test_Check(Sys_ShowEdge() >= 16384, "the software device takes every side a game has");
    Test_Check(!Sys_Show(&texture, 0, 180) && !Sys_Show(&texture, 320, 0),
               "a window without pixels");
    refuse_show = true;
    Test_Check(!Sys_Show(&texture, 320, 180), "a refused show is a failed present");
    Sys_GetLastError(error, sizeof error);
    Test_Check(strstr(error, "show the picture") != nullptr, "that says what failed");
    refuse_show = false;
    Test_Check(Sys_Show(&texture, 320, 180), "and the next one works");
    end();
}

/**
 * Runs every case.
 *
 * @return 0 when all hold.
 */
int main(void) {
    the_shape_is_kept();
    one_loan_serves_every_show();
    rows_from_the_bottom();
    the_filter_moves_and_dims();
    the_lines_of_a_television();
    the_scale_filter_follows_the_setting();
    refusals_reach_the_game();
    (void)puts("sys_video_show ok");
    return 0;
}
