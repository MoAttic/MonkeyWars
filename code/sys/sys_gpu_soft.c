/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The software device under sys_video.c: every picture is drawn on the processor (code/soft), with no graphics driver.
 *
 * A finished picture goes the one way of every device (sys_video_show.h), through the software device of MoTech and the filters
 * around it. That device computes only what a capture asks for. So the table that the filters wrap here (window_show) asks it for
 * the whole output, or copies the rows itself when the picture is shown as it is, and hands them to the surface of the window.
 *
 * It draws on as many threads as the process has cores. A container may hide that it has less than that, and more threads then
 * only cost. So the device measures a few pictures on one thread against all of them, now and then, and keeps the faster way.
 */
#include "qcommon/com_format.h"
#include "qcommon/com_note.h"
#include "soft/soft_pool.h"
#include "soft/soft_view.h"
#include "sys_gpu.h"
#include "sys_local.h"
#include "sys_noise_seed.h"
#include "sys_video_show.h"
#include "motech/profiler.h"
#include "motech/status.h"

#include <stdlib.h>
#include <string.h>

/* How many pictures one measure of the threads takes each way, and after how many it is made again. */
enum { MEASURED = 8, MEASURE_AGAIN = 1024 };

/** The measure of one thread against all of them. */
typedef struct Threads {
    uint32_t turn; /* the picture since the last measure began */
    uint64_t alone_ns, shared_ns;
    bool alone; /* one thread was faster */
} Threads;

static struct {
    SDL_Window *window;
    SoftPool *pool;
    SoftView *view; /* nullptr without a target */
    SoftImages images;
    MoTechGpuSoft *presenter;
    MoTechGpuApi shows; /* window_show around the presenter */
    uint32_t *output;   /* the pixels of the window, for a picture that is not shown as it is */
    size_t output_room;
    uint32_t cores;
    Threads threads;
    R_Pass *resolved;   /* the passes of a frame with their kept meshes resolved */
    size_t resolved_room;
    R_RenderStats last; /* of the last drawn frame */
    uint64_t frames;
    uint32_t width, height; /* of the target */
    unsigned char *copy;    /* the armed capture */
    bool copy_wanted;
    bool shown; /* window_show put the last picture into the window */
} held;

/**
 * Says whether a show puts the pixels of the picture into the window as they are.
 *
 * @param show The show, as the filters left it.
 * @return True when it does.
 */
static bool shows_plainly(const MoTechGpuShow *show) {
    const bool whole = show->source.x == 0 && show->source.y == 0 && show->source.width == (int32_t)held.width &&
                       show->source.height == (int32_t)held.height;
    const bool same = show->dest.width == show->source.width && show->dest.height == show->source.height;
    const bool alone = show->overlay_count == 0 && show->other_field == MOTECH_GPU_NO_NAME;
    return whole && same && alone && show->turns == 0 && show->brightness == 1.0f && show->target != MOTECH_GPU_NO_NAME;
}

/**
 * Copies pixels into the surface of the window, whose other pixels become black.
 *
 * @param pixels Rows from the top, 0xAABBGGRR.
 * @param width Width.
 * @param height Height.
 * @param x Where the left one goes.
 * @param y Where the top one goes.
 * @return True when the window has them.
 */
static bool put_pixels(uint32_t *pixels, int width, int height, int x, int y) {
    SDL_Surface *onto = SDL_GetWindowSurface(held.window);
    if (!onto)
        return Sys_VideoFail("get the surface of the window");
    SDL_Surface *from = SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_XBGR8888, pixels, width * (int)sizeof *pixels);
    if (!from)
        return Sys_VideoFail("lay a surface over the picture");
    const bool covers = x <= 0 && y <= 0 && x + width >= onto->w && y + height >= onto->h;
    const bool put = (covers || SDL_ClearSurface(onto, 0.0f, 0.0f, 0.0f, 1.0f)) &&
                     SDL_BlitSurface(from, NULL, onto, &(SDL_Rect){x, y, width, height});
    SDL_DestroySurface(from);
    return put || Sys_VideoFail("copy the picture into the window");
}

/** The show has the status of its capture too, so nothing waits for it. */
static void capture_done(void *user, int status) {
    (void)user;
    (void)status;
}

/**
 * Computes a show that scales, turns or filters the picture, and puts it into the window.
 *
 * @param show The show.
 * @return The status.
 */
static int show_computed(const MoTechGpuShow *show) {
    int width = 0, height = 0;
    if (!SDL_GetWindowSizeInPixels(held.window, &width, &height))
        return MOTECH_ERR_IO;
    const size_t count = (size_t)width * (size_t)height;
    if (count > held.output_room) {
        SDL_free(held.output);
        held.output = SDL_malloc(count * sizeof *held.output);
        held.output_room = held.output ? count : 0;
        if (!held.output)
            return MOTECH_ERR_NOMEM;
    }
    const MoTechGpuReadback whole = {.rect = {.width = width, .height = height}, .pixels = held.output, .pixel_count = count, .done = capture_done};
    MoTechGpuShow captured = *show;
    captured.capture = &whole;
    const MoTechGpuApi *device = motech_gpu_soft_api(held.presenter);
    const int status = device->show(device->self, &captured);
    if (status != MOTECH_OK)
        return status;
    return put_pixels(held.output, width, height, 0, 0) ? MOTECH_OK : MOTECH_ERR_IO;
}

/** Puts a show into the window. */
static int window_show(void *self, const MoTechGpuShow *show) {
    (void)self;
    int status = MOTECH_OK;
    if (!shows_plainly(show))
        status = show_computed(show);
    else if (!put_pixels(Soft_ViewPixels(held.view), (int)held.width, (int)held.height, show->dest.x, show->dest.y))
        status = MOTECH_ERR_IO;
    held.shown = status == MOTECH_OK;
    return status;
}

/** The target is freed with the view that owns it (drop_view), after its loan has ended. */
static void keep_shown(const SysShowTexture *texture) { (void)texture; }

/** Frees the view, and the filters with the loan of its pixels before it. */
static void drop_view(void) {
    if (!held.view)
        return;
    Sys_ShowClose();
    Soft_ViewDestroy(held.view);
    held.view = NULL;
}

/** Releases everything. */
static void soft_close(void) {
    drop_view();
    motech_gpu_soft_destroy(held.presenter);
    Soft_ImagesFree(&held.images);
    Soft_PoolDestroy(held.pool);
    SDL_free(held.output);
    SDL_free(held.copy);
    free(held.resolved);
    held = (typeof(held)){0};
}

/**
 * Opens the device on the window.
 *
 * @param window The window.
 * @param headless True when there is no surface to draw on.
 * @param error Receives the reason on failure.
 * @param size The size of error.
 * @return True when the device is ready, or when headless.
 */
static bool soft_open(SDL_Window *window, bool headless, char *error, size_t size) {
    if (error && size)
        error[0] = '\0'; /* Sys_VideoFail keeps the reason */
    held.window = window;
    if (headless)
        return true;
    /* SDL would else draw the surface of the window with a graphics driver. */
    (void)SDL_SetHint(SDL_HINT_FRAMEBUFFER_ACCELERATION, "0");
    held.cores = Soft_PoolCores();
    held.pool = Soft_PoolCreate(held.cores);
    held.presenter = motech_gpu_soft_create();
    if (!held.pool || !held.presenter) {
        soft_close();
        return Sys_VideoFail("start the threads of the software device");
    }
    const MoTechWorkers workers = Soft_PoolWorkers(held.pool);
    held.shows = *motech_gpu_soft_api(held.presenter);
    held.shows.show = window_show;
    if (motech_gpu_soft_set_workers(held.presenter, &workers) != MOTECH_OK) {
        soft_close();
        return Sys_VideoFail("lend the threads to the device that shows");
    }
    Com_Note("video: the software device draws on %u threads", (unsigned)held.cores);
    return true;
}

/** Every thread may draw. */
static bool soft_bind_thread(void) { return true; }

/** There is nothing to release. */
static void soft_unbind_thread(void) {}

/**
 * Makes the target.
 *
 * @param width Target width.
 * @param height Target height.
 * @param msaa Sample count, 1 alone.
 * @return True when made.
 */
static bool soft_target(uint32_t width, uint32_t height, uint32_t msaa) {
    if (msaa > 1)
        return Sys_VideoFail("the software device draws one sample a pixel");
    drop_view();
    held.view = Soft_ViewCreate(&(SoftViewSpec){.width = width, .height = height, .workers = Soft_PoolWorkers(held.pool)});
    if (!held.view)
        return Sys_VideoFail("allocate the render target");
    held.width = width;
    held.height = height;
    return Sys_ShowOpen(&held.shows, keep_shown);
}

/**
 * Replaces the texture set.
 *
 * @param mesh The mesh whose textures are the new set.
 * @param keep How many leading textures stay.
 * @return True when replaced.
 */
static bool soft_upload(const R_Mesh *mesh, size_t keep) {
    return Soft_ImagesTake(&held.images, mesh, keep) || Sys_VideoFail("take the textures of the frame");
}

/**
 * Says whether the next picture is drawn on the calling thread alone.
 *
 * @return True for one thread.
 */
static bool draws_alone(void) {
    if (held.cores < 2)
        return true;
    return held.threads.turn < 2 * MEASURED ? held.threads.turn % 2 == 0 : held.threads.alone;
}

/**
 * Counts the time of a picture for the measure of the threads.
 *
 * @param alone Whether one thread drew it.
 * @param ns The time.
 */
static void measure_threads(bool alone, uint64_t ns) {
    Threads *threads = &held.threads;
    if (held.cores < 2)
        return;
    if (threads->turn < 2 * MEASURED)
        *(alone ? &threads->alone_ns : &threads->shared_ns) += ns;
    if (++threads->turn == 2 * MEASURED) {
        const bool was_alone = threads->alone;
        threads->alone = threads->alone_ns < threads->shared_ns;
        if (held.frames < MEASURE_AGAIN || was_alone != threads->alone)
            Com_Note("video: the software device draws on %u of %u threads, %llu us a picture on one and %llu us on all",
                     threads->alone ? 1u : (unsigned)held.cores, (unsigned)held.cores,
                     (unsigned long long)(threads->alone_ns / MEASURED / 1000u),
                     (unsigned long long)(threads->shared_ns / MEASURED / 1000u));
    }
    if (threads->turn == MEASURE_AGAIN)
        *threads = (Threads){.alone = threads->alone};
}

/**
 * Copies the target as RGB rows.
 *
 * @return The rows, freed with SDL_free, or NULL without memory.
 */
static unsigned char *pack_target(void) {
    const size_t count = (size_t)held.width * held.height;
    const uint32_t *pixels = Soft_ViewPixels(held.view);
    unsigned char *rgb = SDL_malloc(count * 3u);
    for (size_t i = 0; rgb && i < count; ++i) {
        rgb[i * 3u] = (unsigned char)pixels[i];
        rgb[i * 3u + 1u] = (unsigned char)(pixels[i] >> 8u);
        rgb[i * 3u + 2u] = (unsigned char)(pixels[i] >> 16u);
    }
    return rgb;
}

/**
 * Draws the frame into the target.
 *
 * @param commands The frame.
 * @return True when drawn.
 */
static bool soft_draw(const R_CommandList *commands) {
    const uint64_t start_ns = Sys_Nanoseconds();
    if (!held.view)
        return Sys_VideoFail("draw without a render target");
    /* A kept mesh stays where the renderer has it, with its new colours, so it needs no copy here. */
    R_CommandList shown;
    if (!R_ListResolve(commands, &shown, &held.resolved, &held.resolved_room))
        return Sys_VideoFail("resolve the static meshes of the frame");
    R_Pass clear_pass;
    if (shown.pass_count == 0) {
        /* A frame with no pass shows its clear colour. */
        R_PassInit(&clear_pass);
        clear_pass.clear_flags = R_CLEAR_ALL;
        memcpy(clear_pass.clear_color, commands->clear, sizeof clear_pass.clear_color);
        shown.passes = &clear_pass;
        shown.pass_count = 1;
    }
    const bool alone = draws_alone();
    const SoftFrame frame = {.list = &shown,
                             .images = &held.images,
                             .look = {.noise_seed = (float)(Sys_NoiseSeed()),
                                      .brightness = sys_brightness,
                                      .texture_filter = sys_texture_filter,
                                      .world_smooth = sys_world_smooth,
                                      .world_width = commands->world_width,
                                      .world_height = commands->world_height,
                                      .clock_passed = commands->clock_passed},
                             .alone = alone};
    MOTECH_PROFILE_BEGIN(draw_zone, "Frame Draw", MOTECH_PROFILE_TAG_RENDER, MOTECH_PROFILE_CPU);
    const char *refusal = Soft_ViewDraw(held.view, &frame);
    MOTECH_PROFILE_END(draw_zone);
    if (refusal)
        return Sys_VideoFail(refusal);
    const uint64_t spent = Sys_Nanoseconds() - start_ns;
    measure_threads(alone, spent);
    if (held.copy_wanted && !held.copy) {
        held.copy = pack_target();
        held.copy_wanted = false;
        if (!held.copy)
            return Sys_VideoFail("allocate the capture");
    }
    R_ComputeStats(commands, &held.last);
    held.last.frame_us = spent / 1000u;
    ++held.frames;
    return true;
}

/**
 * Shows the target in the window.
 *
 * @param mode The present mode. The window has no display to wait for.
 * @return True when shown.
 */
static bool soft_present(Sys_PresentMode mode) {
    (void)mode;
    int width = 0, height = 0;
    if (!held.view)
        return false;
    if (!SDL_GetWindowSizeInPixels(held.window, &width, &height))
        return Sys_VideoFail("read the window size for present");
    if (width < 1 || height < 1)
        return true; /* a window without pixels shows nothing */
    if (motech_gpu_soft_set_output(held.presenter, width, height) != MOTECH_OK)
        return Sys_VideoFail("set the size of the output");
    const SysShowTexture picture = {.object = Soft_ViewPixels(held.view), .width = held.width, .height = held.height};
    held.shown = false;
    if (!Sys_Show(&picture, (uint32_t)width, (uint32_t)height) || !held.shown)
        return false;
    return SDL_UpdateWindowSurface(held.window) || Sys_VideoFail("update the window");
}

/**
 * Hands RGB rows of the size of the target to the caller.
 *
 * @param rows The rows.
 * @param rgb Receives them.
 * @param width Receives the width.
 * @param height Receives the height.
 * @return True when there are rows.
 */
static bool give(unsigned char *rows, unsigned char **rgb, uint32_t *width, uint32_t *height) {
    if (!rows)
        return false;
    *rgb = rows;
    *width = held.width;
    *height = held.height;
    return true;
}

/**
 * Reads the target.
 *
 * @param rgb Receives the pixels, freed with SDL_free.
 * @param width Receives the width.
 * @param height Receives the height.
 * @return True when read.
 */
static bool soft_read_pixels(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    const bool asked = rgb && width && height;
    if (!asked || !held.view)
        return false;
    return give(pack_target(), rgb, width, height) || Sys_VideoFail("read the picture back");
}

/**
 * Asks the next drawn frame to be copied.
 *
 * @return True when asked.
 */
static bool soft_arm_capture(void) {
    if (!held.pool || held.copy)
        return false;
    held.copy_wanted = true;
    return true;
}

/**
 * Says whether an armed capture is asked for or waiting.
 *
 * @return True when pending.
 */
static bool soft_capture_pending(void) { return held.copy_wanted || held.copy; }

/**
 * Gives the armed capture, which the draw made.
 *
 * @param rgb Receives the pixels, freed with SDL_free.
 * @param width Receives the width.
 * @param height Receives the height.
 * @return True when there was one.
 */
static bool soft_read_armed(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    const bool asked = rgb && width && height;
    if (!asked || !give(held.copy, rgb, width, height))
        return false;
    held.copy = NULL;
    return true;
}

/**
 * Gives the stats of the last drawn frame.
 *
 * @param out Receives them.
 * @return True when a frame was drawn.
 */
static bool soft_stats(R_RenderStats *out) {
    if (!out || !held.frames)
        return false;
    *out = held.last;
    out->frames_drawn = held.frames;
    out->textures_made = held.images.made;
    out->held_texture_bytes = held.images.bytes;
    return true;
}

/**
 * Names the device.
 *
 * @return The name.
 */
static const char *soft_name(void) { return "Software"; }

/**
 * Says what the device needs.
 *
 * @return The sentence for the player.
 */
static const char *soft_needs(void) { return "MonkeyWars draws on the processor and needs more free memory. Close other programs."; }

/**
 * Says whether the window can present with the mode. A surface goes to the window at once.
 *
 * @param mode The mode.
 * @return True for immediate on an open device.
 */
static bool soft_present_supported(Sys_PresentMode mode) { return held.pool && mode == SYS_PRESENT_IMMEDIATE; }

/**
 * Says whether the targets can have the sample count.
 *
 * @param samples 2, 4 or 8.
 * @return Always false.
 */
static bool soft_msaa_supported(uint32_t samples) {
    (void)samples;
    return false;
}

/**
 * Says whether the device draws lit passes.
 *
 * @return False: it draws the baked light of the levels alone.
 */
static bool soft_draws_lights(void) { return false; }

/**
 * Says whether the target is shown through the filters of MoTech.
 *
 * @return Always true.
 */
static bool soft_shows_filters(void) { return true; }

/**
 * A frame is finished when its draw returns, so there is no queue to set.
 *
 * @param frames Unused.
 * @return Always false.
 */
static bool soft_frames_in_flight(uint32_t frames) {
    (void)frames;
    return false;
}

/**
 * Describes the device.
 *
 * @param out Receives the description.
 * @return True when described.
 */
static bool soft_info(Sys_GpuInfo *out) {
    if (!out || !held.pool)
        return false;
    *out = (Sys_GpuInfo){.software = true};
    Com_Text(out->renderer, sizeof out->renderer, "MonkeyWars software");
    Com_Text(out->adapter, sizeof out->adapter, "Processor, %u threads", (unsigned)held.cores);
    return true;
}

/** A frame is finished when its draw returns. */
static void soft_wait_idle(void) {}

/**
 * Chooses the API the next open makes. This device is the processor alone, so only auto and software are possible.
 *
 * @param renderer auto, opengl, vulkan or software.
 * @param adapter Unused, the caller checks the opened device against it.
 * @param error Receives the refusal.
 * @param size Size of the error buffer.
 * @return True for auto and software.
 */
static bool soft_select(const char *renderer, const char *adapter, char *error, size_t size) {
    (void)adapter;
    if (!strcmp(renderer, "auto") || !strcmp(renderer, "software"))
        return true;
    Com_Text(error, size, "the %s renderer does not exist in the software backend of this build", renderer);
    return false;
}

const Sys_GpuDevice *Sys_GpuBackend(void) {
    static const Sys_GpuDevice device = {.open = soft_open,
                                         .close = soft_close,
                                         .bind_thread = soft_bind_thread,
                                         .unbind_thread = soft_unbind_thread,
                                         .target = soft_target,
                                         .upload = soft_upload,
                                         .draw = soft_draw,
                                         .present = soft_present,
                                         .read_pixels = soft_read_pixels,
                                         .stats = soft_stats,
                                         .name = soft_name,
                                         .needs = soft_needs,
                                         .present_supported = soft_present_supported,
                                         .msaa_supported = soft_msaa_supported,
                                         .draws_lights = soft_draws_lights,
                                         .shows_filters = soft_shows_filters,
                                         .frames_in_flight = soft_frames_in_flight,
                                         .info = soft_info,
                                         .arm_capture = soft_arm_capture,
                                         .capture_pending = soft_capture_pending,
                                         .read_armed = soft_read_armed,
                                         .wait_idle = soft_wait_idle,
                                         .select = soft_select};
    return &device;
}

uint64_t Sys_GpuWindowFlags(void) { return SDL_WINDOW_RESIZABLE; }
