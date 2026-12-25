/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef STRESS_PLATFORM_H
#define STRESS_PLATFORM_H
/* A windowless platform for the renderer plugin: the render target takes any size and every valid
 * list is accepted. Include it in one translation unit of a test. */
#include "renderer/r_plugin.h"
#include "test_check.h"

#include <stdlib.h>

static uint32_t stress_width, stress_height;

static bool stress_set_size(uint32_t width, uint32_t height) {
    stress_width = width;
    stress_height = height;
    return true;
}

static bool stress_target_size(uint32_t *width, uint32_t *height) {
    *width = stress_width;
    *height = stress_height;
    return true;
}

static bool stress_update(const R_Mesh *resources, size_t keep) {
    (void)resources;
    (void)keep;
    return true;
}

static bool stress_render(const R_CommandList *commands) {
    return R_Validate(commands);
}

static bool stress_present(void) {
    return true;
}

static bool stress_capture(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    (void)rgb;
    (void)width;
    (void)height;
    return false;
}

static void stress_free_capture(unsigned char *rgb) {
    free(rgb);
}

static void stress_bind(void) {
    static const R_HostSys sys = {.present = stress_present,
                                  .capture_to_memory = stress_capture,
                                  .free_capture = stress_free_capture,
                                  .render_target_size = stress_target_size,
                                  .update_resources = stress_update,
                                  .render = stress_render,
                                  .set_render_size = stress_set_size};
    Test_Check(R_PluginBind(&sys, false) == MOTECH_OK, "the windowless platform binds");
}

#endif
