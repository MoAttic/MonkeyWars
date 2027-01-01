/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The MoTech Renderer plugin: MoTechRendererApi over R_Pass, one texture registry, one frame recording.
 *
 * A frame is recorded between R_FrameBegin and R_FrameEnd. Native passes arrive through R_FramePass. 2D quads, 9 slices
 * and flat meshes arrive through the MoTechRendererApi table and become one R_Draw each, drawn after the native passes
 * in call order. Every texture goes through R_RegisterTexture, so one registry holds all of them. R_FrameEnd captures
 * the finished list as an immutable R_FramePacket. The api end_frame draws that list on the platform and presents it,
 * inline on the calling thread when cvar r_smp is 0 and through the render thread of r_smp.c when it is 1.
 *
 * Four picture settings apply to each presented frame, each from its own cvar, none changing another. r_renderLines draws
 * the 3D world at that many lines with the aspect of the frame, 0 at the frame's own size, and the HUD and the menus over
 * it at the frame's own size (r_composite.h). r_aaMethod says how r_msaa,
 * the anti-aliasing level, is made: msaa by the samples the platform holds, ssaa by drawing that many times the pixels
 * with one sample each. r_renderScaleSmooth is the blur of the video output, the smooth filter that takes a picture of
 * another size to the window. A supersampled picture larger than the window is filtered on the way down in any case.
 */
#include "renderer/r_plugin.h"

#include "renderer/r_composite.h"
#include "renderer/r_draw.h"
#include "renderer/r_host.h"
#include "renderer/r_hud.h"
#include "renderer/r_model.h"
#include "renderer/r_present.h"
#include "renderer/r_smp.h"
#include "renderer/r_world.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "sys/sys_perf.h"
#include "sys/sys_public.h"

#include "motech/hold.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** Name the plugin registers under. */
#define R_PLUGIN_NAME "monkeywars.renderer"

/** A late latch turn must stay under this many radians, where the tangent of the turn is still a usable shift. */
#define R_PLUGIN_LATCH_LIMIT 1.5

/** Clip depth every 2D draw uses. Depth test and write are off, so the value only has to be inside 0..1. */
#define R_PLUGIN_DEPTH 0.0f
/** The images one frame remembers: a menu page alternates a handful of fonts, sheets and pictures. */

/** The fewest and the most lines a fixed render resolution takes. */
#define R_PLUGIN_LINES_MIN 120u
#define R_PLUGIN_LINES_MAX 4320u

/** The longest side of a target of a fixed render resolution, and of a supersampled one. */
#define R_PLUGIN_TARGET_EDGE 16384u
#define R_PLUGIN_SUPERSAMPLE_EDGE 8192u

/** The picture settings of one presented frame. */
typedef struct PictureSettings {
    uint32_t lines;   /* lines of the picture, 0 for the size of the frame */
    uint32_t samples; /* the anti-aliasing level: 0 off, else 2, 4 or 8 */
    bool supersample; /* the level is made of more pixels and not of more samples */
    bool multisample; /* the platform draws the samples of the level */
    bool fxaa;        /* the composite smooths the edges of the world picture */
    bool vi_blur;     /* a picture of another size than the window is filtered smooth */
} PictureSettings;

/** The late latch turn of one player view, in radians to the right and up. */
typedef struct Latch {
    double yaw, pitch;
} Latch;

/** The recording of the frame in flight and the platform it is drawn on. */
static struct {
    const R_HostSys *sys; /* the platform table, wrapped by r_smp.c when r_smp is 1 */
    const R_HostSys *raw_sys; /* the platform table as it came, which the render thread wraps and unwraps */
    bool bound;
    bool smp;
    bool in_frame;
    bool unseen; /* no picture shows the open frame, so it records no pass */
    bool have_picture; /* a frame was drawn and can be read back */
    bool upload_pending; /* the texture table changed and the platform has not seen it */
    size_t upload_first; /* first texture the platform must take when upload_pending */
    uint32_t width, height;
    uint32_t picture_width, picture_height;
    MoTechColor clear;
    MoTechViewport viewport;
    MoTechCamera camera;
    R_Draw **draws;
    size_t draw_count, draw_capacity;
    R_Vertex *batch_vertices;
    size_t batch_vertex_count, batch_vertex_capacity;
    uint32_t *batch_indices;
    size_t batch_index_count, batch_index_capacity;
    R_MaterialHandle batch_material;
    R_Viewport batch_viewport;
    R_Scissor batch_scissor;
    bool batch_active;
    MoTechHoldCache *drawn; /* the textures of the images, one registration each, and which the recording frame drew */
    uint64_t drawn_epoch;   /* the registry epoch they belong to */
    size_t image_budget;    /* the bytes of undrawn images the cache may keep */
    uint64_t budget_at;     /* when image_budget was read, 0 before the first time */
    R_Pass *passes;
    size_t pass_count, pass_capacity;
    R_CommandList native[2]; /* the recorded passes joined, the ones under the 2D draws and the overlays */
    bool native_joined;      /* native holds what passes holds, so a replay joins nothing */
    R_Build build;
    R_Composite composite; /* the staged list of a picture with a world target */
    const R_Texture *checked_table; /* the table of build once a pass validated it, nullptr after it changed */
    R_CommandList commands;
    R_FramePacket packet;
    bool replayable; /* the last frame finished through end_frame, with or without native passes, for R_FrameReplay */
    bool msaa_suppressed; /* supersampling holds the platform at one sample */
    Latch *latches; /* the late latch of each player view of the open frame, spent when the frame ends */
    size_t latch_count, latch_capacity; /* views up to the highest one latched */
    float phase; /* where the picture stands between the last two ticks */
    float slide; /* how far the picture moves the draws of a menu door across, in pixels */
    float clock_passed; /* game frames from the clock of the frame to the picture */
} frame;

/**
 * Reports a failure through the host log and returns its status.
 *
 * @param status MoTechStatus code to return.
 * @param message What was refused and why.
 * @return status, unchanged.
 */
static int fail(int status, const char *message) {
    const MoTechHost *host = Sys_Host();
    if (host && host->log)
        host->log(host, MOTECH_LOG_ERROR, message);
    else
        if (fprintf(stderr, "renderer: %s\n", message) < 0)
            return status; /* nothing is left to report a lost report on */
    return status;
}

/**
 * Grows an array to hold one more element.
 *
 * @param array Address of the array pointer.
 * @param capacity Address of the element capacity.
 * @param count Elements in use.
 * @param element Size of one element in bytes.
 * @return True when room for one more element exists.
 */
static bool grow(void **array, size_t *capacity, size_t count, size_t element) {
    if (count < *capacity)
        return true;
    const size_t next = *capacity ? *capacity * 2 : 16;
    if (next <= *capacity || next > SIZE_MAX / element)
        return false;
    void *bigger = realloc(*array, next * element);
    if (!bigger)
        return false;
    *array = bigger;
    *capacity = next;
    return true;
}

/**
 * Frees every recorded draw and pass of the frame.
 */
static void drop_recording(void) {
    for (size_t i = 0; i < frame.draw_count; ++i)
        R_DrawFree(frame.draws[i]);
    frame.draw_count = 0;
    frame.batch_vertex_count = 0;
    frame.batch_index_count = 0;
    frame.batch_active = false;
    motech_hold_cache_unnote(frame.drawn); /* a freed picture can come back at its address */
    frame.pass_count = 0;
    frame.native_joined = false;
    frame.replayable = false;
}

/**
 * Frees the recorded 2D draws of the frame and keeps its native passes, which R_FrameReplay draws again.
 */
static void drop_draws(void) {
    for (size_t i = 0; i < frame.draw_count; ++i)
        R_DrawFree(frame.draws[i]);
    frame.draw_count = 0;
    frame.batch_vertex_count = 0;
    frame.batch_index_count = 0;
    frame.batch_active = false;
    motech_hold_cache_unnote(frame.drawn);
}

/**
 * Tells whether a platform table holds every call the plugin needs.
 *
 * @param sys Platform table.
 * @return True when none is missing.
 */
static bool platform_complete(const R_HostSys *sys) {
    const bool drawing = sys->render && sys->present && sys->update_resources;
    const bool capturing = sys->capture_to_memory && sys->free_capture;
    const bool sizing = sys->set_render_size && sys->render_target_size;
    return drawing && capturing && sizing;
}

/* The kept meshes change while the render thread is idle: it reads them as it draws. */
static int world_create(void *self, const MoTechWorldMesh *mesh, uint32_t *out) {
    (void)self;
    if (!mesh)
        return MOTECH_ERR_INVALID;
    R_SmpDrain();
    return R_WorldMeshCreate(mesh->vertices, mesh->vertex_count, mesh->indices, mesh->index_count, out);
}

static int world_recolor(void *self, uint32_t mesh, uint32_t first_vertex, const float *rgba, uint32_t count) {
    (void)self;
    R_SmpDrain();
    return R_WorldMeshRecolor(mesh, first_vertex, rgba, count);
}

/* Drops the recorded passes of the mesh too, so no later picture of the frame or replay names it. */
static void world_destroy(void *self, uint32_t mesh) {
    (void)self;
    R_SmpDrain();
    size_t held = 0;
    for (size_t i = 0; i < frame.pass_count; ++i)
        if (!frame.passes[i].has_mesh || frame.passes[i].mesh.world_mesh != mesh)
            frame.passes[held++] = frame.passes[i];
    if (held != frame.pass_count) {
        frame.pass_count = held;
        frame.native_joined = false;
        frame.replayable = false;
    }
    R_WorldMeshDestroy(mesh);
}

/**
 * Binds the platform the frames are drawn on. A render thread that does not start leaves drawing inline, and the plugin
 * reports it so.
 *
 * @param sys Platform table.
 * @param smp True to draw on the render thread of r_smp.c.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT when the table lacks a call the plugin needs.
 */
static int bind_platform(const R_HostSys *sys, bool smp) {
    if (!sys || !platform_complete(sys))
        return fail(MOTECH_ERR_CONTRACT, "the platform table lacks render, present, resources, capture or render size");
    frame.raw_sys = sys;
    frame.sys = R_SmpSys(sys, smp);
    frame.smp = frame.sys != sys; /* r_smp.c hands the raw table back when no render thread runs */
    const R_WorldGpu world = {.create_mesh = world_create, .recolor = world_recolor, .destroy_mesh = world_destroy};
    const int status = R_WorldDeviceBind(&world);
    if (status != MOTECH_OK)
        return fail(status, "the static level refused the device");
    frame.bound = true;
    return MOTECH_OK;
}

/**
 * Writes why a switch is refused.
 *
 * @param error Receives the text.
 * @param capacity Size of the error buffer.
 * @param status MoTechStatus code of the refusal.
 * @param why What was refused and why.
 * @return status, or MOTECH_ERR_IO when the text could not be written.
 */
static int refuse_switch(char *error, size_t capacity, int status, const char *why) {
    if (snprintf(error, capacity, "%s", why) < 0)
        return MOTECH_ERR_IO;
    return status;
}

/**
 * Drains the render thread, then switches between drawing inline and drawing on the render thread. Nothing is in flight
 * when the switch happens, and a render thread that does not start is refused, never replaced by inline drawing.
 *
 * @param smp True for the render thread of r_smp.c, false for inline drawing.
 * @param error Receives the refusal.
 * @param capacity Size of the error buffer.
 * @return MOTECH_OK, MOTECH_ERR_INVALID inside a frame, or MOTECH_ERR_IO when the render thread did not start.
 */
int R_PluginSetSmp(bool smp, char *error, size_t capacity) {
    if (frame.in_frame)
        return refuse_switch(error, capacity, MOTECH_ERR_INVALID, "a frame is being recorded");
    if (!frame.bound || frame.smp == smp)
        return MOTECH_OK; /* an unbound plugin reads r_smp at its first frame */
    R_SmpDrain();
    const R_HostSys *table = R_SmpSys(frame.raw_sys, smp);
    if (smp && table == frame.raw_sys) {
        /* The thread did not start: the table is the raw one again, so drawing stays inline and says so. */
        frame.sys = table;
        frame.smp = false;
        return refuse_switch(error, capacity, MOTECH_ERR_IO, "the render thread did not start");
    }
    frame.sys = table;
    frame.smp = smp;
    return MOTECH_OK;
}

/**
 * Tells whether the plugin draws on the render thread.
 *
 * @return True when r_smp is in force.
 */
bool R_PluginSmp(void) {
    return frame.bound && frame.smp;
}

/**
 * Marks the texture table dirty: the next frame uploads every texture of the registry again, from the first.
 */
void R_PluginTexturesDirty(void) {
    frame.upload_pending = true;
    frame.upload_first = 0;
}

/**
 * Binds the real platform on first use, with r_smp read from the host cvar table.
 *
 * @return MOTECH_OK when a platform is bound, else the failure of the binding.
 */
static int ensure_bound(void) {
    if (frame.bound)
        return MOTECH_OK;
    const MoTechHost *host = Sys_Host();
    if (!host || !host->cvar_register)
        return fail(MOTECH_ERR_CONTRACT, "no host to read r_smp from and no platform bound");
    const MoTechCvar *smp = host->cvar_register(host, R_CVAR_SMP, R_SMP_DEFAULT, MOTECH_CVAR_ARCHIVE);
    if (!smp)
        return fail(MOTECH_ERR_CONTRACT, "the host refused the r_smp cvar");
    return bind_platform(R_HostGetSys(), smp->integer != 0);
}

/**
 * Binds an explicit platform table, for the composition root and for tests with a fake platform.
 *
 * @param sys Platform table with render, present, resources, capture and render size calls.
 * @param smp True to draw on the render thread of r_smp.c, false to draw inline.
 * @return MOTECH_OK, MOTECH_ERR_EXISTS when a platform is bound or MOTECH_ERR_CONTRACT for an incomplete table.
 */
int R_PluginBind(const R_HostSys *sys, bool smp) {
    if (frame.bound)
        return fail(MOTECH_ERR_EXISTS, "a platform is already bound");
    return bind_platform(sys, smp);
}

static void images_follow(void);

/**
 * Stops the render thread when r_smp is 1 and frees everything the plugin holds. A later frame binds again.
 */
void R_PluginShutdown(void) {
    /* Forgets the world through world_destroy, while the frame and the render thread still stand. */
    if (frame.bound && R_WorldDeviceBind(nullptr) != MOTECH_OK)
        (void)fail(MOTECH_ERR_CONTRACT, "the static level kept its device");
    drop_recording();
    R_HudFrameBegin();
    free((void *)frame.draws);
    free(frame.batch_vertices);
    free(frame.batch_indices);
    free(frame.passes);
    free(frame.latches);
    R_BuildRelease(&frame.build);
    images_follow();
    motech_hold_cache_destroy(frame.drawn);
    R_CompositeFree(&frame.composite);
    R_Free(&frame.commands);
    R_Free(&frame.native[0]);
    R_Free(&frame.native[1]);
    R_FramePacketFree(&frame.packet);
    if (frame.smp)
        frame.sys = R_SmpSys(frame.sys, false);
    frame = (typeof(frame)){0};
}

/**
 * Checks that a float is finite.
 *
 * @param value Value to test.
 * @return True for a finite value.
 */
static bool is_number(float value) {
    return isfinite(value);
}

/**
 * Converts a MoTech color to the float color of a vertex.
 *
 * @param color Straight alpha 8 bit color.
 * @param out Four floats, red green blue alpha, each 0 to 1.
 */
static void color_floats(MoTechColor color, float out[4]) {
    out[0] = (float)color.r / 255.0f;
    out[1] = (float)color.g / 255.0f;
    out[2] = (float)color.b / 255.0f;
    out[3] = (float)color.a / 255.0f;
}

/**
 * The viewport of the frame in target pixels. A zero width or height selects the whole target.
 *
 * @return The rectangle every 2D coordinate is relative to.
 */
static MoTechViewport effective_viewport(void) {
    MoTechViewport viewport = frame.viewport;
    if (viewport.width == 0 || viewport.height == 0)
        viewport = (MoTechViewport){0, 0, (int32_t)frame.width, (int32_t)frame.height};
    return viewport;
}

/**
 * Writes one vertex from world coordinates into the clip space of the viewport.
 *
 * @param vertex Destination vertex.
 * @param at World x and y.
 * @param uv Texture u and v.
 * @param color Vertex color.
 * @param viewport Viewport the clip space spans.
 */
static void put_vertex(R_Vertex *vertex, const float at[2], const float uv[2], MoTechColor color,
                       MoTechViewport viewport) {
    const float px = (at[0] - frame.camera.x) * frame.camera.zoom;
    const float py = (at[1] - frame.camera.y) * frame.camera.zoom;
    vertex->position[0] = 2.0f * px / (float)viewport.width - 1.0f;
    vertex->position[1] = 1.0f - 2.0f * py / (float)viewport.height;
    vertex->position[2] = R_PLUGIN_DEPTH;
    color_floats(color, vertex->color);
    vertex->uv[0] = uv[0];
    vertex->uv[1] = uv[1];
}

/** Gives one registration of an image texture back to the registry. */
static void image_give_back(void *user, uint32_t texture) {
    (void)user;
    R_ReleaseTexture(texture);
}

/** Drops the held images of a registry that was cleared, whose handles are dead. */
static void images_follow(void) {
    const uint64_t epoch = R_RegistryEpoch();
    if (frame.drawn_epoch != epoch) {
        motech_hold_cache_forfeit(frame.drawn);
        frame.drawn_epoch = epoch;
    }
}

/**
 * Gives the texture of an image, hashing its pixels only the first time a frame draws it.
 *
 * @param image Image with pixels and a size.
 * @return The texture, or R_TEXTURE_NONE when the registry refused the image or memory ran out.
 */
static R_TextureHandle texture_for(const MoTechImage *image) {
    const MoTechHoldHost host = {.release = image_give_back};
    if (!frame.drawn && motech_hold_cache_create(&host, &frame.drawn) != MOTECH_OK)
        return R_TEXTURE_NONE;
    images_follow();
    const uint64_t shape = (uint64_t)image->width << 32u | image->height;
    uint32_t noted = R_TEXTURE_NONE;
    if (motech_hold_cache_find(frame.drawn, image->rgba, shape, &noted) == MOTECH_OK)
        return noted;
    const R_TextureHandle texture = R_RegisterTexture(image->width, image->height, image->rgba);
    if (texture == R_TEXTURE_NONE)
        return texture;
    const size_t bytes = (size_t)image->width * image->height * 4u;
    if (motech_hold_cache_draw(frame.drawn, texture, bytes) != MOTECH_OK) {
        R_ReleaseTexture(texture);
        return R_TEXTURE_NONE;
    }
    return motech_hold_cache_note(frame.drawn, image->rgba, shape, texture) == MOTECH_OK ? texture : R_TEXTURE_NONE;
}

/**
 * The budget of undrawn images the memory of the system gives: a sixteenth of what the process can have, as
 * Sys_MemoryHolds allows for what it could do without. A texture takes its texels here and 4/3 of them on the device.
 */
static size_t image_budget_of_memory(void) {
    const uint64_t bytes = Sys_MemoryLimit() / 16u * 3u / 7u;
    return bytes < SIZE_MAX ? (size_t)bytes : SIZE_MAX;
}

static size_t (*image_budget_source)(void) = image_budget_of_memory;

void R_PluginImageBudgetSource(size_t (*source)(void)) {
    image_budget_source = source ? source : image_budget_of_memory;
    frame.budget_at = 0;
}

/** Opens the next frame of the held images. The budget is read once a second, so it follows the pressure on memory. */
static void images_next(void) {
    const uint64_t now = Sys_Nanoseconds();
    if (!frame.budget_at || now - frame.budget_at >= UINT64_C(1000000000)) {
        frame.image_budget = image_budget_source();
        frame.budget_at = now;
    }
    images_follow();
    motech_hold_cache_next(frame.drawn, frame.image_budget);
}

/**
 * Registers the material of a 2D draw: no depth, straight alpha, clamped linear sampling.
 *
 * @param image Image to sample, or nullptr for a flat fill.
 * @param material Receives the material handle.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for an unusable image or MOTECH_ERR_NOMEM.
 */
static int material_for(const MoTechImage *image, R_MaterialHandle *material) {
    R_TextureHandle texture = R_TEXTURE_NONE;
    if (image) {
        if (!image->rgba || image->width == 0 || image->height == 0)
            return fail(MOTECH_ERR_INVALID, "image has no pixels or no size");
        texture = texture_for(image);
        if (texture == R_TEXTURE_NONE)
            return fail(MOTECH_ERR_NOMEM, "the texture registry refused the image");
    }
    R_MaterialSpec def = R_MaterialDefault(texture);
    def.state.depth_test = false;
    def.state.depth_write = false;
    def.state.blend_mode = R_BLEND_ALPHA;
    def.state.sampler.wrap_u = R_WRAP_CLAMP;
    def.state.sampler.wrap_v = R_WRAP_CLAMP;
    def.state.sampler.filter = R_FILTER_LINEAR;
    *material = R_RegisterMaterial(&def);
    return *material == R_MATERIAL_NONE ? fail(MOTECH_ERR_NOMEM, "the material registry refused the draw") : MOTECH_OK;
}

/**
 * Stores one triangle list as an owned draw of the frame.
 *
 * @param vertices Vertices in clip space of the viewport.
 * @param vertex_count Number of vertices.
 * @param indices Triangle list indices.
 * @param index_count Number of indices.
 * @param material Material of the draw.
 * @param viewport Viewport the vertices were written for.
 * @return MOTECH_OK, MOTECH_ERR_INVALID when the draw is not valid or MOTECH_ERR_NOMEM.
 */
static bool grow_to(void **array, size_t *capacity, size_t need, size_t element) {
    if (need <= *capacity)
        return true;
    size_t next = *capacity ? *capacity * 2 : 64;
    while (next < need) {
        if (next > SIZE_MAX / 2) {
            next = need;
            break;
        }
        next *= 2;
    }
    if (next > SIZE_MAX / element)
        return false;
    void *bigger = realloc(*array, next * element);
    if (!bigger)
        return false;
    *array = bigger;
    *capacity = next;
    return true;
}

/**
 * Flushes the active coalesced 2D draw run into frame.draws[].
 *
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_NOMEM.
 */
static int flush_batch(void) {
    if (!frame.batch_active || frame.batch_index_count == 0) {
        frame.batch_vertex_count = 0;
        frame.batch_index_count = 0;
        frame.batch_active = false;
        return MOTECH_OK;
    }
    R_Draw draw;
    R_DrawInit(&draw);
    draw.vertices = frame.batch_vertices;
    draw.vertex_count = frame.batch_vertex_count;
    draw.indices = frame.batch_indices;
    draw.index_count = frame.batch_index_count;
    draw.material = frame.batch_material;
    draw.ref_width = (float)frame.width;
    draw.ref_height = (float)frame.height;
    draw.viewport = frame.batch_viewport;
    draw.scissor = frame.batch_scissor;
    if (!grow((void **)&frame.draws, &frame.draw_capacity, frame.draw_count, sizeof *frame.draws))
        return fail(MOTECH_ERR_NOMEM, "no memory to record the draw");
    R_Draw *owned = R_DrawClone(&draw);
    if (!owned)
        return fail(MOTECH_ERR_INVALID, "the draw is not valid");
    frame.draws[frame.draw_count++] = owned;
    frame.batch_vertex_count = 0;
    frame.batch_index_count = 0;
    frame.batch_active = false;
    return MOTECH_OK;
}

/**
 * Compares two viewports field by field, since their padding bytes hold no value.
 *
 * @param a One viewport.
 * @param b The other.
 * @return True when every field is equal.
 */
static bool same_viewport(const R_Viewport *a, const R_Viewport *b) {
    const bool placed = a->x == b->x && a->y == b->y;
    const bool sized = a->width == b->width && a->height == b->height;
    const bool deep = a->min_depth == b->min_depth && a->max_depth == b->max_depth;
    const bool boxed = placed && sized;
    return boxed && deep && a->enabled == b->enabled;
}

/**
 * Compares two scissors field by field, since their padding bytes hold no value.
 *
 * @param a One scissor.
 * @param b The other.
 * @return True when every field is equal.
 */
static bool same_scissor(const R_Scissor *a, const R_Scissor *b) {
    const bool placed = a->x == b->x && a->y == b->y;
    const bool sized = a->width == b->width && a->height == b->height;
    return placed && sized && a->enabled == b->enabled;
}

/**
 * Cuts a viewport to the target.
 *
 * @param viewport The viewport in pixels of the target.
 * @param out Receives the part that lies on the target.
 * @return False when nothing of it does.
 */
static bool viewport_scissor(MoTechViewport viewport, R_Scissor *out) {
    const int64_t right = (int64_t)viewport.x + viewport.width, bottom = (int64_t)viewport.y + viewport.height;
    const int64_t x0 = viewport.x > 0 ? viewport.x : 0;
    const int64_t y0 = viewport.y > 0 ? viewport.y : 0;
    const int64_t x1 = right < (int64_t)frame.width ? right : (int64_t)frame.width;
    const int64_t y1 = bottom < (int64_t)frame.height ? bottom : (int64_t)frame.height;
    if (x1 <= x0 || y1 <= y0)
        return false;
    *out = (R_Scissor){(int32_t)x0, (int32_t)y0, (uint32_t)(x1 - x0), (uint32_t)(y1 - y0), true};
    return true;
}

/**
 * Stores one triangle list into the active 2D batch, coalescing consecutive draws that share material, viewport and
 * scissor into one R_Draw so glyph runs and tiled skins submit in one pass instead of one per quad.
 *
 * @param vertices Vertices in clip space of the viewport.
 * @param vertex_count Number of vertices.
 * @param indices Triangle list indices.
 * @param index_count Number of indices.
 * @param material Material of the draw.
 * @param viewport Viewport the vertices were written for.
 * @return MOTECH_OK, MOTECH_ERR_INVALID when the draw is not valid or MOTECH_ERR_NOMEM.
 */
static int push_draw(const R_Vertex *vertices, size_t vertex_count, const uint32_t *indices, size_t index_count,
                     R_MaterialHandle material, MoTechViewport viewport) {
    /* Finite input can still overflow in the camera transform. Refuse it here: once joined to the batch, one such
     * vertex makes the whole batch invalid, and the batch would fail every flush after it. */
    for (size_t i = 0; i < vertex_count; ++i) {
        if (!is_number(vertices[i].position[0]) || !is_number(vertices[i].position[1]))
            return fail(MOTECH_ERR_INVALID, "the draw overflows clip space");
    }
    const R_Viewport vp = {(float)viewport.x, (float)viewport.y, (float)viewport.width, (float)viewport.height,
                           0.0f, 1.0f, true};
    R_Scissor sc;
    if (!viewport_scissor(viewport, &sc))
        return MOTECH_OK; /* the viewport lies outside the target: nothing can show */
    const bool same_batch = frame.batch_active && frame.batch_material == material;
    const bool same_cut = same_batch && same_viewport(&frame.batch_viewport, &vp);
    const bool same_run = same_cut && same_scissor(&frame.batch_scissor, &sc) &&
                          frame.batch_vertex_count <= (size_t)UINT32_MAX - vertex_count;
    if (!same_run) {
        const int flushed = flush_batch();
        if (flushed != MOTECH_OK)
            return flushed;
        frame.batch_material = material;
        frame.batch_viewport = vp;
        frame.batch_scissor = sc;
        frame.batch_active = true;
    }
    if (!grow_to((void **)&frame.batch_vertices, &frame.batch_vertex_capacity, frame.batch_vertex_count + vertex_count,
                 sizeof *frame.batch_vertices) ||
        !grow_to((void **)&frame.batch_indices, &frame.batch_index_capacity, frame.batch_index_count + index_count,
                 sizeof *frame.batch_indices))
        return fail(MOTECH_ERR_NOMEM, "no memory to coalesce the 2D draw batch");
    const uint32_t base = (uint32_t)frame.batch_vertex_count;
    memcpy(&frame.batch_vertices[frame.batch_vertex_count], vertices, vertex_count * sizeof *vertices);
    for (size_t i = 0; i < index_count; ++i)
        frame.batch_indices[frame.batch_index_count + i] = indices[i] + base;
    frame.batch_vertex_count += vertex_count;
    frame.batch_index_count += index_count;
    return MOTECH_OK;
}

/**
 * Writes the four vertices of one textured rectangle.
 *
 * @param out Four vertices: top left, top right, bottom right, bottom left.
 * @param dst Destination rectangle in world units.
 * @param uv Texture rectangle as u0, v0, u1, v1.
 * @param color Vertex color.
 * @param viewport Viewport the clip space spans.
 */
static void put_rect(R_Vertex out[4], MoTechRect dst, const float uv[4], MoTechColor color, MoTechViewport viewport) {
    put_vertex(&out[0], (const float[2]){dst.x, dst.y}, (const float[2]){uv[0], uv[1]}, color, viewport);
    put_vertex(&out[1], (const float[2]){dst.x + dst.w, dst.y}, (const float[2]){uv[2], uv[1]}, color, viewport);
    put_vertex(&out[2], (const float[2]){dst.x + dst.w, dst.y + dst.h}, (const float[2]){uv[2], uv[3]}, color,
               viewport);
    put_vertex(&out[3], (const float[2]){dst.x, dst.y + dst.h}, (const float[2]){uv[0], uv[3]}, color, viewport);
}

/**
 * Checks that a MoTech rectangle holds finite numbers and no negative size.
 *
 * @param rect Rectangle to test.
 * @return True when usable.
 */
static bool rect_ok(MoTechRect rect) {
    const bool placed = is_number(rect.x) && is_number(rect.y);
    const bool sized = is_number(rect.w) && is_number(rect.h);
    const bool positive = rect.w >= 0.0f && rect.h >= 0.0f;
    return placed && sized && positive;
}

/**
 * Checks the frame state a draw call needs.
 *
 * @return MOTECH_OK inside a frame, else MOTECH_ERR_INVALID.
 */
static int need_frame(void) {
    return frame.in_frame ? MOTECH_OK : fail(MOTECH_ERR_INVALID, "no frame is open");
}

/**
 * Starts a frame of the target size.
 *
 * @param width Target width in pixels, above zero.
 * @param height Target height in pixels, above zero.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for an open frame or an empty target, or the failure of the platform binding.
 */
int R_FrameBegin(uint32_t width, uint32_t height) {
    if (frame.in_frame)
        return fail(MOTECH_ERR_INVALID, "a frame is already open");
    const bool empty = width == 0 || height == 0;
    const bool huge = width > INT32_MAX || height > INT32_MAX;
    if (empty || huge)
        return fail(MOTECH_ERR_INVALID, "the frame target has no usable size");
    const int bound = ensure_bound();
    if (bound != MOTECH_OK)
        return bound;
    if (!frame.sys->set_render_size(width, height))
        return fail(MOTECH_ERR_UNSUPPORTED, "the platform refused the render target size");
    uint32_t actual_w = 0, actual_h = 0;
    if (!frame.sys->render_target_size(&actual_w, &actual_h) || actual_w != width || actual_h != height)
        return fail(MOTECH_ERR_CONTRACT, "the platform render target does not have the requested size");
    drop_recording();
    images_next();
    frame.unseen = false;
    R_ModelFrameBegin();
    R_HudFrameBegin();
    frame.width = width;
    frame.height = height;
    frame.clear = (MoTechColor){0, 0, 0, 0};
    frame.viewport = (MoTechViewport){0, 0, 0, 0};
    frame.camera = (MoTechCamera){0.0f, 0.0f, 1.0f};
    frame.latch_count = 0;
    frame.phase = 1.0f;
    frame.slide = 0.0f;
    frame.clock_passed = 0.0f;
    frame.in_frame = true;
    return MOTECH_OK;
}

int R_FramePhaseSet(double phase) {
    if (need_frame() != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    if (!(phase >= 0.0 && phase <= 1.0))
        return fail(MOTECH_ERR_INVALID, "the phase of a picture is outside 0 to 1");
    frame.phase = (float)phase;
    return MOTECH_OK;
}

int R_FrameSlideSet(float pixels) {
    if (need_frame() != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    if (!isfinite(pixels))
        return fail(MOTECH_ERR_INVALID, "the slide of a picture is not finite");
    frame.slide = pixels;
    return MOTECH_OK;
}

int R_FrameClockSet(double passed) {
    if (need_frame() != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    if (!(passed >= 0.0 && passed <= 2.0))
        return fail(MOTECH_ERR_INVALID, "the clock of a picture is outside 0 to 2 game frames");
    frame.clock_passed = (float)passed;
    return MOTECH_OK;
}

int R_FrameLatch(int player, double yaw, double pitch) {
    if (need_frame() != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    if (player < 0)
        return fail(MOTECH_ERR_INVALID, "the late latch names no player view");
    while (frame.latch_count <= (size_t)player) {
        if (!grow((void **)&frame.latches, &frame.latch_capacity, frame.latch_count, sizeof *frame.latches))
            return fail(MOTECH_ERR_NOMEM, "no memory for the late latch of a player view");
        frame.latches[frame.latch_count++] = (Latch){0};
    }
    frame.latches[player] = (Latch){0};
    if (!isfinite(yaw) || !isfinite(pitch))
        return fail(MOTECH_ERR_INVALID, "the late latch offset is not a finite turn");
    if (fabs(yaw) >= R_PLUGIN_LATCH_LIMIT || fabs(pitch) >= R_PLUGIN_LATCH_LIMIT)
        return MOTECH_ERR_UNSUPPORTED;
    frame.latches[player] = (Latch){.yaw = yaw, .pitch = pitch};
    return MOTECH_OK;
}

/** A direction in the space of the vertices of a pass. */
typedef struct Axis {
    double x, y, z;
} Axis;

static double axis_dot(Axis a, Axis b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

static Axis axis_cross(Axis a, Axis b) {
    return (Axis){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

static Axis axis_scale(Axis a, double by) { return (Axis){a.x * by, a.y * by, a.z * by}; }

/**
 * Turns a direction about an axis.
 *
 * @param v Direction.
 * @param about Axis of unit length.
 * @param angle Radians, right handed.
 * @return The turned direction.
 */
static Axis axis_turn(Axis v, Axis about, double angle) {
    const Axis across = axis_cross(about, v);
    const double c = cos(angle), s = sin(angle), along = axis_dot(about, v) * (1.0 - c);
    return (Axis){v.x * c + across.x * s + about.x * along, v.y * c + across.y * s + about.y * along,
                  v.z * c + across.z * s + about.z * along};
}

/**
 * Moves the camera of a pass back along the step its eye made since the frame before, to where the phase of the picture
 * stands. The view turns with the mouse in every picture, so an eye that only moved when a frame is built would jump under a
 * smooth turn. The pass is the caller's copy.
 *
 * @param pass Copy of a recorded pass.
 */
static void glide_pass(R_Pass *pass) {
    float *m = pass->projection.matrix;
    const double rest = 1.0 - (double)frame.phase;
    const double reach = rest * (fabs((double)pass->step[0]) + fabs((double)pass->step[1]) + fabs((double)pass->step[2]));
    if (pass->held || !(reach > 0.0))
        return;
    /* An eye that stands back by a step sees every point as if the point stood forward by it. */
    double shown[4];
    for (size_t row = 0; row < 4; ++row) {
        shown[row] = (double)m[12 + row];
        for (size_t axis = 0; axis < 3; ++axis)
            shown[row] += rest * (double)pass->step[axis] * (double)m[axis * 4 + row];
        if (!(fabs(shown[row]) <= (double)FLT_MAX))
            return;
    }
    for (size_t row = 0; row < 4; ++row)
        m[12 + row] = (float)shown[row];
}

/**
 * Moves a pass that stands in a menu door across by the slide of the picture, its scissor with it. A scissor edge rounds
 * outward: the page over it cuts the window. The pass is the caller's copy.
 *
 * @param pass Copy of a recorded pass, which covers the whole target.
 * @return False for a pass whose scissor has left the target, which draws nothing.
 */
static bool slide_pass(R_Pass *pass) {
    if (!pass->slides || frame.slide == 0.0f)
        return true;
    if (pass->scissor.enabled) {
        const double from = (double)pass->scissor.x + (double)frame.slide;
        const double left = fmax(floor(from), 0.0);
        const double right = fmin(ceil(from + (double)pass->scissor.width), (double)frame.width);
        if (!(right > left))
            return false;
        pass->scissor.x = (int32_t)left;
        pass->scissor.width = (uint32_t)(right - left);
    }
    /* Clip x runs from -w to w over the width of the target. */
    const float across = 2.0f * frame.slide / (float)frame.width;
    for (size_t column = 0; column < 4; ++column)
        pass->projection.matrix[column * 4] += across * pass->projection.matrix[column * 4 + 3];
    return true;
}

/** The rows of clip x, y and w in a column of a projection. */
static const size_t k_clip_rows[3] = {0, 1, 3};

/**
 * Finds the axes of the camera a pass is seen through. Clip x, y and w of a view through a lens are the distances of a point
 * along three axes from the eye, each times a scale: across the screen, up the screen and into it.
 *
 * @param m Projection of the pass, column major.
 * @param axis Receives the three axes, unit length.
 * @param scale Receives their scales.
 * @return False for a pass that no camera can turn. Clip w has no axis in an orthographic pass or a 2D pass, which hold the view
 *         as it was, and a lens that is sheared is no camera.
 */
static bool pass_axes(const float m[16], Axis axis[3], double scale[3]) {
    static constexpr double SQUARE = 1e-2;
    for (size_t k = 0; k < 3; ++k) {
        const size_t at = k_clip_rows[k];
        const Axis row = {(double)m[at], (double)m[4 + at], (double)m[8 + at]};
        scale[k] = sqrt(axis_dot(row, row));
        if (!(scale[k] > 0.0))
            return false;
        axis[k] = axis_scale(row, 1.0 / scale[k]);
    }
    return !(fabs(axis_dot(axis[0], axis[1])) > SQUARE) && !(fabs(axis_dot(axis[0], axis[2])) > SQUARE) &&
           !(fabs(axis_dot(axis[1], axis[2])) > SQUARE);
}

/**
 * Writes a turned projection back. A lens next to zero overflows: such a pass is no usable camera and stays as built.
 *
 * @param shown The turned projection.
 * @param m Receives it.
 */
static void pass_axes_store(const double shown[16], float m[16]) {
    for (size_t i = 0; i < 16; ++i)
        if (!(fabs(shown[i]) <= (double)FLT_MAX))
            return;
    for (size_t i = 0; i < 16; ++i)
        m[i] = (float)shown[i];
}

/**
 * Says how far the camera of a pass turns from where the pass recorded it: back along the turn its eye made since the frame
 * before, to where the phase of the picture stands, and on by the late latch offset of its player.
 *
 * @param pass Recorded pass.
 * @param yaw Receives the radians to the right.
 * @param pitch Receives the radians up.
 * @return True when the camera turns at all.
 */
static bool pass_turned(const R_Pass *pass, double *yaw, double *pitch) {
    const double rest = 1.0 - (double)frame.phase;
    const bool seated = pass->view > 0U && pass->view <= frame.latch_count;
    const Latch late = seated ? frame.latches[pass->view - 1U] : (Latch){0};
    *yaw = late.yaw - rest * (double)pass->turn[0];
    *pitch = late.pitch - rest * (double)pass->turn[1];
    return *yaw != 0.0 || *pitch != 0.0;
}

/**
 * Turns the camera of a perspective pass in place: back along the turn its eye made since the frame before, to where the phase
 * of the picture stands, and on by the late latch offset of its player. The pass is the caller's copy: the recorded pass that a
 * replay keeps is never written.
 *
 * @param pass Copy of a recorded pass.
 */
static void latch_pass(R_Pass *pass) {
    static const Axis up = {0.0, 1.0, 0.0};
    float *m = pass->projection.matrix;
    double yaw = 0.0;
    double pitch = 0.0;
    if (pass->held || !pass->has_mesh || !pass_turned(pass, &yaw, &pitch))
        return;
    Axis axis[3];
    double scale[3];
    if (!pass_axes(m, axis, scale))
        return;
    /* The game mirrors its picture, so the axis across the screen may point to the other hand. The view pitches about the level
     * axis across it, whatever its roll. Straight up or down there is no level but the one of the screen. */
    const double hand = axis_dot(axis_cross(axis[2], axis[1]), axis[0]) < 0.0 ? -1.0 : 1.0;
    Axis level = axis_cross(axis[2], up);
    const double tilt = sqrt(axis_dot(level, level));
    const double side = axis_dot(level, axis[0]) * hand < 0.0 ? -1.0 : 1.0;
    level = tilt > 1e-6 ? axis_scale(level, side / tilt) : axis_scale(axis[0], hand);
    double shown[16];
    for (size_t i = 0; i < 16; ++i)
        shown[i] = (double)m[i];
    const double depth = (double)m[2] * axis[2].x + (double)m[6] * axis[2].y + (double)m[10] * axis[2].z; /* clip z for one unit into the screen */
    for (size_t k = 0; k < 3; ++k) {
        const Axis turned = axis_turn(axis_turn(axis[k], level, pitch), up, -hand * yaw);
        for (size_t column = 0; column < 4; ++column) {
            const float *const entry = &m[column * 4];
            double along = 0.0;
            for (size_t j = 0; j < 3; ++j)
                along += axis_dot(turned, axis[j]) * (double)entry[k_clip_rows[j]] / scale[j];
            shown[column * 4 + k_clip_rows[k]] = scale[k] * along;
            if (k == 2)
                shown[column * 4 + 2] += depth * (along - (double)entry[3] / scale[2]);
        }
    }
    pass_axes_store(shown, m);
}

bool R_FrameReplayable(void) {
    return frame.bound && !frame.in_frame && frame.replayable;
}

int R_FrameReplay(uint32_t width, uint32_t height) {
    if (frame.in_frame)
        return fail(MOTECH_ERR_INVALID, "a frame is already open");
    if (!frame.bound || !frame.replayable)
        return fail(MOTECH_ERR_INVALID, "no finished frame to replay");
    if (width != frame.width || height != frame.height)
        return fail(MOTECH_ERR_INVALID, "the target size changed since the frame the passes came from");
    drop_draws();
    frame.clear = (MoTechColor){0, 0, 0, 0};
    frame.viewport = (MoTechViewport){0, 0, 0, 0};
    frame.camera = (MoTechCamera){0.0f, 0.0f, 1.0f};
    frame.latch_count = 0;
    frame.phase = 1.0f;
    frame.slide = 0.0f;
    frame.clock_passed = 0.0f;
    frame.in_frame = true;
    return MOTECH_OK;
}

/**
 * Appends a native pass. Native passes draw before the 2D calls of the frame, in submission order, and the ones marked as
 * overlays after them.
 *
 * @param pass Pass to record. Its texture table must be the one the platform holds.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID outside a frame, for an invalid pass or after a 2D call.
 */
int R_FramePass(const R_Pass *pass) {
    if (need_frame() != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    if (frame.draw_count != 0 || frame.batch_active)
        return fail(MOTECH_ERR_INVALID, "native passes must come before the 2D draws of a frame");
    if (!pass)
        return fail(MOTECH_ERR_INVALID, "no pass to record");
    if (frame.unseen)
        return MOTECH_OK;
    if (!grow((void **)&frame.passes, &frame.pass_capacity, frame.pass_count, sizeof *frame.passes))
        return fail(MOTECH_ERR_NOMEM, "no memory to record the pass");
    R_Pass *recorded = &frame.passes[frame.pass_count];
    *recorded = *pass;
    const bool shared = pass->has_mesh && pass->mesh.textures == frame.build.table &&
                        pass->mesh.texture_count == frame.build.table_count;
    const bool known = shared && frame.checked_table == frame.build.table && frame.checked_table;
    if (!R_CheckPass(recorded, known, frame.pass_count > 0 ? recorded - 1 : nullptr))
        return fail(MOTECH_ERR_INVALID, "the pass is not valid");
    if (shared)
        frame.checked_table = frame.build.table;
    ++frame.pass_count;
    frame.native_joined = false;
    return MOTECH_OK;
}

/**
 * Records that the pass builder rebuilt the texture table, so the next build of the frame uploads the new textures.
 * Several changes in one frame upload from the lowest first new texture.
 */
static void note_table_change(void) {
    if (!frame.build.table_changed)
        return;
    frame.checked_table = nullptr;
    frame.upload_first = frame.upload_pending && frame.upload_first < frame.build.first_new ? frame.upload_first
                                                                                              : frame.build.first_new;
    frame.upload_pending = true;
}

/**
 * Brings the texture table of the frame up to the registry.
 *
 * @return MOTECH_OK, or MOTECH_ERR_NOMEM when the table could not be built.
 */
static int sync_table(void) {
    R_CommandList none = {0};
    if (!R_BuildPasses(&none, &frame.build, nullptr, 0, frame.width, frame.height, nullptr, R_TEXFILTER_HARDWARE)) {
        frame.checked_table = nullptr;
        return fail(MOTECH_ERR_NOMEM, "the texture table could not be built");
    }
    note_table_change();
    return MOTECH_OK;
}

/**
 * Joins the recorded native passes into the fewest passes, once for a recording: every picture that shows it, the first and
 * each replay, draws from the joined lists. A moving pass joins no other.
 *
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT when a list refused a pass.
 */
static int join_native(void) {
    static const float none[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    if (frame.native_joined)
        return MOTECH_OK;
    R_BeginKeep(&frame.native[0], none);
    R_BeginKeep(&frame.native[1], none);
    for (size_t i = 0; i < frame.pass_count; ++i) {
        R_Pass *pass = &frame.passes[i];
        /* Passes recorded before the table grew name an older one. Only passes of one table join. */
        if (pass->has_mesh) {
            pass->mesh.textures = frame.build.table;
            pass->mesh.texture_count = frame.build.table_count;
        }
        if (!R_SubmitPass(&frame.native[pass->overlay ? 1 : 0], pass))
            return fail(MOTECH_ERR_CONTRACT, "a native pass was refused by the command list");
    }
    if (!R_ListGroupBatches(&frame.native[0]) || !R_ListGroupBatches(&frame.native[1]))
        return fail(MOTECH_ERR_NOMEM, "no memory to group the batches of the native passes");
    frame.native_joined = true;
    return MOTECH_OK;
}

/**
 * Submits the native passes of one kind in the order they were recorded. The overlays start on a clear depth, so nothing of
 * the world hides them.
 *
 * @param overlay True for the passes that lie over the 2D draws, false for the ones under them.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT when the command list refused a pass.
 */
static int submit_native(bool overlay) {
    const int joined = join_native();
    if (joined != MOTECH_OK)
        return joined;
    const R_CommandList *native = &frame.native[overlay ? 1 : 0];
    bool cleared = !overlay; /* the first overlay that is drawn clears the depth of the page */
    for (size_t i = 0; i < native->pass_count; ++i) {
        /* The table, the place on the way and the late latch are the picture's own, so they go on a copy: the joined pass
         * stays as built. An overlay belongs to the menu and holds the view as it was. */
        R_Pass shown = native->passes[i];
        if (shown.has_mesh) {
            shown.mesh.textures = frame.build.table;
            shown.mesh.texture_count = frame.build.table_count;
        }
        glide_pass(&shown);
        if (!overlay)
            latch_pass(&shown);
        if (!slide_pass(&shown))
            continue;
        if (!cleared)
            shown.clear_flags |= (uint32_t)R_CLEAR_DEPTH;
        cleared = true;
        if (!R_SubmitPass(&frame.commands, &shown))
            return fail(MOTECH_ERR_CONTRACT, "a native pass was refused by the command list");
    }
    return MOTECH_OK;
}

/**
 * Submits the native passes, the 2D draws over them and the overlays, all with the texture table that is held.
 *
 * @param clear Clear colour of the frame.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT when the list was refused.
 */
static int submit_recording(const float clear[4]) {
    int status = submit_native(false);
    if (status != MOTECH_OK)
        return status;
    status = flush_batch();
    if (status != MOTECH_OK)
        return status;
    if (frame.draw_count != 0 &&
        !R_BuildPasses(&frame.commands, &frame.build, (const R_Draw *const *)frame.draws, frame.draw_count, frame.width,
                       frame.height, clear, R_TEXFILTER_HARDWARE))
        return fail(MOTECH_ERR_CONTRACT, "the 2D draws were refused by the pass builder");
    return submit_native(true);
}

/**
 * Turns the recording into one command list and uploads the textures it needs.
 *
 * @return MOTECH_OK with frame.commands ready to draw, MOTECH_ERR_CONTRACT when the list was refused, or
 *         MOTECH_ERR_IO when the platform refused the textures.
 */
static int build_commands(void) {
    if (frame.unseen)
        return fail(MOTECH_ERR_CONTRACT, "a frame that no picture shows was finished");
    const float clear[4] = {(float)frame.clear.r / 255.0f, (float)frame.clear.g / 255.0f,
                            (float)frame.clear.b / 255.0f, (float)frame.clear.a / 255.0f};
    R_BeginKeep(&frame.commands, clear);
    frame.commands.clock_passed = frame.clock_passed;
    const int lights = R_ModelFrameFinish();
    if (lights != MOTECH_OK)
        return lights;
    /* The table goes up to the registry first. A native pass recorded earlier in the frame may hold an older table, which
     * the sync can free, so every native pass is pointed at the final table before the list sees it. */
    int status = sync_table();
    if (status != MOTECH_OK)
        return status;
    R_ModelsPose(frame.phase);
    /* Every texture the frame names was registered before the sync. One that another thread registers from here on would
     * replace the table under the passes that point at it, so the table stays as it is until the list is whole. */
    frame.build.table_held = true;
    status = submit_recording(clear);
    frame.build.table_held = false;
    if (status != MOTECH_OK)
        return status;
    R_ListFoldFills(&frame.commands, frame.width, frame.height);
    if (frame.upload_pending) {
        const R_Mesh resources = R_BuildResources(&frame.build);
        if (!frame.sys->update_resources(&resources, frame.upload_first))
            return fail(MOTECH_ERR_IO, "the platform refused the texture upload");
        frame.upload_pending = false;
    }
    return MOTECH_OK;
}

/**
 * Hands out the texture table of the frame, brought up to the registry, for the native passes of the frame.
 *
 * @param table Receives the table, indexed by texture handle. It stays valid until the next call of this function or the
 *        end of the frame. The frame re-points every native pass at the final table, which only ever grows.
 * @param count Receives the number of textures in the table.
 * @return MOTECH_OK, MOTECH_ERR_INVALID outside a frame or without outputs, or the failure of the table build.
 */
int R_FrameTextures(const R_Texture **table, size_t *count) {
    if (need_frame() != MOTECH_OK || !table || !count)
        return MOTECH_ERR_INVALID;
    const int status = sync_table();
    if (status != MOTECH_OK)
        return status;
    *table = frame.build.table;
    *count = frame.build.table_count;
    return MOTECH_OK;
}

/**
 * Finishes the frame into an immutable packet.
 *
 * @param packet Destination that receives a deep copy of the finished command list.
 * @return MOTECH_OK, MOTECH_ERR_INVALID outside a frame or without a packet, or the failure of the build.
 */
int R_FrameEnd(R_FramePacket *packet) {
    if (need_frame() != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    if (!packet)
        return fail(MOTECH_ERR_INVALID, "no packet to finish the frame into");
    int status = build_commands();
    frame.in_frame = false;
    frame.latch_count = 0;
    if (status == MOTECH_OK && !R_FramePacketCapture(packet, &frame.commands, R_TEXELS_BORROW))
        status = fail(MOTECH_ERR_NOMEM, "no memory to capture the frame packet");
    drop_recording();
    return status;
}

int R_FrameUnseen(void) {
    if (need_frame() != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    frame.unseen = true;
    R_ModelFrameUnseen();
    return MOTECH_OK;
}

int R_FrameDrop(void) {
    if (need_frame() != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    frame.in_frame = false;
    frame.latch_count = 0;
    drop_recording();
    return MOTECH_OK;
}

/**
 * Begins a frame on the table.
 *
 * @param self Unused.
 * @param width Target width in pixels.
 * @param height Target height in pixels.
 * @return Status of R_FrameBegin.
 */
static int api_begin_frame(void *self, uint32_t width, uint32_t height) {
    (void)self;
    return R_FrameBegin(width, height);
}

/**
 * Discards what was drawn so far and sets the clear color of the frame.
 *
 * @param self Unused.
 * @param color Color the whole target is cleared to.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID outside a frame.
 */
static int api_clear(void *self, MoTechColor color) {
    (void)self;
    if (need_frame() != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    drop_recording();
    frame.clear = color;
    return MOTECH_OK;
}

/**
 * Sets the viewport the next draws are relative to and clipped by.
 *
 * @param self Unused.
 * @param viewport Target pixels. A zero width or height selects the whole target.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID outside a frame or for a negative size.
 */
static int api_set_viewport(void *self, MoTechViewport viewport) {
    (void)self;
    if (need_frame() != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    if (viewport.width < 0 || viewport.height < 0)
        return fail(MOTECH_ERR_INVALID, "the viewport has a negative size");
    frame.viewport = viewport;
    return MOTECH_OK;
}

/**
 * Tells whether a 2D camera can be drawn with.
 *
 * @param camera Camera, or nullptr.
 * @return True for a finite offset and a zoom above zero.
 */
static bool camera_ok(const MoTechCamera *camera) {
    if (!camera)
        return false;
    const bool finite = is_number(camera->x) && is_number(camera->y) && is_number(camera->zoom);
    return finite && camera->zoom > 0.0f;
}

/**
 * Sets the 2D camera of the next draws.
 *
 * @param self Unused.
 * @param camera Camera, with a finite offset and a zoom above zero.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID outside a frame or for a bad camera.
 */
static int api_set_camera(void *self, const MoTechCamera *camera) {
    (void)self;
    if (need_frame() != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    if (!camera_ok(camera))
        return fail(MOTECH_ERR_INVALID, "the camera has a non finite value or a zoom of zero or less");
    frame.camera = *camera;
    return MOTECH_OK;
}

/**
 * Draws one rectangle, filled or textured.
 *
 * @param self Unused.
 * @param quad Rectangle in world units with an optional image.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID outside a frame, for a bad rectangle or for an unusable image.
 */
static int api_draw_quad(void *self, const MoTechQuad *quad) {
    (void)self;
    if (need_frame() != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    if (!quad || !rect_ok(quad->dst) || !rect_ok(quad->src))
        return fail(MOTECH_ERR_INVALID, "the quad has a non finite or negative rectangle");
    R_MaterialHandle material;
    const int made = material_for(quad->image, &material);
    if (made != MOTECH_OK)
        return made;
    float uv[4] = {0.0f, 0.0f, 1.0f, 1.0f};
    if (quad->image && quad->src.w != 0.0f && quad->src.h != 0.0f) {
        const float iw = (float)quad->image->width, ih = (float)quad->image->height;
        const bool before = quad->src.x < 0.0f || quad->src.y < 0.0f;
        const bool past = quad->src.x + quad->src.w > iw || quad->src.y + quad->src.h > ih;
        if (before || past)
            return fail(MOTECH_ERR_INVALID, "the source rectangle leaves the image");
        uv[0] = quad->src.x / iw;
        uv[1] = quad->src.y / ih;
        uv[2] = (quad->src.x + quad->src.w) / iw;
        uv[3] = (quad->src.y + quad->src.h) / ih;
    }
    const MoTechViewport viewport = effective_viewport();
    R_Vertex vertices[4];
    put_rect(vertices, quad->dst, uv, quad->color, viewport);
    static const uint32_t indices[6] = {0, 1, 2, 0, 2, 3};
    return push_draw(vertices, 4, indices, 6, material, viewport);
}

/** One axis of a 9 slice part. */
typedef struct {
    float start, size;
} SliceSpan;

/**
 * Cuts one axis of a 9 slice part into three spans for linear sampling. The first and last half texel of the part hold the
 * colour of its outer texel, so no neighbouring part bleeds in, and the middle span maps texels to pixels unchanged.
 *
 * @param dst The part on the target.
 * @param src The part in the image, in texels.
 * @param image_size Size of the image on this axis, in texels.
 * @param at Receives the four positions that bound the spans.
 * @param uv Receives the texture coordinate at each position.
 */
static void slice_axis(SliceSpan dst, SliceSpan src, float image_size, float at[4], float uv[4]) {
    const float half = fminf(0.5f, src.size * 0.5f);
    const float margin = src.size > 0.0f ? dst.size * (half / src.size) : 0.0f;
    at[0] = dst.start;
    at[1] = dst.start + margin;
    at[2] = dst.start + dst.size - margin;
    at[3] = dst.start + dst.size;
    /* A coordinate that stays the same across a quad has no derivative, and anisotropic sampling of it can return nothing.
     * The held spans therefore lean by 1/256 texel, less than one step of an 8 bit colour. */
    const float lean = half > 0.0f ? 1.0f / 256.0f : 0.0f;
    uv[0] = (src.start + half - lean) / image_size;
    uv[1] = (src.start + half) / image_size;
    uv[2] = (src.start + src.size - half) / image_size;
    uv[3] = (src.start + src.size - half + lean) / image_size;
}

/**
 * Tells whether one border width of a 9 slice can be drawn.
 *
 * @param width The width.
 * @return True for a finite one that is not negative.
 */
static bool inset_ok(float width) { return is_number(width) && width >= 0.0f; }

/**
 * Tells whether the borders of a 9 slice can be drawn.
 *
 * @param border The borders.
 * @return True when all four can.
 */
static bool insets_ok(MoTechInsets border) {
    const bool first_pair = inset_ok(border.left) && inset_ok(border.top);
    return first_pair && inset_ok(border.right) && inset_ok(border.bottom);
}

/**
 * Draws a 9 slice panel as nine textured parts in one draw, each part clamped to its own texels.
 *
 * @param self Unused.
 * @param slice Panel with its image and borders.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID outside a frame, without an image or for a bad rectangle or border.
 */
static int api_draw_9slice(void *self, const MoTech9Slice *slice) {
    (void)self;
    if (need_frame() != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    if (!slice || !slice->image)
        return fail(MOTECH_ERR_INVALID, "a 9 slice needs an image");
    if (!rect_ok(slice->dst) || !insets_ok(slice->dst_border) || !insets_ok(slice->src_border))
        return fail(MOTECH_ERR_INVALID, "the 9 slice has a non finite or negative rectangle or border");
    R_MaterialHandle material;
    const int made = material_for(slice->image, &material);
    if (made != MOTECH_OK)
        return made;
    const float iw = (float)slice->image->width, ih = (float)slice->image->height;
    MoTechRect src_parts[9], dst_parts[9];
    motech_ui_nine_slice((MoTechRect){0.0f, 0.0f, iw, ih}, slice->src_border, src_parts);
    motech_ui_nine_slice(slice->dst, slice->dst_border, dst_parts);
    const MoTechViewport viewport = effective_viewport();
    R_Vertex vertices[9 * 9 * 4] = {0};
    uint32_t indices[9 * 9 * 6] = {0};
    for (uint32_t cell = 0; cell < 9 * 9; ++cell) {
        const MoTechRect t = src_parts[cell / 9], d_part = dst_parts[cell / 9];
        const uint32_t column = cell % 9 % 3, row = cell % 9 / 3;
        float x[4], y[4], u[4], v[4];
        slice_axis((SliceSpan){d_part.x, d_part.w}, (SliceSpan){t.x, t.w}, iw, x, u);
        slice_axis((SliceSpan){d_part.y, d_part.h}, (SliceSpan){t.y, t.h}, ih, y, v);
        const MoTechRect rect = {x[column], y[row], x[column + 1] - x[column], y[row + 1] - y[row]};
        const float uv[4] = {u[column], v[row], u[column + 1], v[row + 1]};
        put_rect(&vertices[(size_t)cell * 4], rect, uv, slice->color, viewport);
        const uint32_t base = cell * 4;
        const uint32_t quad[6] = {base, base + 1, base + 2, base, base + 2, base + 3};
        memcpy(&indices[(size_t)cell * 6], quad, sizeof quad);
    }
    return push_draw(vertices, sizeof vertices / sizeof *vertices, indices, sizeof indices / sizeof *indices, material,
                     viewport);
}

/**
 * Finds the corners of one triangle of a mesh.
 *
 * @param mesh The mesh.
 * @param tri Index of the triangle.
 * @param corner Receives the three corners.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for an index past the vertices or a corner that is not finite.
 */
static int mesh_triangle(const MoTechMesh *mesh, size_t tri, const MoTechVertex *corner[3]) {
    for (size_t k = 0; k < 3; ++k) {
        const size_t at = mesh->indices ? mesh->indices[tri * 3 + k] : tri * 3 + k;
        if (at >= mesh->vertex_count)
            return fail(MOTECH_ERR_INVALID, "a mesh index points past the vertices");
        corner[k] = &mesh->vertices[at];
        if (!is_number(corner[k]->x) || !is_number(corner[k]->y))
            return fail(MOTECH_ERR_INVALID, "a mesh vertex is not finite");
    }
    return MOTECH_OK;
}

/**
 * Writes the triangles of a mesh as vertices in clip space, each corner with a vertex of its own.
 *
 * @param mesh The mesh.
 * @param corners Number of its corners, a multiple of three.
 * @param viewport Viewport the vertices are written for.
 * @param vertices Receives the vertices.
 * @param indices Receives their indices.
 * @return MOTECH_OK or the refusal of a triangle.
 */
static int mesh_flatten(const MoTechMesh *mesh, size_t corners, MoTechViewport viewport, R_Vertex *vertices,
                        uint32_t *indices) {
    for (size_t tri = 0; tri < corners / 3; ++tri) {
        const MoTechVertex *corner[3];
        const int status = mesh_triangle(mesh, tri, corner);
        if (status != MOTECH_OK)
            return status;
        for (size_t k = 0; k < 3; ++k) {
            put_vertex(&vertices[tri * 3 + k], (const float[2]){corner[k]->x, corner[k]->y},
                       (const float[2]){0.0f, 0.0f}, corner[0]->color, viewport);
            indices[tri * 3 + k] = (uint32_t)(tri * 3 + k);
        }
    }
    return MOTECH_OK;
}

/**
 * Draws flat shaded triangles, each filled with the color of its first vertex.
 *
 * @param self Unused.
 * @param mesh Vertices and optional indices.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID outside a frame, for a count that is not a multiple of three or an
 *         index past the vertices.
 */
static int api_draw_mesh(void *self, const MoTechMesh *mesh) {
    (void)self;
    if (need_frame() != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    const bool hollow = mesh && mesh->vertex_count && !mesh->vertices;
    if (!mesh || hollow)
        return fail(MOTECH_ERR_INVALID, "the mesh has no vertices");
    const size_t corners = mesh->indices ? mesh->index_count : mesh->vertex_count;
    if (corners % 3 != 0)
        return fail(MOTECH_ERR_INVALID, "a mesh needs a multiple of three corners");
    if (corners == 0)
        return MOTECH_OK;
    if (corners > UINT32_MAX || corners > SIZE_MAX / sizeof(R_Vertex))
        return fail(MOTECH_ERR_NOMEM, "the mesh is too large");
    R_Vertex *vertices = calloc(corners, sizeof *vertices);
    uint32_t *indices = calloc(corners, sizeof *indices);
    if (!vertices || !indices) {
        free(vertices);
        free(indices);
        return fail(MOTECH_ERR_NOMEM, "no memory for the mesh");
    }
    const MoTechViewport viewport = effective_viewport();
    int status = mesh_flatten(mesh, corners, viewport, vertices, indices);
    R_MaterialHandle material = R_MATERIAL_NONE;
    if (status == MOTECH_OK)
        status = material_for(nullptr, &material);
    if (status == MOTECH_OK)
        status = push_draw(vertices, corners, indices, corners, material, viewport);
    free(vertices);
    free(indices);
    return status;
}

/**
 * Tells the performance log what the picture just built asked of the renderer.
 */
static void note_picture(void) {
    if (!Sys_PerfEnabled())
        return;
    SysPerfPicture picture = {.passes = frame.commands.pass_count};
    for (size_t i = 0; i < frame.commands.pass_count; ++i) {
        const R_Pass *pass = &frame.commands.passes[i];
        if (!pass->has_mesh)
            continue;
        picture.batches += pass->mesh.batch_count;
        picture.vertices += pass->mesh.vertex_count;
        picture.indices += pass->mesh.index_count;
    }
    Sys_PerfNotePicture(&picture);
}

/**
 * Reads the text of a whole number cvar that holds one of a few values.
 *
 * @param text Cvar text.
 * @param out Receives the number.
 * @return True for digits alone, at most four of them.
 */
static bool picture_number(const char *text, uint32_t *out) {
    uint32_t number = 0;
    size_t digits = 0;
    for (; text[digits]; ++digits) {
        if (text[digits] < '0' || text[digits] > '9' || digits >= 4)
            return false;
        number = number * 10u + (uint32_t)(text[digits] - '0');
    }
    *out = number;
    return digits != 0;
}

/**
 * Reads the way edges are smoothed.
 *
 * @param method Text of r_aaMethod.
 * @param out Receives it.
 * @return False for a text that names no way.
 */
static bool picture_method(const char *method, PictureSettings *out) {
    out->supersample = !strcmp(method, "ssaa");
    out->multisample = !strcmp(method, "msaa");
    out->fxaa = !strcmp(method, "fxaa");
    const bool sampled = out->supersample || out->multisample;
    return sampled || out->fxaa || strcmp(method, "0") == 0;
}

/**
 * Reads the count of lines the picture is drawn with.
 *
 * @param text Text of r_renderLines.
 * @param out Receives the count, 0 for that of the frame.
 * @return False for a text that is no count the renderer draws.
 */
static bool picture_lines(const char *text, uint32_t *out) {
    if (!picture_number(text, out))
        return false;
    const bool ranged = *out >= R_PLUGIN_LINES_MIN && *out <= R_PLUGIN_LINES_MAX;
    return *out == 0 || ranged;
}

/**
 * Reads the level of the smoothing.
 *
 * @param text Text of r_msaa.
 * @param out Receives it.
 * @return False for a text that is no level.
 */
static bool picture_level(const char *text, uint32_t *out) {
    if (!picture_number(text, out))
        return false;
    const bool low = *out == 0 || *out == 2;
    return low || *out == 4 || *out == 8;
}

/**
 * Reads the four picture cvars. A value outside its setting is refused, never replaced.
 *
 * @param out Receives the settings.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a cvar that is not registered or MOTECH_ERR_INVALID for a bad value.
 */
static int read_picture(PictureSettings *out) {
    const MoTechCvarRegistry *cvars = motech_engine_cvars(Sys_Engine());
    const char *lines = Sys_CvarText(cvars, "r_renderLines");
    const char *method = Sys_CvarText(cvars, "r_aaMethod");
    const char *level = Sys_CvarText(cvars, "r_msaa");
    const char *blur = Sys_CvarText(cvars, "r_renderScaleSmooth");
    const bool sized = lines && method;
    const bool smoothed = level && blur;
    if (!sized || !smoothed)
        return fail(MOTECH_ERR_NOT_FOUND, "a picture cvar is not registered");
    if (!picture_lines(lines, &out->lines))
        return fail(MOTECH_ERR_INVALID, "r_renderLines is not 0 or a count of lines");
    if (!picture_method(method, out))
        return fail(MOTECH_ERR_INVALID, "r_aaMethod is not 0, fxaa, msaa or ssaa");
    if (!picture_level(level, &out->samples))
        return fail(MOTECH_ERR_INVALID, "r_msaa is not 0, 2, 4 or 8");
    uint32_t smooth = 0;
    if (!picture_number(blur, &smooth) || smooth > 1)
        return fail(MOTECH_ERR_INVALID, "r_renderScaleSmooth is not 0 or 1");
    out->vi_blur = smooth != 0;
    return MOTECH_OK;
}

/**
 * The size the picture of a frame is drawn at. A fixed count of lines keeps the aspect of the frame. Supersampling then
 * multiplies the pixels by the level, as far as the longest side of a supersampled target allows.
 *
 * @param picture Settings of the frame.
 * @param width Receives the target width.
 * @param height Receives the target height.
 */
static void picture_size(const PictureSettings *picture, uint32_t *width, uint32_t *height) {
    uint64_t w = frame.width, h = frame.height;
    if (picture->lines != 0) {
        w = ((uint64_t)frame.width * picture->lines + frame.height / 2u) / frame.height;
        w = w ? w : 1u;
        h = picture->lines;
        if (w > R_PLUGIN_TARGET_EDGE) {
            h = h * R_PLUGIN_TARGET_EDGE / w;
            h = h ? h : 1u;
            w = R_PLUGIN_TARGET_EDGE;
        }
    }
    if (picture->supersample && picture->samples > 1) {
        const double longest = (double)(w > h ? w : h);
        const double factor = fmin(sqrt((double)picture->samples), (double)R_PLUGIN_SUPERSAMPLE_EDGE / longest);
        if (factor > 1.0) {
            w = (uint64_t)llround((double)w * factor);
            h = (uint64_t)llround((double)h * factor);
        }
    }
    *width = (uint32_t)w;
    *height = (uint32_t)h;
}

/**
 * Moves the viewport and scissor of the first passes of a built list from the size of the frame to the size they are drawn
 * at. The recorded passes a replay keeps are not written.
 *
 * @param list The built list.
 * @param count How many of its first passes move.
 * @param width Width they are drawn at.
 * @param height Height they are drawn at.
 */
static void scale_commands(R_CommandList *list, size_t count, uint32_t width, uint32_t height) {
    const R_TargetSize from = {frame.width, frame.height}, to = {width, height};
    for (size_t i = 0; i < count; ++i)
        R_ScalePassView(&list->passes[i], from, to);
}

/**
 * Tells whether a supersampled picture has more lines than the window shows. Such a picture is averaged on the way down,
 * since a point sample would throw away the pixels supersampling drew.
 *
 * @param picture Settings of the frame.
 * @param lines Lines of the target.
 * @return True when the way to the window must filter whatever the blur says.
 */
static bool resolves_down(const PictureSettings *picture, uint32_t lines) {
    uint32_t width = 0, height = 0;
    if (!picture->supersample || picture->samples <= 1)
        return false;
    if (!frame.sys->video_size || !frame.sys->video_size(&width, &height))
        height = frame.height; /* no window to ask: the frame is what is shown */
    return lines > height;
}

/**
 * Puts the sample count into force. Supersampling draws one sample a pixel. The platform takes the level back when the method
 * leaves it, and is left to the live settings under every other method.
 *
 * @param picture The settings.
 * @return MOTECH_OK, MOTECH_ERR_UNSUPPORTED or MOTECH_ERR_IO.
 */
static int apply_samples(const PictureSettings *picture) {
    if (!picture->supersample && !frame.msaa_suppressed)
        return MOTECH_OK;
    if (!frame.sys->set_msaa)
        return fail(MOTECH_ERR_UNSUPPORTED, "the platform cannot set the sample count");
    const uint32_t samples = picture->multisample && picture->samples != 0 ? picture->samples : 1u;
    if (!frame.sys->set_msaa(samples))
        return fail(MOTECH_ERR_IO, "the platform refused the sample count");
    frame.msaa_suppressed = picture->supersample;
    return MOTECH_OK;
}

/**
 * Puts the output filter into force.
 *
 * @param smooth True to filter the picture as it is shown.
 * @return MOTECH_OK, MOTECH_ERR_UNSUPPORTED or MOTECH_ERR_IO.
 */
static int apply_filter(bool smooth) {
    if (!frame.sys->set_world_smooth)
        return smooth ? fail(MOTECH_ERR_UNSUPPORTED, "the platform cannot filter its output") : MOTECH_OK;
    if (!frame.sys->set_world_smooth(smooth ? 1 : 0))
        return fail(MOTECH_ERR_IO, "the platform refused the output filter");
    return MOTECH_OK;
}

/**
 * Moves the staged world passes to a target of their own size and gives the frame its size back.
 *
 * @param drawn_w Width of the world target.
 * @param drawn_h Height of the world target.
 * @return MOTECH_OK or MOTECH_ERR_IO.
 */
static int apply_world_target(uint32_t drawn_w, uint32_t drawn_h) {
    if (!frame.sys->set_render_size(frame.width, frame.height))
        return fail(MOTECH_ERR_IO, "the platform refused the frame size back");
    scale_commands(&frame.composite.list, frame.composite.world_count, drawn_w, drawn_h);
    frame.composite.list.world_width = drawn_w;
    frame.composite.list.world_height = drawn_h;
    return MOTECH_OK;
}

/**
 * Reads the picture settings and puts the sample count into force.
 *
 * @param picture Receives the settings.
 * @return MOTECH_OK or the refusal of a setting.
 */
static int picture_begin(PictureSettings *picture) {
    const int status = read_picture(picture);
    return status == MOTECH_OK ? apply_samples(picture) : status;
}

/**
 * Puts the picture settings into force for the built frame: the samples, the size of the target and the output filter.
 * Without a host there are no settings and the frame draws as recorded. A fixed count of lines or FXAA draws the world alone: the
 * list is staged into world and UI passes, and the target keeps the frame's size.
 *
 * @param list Receives the list to draw.
 * @param width Receives the width of the target.
 * @param height Receives the height of the target.
 * @return MOTECH_OK, the refusal of a setting, MOTECH_ERR_UNSUPPORTED for a platform without the call a setting needs or
 *         MOTECH_ERR_IO when the platform refused it.
 */
static int apply_picture(const R_CommandList **list, uint32_t *width, uint32_t *height) {
    *list = &frame.commands;
    *width = frame.width;
    *height = frame.height;
    if (!Sys_Host())
        return MOTECH_OK;
    PictureSettings picture = {0};
    int status = picture_begin(&picture);
    if (status != MOTECH_OK)
        return status;
    uint32_t drawn_w = 0, drawn_h = 0;
    picture_size(&picture, &drawn_w, &drawn_h);
    status = apply_filter(picture.vi_blur || resolves_down(&picture, drawn_h));
    if (status != MOTECH_OK)
        return status;
    const bool own_target = picture.lines != 0 || picture.fxaa;
    if (drawn_w == frame.width && drawn_h == frame.height && !picture.fxaa)
        return MOTECH_OK;
    if (own_target) {
        const int staged = R_CompositeStage(&frame.composite, &frame.commands, frame.width, frame.height, picture.fxaa);
        if (staged == MOTECH_ERR_NOT_FOUND)
            return MOTECH_OK; /* no world in this frame: all of it is UI and draws at the frame's size */
        if (staged != MOTECH_OK)
            return fail(staged, "the frame could not be split into world and UI passes");
    }
    /* The platform cuts a size past the device limit, so the size it holds is the one the passes move to. */
    if (!frame.sys->set_render_size(drawn_w, drawn_h) || !frame.sys->render_target_size(&drawn_w, &drawn_h))
        return fail(MOTECH_ERR_UNSUPPORTED, "the platform refused the render resolution");
    if (own_target) {
        *list = &frame.composite.list;
        return apply_world_target(drawn_w, drawn_h);
    }
    *width = drawn_w;
    *height = drawn_h;
    scale_commands(&frame.commands, frame.commands.pass_count, drawn_w, drawn_h);
    return MOTECH_OK;
}

/**
 * Finishes the frame, draws it and presents it. Inline on this thread when r_smp is 0, through the render thread when 1.
 *
 * @param self Unused.
 * @return MOTECH_OK, MOTECH_ERR_INVALID outside a frame, or the failure of the build or the platform.
 */
static int api_end_frame(void *self) {
    (void)self;
    if (need_frame() != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    const int built = build_commands();
    frame.in_frame = false;
    frame.latch_count = 0;
    int status = built;
    uint32_t width = frame.width, height = frame.height;
    if (built == MOTECH_OK) {
        note_picture();
        const R_CommandList *list = nullptr;
        status = apply_picture(&list, &width, &height);
        if (status == MOTECH_OK) {
            if (!frame.sys->render(list))
                status = fail(MOTECH_ERR_IO, "the platform refused the frame");
            else if (!frame.sys->present())
                status = fail(MOTECH_ERR_IO, "the platform could not present the frame");
        }
        /* The game and its menus lay out against the size the frame began with until the next one begins. Present has
         * drained the render thread, so this costs no wait. */
        const bool resized = width != frame.width || height != frame.height;
        if (resized && !frame.sys->set_render_size(frame.width, frame.height))
            status = fail(MOTECH_ERR_IO, "the platform refused the frame size back");
    }
    drop_draws();
    /* A menu only frame has no native pass, and its replay draws the menus afresh over an empty world all the same. */
    frame.replayable = status == MOTECH_OK;
    if (status != MOTECH_OK) {
        frame.pass_count = 0;
        frame.native_joined = false;
    }
    if (status == MOTECH_OK) {
        frame.have_picture = true;
        frame.picture_width = width;
        frame.picture_height = height;
    }
    return status;
}

/**
 * Copies the last finished frame as RGBA8, top row first.
 *
 * @param self Unused.
 * @param out Destination, or nullptr to ask for the size.
 * @param capacity Bytes available in out.
 * @param width Receives the frame width.
 * @param height Receives the frame height.
 * @return MOTECH_OK, MOTECH_ERR_FULL when out is nullptr or too small, MOTECH_ERR_INVALID before a frame finished,
 *         MOTECH_ERR_IO when the platform cannot read the picture back or MOTECH_ERR_CONTRACT when its size differs.
 */
static int api_readback_rgba(void *self, uint8_t *out, size_t capacity, uint32_t *width, uint32_t *height) {
    (void)self;
    if (!frame.have_picture)
        return fail(MOTECH_ERR_INVALID, "no finished frame to read back");
    if (width)
        *width = frame.picture_width;
    if (height)
        *height = frame.picture_height;
    const size_t need = (size_t)frame.picture_width * frame.picture_height * 4u;
    if (!out || capacity < need)
        return MOTECH_ERR_FULL;
    unsigned char *rgb = nullptr;
    uint32_t w = 0, h = 0;
    if (!frame.sys->capture_to_memory(&rgb, &w, &h) || !rgb)
        return fail(MOTECH_ERR_IO, "the platform could not read the frame back");
    int status = MOTECH_OK;
    if (w != frame.picture_width || h != frame.picture_height) {
        status = fail(MOTECH_ERR_CONTRACT, "the readback size differs from the frame size");
    } else {
        for (size_t i = 0; i < (size_t)w * h; ++i) {
            out[i * 4 + 0] = rgb[i * 3 + 0];
            out[i * 4 + 1] = rgb[i * 3 + 1];
            out[i * 4 + 2] = rgb[i * 3 + 2];
            out[i * 4 + 3] = 255;
        }
    }
    frame.sys->free_capture(rgb);
    return status;
}

/**
 * The 2D and frame renderer table.
 *
 * @return The static table, which every callback of motech_renderer_api_complete is set in.
 */
const MoTechRendererApi *R_RendererApi(void) {
    static const MoTechRendererApi api = {
        .self = nullptr,
        .begin_frame = api_begin_frame,
        .clear = api_clear,
        .set_viewport = api_set_viewport,
        .set_camera = api_set_camera,
        .draw_quad = api_draw_quad,
        .draw_9slice = api_draw_9slice,
        .draw_mesh = api_draw_mesh,
        .end_frame = api_end_frame,
        .readback_rgba = api_readback_rgba,
    };
    return &api;
}

/**
 * The plugin descriptor of the renderer.
 *
 * @return Descriptor of kind MOTECH_PLUGIN_RENDERER that points at R_RendererApi.
 */
MoTechPluginInfo R_Plugin(void) {
    return (MoTechPluginInfo){
        .table = {(uint32_t)sizeof(MoTechPluginInfo),
                  ((uint32_t)MOTECH_ABI_MAJOR << 16u) | (uint32_t)MOTECH_ABI_MINOR},
        .kind = MOTECH_PLUGIN_RENDERER,
        .api_size = sizeof(MoTechRendererApi),
        .name = R_PLUGIN_NAME,
        .api = R_RendererApi(),
    };
}
