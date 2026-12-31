/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Fake displays from 4:3 to 48:9, tall phone screens and windows up to 100000 pixels wide, against fake device limits,
 * with no window and no GPU: the render target stays inside the limit and its own aspect, the present fills the window,
 * the HUD keeps square pixels and stays whole, and the cull angle never turns over. */
#include "CAMERA/CAMERA_LENS.H"
#include "COMMON/HUD_FIT.H"
#include "PORT/HUD_COUNTER.H"
#include "sys/sys_video_policy.h"

#include <math.h>
#include <stdio.h>

#include "test_check.h"
#include "qcommon/com_format.h"

typedef struct {
    const char *name;
    uint32_t width, height;
} Display;

static const Display displays[] = {
    {"4:3", 640, 480},
    {"16:9", 1920, 1080},
    {"21:9", 2560, 1080},
    {"32:9", 5120, 1440},
    {"48:9", 5760, 1080},
    {"9:16", 1080, 1920},
    {"9:20", 1080, 2400},
    {"8K", 7680, 4320},
    {"100000 16:9", 100000, 56250},
    {"100000 32:9", 100000, 28125},
    {"100000 48:9", 100000, 18750},
    {"100000x2160", 100000, 2160},
    {"100000 square", 100000, 100000},
    {"100000 tall", 56250, 100000},
};

/* 0 is a device that names no limit, the rest are real image limits. */
static const uint32_t edges[] = {0, 4096, 8192, 16384, 32768};

/**
 * Fails the run when a rule does not hold for a fake display.
 *
 * @param condition The rule.
 * @param display The fake display.
 * @param edge The device limit, 0 for none.
 * @param what The rule in words.
 */
static void check(bool condition, const Display *display, uint32_t edge, const char *what) {
    char message[200];
    Com_Text(message, sizeof message, "%s with a %u pixel limit: %s", display->name, edge, what);
    Test_Check(condition, message);
}

/**
 * Cuts a size to what a device with this edge takes.
 *
 * @param width Width asked for.
 * @param height Height asked for.
 * @param edge The device limit, 0 for none.
 * @param out_w Receives the width.
 * @param out_h Receives the height.
 * @return True when cut.
 */
static bool cut_to(uint32_t width, uint32_t height, uint32_t edge, uint32_t *out_w, uint32_t *out_h) {
    MoTechViewportSize cut;
    if (motech_viewport_clamp((MoTechViewportSize){width, height}, Sys_TargetLimit(edge), &cut) != MOTECH_OK)
        return false;
    *out_w = cut.width;
    *out_h = cut.height;
    return true;
}

/**
 * Checks the render target of a fake display and its present into the window.
 *
 * @param display The fake display.
 * @param edge The device limit, 0 for none.
 * @param multiply How many times the window's size the picture is drawn at.
 */
static void target_fits_the_device_and_fills_the_window(const Display *display, uint32_t edge, uint32_t multiply) {
    const uint32_t w = display->width * multiply, h = display->height * multiply;
    uint32_t tw = 0, th = 0, again_w = 0, again_h = 0;
    check(cut_to(w, h, edge, &tw, &th), display, edge, "the size is cut");
    check(tw >= 1 && th >= 1 && (!edge || (tw <= edge && th <= edge)), display, edge, "no side passes the limit");
    check((uint64_t)tw * th * 4u <= INT32_MAX, display, edge, "the bytes stay inside 32 bits");
    check(cut_to(tw, th, edge, &again_w, &again_h) && again_w == tw && again_h == th, display, edge,
          "a second cut changes nothing");
    check(fabs((double)tw * h - (double)th * w) <= (double)w + h, display, edge, "the aspect holds to one pixel");
    const bool cut = tw != w || th != h;
    const bool limited = (edge && (w > edge || h > edge)) || (uint64_t)w * h > SYS_TARGET_PIXELS_MAX;
    check(cut == limited, display, edge, "only a size past a limit is cut");
    if (cut && edge && (uint64_t)w * h <= SYS_TARGET_PIXELS_MAX)
        check(tw == edge || th == edge, display, edge, "the cut size is the largest the device makes");
    Sys_PresentRect fit;
    check(Sys_PresentFit(tw, th, display->width, display->height, &fit), display, edge, "the target presents");
    check(fit.x == 0 && fit.y == 0 && fit.width == display->width && fit.height == display->height, display, edge,
          "the scaled up picture fills the window");
}

/**
 * Checks that the HUD keeps square pixels and stays inside the target.
 *
 * @param display The fake display.
 * @param reference_width Width of the HUD reference viewport.
 * @param reference_height Height of the HUD reference viewport.
 */
static void hud_stays_whole_and_square(const Display *display, int reference_width, int reference_height) {
    uint32_t tw = 0, th = 0;
    check(cut_to(display->width, display->height, 16384, &tw, &th), display, 16384, "the HUD target");
    const HudFitFrame whole = {0.0f, 0.0f, (float)tw, (float)th};
    float sx = 0.0f, sy = 0.0f;
    Hud_FitScale(&whole, reference_width, reference_height, &sx, &sy);
    const float unit = Hud_FitUnit(sx, sy, reference_width, reference_height);
    const HudCounterView view = {0.0f, 0.0f, (float)reference_width, (float)reference_height, (float)reference_width,
                                 (float)reference_height, Hud_FitSquareWidth(sx, unit)};
    const float scale = Hud_CounterScale(&view);
    const float across = scale * view.square * sx, down = scale * unit;
    check(fabsf(across - down) <= down * 1e-4f, display, 16384, "a HUD pixel is square");
    check(HUD_COUNTER_GRID_W * across <= (float)tw * 1.001f, display, 16384, "the counter grid fits across");
    check(HUD_COUNTER_GRID_H * down <= (float)th * 1.001f, display, 16384, "the counter grid fits down");
    /* One view, and the two rows of a split screen: the art stands on the first rows of its own panel, about its middle
     * or on its last rows. */
    for (int panels = 1; panels <= 2; ++panels) {
        const float rows = (float)reference_height / (float)panels;
        const float pad = Hud_FitPad(rows, sy, unit, HUD_FIT_ROW_CENTRE);
        check(pad >= 0.0f && fabsf(2.0f * pad + rows * unit - rows * sy) <= (float)th * 1e-4f, display, 16384,
              "the panel art is centred in its own rows");
        check(Hud_FitPad(rows, sy, unit, HUD_FIT_ROW_TOP) == 0.0f, display, 16384, "top art starts on the first row");
        check(fabsf(Hud_FitPad(rows, sy, unit, HUD_FIT_ROW_BOTTOM) + rows * unit - rows * sy) <= (float)th * 1e-4f,
              display, 16384, "bottom art ends on the last row");
    }
    if ((uint64_t)tw * 3u >= (uint64_t)th * 4u)
        check(fabsf(unit - sy) <= sy * 1e-5f, display, 16384, "a wide screen lays the HUD out as before");
}

/**
 * Checks that the cull pyramid of a view as wide as the display stays under a right angle.
 *
 * @param display The fake display.
 */
static void cull_angle_never_turns_over(const Display *display) {
    const float aspect = (float)display->width / (float)display->height;
    const float angle = Camera_CullHalfAngle(75.0f * aspect * 0.00872664712f);
    check(angle > 0.0f && cosf(angle) > 0.0f && sinf(angle) > 0.0f, display, 0, "the cull pyramid stays right way out");
}

/**
 * Checks the present into a swapchain the surface made narrower than its window.
 */
static void a_narrow_swapchain_keeps_the_picture_whole(void) {
    Sys_PresentRect r;
    Test_Check(Sys_PresentInto(32768, 3538, 20000, 2160, 16384, 2160, &r) && r.x == 0 && r.y == 0 && r.width == 16384 &&
                   r.height == 2160,
               "a picture of the window's shape fills a narrow swapchain");
    Test_Check(Sys_PresentInto(640, 480, 20000, 2160, 16384, 2160, &r) && r.height == 2160 && r.width == 2360 &&
                   r.x == 7012,
               "bars are measured on the window and mapped into the swapchain");
    Test_Check(Sys_PresentInto(640, 480, 1920, 1080, 1920, 1080, &r) && r.x == 240 && r.width == 1440,
               "a swapchain of the window's size is the plain fit");
    Test_Check(!Sys_PresentInto(640, 480, 1920, 1080, 0, 1080, &r), "no empty swapchain");
}

/**
 * Checks which device's limit is taken when several answer.
 */
static void the_picked_device_names_the_limit(void) {
    const Sys_DeviceEdge both[] = {{SYS_DEVICE_CPU, 8192}, {SYS_DEVICE_DISCRETE, 32768}, {SYS_DEVICE_DISCRETE, 16384},
                                   {SYS_DEVICE_INTEGRATED, 4096}};
    Test_Check(Sys_PickedDeviceEdge(both, 4) == 16384, "the smallest edge of the best kind of device");
    Test_Check(Sys_PickedDeviceEdge(both, 1) == 8192, "a lone software device names its own edge");
    Test_Check(Sys_PickedDeviceEdge(both, 0) == 0 && Sys_PickedDeviceEdge(NULL, 4) == 0, "no device names no edge");
}

/**
 * Runs every rule over every fake display.
 *
 * @return 0 when all hold.
 */
int main(void) {
    uint32_t w = 0, h = 0;
    for (size_t d = 0; d < sizeof displays / sizeof displays[0]; ++d) {
        for (size_t e = 0; e < sizeof edges / sizeof edges[0]; ++e) {
            target_fits_the_device_and_fills_the_window(&displays[d], edges[e], 1);
            target_fits_the_device_and_fills_the_window(&displays[d], edges[e], 2);
        }
        hud_stays_whole_and_square(&displays[d], 320, 240);
        hud_stays_whole_and_square(&displays[d], 284, 222);
        cull_angle_never_turns_over(&displays[d]);
    }
    Test_Check(Camera_CullHalfAngle(0.87f) == 0.87f, "a 4:3 view culls as the cartridge does");
    Test_Check(!cut_to(0, 1080, 16384, &w, &h) && !cut_to(1920, 0, 16384, &w, &h), "no empty size");
    Test_Check(cut_to(UINT32_MAX, UINT32_MAX, 0, &w, &h) && (uint64_t)w * h <= SYS_TARGET_PIXELS_MAX,
               "the largest size still fits");
    Test_Check(cut_to(UINT32_MAX, 1, 0, &w, &h) && h == 1 && w <= SYS_TARGET_PIXELS_MAX,
               "a one row size still fits");
    the_picked_device_names_the_limit();
    a_narrow_swapchain_keeps_the_picture_whole();
    puts("sys_fake_display ok");
    return 0;
}
