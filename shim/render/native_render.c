/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_render.h"
#include "native_report.h"
#include <pthread.h>
#include <string.h>

static pthread_mutex_t g_native_render_lock = PTHREAD_MUTEX_INITIALIZER;
static N64cNativeOverlay g_pending_overlays[N64C_NATIVE_MAX_OVERLAYS];
static size_t g_pending_count;
static R_RenderStats g_last_stats;
static bool g_has_stats;
static N64cReportCause g_overlay_full, g_overlay_no_reference;

void n64c_native_render_reset(void) {
    pthread_mutex_lock(&g_native_render_lock);
    g_pending_count = 0;
    memset(g_pending_overlays, 0, sizeof(g_pending_overlays));
    g_last_stats = (R_RenderStats){0};
    g_has_stats = false;
    pthread_mutex_unlock(&g_native_render_lock);
}

void n64c_native_render_submit_color_rect(uint8_t r, uint8_t g, uint8_t b, uint8_t a, int32_t left,
                                          int32_t top, int32_t right, int32_t bottom,
                                          int32_t ref_width, int32_t ref_height) {
    if (ref_width <= 0 || ref_height <= 0) {
        n64c_report_cause(&g_overlay_no_reference,
                          "overlay refused: its reference size is not positive, so the surface it is laid out on is unknown");
        return;
    }
    if (a == 0 || right <= left || bottom <= top)
        return; /* nothing to draw: not an error */
    pthread_mutex_lock(&g_native_render_lock);
    const bool room = g_pending_count < N64C_NATIVE_MAX_OVERLAYS;
    if (room)
        g_pending_overlays[g_pending_count++] = (N64cNativeOverlay){.r = r,
                                                                    .g = g,
                                                                    .b = b,
                                                                    .a = a,
                                                                    .left = left,
                                                                    .top = top,
                                                                    .right = right,
                                                                    .bottom = bottom,
                                                                    .ref_width = ref_width,
                                                                    .ref_height = ref_height};
    pthread_mutex_unlock(&g_native_render_lock);
    if (!room)
        n64c_report_cause(&g_overlay_full, "overlay dropped: the frame's overlay queue is full");
}

void n64c_native_render_submit_transition_overlay(uint8_t r, uint8_t g, uint8_t b, uint8_t a,
                                                  int32_t ref_width, int32_t ref_height) {
    n64c_native_render_submit_color_rect(r, g, b, a, 0, 0, ref_width, ref_height, ref_width, ref_height);
}

unsigned long n64c_native_render_dropped_count(void) { return n64c_report_count(&g_overlay_full); }

unsigned long n64c_native_render_refused_count(void) { return n64c_report_count(&g_overlay_no_reference); }

bool n64c_native_render_has_pending(void) {
    pthread_mutex_lock(&g_native_render_lock);
    const bool pending = g_pending_count > 0;
    pthread_mutex_unlock(&g_native_render_lock);
    return pending;
}

size_t n64c_native_render_pending_count(void) {
    pthread_mutex_lock(&g_native_render_lock);
    const size_t count = g_pending_count;
    pthread_mutex_unlock(&g_native_render_lock);
    return count;
}

bool n64c_native_render_build_overlay_list(const N64cNativeOverlay *overlays, size_t overlay_count,
                                           uint32_t viewport_width, uint32_t viewport_height,
                                           N64cNativeRenderScratch *scratch,
                                           R_CommandList *out_list, R_RenderStats *out_stats) {
    if (!overlays || !overlay_count || overlay_count > N64C_NATIVE_MAX_OVERLAYS ||
        !viewport_width || !viewport_height || viewport_width > R_MAX_TEXTURE_SIZE ||
        viewport_height > R_MAX_TEXTURE_SIZE || !scratch || !out_list)
        return false;

    const R_UIBuffers buffers = {.vertices = scratch->vertices,
                                 .vertex_capacity = N64C_NATIVE_MAX_VERTICES,
                                 .indices = scratch->indices,
                                 .index_capacity = N64C_NATIVE_MAX_INDICES,
                                 .materials = scratch->materials,
                                 .material_capacity = N64C_NATIVE_MAX_MATERIALS,
                                 .batches = scratch->batches,
                                 .batch_capacity = N64C_NATIVE_MAX_BATCHES};
    R_UIBuilder builder;
    if (!R_UIBegin(&builder, &buffers, NULL, 0, (float)viewport_width, (float)viewport_height))
        return false;

    const R_UIRect unit_src = {.x = 0.0f, .y = 0.0f, .width = 1.0f, .height = 1.0f};
    size_t added = 0;
    for (size_t i = 0; i < overlay_count; ++i) {
        const N64cNativeOverlay *ov = &overlays[i];
        if (ov->a == 0 || ov->right <= ov->left || ov->bottom <= ov->top || ov->ref_width <= 0 ||
            ov->ref_height <= 0)
            continue;
        const float sx = (float)viewport_width / (float)ov->ref_width;
        const float sy = (float)viewport_height / (float)ov->ref_height;
        const R_UIRect dst = {.x = (float)ov->left * sx,
                              .y = (float)ov->top * sy,
                              .width = (float)(ov->right - ov->left) * sx,
                              .height = (float)(ov->bottom - ov->top) * sy};
        const R_UIPaint paint = {.rgba = {(float)ov->r / 255.0f, (float)ov->g / 255.0f,
                                          (float)ov->b / 255.0f, (float)ov->a / 255.0f},
                                 .wrap_u = R_WRAP_CLAMP,
                                 .wrap_v = R_WRAP_CLAMP,
                                 .filter = R_FILTER_NEAREST,
                                 .alpha_mode = R_ALPHA_BLEND,
                                 .alpha_cutoff = 0.0f};
        if (!R_UIAddQuad(&builder, R_TEXTURE_NONE, dst, unit_src, &paint))
            return false;
        added++;
    }
    if (!added)
        return false;

    R_Mesh mesh;
    if (!R_UIFinish(&builder, &mesh))
        return false;

    scratch->draw_states[0] = (R_DrawState){.depth_test = false,
                                            .depth_write = false,
                                            .cull_mode = R_CULL_NONE,
                                            .blend_mode = R_BLEND_ALPHA,
                                            .alpha_compare = R_ALPHA_COMPARE_NONE,
                                            .alpha_cutoff = 0.0f,
                                            .sampler = {.wrap_u = R_WRAP_CLAMP,
                                                        .wrap_v = R_WRAP_CLAMP,
                                                        .filter = R_FILTER_NEAREST}};

    const float clear_zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    R_Begin(out_list, clear_zero);
    R_Pass pass;
    R_PassInit(&pass);
    pass.viewport = (R_Viewport){.x = 0.0f,
                                 .y = 0.0f,
                                 .width = (float)viewport_width,
                                 .height = (float)viewport_height,
                                 .min_depth = 0.0f,
                                 .max_depth = 1.0f,
                                 .enabled = true};
    pass.scissor = (R_Scissor){.x = 0,
                               .y = 0,
                               .width = viewport_width,
                               .height = viewport_height,
                               .enabled = true};
    pass.clear_flags = R_CLEAR_NONE;
    pass.mesh = mesh;
    pass.has_mesh = true;
    pass.draw_states = scratch->draw_states;
    pass.draw_state_count = 1;
    out_list->retired_gbi_commands = 0;

    if (!R_SubmitPass(out_list, &pass) || !R_Validate(out_list))
        return false;
    if (out_stats)
        R_ComputeStats(out_list, out_stats);
    return true;
}

bool n64c_native_render_consume_command_list(uint32_t viewport_width, uint32_t viewport_height,
                                             N64cNativeRenderScratch *scratch,
                                             R_CommandList *out_list, R_RenderStats *out_stats) {
    N64cNativeOverlay local[N64C_NATIVE_MAX_OVERLAYS];
    size_t count = 0;
    pthread_mutex_lock(&g_native_render_lock);
    count = g_pending_count;
    if (count > 0) {
        memcpy(local, g_pending_overlays, count * sizeof(local[0]));
        g_pending_count = 0;
    }
    pthread_mutex_unlock(&g_native_render_lock);
    if (!count)
        return false;
    R_RenderStats stats = {0};
    if (!n64c_native_render_build_overlay_list(local, count, viewport_width, viewport_height,
                                               scratch, out_list, &stats))
        return false;
    n64c_native_render_record_stats(&stats);
    if (out_stats)
        *out_stats = stats;
    return true;
}

void n64c_native_render_record_stats(const R_RenderStats *stats) {
    if (!stats)
        return;
    pthread_mutex_lock(&g_native_render_lock);
    g_last_stats = *stats;
    g_has_stats = true;
    pthread_mutex_unlock(&g_native_render_lock);
}

bool n64c_native_render_last_stats(R_RenderStats *out_stats) {
    if (!out_stats)
        return false;
    pthread_mutex_lock(&g_native_render_lock);
    const bool ok = g_has_stats;
    if (ok)
        *out_stats = g_last_stats;
    pthread_mutex_unlock(&g_native_render_lock);
    return ok;
}
