/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_present.h"
#include "renderer/r_public.h"
#include "sys_frame_ring.h"
#include "sys_pipeline_states.h"
#include "sys_prewarm_budget.h"
#include "sys_prewarm_pace.h"
#include "sys_progress_bar.h"
#include "sys_local.h"
#include "sys_video_policy.h"
#include "sys_video_window.h"
#include "sys_world_seal.h"
#include "seal_frag.h"
#include "seal_vert.h"
#include "triangle_frag.h"
#include "triangle_vert.h"
#include <fenv.h>
#include <math.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

SDL_Window *sys_window;
/* What the GPU path is inside right now, for the hang report: a frame that never completes names its stage. */
static _Atomic(const char *) video_stage = "idle";
const char *Sys_VideoStage(void) { return atomic_load(&video_stage); }
static SDL_GPUDevice *device;
static SDL_GPUShader *vertex_shader;
static SDL_GPUShader *fragment_shader;
enum { kBlendModes = 7, kSampleKinds = 4 };
/* By sample count (1, 2, 4, 8), depth test, depth write, cull and blend. Made when first used or by prewarm. */
static SDL_GPUGraphicsPipeline *pipelines[kSampleKinds][2][2][3][kBlendModes];
/* Render scale and MSAA. The render target is the window times the scale, or the fixed size. With MSAA the passes draw
 * into msaa_color and msaa_depth and resolve into color_target, which capture and the present blit read. */
static float render_scale = 1.0f;
static uint32_t fixed_width, fixed_height;
static uint32_t msaa_samples = 1;
static SDL_GPUTexture *msaa_color;
static Sys_LifecycleHook lifecycle_hook;
static void *lifecycle_context;
static uint64_t lifecycle_epoch;
static SDL_AtomicInt window_paused;
static SDL_AtomicInt cached_window_w;
static SDL_AtomicInt cached_window_h;
/* An armed capture: a download made inside the frame that draws, read once its fence has signalled. */
static SDL_GPUTransferBuffer *armed_download;
static SDL_GPUFence *armed_fence;
static uint32_t armed_width, armed_height;
static bool armed_request;
/* Per pass offsets, kept across frames so a frame allocates nothing. */
static uint32_t *pass_scratch;
static size_t pass_scratch_capacity;
static SDL_GPUSampler *samplers[3][3][2];
typedef struct {
    SDL_GPUTexture **textures;
    size_t texture_count;
    SDL_GPUTexture *white;
    const R_Texture *source_textures;
    bool ready;
} RenderResources;
static RenderResources resources;
static SDL_GPUTexture *default_white;
static SDL_GPUTextureFormat depth_format;
static SDL_GPUTexture *color_target;
static SDL_GPUTexture *depth_target;
/* The world seal (sys_world_seal.h): its shaders and pipeline, the copy of the colour target it reads while it writes the
 * target, a point sampler, the frame's runs, and whether the depth target can be sampled (a single sampled target whose
 * depth format the device samples; a multisampled frame resolves partly covered pixels itself and is not sealed). */
static SDL_GPUShader *seal_vertex_shader;
static SDL_GPUShader *seal_fragment_shader;
static SDL_GPUGraphicsPipeline *seal_pipeline;
static SDL_GPUTexture *seal_copy;
static SDL_GPUSampler *seal_sampler;
static SysSealRange *seal_ranges;
static size_t seal_range_count, seal_range_capacity;
static bool depth_sampled;
static SDL_GPUBuffer *vertex_buffer;
static SDL_GPUBuffer *index_buffer;
static SDL_GPUTransferBuffer *vertex_transfer;
static SDL_GPUTransferBuffer *index_transfer;
static uint32_t vertex_capacity;
static uint32_t index_capacity;
/* The lit passes' normals, and the frame's lights and shadow casters, as storage buffers. They always exist, a few bytes
 * when nothing is lit, so every pass has something bound. None has a fixed count. */
static SDL_GPUBuffer *normal_buffer;
static SDL_GPUBuffer *light_buffer;
static SDL_GPUBuffer *caster_buffer;
static SDL_GPUTransferBuffer *normal_transfer;
static SDL_GPUTransferBuffer *light_transfer;
static SDL_GPUTransferBuffer *caster_transfer;
static uint32_t normal_capacity;
static uint32_t light_capacity;
static uint32_t caster_capacity;
static uint32_t target_width;
static uint32_t target_height;
static bool claimed;
/* The prewarm asks for the swapchain image without waiting for it: a window that is not shown yet may never give one, and
 * a wait would hold the whole start. A frame that got none is skipped and says so here, and the prewarm tries again. */
static bool prewarm_no_wait;
static bool frame_skipped;
/* The frames in flight of an offscreen target, which has no swapchain to pace the loop (sys_frame_ring.h). */
static SysFrameRing offscreen_ring;
static bool offscreen_wait(void *context, void *fence) {
    (void)context;
    SDL_GPUFence *waited = fence;
    return SDL_WaitForGPUFences(device, true, &waited, 1);
}
static void offscreen_release(void *context, void *fence) {
    (void)context;
    SDL_ReleaseGPUFence(device, fence);
}
static bool offscreen_signaled(void *context, void *fence) {
    (void)context;
    return SDL_QueryGPUFence(device, fence);
}
static const SysFrameRingOps offscreen_ring_ops = {offscreen_wait, offscreen_release, NULL, offscreen_signaled};
static bool has_frame;
static R_RenderStats last_stats;
static bool has_stats;
/* What the GPU path did over the last few seconds, written to the log (sys_video_window.h). */
static SysVideoWindow video_window;
static void video_window_log(uint64_t now_ns) {
    if (!sys_video_window_due(&video_window, now_ns))
        return;
    char line[640];
    (void)sys_video_window_report(&video_window, now_ns, line, sizeof line);
    Sys_Log(line);
}
static char last_error[512];
static bool video_fail(const char *stage) {
    char message[512];
    const char *detail = SDL_GetError();
    (void)snprintf(message, sizeof(message), "video: %s: %s", stage,
                   detail && *detail ? detail : "no SDL error detail");
    Sys_Log(message);
    (void)snprintf(last_error, sizeof(last_error), "%s", message);
    return false;
}
void Sys_GetLastError(char *buffer, size_t size) {
    if (!buffer || !size)
        return;
    (void)snprintf(buffer, size, "%s", last_error);
    last_error[0] = '\0';
}
static bool submit_after_acquire_failed(SDL_GPUCommandBuffer *buffer, const char *stage) {
    (void)video_fail(stage);
    if (!SDL_SubmitGPUCommandBuffer(buffer))
        (void)video_fail("submit acquired swapchain after failure");
    return false;
}

static SDL_GPUShader *create_shader(const unsigned char *bytes, size_t size,
                                    SDL_GPUShaderStage stage, uint32_t uniforms,
                                    uint32_t samplers_count, uint32_t storage_buffers) {
    const SDL_GPUShaderCreateInfo info = {.code_size = size,
                                          .code = bytes,
                                          .entrypoint = "main",
                                          .format = SDL_GPU_SHADERFORMAT_SPIRV,
                                          .stage = stage,
                                          .num_uniform_buffers = uniforms,
                                          .num_samplers = samplers_count,
                                          .num_storage_buffers = storage_buffers};
    return SDL_CreateGPUShader(device, &info);
}

static SDL_GPUSampleCount sample_count_enum(uint32_t samples) {
    return samples == 8 ? SDL_GPU_SAMPLECOUNT_8 : samples == 4 ? SDL_GPU_SAMPLECOUNT_4
           : samples == 2 ? SDL_GPU_SAMPLECOUNT_2 : SDL_GPU_SAMPLECOUNT_1;
}
static uint32_t sample_kind(uint32_t samples) { return samples == 8 ? 3u : samples == 4 ? 2u : samples == 2 ? 1u : 0u; }

/* The render target size for a swapchain of width by height. Done in double and cut to the API's 32 bit edge, so a scale
 * that overflows is refused and never wraps. */
static bool render_size_for(uint32_t width, uint32_t height, uint32_t *out_w, uint32_t *out_h) {
    if (fixed_width && fixed_height) {
        *out_w = fixed_width;
        *out_h = fixed_height;
        return true;
    }
    const double w = floor((double)width * (double)render_scale + 0.5);
    const double h = floor((double)height * (double)render_scale + 0.5);
    if (!(w >= 1.0 && h >= 1.0 && w <= 4294967295.0 && h <= 4294967295.0))
        return false;
    *out_w = (uint32_t)w;
    *out_h = (uint32_t)h;
    return true;
}

static uint32_t target_msaa = 1;
/* A target size the device could not make is remembered, so a frame loop at 10000 frames a second neither retries the
 * allocation nor writes the same log line every frame. Asking for another scale, size or sample count forgets it. */
static uint32_t failed_width, failed_height, failed_msaa;
static bool ensure_target(uint32_t width, uint32_t height) {
    if (color_target && width == target_width && height == target_height && target_msaa == msaa_samples)
        return true;
    if (failed_width && width == failed_width && height == failed_height && msaa_samples == failed_msaa)
        return false;
    if ((uint64_t)width * height > (UINT64_MAX / 16u))
        return video_fail("render target size overflows");
    const SDL_GPUTextureCreateInfo color_info = {.type = SDL_GPU_TEXTURETYPE_2D,
                                                 .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                                                 .usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET |
                                                          SDL_GPU_TEXTUREUSAGE_SAMPLER,
                                                 .width = width,
                                                 .height = height,
                                                 .layer_count_or_depth = 1,
                                                 .num_levels = 1,
                                                 .sample_count = SDL_GPU_SAMPLECOUNT_1};
    SDL_GPUTextureCreateInfo depth_info = color_info;
    depth_info.format = depth_format;
    depth_info.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    depth_info.sample_count = sample_count_enum(msaa_samples);
    /* The world seal reads the depth of a single sampled target, when the device samples its depth format. */
    const bool seal_depth = msaa_samples == 1 && seal_fragment_shader &&
                            SDL_GPUTextureSupportsFormat(device, depth_format, SDL_GPU_TEXTURETYPE_2D,
                                                         SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET |
                                                             SDL_GPU_TEXTUREUSAGE_SAMPLER);
    if (seal_depth)
        depth_info.usage |= SDL_GPU_TEXTUREUSAGE_SAMPLER;
    SDL_GPUTextureCreateInfo msaa_info = color_info;
    msaa_info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    msaa_info.sample_count = sample_count_enum(msaa_samples);
    SDL_GPUTextureCreateInfo copy_info = color_info;
    copy_info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    SDL_GPUTexture *new_color = SDL_CreateGPUTexture(device, &color_info);
    SDL_GPUTexture *new_depth = SDL_CreateGPUTexture(device, &depth_info);
    SDL_GPUTexture *new_msaa = msaa_samples > 1 ? SDL_CreateGPUTexture(device, &msaa_info) : NULL;
    SDL_GPUTexture *new_copy = seal_depth ? SDL_CreateGPUTexture(device, &copy_info) : NULL;
    if (!new_color || !new_depth || (msaa_samples > 1 && !new_msaa) || (seal_depth && !new_copy)) {
        if (new_color)
            SDL_ReleaseGPUTexture(device, new_color);
        if (new_depth)
            SDL_ReleaseGPUTexture(device, new_depth);
        if (new_msaa)
            SDL_ReleaseGPUTexture(device, new_msaa);
        if (new_copy)
            SDL_ReleaseGPUTexture(device, new_copy);
        failed_width = width;
        failed_height = height;
        failed_msaa = msaa_samples;
        return video_fail("create render targets");
    }
    if (color_target)
        SDL_ReleaseGPUTexture(device, color_target);
    if (depth_target)
        SDL_ReleaseGPUTexture(device, depth_target);
    if (msaa_color)
        SDL_ReleaseGPUTexture(device, msaa_color);
    if (seal_copy)
        SDL_ReleaseGPUTexture(device, seal_copy);
    color_target = new_color;
    depth_target = new_depth;
    msaa_color = new_msaa;
    seal_copy = new_copy;
    depth_sampled = seal_depth;
    target_width = width;
    target_height = height;
    target_msaa = msaa_samples;
    has_frame = false;
    return true;
}

static bool grow_pair(SDL_GPUBuffer **gpu, SDL_GPUTransferBuffer **transfer, uint32_t *capacity,
                      uint32_t bytes, SDL_GPUBufferUsageFlags usage) {
    if (bytes <= *capacity)
        return true;
    /* Doubled in 64 bits and cut to the API's 32 bit size: a 32 bit doubling past 2 GiB wraps to zero and never ends. */
    uint64_t wide = *capacity ? *capacity : 4096u;
    while (wide < bytes)
        wide *= 2u;
    const uint32_t next = wide > UINT32_MAX ? UINT32_MAX : (uint32_t)wide;
    const SDL_GPUBufferCreateInfo buffer_info = {.usage = usage, .size = next};
    const SDL_GPUTransferBufferCreateInfo transfer_info = {
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = next};
    SDL_GPUBuffer *new_gpu = SDL_CreateGPUBuffer(device, &buffer_info);
    SDL_GPUTransferBuffer *new_transfer = SDL_CreateGPUTransferBuffer(device, &transfer_info);
    if (!new_gpu || !new_transfer) {
        if (new_gpu)
            SDL_ReleaseGPUBuffer(device, new_gpu);
        if (new_transfer)
            SDL_ReleaseGPUTransferBuffer(device, new_transfer);
        return video_fail("grow mesh GPU buffer");
    }
    if (*gpu)
        SDL_ReleaseGPUBuffer(device, *gpu);
    if (*transfer)
        SDL_ReleaseGPUTransferBuffer(device, *transfer);
    *gpu = new_gpu;
    *transfer = new_transfer;
    *capacity = next;
    return true;
}

static void release_resources(RenderResources *set) {
    if (device) {
        for (size_t i = 0; i < set->texture_count; ++i)
            if (set->textures && set->textures[i])
                SDL_ReleaseGPUTexture(device, set->textures[i]);
        if (set->white)
            SDL_ReleaseGPUTexture(device, set->white);
    }
    SDL_free((void *)set->textures);
    *set = (RenderResources){0};
}

/* Frees a set under construction. Its first keep textures belong to the set it was built from, so they stay. */
static void release_new_resources(RenderResources *set, size_t keep) {
    if (set->textures)
        for (size_t i = 0; i < keep && i < set->texture_count; ++i)
            set->textures[i] = NULL;
    release_resources(set);
}

bool Sys_SetRenderResources(const R_Mesh *mesh) { return Sys_UpdateRenderResources(mesh, 0); }

/* Replaces the texture set with mesh's textures. The first keep textures are the ones the current set already holds, in
 * the same order and unchanged, so they stay on the GPU and only the textures after them are created and uploaded. A
 * registry that only grows then costs the new textures, not the whole table. */
static bool update_render_resources(const R_Mesh *mesh, size_t keep);
bool Sys_UpdateRenderResources(const R_Mesh *mesh, size_t keep) {
    atomic_store(&video_stage, "texture upload");
    const bool ok = update_render_resources(mesh, keep);
    atomic_store(&video_stage, "idle");
    return ok;
}
static bool update_render_resources(const R_Mesh *mesh, size_t keep) {
    if (!R_ValidateMesh(mesh)) {
        Sys_Log("video: invalid mesh resources");
        return false;
    }
    if (sys_headless) {
        resources.source_textures = mesh->textures;
        resources.texture_count = mesh->texture_count;
        resources.ready = true;
        return true;
    }
    if (!device)
        return video_fail("set render resources before GPU initialization");
    if (keep > mesh->texture_count || keep > resources.texture_count || (keep && !resources.ready)) {
        Sys_Log("video: kept textures are not in the current set");
        return false;
    }
    RenderResources next = {.texture_count = mesh->texture_count,
                            .source_textures = mesh->textures};
    if (next.texture_count) {
        next.textures = (SDL_GPUTexture **)SDL_calloc(next.texture_count, sizeof(*next.textures));
        if (!next.textures)
            return video_fail("allocate texture handles");
    }
    for (size_t i = 0; i < keep; ++i)
        next.textures[i] = resources.textures[i];
    const SDL_GPUTextureCreateInfo white_info = {.type = SDL_GPU_TEXTURETYPE_2D,
                                                 .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                                                 .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER,
                                                 .width = 1,
                                                 .height = 1,
                                                 .layer_count_or_depth = 1,
                                                 .num_levels = 1,
                                                 .sample_count = SDL_GPU_SAMPLECOUNT_1};
    next.white = SDL_CreateGPUTexture(device, &white_info);
    if (!next.white) {
        (void)video_fail("create white fallback texture");
        release_new_resources(&next, keep);
        return false;
    }
    size_t image_bytes = 0;
    for (size_t i = keep; i < next.texture_count; ++i) {
        const R_Texture *source = &mesh->textures[i];
        SDL_GPUTextureCreateInfo info = white_info;
        info.width = source->width;
        info.height = source->height;
        next.textures[i] = SDL_CreateGPUTexture(device, &info);
        if (!next.textures[i]) {
            (void)video_fail("create scene texture");
            release_new_resources(&next, keep);
            return false;
        }
        image_bytes += (size_t)source->width * source->height * 4u;
    }
    /* The upload buffer size and the offsets into it are 32 bit in the API. A texture set past that is refused, and not
     * cut to a size that would write past the buffer. */
    if (image_bytes > (size_t)UINT32_MAX - 4u) {
        (void)video_fail("texture set larger than one GPU upload");
        release_new_resources(&next, keep);
        return false;
    }
    const SDL_GPUTransferBufferCreateInfo upload_info = {
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = (uint32_t)(image_bytes + 4u)};
    SDL_GPUTransferBuffer *upload = SDL_CreateGPUTransferBuffer(device, &upload_info);
    if (!upload) {
        (void)video_fail("allocate texture upload");
        release_new_resources(&next, keep);
        return false;
    }
    unsigned char *mapped = SDL_MapGPUTransferBuffer(device, upload, false);
    if (!mapped) {
        (void)video_fail("map texture upload");
        SDL_ReleaseGPUTransferBuffer(device, upload);
        release_new_resources(&next, keep);
        return false;
    }
    size_t offset = 0;
    for (size_t i = keep; i < next.texture_count; ++i) {
        const R_Texture *source = &mesh->textures[i];
        size_t bytes = (size_t)source->width * source->height * 4u;
        memcpy(mapped + offset, source->rgba8, bytes);
        offset += bytes;
    }
    memset(mapped + offset, 255, 4);
    SDL_UnmapGPUTransferBuffer(device, upload);
    SDL_GPUCommandBuffer *buffer = SDL_AcquireGPUCommandBuffer(device);
    if (!buffer) {
        (void)video_fail("acquire texture upload command");
        SDL_ReleaseGPUTransferBuffer(device, upload);
        release_new_resources(&next, keep);
        return false;
    }
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(buffer);
    if (!copy) {
        (void)video_fail("begin texture upload pass");
        (void)SDL_CancelGPUCommandBuffer(buffer);
        SDL_ReleaseGPUTransferBuffer(device, upload);
        release_new_resources(&next, keep);
        return false;
    }
    offset = 0;
    for (size_t i = keep; i < next.texture_count; ++i) {
        const R_Texture *source = &mesh->textures[i];
        const SDL_GPUTextureTransferInfo from = {.transfer_buffer = upload,
                                                 .offset = (uint32_t)offset,
                                                 .pixels_per_row = source->width,
                                                 .rows_per_layer = source->height};
        const SDL_GPUTextureRegion to = {
            .texture = next.textures[i], .w = source->width, .h = source->height, .d = 1};
        SDL_UploadToGPUTexture(copy, &from, &to, false);
        offset += (size_t)source->width * source->height * 4u;
    }
    const SDL_GPUTextureTransferInfo white_from = {.transfer_buffer = upload,
                                                   .offset = (uint32_t)offset,
                                                   .pixels_per_row = 1,
                                                   .rows_per_layer = 1};
    const SDL_GPUTextureRegion white_to = {.texture = next.white, .w = 1, .h = 1, .d = 1};
    SDL_UploadToGPUTexture(copy, &white_from, &white_to, false);
    SDL_EndGPUCopyPass(copy);
    /* The upload goes to the same queue ahead of every later frame, so no wait is needed and a growing registry costs a
     * frame no stall. SDL frees the transfer buffer and the replaced textures once the GPU is done with them. */
    const bool uploaded = SDL_SubmitGPUCommandBuffer(buffer);
    if (!uploaded)
        (void)video_fail("submit texture upload");
    SDL_ReleaseGPUTransferBuffer(device, upload);
    if (!uploaded) {
        release_new_resources(&next, keep);
        return false;
    }
    next.ready = true;
    RenderResources old = resources;
    resources = next;
    /* The kept textures moved to the new set. The rest of the old set, and its white texture, are released. */
    if (old.textures)
        for (size_t i = 0; i < keep; ++i)
            old.textures[i] = NULL;
    release_resources(&old);
    return true;
}

static SDL_GPUGraphicsPipeline *get_pipeline(bool depth_test, bool depth_write, uint32_t cull_mode,
                                             uint32_t blend_mode) {
    const uint32_t dt = depth_test ? 1u : 0u;
    const uint32_t dw = depth_write ? 1u : 0u;
    if (cull_mode > R_CULL_BACK || blend_mode > R_BLEND_SCREEN)
        return NULL;
    const uint32_t kind = sample_kind(msaa_samples);
    if (pipelines[kind][dt][dw][cull_mode][blend_mode])
        return pipelines[kind][dt][dw][cull_mode][blend_mode];
    if (!device || !vertex_shader || !fragment_shader)
        return NULL;
    const SDL_GPUVertexBufferDescription buffer_description = {
        .slot = 0, .pitch = sizeof(R_Vertex), .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX};
    const SDL_GPUVertexAttribute attributes[3] = {{.location = 0,
                                                   .buffer_slot = 0,
                                                   .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
                                                   .offset = offsetof(R_Vertex, position)},
                                                  {.location = 1,
                                                   .buffer_slot = 0,
                                                   .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
                                                   .offset = offsetof(R_Vertex, color)},
                                                  {.location = 2,
                                                   .buffer_slot = 0,
                                                   .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
                                                   .offset = offsetof(R_Vertex, uv)}};
    static const SDL_GPUCullMode cull_map[3] = {SDL_GPU_CULLMODE_NONE, SDL_GPU_CULLMODE_FRONT,
                                                SDL_GPU_CULLMODE_BACK};
    SDL_GPUColorTargetDescription target = {.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM};
    if (blend_mode == R_BLEND_ALPHA) {
        target.blend_state = (SDL_GPUColorTargetBlendState){
            .src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA,
            .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
            .color_blend_op = SDL_GPU_BLENDOP_ADD,
            .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
            .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
            .enable_blend = true};
    } else if (blend_mode == R_BLEND_ADDITIVE) {
        target.blend_state = (SDL_GPUColorTargetBlendState){
            .src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA,
            .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .color_blend_op = SDL_GPU_BLENDOP_ADD,
            .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
            .enable_blend = true};
    } else if (blend_mode == R_BLEND_PREMULTIPLIED) {
        target.blend_state = (SDL_GPUColorTargetBlendState){
            .src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
            .color_blend_op = SDL_GPU_BLENDOP_ADD,
            .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
            .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
            .enable_blend = true};
    } else if (blend_mode == R_BLEND_MULTIPLY || blend_mode == R_BLEND_MODULATE2X) {
        target.blend_state = (SDL_GPUColorTargetBlendState){
            .src_color_blendfactor = SDL_GPU_BLENDFACTOR_DST_COLOR,
            .dst_color_blendfactor =
                blend_mode == R_BLEND_MULTIPLY ? SDL_GPU_BLENDFACTOR_ZERO : SDL_GPU_BLENDFACTOR_SRC_COLOR,
            .color_blend_op = SDL_GPU_BLENDOP_ADD,
            .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO,
            .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
            .enable_blend = true};
    } else if (blend_mode == R_BLEND_SCREEN) {
        target.blend_state = (SDL_GPUColorTargetBlendState){
            .src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_COLOR,
            .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .color_blend_op = SDL_GPU_BLENDOP_ADD,
            .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO,
            .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
            .enable_blend = true};
    }
    const SDL_GPUGraphicsPipelineCreateInfo info = {
        .vertex_shader = vertex_shader,
        .fragment_shader = fragment_shader,
        .vertex_input_state = {.vertex_buffer_descriptions = &buffer_description,
                               .num_vertex_buffers = 1,
                               .vertex_attributes = attributes,
                               .num_vertex_attributes = 3},
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        .rasterizer_state = {.fill_mode = SDL_GPU_FILLMODE_FILL,
                             .cull_mode = cull_map[cull_mode],
                             .front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE},
        .depth_stencil_state = {.compare_op = Sys_IfaceFault("video") ? SDL_GPU_COMPAREOP_GREATER
                                                                      : SDL_GPU_COMPAREOP_LESS,
                                .enable_depth_test = depth_test,
                                .enable_depth_write = depth_write},
        .multisample_state = {.sample_count = sample_count_enum(msaa_samples)},
        .target_info = {.color_target_descriptions = &target,
                        .num_color_targets = 1,
                        .depth_stencil_format = depth_format,
                        .has_depth_stencil_target = true}};
    const uint64_t created_ns = Sys_Nanoseconds();
    const char *const stage_before = atomic_load(&video_stage);
    atomic_store(&video_stage, "create material pipeline");
    SDL_GPUGraphicsPipeline *pipeline = SDL_CreateGPUGraphicsPipeline(device, &info);
    atomic_store(&video_stage, stage_before);
    if (!pipeline) {
        (void)video_fail("create material pipeline");
        return NULL;
    }
    /* A software Vulkan compiles each pipeline on the calling thread, so the first draw of every state is a stall. The
     * count and the time are on the log, so a slow level is told from a slow driver. */
    static uint32_t pipelines_made;
    static uint64_t pipeline_ns_total;
    const uint64_t took_ns = Sys_Nanoseconds() - created_ns;
    pipeline_ns_total += took_ns;
    ++pipelines_made;
    if (took_ns >= 250u * 1000000u) {
        char note[160];
        (void)snprintf(note, sizeof note, "video: pipeline %u took %llu ms (total %llu ms)", pipelines_made,
                       (unsigned long long)(took_ns / 1000000u), (unsigned long long)(pipeline_ns_total / 1000000u));
        Sys_Log(note);
    }
    pipelines[kind][dt][dw][cull_mode][blend_mode] = pipeline;
    return pipeline;
}

/* The world seal's pipeline: the full screen triangle into the colour target, no depth target and no blend. */
static SDL_GPUGraphicsPipeline *get_seal_pipeline(void) {
    if (seal_pipeline || !device || !seal_vertex_shader || !seal_fragment_shader)
        return seal_pipeline;
    const SDL_GPUColorTargetDescription target = {.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM};
    const SDL_GPUGraphicsPipelineCreateInfo info = {
        .vertex_shader = seal_vertex_shader,
        .fragment_shader = seal_fragment_shader,
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        .rasterizer_state = {.fill_mode = SDL_GPU_FILLMODE_FILL,
                             .cull_mode = SDL_GPU_CULLMODE_NONE,
                             .front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE},
        .multisample_state = {.sample_count = SDL_GPU_SAMPLECOUNT_1},
        .target_info = {.color_target_descriptions = &target, .num_color_targets = 1}};
    seal_pipeline = SDL_CreateGPUGraphicsPipeline(device, &info);
    if (!seal_pipeline)
        Sys_Log("video: the world seal pipeline was refused, frames draw unsealed");
    return seal_pipeline;
}

/* Seals one run of world passes on the colour target (sys_world_seal.h): the target is copied, and the seal reads the
 * copy and the depth target while it writes the target inside the run's scissor. Call with no render pass open. */
static bool encode_seal(SDL_GPUCommandBuffer *buffer, const SysSealRange *run, uint32_t width, uint32_t height) {
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(buffer);
    if (!copy)
        return false;
    const SDL_GPUTextureLocation from = {.texture = color_target}, to = {.texture = seal_copy};
    SDL_CopyGPUTextureToTexture(copy, &from, &to, width, height, 1, false);
    SDL_EndGPUCopyPass(copy);
    const SDL_GPUColorTargetInfo color = {
        .texture = color_target, .load_op = SDL_GPU_LOADOP_LOAD, .store_op = SDL_GPU_STOREOP_STORE};
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(buffer, &color, 1, NULL);
    if (!pass)
        return false;
    const SDL_GPUViewport whole = {.x = 0.0f, .y = 0.0f, .w = (float)width, .h = (float)height, .min_depth = 0.0f,
                                   .max_depth = 1.0f};
    SDL_SetGPUViewport(pass, &whole);
    const SDL_Rect cut = {.x = run->x0, .y = run->y0, .w = run->x1 - run->x0, .h = run->y1 - run->y0};
    SDL_SetGPUScissor(pass, &cut);
    SDL_BindGPUGraphicsPipeline(pass, seal_pipeline);
    const SDL_GPUTextureSamplerBinding images[2] = {{.texture = seal_copy, .sampler = seal_sampler},
                                                    {.texture = depth_target, .sampler = seal_sampler}};
    SDL_BindGPUFragmentSamplers(pass, 0, images, 2);
    enum { FULL_SCREEN_TRIANGLE = 3 };
    SDL_DrawGPUPrimitives(pass, FULL_SCREEN_TRIANGLE, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
    return true;
}

static bool create_default_white(void) {
    const SDL_GPUTextureCreateInfo white_info = {.type = SDL_GPU_TEXTURETYPE_2D,
                                                 .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                                                 .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER,
                                                 .width = 1,
                                                 .height = 1,
                                                 .layer_count_or_depth = 1,
                                                 .num_levels = 1,
                                                 .sample_count = SDL_GPU_SAMPLECOUNT_1};
    default_white = SDL_CreateGPUTexture(device, &white_info);
    if (!default_white)
        return video_fail("create default white texture");
    const SDL_GPUTransferBufferCreateInfo upload_info = {
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = 4u};
    SDL_GPUTransferBuffer *upload = SDL_CreateGPUTransferBuffer(device, &upload_info);
    if (!upload)
        return video_fail("create default white upload");
    unsigned char *mapped = SDL_MapGPUTransferBuffer(device, upload, false);
    if (!mapped) {
        SDL_ReleaseGPUTransferBuffer(device, upload);
        return video_fail("map default white upload");
    }
    memset(mapped, 255, 4);
    SDL_UnmapGPUTransferBuffer(device, upload);
    SDL_GPUCommandBuffer *buffer = SDL_AcquireGPUCommandBuffer(device);
    if (!buffer) {
        SDL_ReleaseGPUTransferBuffer(device, upload);
        return video_fail("acquire default white command");
    }
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(buffer);
    if (!copy) {
        (void)SDL_CancelGPUCommandBuffer(buffer);
        SDL_ReleaseGPUTransferBuffer(device, upload);
        return video_fail("begin default white copy pass");
    }
    const SDL_GPUTextureTransferInfo from = {
        .transfer_buffer = upload, .offset = 0, .pixels_per_row = 1, .rows_per_layer = 1};
    const SDL_GPUTextureRegion to = {.texture = default_white, .w = 1, .h = 1, .d = 1};
    SDL_UploadToGPUTexture(copy, &from, &to, false);
    SDL_EndGPUCopyPass(copy);
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(buffer);
    bool uploaded = fence && SDL_WaitForGPUFences(device, true, &fence, 1);
    if (fence)
        SDL_ReleaseGPUFence(device, fence);
    SDL_ReleaseGPUTransferBuffer(device, upload);
    if (!uploaded)
        return video_fail("upload default white texture");
    return true;
}

static Sys_AudioDeviceHook audio_device_hook;
static void *audio_device_context;
void Sys_SetAudioDeviceHook(Sys_AudioDeviceHook hook, void *context) {
    audio_device_hook = hook;
    audio_device_context = context;
}

static void lifecycle_fire(Sys_LifecycleEvent event) {
    ++lifecycle_epoch;
    if (lifecycle_hook)
        lifecycle_hook(lifecycle_context, event, lifecycle_epoch);
}

static void cache_window_size(int fallback_w, int fallback_h) {
    int w = fallback_w;
    int h = fallback_h;
    if (sys_window) {
        int pw = 0;
        int ph = 0;
        if (SDL_GetWindowSizeInPixels(sys_window, &pw, &ph) && pw > 0 && ph > 0) {
            w = pw;
            h = ph;
        }
    }
    if (w > 0 && h > 0) {
        SDL_SetAtomicInt(&cached_window_w, w);
        SDL_SetAtomicInt(&cached_window_h, h);
    }
}

/* Watches the window events the input poll does not hand on: minimized and restored windows, and the mobile suspend and
 * resume. It runs on whatever thread SDL raises the event on, so it only sets flags and calls the hook. */
static bool SDLCALL video_event_watch(void *userdata, SDL_Event *event) {
    (void)userdata;
    switch (event->type) {
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        if (event->window.data1 > 0 && event->window.data2 > 0) {
            SDL_SetAtomicInt(&cached_window_w, event->window.data1);
            SDL_SetAtomicInt(&cached_window_h, event->window.data2);
        }
        break;
    case SDL_EVENT_WINDOW_MINIMIZED:
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        SDL_SetAtomicInt(&window_paused, 1);
        break;
    case SDL_EVENT_WINDOW_RESTORED:
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        SDL_SetAtomicInt(&window_paused, 0);
        break;
    case SDL_EVENT_AUDIO_DEVICE_ADDED:
    case SDL_EVENT_AUDIO_DEVICE_REMOVED:
    case SDL_EVENT_AUDIO_DEVICE_FORMAT_CHANGED:
        if (audio_device_hook && !event->adevice.recording)
            audio_device_hook(audio_device_context,
                              event->type == SDL_EVENT_AUDIO_DEVICE_ADDED     ? SYS_AUDIO_DEVICE_ADDED
                              : event->type == SDL_EVENT_AUDIO_DEVICE_REMOVED ? SYS_AUDIO_DEVICE_REMOVED
                                                                              : SYS_AUDIO_DEVICE_CHANGED,
                              (uint32_t)event->adevice.which);
        break;
    case SDL_EVENT_WILL_ENTER_BACKGROUND:
        SDL_SetAtomicInt(&window_paused, 1);
        lifecycle_fire(SYS_LIFECYCLE_SUSPEND);
        break;
    case SDL_EVENT_DID_ENTER_FOREGROUND:
        SDL_SetAtomicInt(&window_paused, 0);
        lifecycle_fire(SYS_LIFECYCLE_RESUME);
        break;
    default:
        break;
    }
    return true;
}

static bool video_init_masked(const char *title, int width, int height) {
    sys_window = SDL_CreateWindow(title, width, height, SDL_WINDOW_RESIZABLE);
    if (!sys_window)
        return video_fail("create window");
    cache_window_size(width, height);
    (void)SDL_AddEventWatch(video_event_watch, NULL);
    const char *driver = SDL_GetCurrentVideoDriver();
    if (driver && !strcmp(driver, "dummy"))
        return true; /* Input/audio need a window, but the dummy driver has no GPU surface. */
    device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, false, NULL);
    if (!device)
        return video_fail("create GPU device");
    /* An offscreen window has no presentation surface. Render and read back the
     * same targets without asking the Vulkan driver for a swapchain. */
    if (!driver || strcmp(driver, "offscreen")) {
        if (!SDL_ClaimWindowForGPUDevice(device, sys_window))
            return video_fail("claim GPU window");
        claimed = true;
        /* Two frames queued is enough to keep the GPU busy and bounds the targets a cycling pass leaves behind. */
        (void)SDL_SetGPUAllowedFramesInFlight(device, 2);
    }
    depth_format = SDL_GPUTextureSupportsFormat(device, SDL_GPU_TEXTUREFORMAT_D32_FLOAT,
                                                SDL_GPU_TEXTURETYPE_2D,
                                                SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)
                       ? SDL_GPU_TEXTUREFORMAT_D32_FLOAT
                       : SDL_GPU_TEXTUREFORMAT_D24_UNORM;
    vertex_shader =
        create_shader(triangle_vert, sizeof(triangle_vert), SDL_GPU_SHADERSTAGE_VERTEX, 1, 0, 1);
    fragment_shader =
        create_shader(triangle_frag, sizeof(triangle_frag), SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1, 2);
    if (!vertex_shader || !fragment_shader) {
        (void)video_fail("create mesh shaders");
        if (vertex_shader) {
            SDL_ReleaseGPUShader(device, vertex_shader);
            vertex_shader = NULL;
        }
        if (fragment_shader) {
            SDL_ReleaseGPUShader(device, fragment_shader);
            fragment_shader = NULL;
        }
        return false;
    }
    /* The world seal is an addition: a device that refuses its shaders or sampler draws every frame unsealed. */
    seal_vertex_shader = create_shader(seal_vert, sizeof(seal_vert), SDL_GPU_SHADERSTAGE_VERTEX, 0, 0, 0);
    seal_fragment_shader = create_shader(seal_frag, sizeof(seal_frag), SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 2, 0);
    const SDL_GPUSamplerCreateInfo point = {.min_filter = SDL_GPU_FILTER_NEAREST,
                                            .mag_filter = SDL_GPU_FILTER_NEAREST,
                                            .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST,
                                            .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
                                            .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
                                            .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE};
    seal_sampler = SDL_CreateGPUSampler(device, &point);
    if (!seal_vertex_shader || !seal_fragment_shader || !seal_sampler)
        Sys_Log("video: the world seal shaders were refused, frames draw unsealed");
    if (!get_pipeline(true, true, R_CULL_NONE, R_BLEND_NONE) ||
        !get_pipeline(true, false, R_CULL_NONE, R_BLEND_ALPHA) ||
        !get_pipeline(false, false, R_CULL_NONE, R_BLEND_ALPHA))
        return false;
    if (!create_default_white())
        return false;
    const SDL_GPUSamplerAddressMode address[3] = {SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
                                                  SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
                                                  SDL_GPU_SAMPLERADDRESSMODE_MIRRORED_REPEAT};
    for (uint32_t u = 0; u < 3; ++u)
        for (uint32_t v = 0; v < 3; ++v)
            for (uint32_t filter = 0; filter < 2; ++filter) {
                SDL_GPUFilter quality =
                    filter == R_FILTER_LINEAR ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
                const SDL_GPUSamplerCreateInfo sampler_info = {
                    .min_filter = quality,
                    .mag_filter = quality,
                    .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST,
                    .address_mode_u = address[u],
                    .address_mode_v = address[v],
                    .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE};
                samplers[u][v][filter] = SDL_CreateGPUSampler(device, &sampler_info);
                if (!samplers[u][v][filter])
                    return video_fail("create material sampler");
            }
    /* A failed prewarm costs the first draw of each state later and nothing else. */
    const uint64_t prewarm_ns = Sys_Nanoseconds();
    if (!Sys_PrewarmPipelines())
        Sys_Log("video: pipeline prewarm did not finish");
    char note[96];
    (void)snprintf(note, sizeof note, "video: pipeline prewarm took %llu ms",
                   (unsigned long long)((Sys_Nanoseconds() - prewarm_ns) / 1000000u));
    Sys_Log(note);
    return true;
}
bool Sys_SetFullscreen(bool fullscreen) {
    return sys_headless || (sys_window && SDL_SetWindowFullscreen(sys_window, fullscreen));
}

/**
 * The aspect of the video surface.
 *
 * @return Width over height of the window, or of the render target when there is no window, or 0.0f when neither has
 *         a size yet. A caller treats 0.0f as no video.
 */
float Sys_VideoAspect(void) {
    int width = 0;
    int height = 0;
    if (!sys_headless && sys_window && SDL_GetWindowSizeInPixels(sys_window, &width, &height) && width > 0 &&
        height > 0)
        return (float)width / (float)height;
    return target_height ? (float)target_width / (float)target_height : 0.0f;
}

static bool upload_passes(SDL_GPUCommandBuffer *buffer, const R_Pass *passes, size_t pass_count,
                          uint32_t *vertex_offsets, uint32_t *index_offsets) {
    uint64_t vertex_total = 0;
    uint64_t index_total = 0;
    for (size_t p = 0; p < pass_count; ++p) {
        vertex_offsets[p] = (uint32_t)vertex_total;
        index_offsets[p] = (uint32_t)index_total;
        if (!passes[p].has_mesh)
            continue;
        vertex_total += (uint64_t)passes[p].mesh.vertex_count * sizeof(R_Vertex);
        index_total += (uint64_t)passes[p].mesh.index_count * sizeof(uint32_t);
    }
    /* SDL_GPU buffer sizes are 32 bit: a frame past 4 GiB of one kind cannot be uploaded as one buffer. */
    if (vertex_total > UINT32_MAX || index_total > UINT32_MAX)
        return video_fail("mesh upload larger than a GPU buffer");
    const uint32_t total_vertex_bytes = (uint32_t)vertex_total;
    const uint32_t total_index_bytes = (uint32_t)index_total;
    if (!total_vertex_bytes && !total_index_bytes)
        return true;
    if (!grow_pair(&vertex_buffer, &vertex_transfer, &vertex_capacity, total_vertex_bytes,
                   SDL_GPU_BUFFERUSAGE_VERTEX) ||
        !grow_pair(&index_buffer, &index_transfer, &index_capacity, total_index_bytes,
                   SDL_GPU_BUFFERUSAGE_INDEX))
        return false;
    unsigned char *vertices = SDL_MapGPUTransferBuffer(device, vertex_transfer, true);
    if (!vertices)
        return video_fail("map vertex upload");
    for (size_t p = 0; p < pass_count; ++p) {
        if (!passes[p].has_mesh)
            continue;
        const size_t bytes = passes[p].mesh.vertex_count * sizeof(R_Vertex);
        memcpy(vertices + vertex_offsets[p], passes[p].mesh.vertices, bytes);
    }
    SDL_UnmapGPUTransferBuffer(device, vertex_transfer);
    unsigned char *indices = SDL_MapGPUTransferBuffer(device, index_transfer, true);
    if (!indices)
        return video_fail("map index upload");
    for (size_t p = 0; p < pass_count; ++p) {
        if (!passes[p].has_mesh)
            continue;
        const size_t bytes = passes[p].mesh.index_count * sizeof(uint32_t);
        memcpy(indices + index_offsets[p], passes[p].mesh.indices, bytes);
    }
    SDL_UnmapGPUTransferBuffer(device, index_transfer);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(buffer);
    if (!copy)
        return video_fail("begin mesh upload pass");
    const SDL_GPUTransferBufferLocation vertex_source = {.transfer_buffer = vertex_transfer};
    const SDL_GPUTransferBufferLocation index_source = {.transfer_buffer = index_transfer};
    const SDL_GPUBufferRegion vertex_dest = {.buffer = vertex_buffer, .size = total_vertex_bytes};
    const SDL_GPUBufferRegion index_dest = {.buffer = index_buffer, .size = total_index_bytes};
    SDL_UploadToGPUBuffer(copy, &vertex_source, &vertex_dest, true);
    SDL_UploadToGPUBuffer(copy, &index_source, &index_dest, true);
    SDL_EndGPUCopyPass(copy);
    return true;
}

/* Uploads the frame's lighting: the normals of every lit pass back to back, and the one light set the lit passes share.
 * normal_lo and normal_hi get each pass's first normal, in floats, as the low 16 bits and the rest, which the vertex
 * shader puts back together, so no offset is held in a float that cannot count it. The buffers are the API's 32 bit
 * size, so a frame past 4 GiB of one kind is refused. */
static bool upload_lighting(SDL_GPUCommandBuffer *buffer, const R_Pass *passes, size_t pass_count, uint32_t *normal_lo,
                            uint32_t *normal_hi) {
    const R_LightSet *set = NULL;
    uint64_t normal_floats = 0;
    for (size_t p = 0; p < pass_count; ++p) {
        normal_lo[p] = 0;
        normal_hi[p] = 0;
        if (!passes[p].lit || !passes[p].has_mesh)
            continue;
        if (set && set != passes[p].lights)
            return video_fail("the lit passes of one frame must share one light set");
        set = passes[p].lights;
        normal_lo[p] = (uint32_t)(normal_floats & 0xFFFFu);
        normal_hi[p] = (uint32_t)(normal_floats >> 16);
        normal_floats += (uint64_t)passes[p].mesh.vertex_count * 3u;
    }
    const uint64_t normal_bytes = normal_floats * sizeof(float);
    const uint64_t light_bytes = set ? (uint64_t)set->light_count * sizeof(R_PointLight) : 0;
    const uint64_t caster_bytes = set ? (uint64_t)set->caster_count * sizeof(R_ShadowCaster) : 0;
    if (normal_bytes > UINT32_MAX || light_bytes > UINT32_MAX || caster_bytes > UINT32_MAX)
        return video_fail("lighting upload larger than a GPU buffer");
    /* A buffer is made even for nothing, so a pass that is not lit still has storage buffers to bind. */
    if (!grow_pair(&normal_buffer, &normal_transfer, &normal_capacity,
                   normal_bytes > 64u ? (uint32_t)normal_bytes : 64u, SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ) ||
        !grow_pair(&light_buffer, &light_transfer, &light_capacity, light_bytes > 64u ? (uint32_t)light_bytes : 64u,
                   SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ) ||
        !grow_pair(&caster_buffer, &caster_transfer, &caster_capacity,
                   caster_bytes > 64u ? (uint32_t)caster_bytes : 64u, SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ))
        return false;
    if (!normal_bytes && !light_bytes && !caster_bytes)
        return true;
    if (normal_bytes) {
        unsigned char *mapped = SDL_MapGPUTransferBuffer(device, normal_transfer, true);
        if (!mapped)
            return video_fail("map normal upload");
        for (size_t p = 0, at = 0; p < pass_count; ++p) {
            if (!passes[p].lit || !passes[p].has_mesh)
                continue;
            const size_t bytes = passes[p].mesh.vertex_count * 3u * sizeof(float);
            memcpy(mapped + at, passes[p].mesh.normals, bytes);
            at += bytes;
        }
        SDL_UnmapGPUTransferBuffer(device, normal_transfer);
    }
    if (light_bytes) {
        unsigned char *mapped = SDL_MapGPUTransferBuffer(device, light_transfer, true);
        if (!mapped)
            return video_fail("map light upload");
        memcpy(mapped, set->lights, (size_t)light_bytes);
        SDL_UnmapGPUTransferBuffer(device, light_transfer);
    }
    if (caster_bytes) {
        unsigned char *mapped = SDL_MapGPUTransferBuffer(device, caster_transfer, true);
        if (!mapped)
            return video_fail("map caster upload");
        memcpy(mapped, set->casters, (size_t)caster_bytes);
        SDL_UnmapGPUTransferBuffer(device, caster_transfer);
    }
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(buffer);
    if (!copy)
        return video_fail("begin lighting upload pass");
    if (normal_bytes) {
        const SDL_GPUTransferBufferLocation from = {.transfer_buffer = normal_transfer};
        const SDL_GPUBufferRegion to = {.buffer = normal_buffer, .size = (uint32_t)normal_bytes};
        SDL_UploadToGPUBuffer(copy, &from, &to, true);
    }
    if (light_bytes) {
        const SDL_GPUTransferBufferLocation from = {.transfer_buffer = light_transfer};
        const SDL_GPUBufferRegion to = {.buffer = light_buffer, .size = (uint32_t)light_bytes};
        SDL_UploadToGPUBuffer(copy, &from, &to, true);
    }
    if (caster_bytes) {
        const SDL_GPUTransferBufferLocation from = {.transfer_buffer = caster_transfer};
        const SDL_GPUBufferRegion to = {.buffer = caster_buffer, .size = (uint32_t)caster_bytes};
        SDL_UploadToGPUBuffer(copy, &from, &to, true);
    }
    SDL_EndGPUCopyPass(copy);
    return true;
}

static bool pass_resources_ok(const R_Pass *passes, size_t pass_count) {
    for (size_t p = 0; p < pass_count; ++p) {
        if (!passes[p].has_mesh || passes[p].mesh.texture_count == 0)
            continue;
        if (!resources.ready || !passes[p].mesh.textures ||
            passes[p].mesh.texture_count != resources.texture_count)
            return false;
    }
    return true;
}

bool Sys_GetRenderStats(R_RenderStats *stats) {
    if (!stats || !has_stats)
        return false;
    *stats = last_stats;
    return true;
}

static bool render_masked(const R_CommandList *commands) {
    const uint64_t start_ns = Sys_Nanoseconds();
    if (!R_Validate(commands)) {
        Sys_Log("video: invalid render command list");
        return false;
    }
    R_Pass clear_pass;
    const R_Pass *passes = commands->passes;
    size_t pass_count = commands->pass_count;
    if (pass_count == 0) {
        /* A frame with no pass shows its clear colour. */
        R_PassInit(&clear_pass);
        clear_pass.clear_flags = R_CLEAR_ALL;
        memcpy(clear_pass.clear_color, commands->clear, sizeof(clear_pass.clear_color));
        passes = &clear_pass;
        pass_count = 1;
    }
    if (!pass_resources_ok(passes, pass_count)) {
        Sys_Log("video: mesh texture resources were not loaded");
        return false;
    }
    if (sys_headless) {
        R_ComputeStats(commands, &last_stats);
        const uint64_t end_ns = Sys_Nanoseconds();
        last_stats.frame_us = end_ns >= start_ns ? (end_ns - start_ns) / 1000u : 0u;
        has_stats = true;
        return true;
    }
    if (!device)
        return video_fail("render without GPU device");
    /* A draw takes no swapchain image: the picture goes to the window in Sys_Present, once. So the draws are paced here, by
     * the frame two submits back, and the swapchain's wait never holds a draw. */
    atomic_store(&video_stage, "wait for the frame in flight");
    if (prewarm_no_wait && !sys_frame_ring_ready(&offscreen_ring, &offscreen_ring_ops)) {
        /* The GPU is still on a frame two submits back. The prewarm does not wait for it, it tries again. */
        frame_skipped = true;
        return true;
    }
    if (!sys_frame_ring_begin(&offscreen_ring, &offscreen_ring_ops))
        return video_fail("wait for the frame in flight");
    const uint64_t waited_ns = Sys_Nanoseconds();
    SysVideoFrame frame_counts = {0};
    atomic_store(&video_stage, "acquire command buffer");
    SDL_GPUCommandBuffer *buffer = SDL_AcquireGPUCommandBuffer(device);
    if (!buffer)
        return video_fail("acquire GPU command buffer");
    uint32_t width = 0;
    uint32_t height = 0;
    {
        const int w = SDL_GetAtomicInt(&cached_window_w);
        const int h = SDL_GetAtomicInt(&cached_window_h);
        if (w < 1 || h < 1) {
            (void)SDL_CancelGPUCommandBuffer(buffer);
            return video_fail("get window size for the render target");
        }
        width = (uint32_t)w;
        height = (uint32_t)h;
    }
    const uint64_t acquired_ns = Sys_Nanoseconds();
    const uint32_t swap_width = width, swap_height = height;
    if (!render_size_for(swap_width, swap_height, &width, &height))
        return submit_after_acquire_failed(buffer, "render size from scale");
    atomic_store(&video_stage, "prepare render targets");
    if (!ensure_target(width, height))
        return submit_after_acquire_failed(buffer, "prepare render targets");
    const uint64_t targets_ns = Sys_Nanoseconds();
    atomic_store(&video_stage, "encode passes");
    /* The pass arrays live across frames and grow, so a frame allocates nothing. */
    if (pass_count > SIZE_MAX / (4u * sizeof(uint32_t)))
        return submit_after_acquire_failed(buffer, "pass count overflows");
    if (pass_scratch_capacity < pass_count) {
        size_t next = pass_scratch_capacity ? pass_scratch_capacity : 64u;
        while (next < pass_count)
            next *= 2u;
        uint32_t *grown = (uint32_t *)SDL_realloc(pass_scratch, next * 4u * sizeof(uint32_t));
        if (!grown)
            return submit_after_acquire_failed(buffer, "allocate pass offsets");
        pass_scratch = grown;
        pass_scratch_capacity = next;
    }
    uint32_t *offsets = pass_scratch;
    memset(offsets, 0, pass_count * 4u * sizeof(uint32_t));
    uint32_t *vertex_offsets = offsets;
    uint32_t *index_offsets = offsets + pass_count;
    uint32_t *normal_lo = offsets + pass_count * 2;
    uint32_t *normal_hi = offsets + pass_count * 3;
    if (!upload_passes(buffer, passes, pass_count, vertex_offsets, index_offsets))
        return submit_after_acquire_failed(buffer, "upload mesh");
    if (!upload_lighting(buffer, passes, pass_count, normal_lo, normal_hi))
        return submit_after_acquire_failed(buffer, "upload lighting");
    /* One GPU render pass serves every list pass until one asks for a clear. Native lists make one pass per draw and only
     * the first clears, so a frame is one GPU render pass, not one per draw. Viewport, scissor and the per pass uniforms
     * are set for each list pass inside it. */
    /* The runs of world passes the seal follows: none when the frame is multisampled or the device cannot seal. */
    const bool seal_on = depth_sampled && !msaa_color && seal_copy && seal_sampler && get_seal_pipeline();
    seal_range_count = 0;
    if (seal_on && !Sys_WorldSealRanges(passes, pass_count, width, height, &seal_ranges, &seal_range_count,
                                        &seal_range_capacity, SDL_realloc))
        return submit_after_acquire_failed(buffer, "find the world runs to seal");
    size_t next_seal = 0;
    SDL_GPURenderPass *pass = NULL;
    size_t group_end = 0;
    SDL_GPUGraphicsPipeline *bound_pipeline = NULL;
    SDL_GPUTexture *bound_texture = NULL;
    SDL_GPUSampler *bound_sampler = NULL;
    float bound_uniforms[56];
    bool have_uniforms = false;
    for (size_t p = 0; p < pass_count; ++p) {
        const R_Pass *p_desc = &passes[p];
        R_PassTarget plan;
        R_ResolvePassTarget(p_desc, p, width, height, &plan);
        const bool clear_color = plan.clear_color;
        const bool clear_depth = plan.clear_depth;
        if (pass && !clear_color && !clear_depth)
            goto in_pass;
        if (pass) {
            SDL_EndGPURenderPass(pass);
            pass = NULL;
        }
        group_end = p + 1;
        while (group_end < pass_count && (passes[group_end].clear_flags & R_CLEAR_ALL) == 0)
            ++group_end;
        bound_pipeline = NULL;
        bound_texture = NULL;
        bound_sampler = NULL;
        have_uniforms = false;
        /* With MSAA the passes draw into the multisampled texture and resolve into color_target. A later pass loads the
         * multisampled samples back, so every pass but the last stores them as well as resolving. */
        const bool multisampled = msaa_color != NULL;
        const SDL_GPUColorTargetInfo color = {
            .texture = multisampled ? msaa_color : color_target,
            .resolve_texture = multisampled ? color_target : NULL,
            .clear_color = {.r = plan.color[0] * sys_brightness, .g = plan.color[1] * sys_brightness, .b = plan.color[2] * sys_brightness, .a = plan.color[3]},
            .load_op = clear_color ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD,
            .store_op = !multisampled ? SDL_GPU_STOREOP_STORE
                        : group_end < pass_count ? SDL_GPU_STOREOP_RESOLVE_AND_STORE : SDL_GPU_STOREOP_RESOLVE,
            .cycle = p == 0 && clear_color,
            .cycle_resolve_texture = multisampled && p == 0 && clear_color};
        const SDL_GPUDepthStencilTargetInfo depth = {
            .texture = depth_target,
            .clear_depth = p_desc->clear_depth,
            .load_op = clear_depth ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD,
            .store_op = group_end < pass_count || next_seal < seal_range_count ? SDL_GPU_STOREOP_STORE
                                                                                : SDL_GPU_STOREOP_DONT_CARE,
            .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
            .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
            .cycle = p == 0 && clear_depth};
        pass = SDL_BeginGPURenderPass(buffer, &color, 1, &depth);
        if (!pass)
            return submit_after_acquire_failed(buffer, "begin GPU render pass");
    in_pass:;
        const SDL_GPUViewport vp = {.x = plan.viewport_x,
                                    .y = plan.viewport_y,
                                    .w = plan.viewport_w,
                                    .h = plan.viewport_h,
                                    .min_depth = plan.min_depth,
                                    .max_depth = plan.max_depth};
        SDL_SetGPUViewport(pass, &vp);
        const SDL_Rect sc = {.x = plan.scissor_x, .y = plan.scissor_y, .w = (int)plan.scissor_w, .h = (int)plan.scissor_h};
        SDL_SetGPUScissor(pass, &sc);
        /* A lit pass: the light set it shares and how much of it shines on this pass. The weapon pass takes every light and
         * the others the world lights. A pass that is not lit binds the same buffers and never reads them. */
        const R_LightSet *light_set = p_desc->lit && p_desc->has_mesh ? p_desc->lights : NULL;
        const uint32_t lights_used =
            light_set ? (uint32_t)(p_desc->weapon_pass ? light_set->light_count : light_set->world_light_count) : 0u;
        const uint32_t casters_used = light_set ? (uint32_t)light_set->caster_count : 0u;
        float camera_uniforms[40] = {0};
        memcpy(camera_uniforms, p_desc->projection.matrix, sizeof(p_desc->projection.matrix));
        camera_uniforms[16] = p_desc->fog.near_plane;
        camera_uniforms[17] = p_desc->fog.far_plane;
        camera_uniforms[18] = p_desc->fog.mode == R_FOG_VERTEX_FACTOR ? 1.0f : 0.0f;
        camera_uniforms[19] = p_desc->fog.enabled ? 1.0f : 0.0f;
        memcpy(camera_uniforms + 20, p_desc->model, sizeof(p_desc->model));
        camera_uniforms[36] = light_set ? 1.0f : 0.0f;
        camera_uniforms[37] = (float)normal_lo[p];
        camera_uniforms[38] = (float)normal_hi[p];
        SDL_PushGPUVertexUniformData(buffer, 0, camera_uniforms, sizeof(camera_uniforms));
        SDL_BindGPUVertexStorageBuffers(pass, 0, &normal_buffer, 1);
        SDL_GPUBuffer *const light_bindings[2] = {light_buffer, caster_buffer};
        SDL_BindGPUFragmentStorageBuffers(pass, 0, light_bindings, 2);
        ++frame_counts.state_sets;
        ++frame_counts.uniform_pushes;
        if (p_desc->has_mesh) {
            const R_Mesh *mesh = &p_desc->mesh;
            frame_counts.batches += (uint32_t)mesh->batch_count;
            frame_counts.upload_bytes +=
                (uint64_t)mesh->vertex_count * sizeof(R_Vertex) + (uint64_t)mesh->index_count * sizeof(uint32_t);
            const SDL_GPUBufferBinding vertices = {.buffer = vertex_buffer,
                                                   .offset = vertex_offsets[p]};
            const SDL_GPUBufferBinding indices = {.buffer = index_buffer,
                                                  .offset = index_offsets[p]};
            SDL_BindGPUVertexBuffers(pass, 0, &vertices, 1);
            SDL_BindGPUIndexBuffer(pass, &indices, SDL_GPU_INDEXELEMENTSIZE_32BIT);
            for (size_t i = 0; i < mesh->batch_count; ++i) {
                const R_Batch *batch = &mesh->batches[i];
                const R_Material *material = &mesh->materials[batch->material_index];
                const R_DrawState state = p_desc->draw_state_count > 0
                                              ? p_desc->draw_states[batch->draw_state_index]
                                              : R_DrawStateFromMaterial(material);
                SDL_GPUGraphicsPipeline *pipeline = get_pipeline(
                    state.depth_test, state.depth_write, state.cull_mode, state.blend_mode);
                if (!pipeline) {
                    SDL_EndGPURenderPass(pass);
                    return submit_after_acquire_failed(buffer, "select material pipeline");
                }
                const float fog_mode_flag = !p_desc->fog.enabled
                                                ? 0.0f
                                                : (p_desc->fog.mode == R_FOG_VERTEX_FACTOR ? 2.0f
                                                                                           : 1.0f);
                /* A material that asks for the linear filter is sampled as the pass says: by the hardware filter, by the
                 * three point filter in the shader over a point sample, or by point. */
                const uint32_t pass_filter = Sys_EffectiveTextureFilter(sys_texture_filter, p_desc->texture_filter);
                uint32_t sampler_filter = state.sampler.filter;
                float three_point = 0.0f;
                if (sampler_filter == R_FILTER_LINEAR && pass_filter == R_TEXFILTER_THREE_POINT) {
                    sampler_filter = R_FILTER_NEAREST;
                    three_point = 1.0f;
                } else if (pass_filter == R_TEXFILTER_POINT) {
                    sampler_filter = R_FILTER_NEAREST;
                }
                /* The tile shift of the guest tile: 1 to 10 shifts the coordinate right, 11 to 15 left by 16 minus it. */
                const uint32_t shift_s = state.tile_shift_s, shift_t = state.tile_shift_t;
                const float scale_s = shift_s == 0 ? 1.0f : shift_s <= 10 ? ldexpf(1.0f, -(int)shift_s) : ldexpf(1.0f, 16 - (int)shift_s);
                const float scale_t = shift_t == 0 ? 1.0f : shift_t <= 10 ? ldexpf(1.0f, -(int)shift_t) : ldexpf(1.0f, 16 - (int)shift_t);
                float uniforms[56] = {
                    state.alpha_cutoff,
                    (float)state.alpha_compare,
                    p_desc->fog.near_plane,
                    p_desc->fog.far_plane,
                    p_desc->fog.color[0],
                    p_desc->fog.color[1],
                    p_desc->fog.color[2],
                    fog_mode_flag,
                    (float)state.combiner_mode,
                    three_point,
                    state.glyph_shadow_strength,
                    sys_brightness,
                    light_set ? 1.0f : 0.0f,
                    0.0f,
                    0.0f,
                    light_set && p_desc->weapon_pass ? 1.0f : 0.0f,
                    light_set ? light_set->camera[0] : 0.0f,
                    light_set ? light_set->camera[1] : 0.0f,
                    light_set ? light_set->camera[2] : 0.0f,
                    0.0f,
                    (float)(lights_used & 0xFFFFu),
                    (float)(lights_used >> 16),
                    (float)(casters_used & 0xFFFFu),
                    (float)(casters_used >> 16),
                    (float)p_desc->fog.mix,
                    state.two_cycle ? 1.0f : 0.0f,
                    scale_s,
                    scale_t};
                memcpy(uniforms + 28, state.prim_color, sizeof(state.prim_color));
                memcpy(uniforms + 32, state.env_color, sizeof(state.env_color));
                for (size_t k = 0; k < R_COMBINE_SLOTS; ++k)
                    uniforms[36 + k] = (float)state.combine[k];
                memcpy(uniforms + 52, state.tint_color, sizeof(state.tint_color));
                uniforms[55] = state.tint_amount;
                /* A batch that repeats the last one's uniforms, pipeline, texture and sampler pushes and binds nothing,
                 * so a run of draws of one material costs the draw call alone. */
                if (!have_uniforms || memcmp(bound_uniforms, uniforms, sizeof(uniforms)) != 0) {
                    SDL_PushGPUFragmentUniformData(buffer, 0, uniforms, sizeof(uniforms));
                    ++frame_counts.uniform_pushes;
                    memcpy(bound_uniforms, uniforms, sizeof(uniforms));
                    have_uniforms = true;
                }
                const bool pipeline_changed = pipeline != bound_pipeline;
                if (pipeline_changed) {
                    SDL_BindGPUGraphicsPipeline(pass, pipeline);
                    ++frame_counts.pipeline_binds;
                    bound_pipeline = pipeline;
                }
                SDL_GPUTexture *white_tex = resources.white ? resources.white : default_white;
                SDL_GPUTexture *texture = material->texture_index == R_TEXTURE_NONE
                                              ? white_tex
                                              : resources.textures[material->texture_index];
                SDL_GPUSampler *sampler = samplers[state.sampler.wrap_u][state.sampler.wrap_v][sampler_filter];
                if (pipeline_changed || texture != bound_texture || sampler != bound_sampler) {
                    const SDL_GPUTextureSamplerBinding binding = {.texture = texture, .sampler = sampler};
                    SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
                    ++frame_counts.sampler_binds;
                    bound_texture = texture;
                    bound_sampler = sampler;
                }
                SDL_DrawGPUIndexedPrimitives(pass, batch->index_count, 1, batch->first_index, 0, 0);
            }
        }
        /* A run of world passes ends here: seal its T junction gaps before the weapon's depth clear or the HUD draws. The
         * next pass opens a new render pass that loads the sealed colour and the depth. */
        if (next_seal < seal_range_count && seal_ranges[next_seal].last_pass == p) {
            SDL_EndGPURenderPass(pass);
            pass = NULL;
            if (!encode_seal(buffer, &seal_ranges[next_seal], width, height))
                return submit_after_acquire_failed(buffer, "seal the world");
            ++next_seal;
        }
    }
    if (pass)
        SDL_EndGPURenderPass(pass);
    /* An armed capture copies the frame inside this command buffer, so reading it later never waits on the GPU. */
    SDL_GPUTransferBuffer *arm_download = NULL;
    if (armed_request && !armed_download) {
        const uint64_t bytes = (uint64_t)width * height * 4u;
        if (bytes <= UINT32_MAX) {
            const SDL_GPUTransferBufferCreateInfo download_info = {.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD,
                                                                   .size = (uint32_t)bytes};
            arm_download = SDL_CreateGPUTransferBuffer(device, &download_info);
            SDL_GPUCopyPass *copy = arm_download ? SDL_BeginGPUCopyPass(buffer) : NULL;
            if (copy) {
                const SDL_GPUTextureRegion source = {.texture = color_target, .w = width, .h = height, .d = 1};
                const SDL_GPUTextureTransferInfo dest = {
                    .transfer_buffer = arm_download, .pixels_per_row = width, .rows_per_layer = height};
                SDL_DownloadFromGPUTexture(copy, &source, &dest);
                SDL_EndGPUCopyPass(copy);
            } else if (arm_download) {
                SDL_ReleaseGPUTransferBuffer(device, arm_download);
                arm_download = NULL;
            }
        }
        armed_request = false;
    }
    const uint64_t encoded_ns = Sys_Nanoseconds();
    atomic_store(&video_stage, "submit");
    if (arm_download) {
        armed_fence = SDL_SubmitGPUCommandBufferAndAcquireFence(buffer);
        has_frame = armed_fence != NULL;
        if (has_frame) {
            armed_download = arm_download;
            armed_width = width;
            armed_height = height;
        } else {
            SDL_ReleaseGPUTransferBuffer(device, arm_download);
        }
        sys_frame_ring_end(&offscreen_ring, NULL); /* the capture owns this frame's fence */
    } else {
        SDL_GPUFence *frame_fence = SDL_SubmitGPUCommandBufferAndAcquireFence(buffer);
        has_frame = frame_fence != NULL;
        sys_frame_ring_end(&offscreen_ring, frame_fence);
    }
    if (!has_frame)
        return video_fail("submit rendered GPU frame");
    R_ComputeStats(commands, &last_stats);
    const uint64_t end_ns = Sys_Nanoseconds();
    last_stats.frame_us = end_ns >= start_ns ? (end_ns - start_ns) / 1000u : 0u;
    has_stats = true;
    frame_counts.passes = (uint32_t)pass_count;
    frame_counts.triangles = last_stats.triangle_count;
    frame_counts.ring_ns = waited_ns - start_ns;
    frame_counts.acquire_ns = acquired_ns - waited_ns;
    frame_counts.targets_ns = targets_ns - acquired_ns;
    frame_counts.encode_ns = encoded_ns - targets_ns;
    frame_counts.submit_ns = end_ns - encoded_ns;
    sys_video_window_frame(&video_window, end_ns, &frame_counts);
    video_window_log(end_ns);
    /* A frame that takes over a second names the stage that took it, so a driver that compiles or stalls inside one
     * call is told from a frame that is only large. */
    if (end_ns - start_ns >= 1000u * 1000000u) {
        char note[256];
        (void)snprintf(note, sizeof note,
                       "video: slow frame %llu ms: ring wait %llu, targets %llu, encode %llu, submit %llu, "
                       "%zu passes, %ux%u",
                       (unsigned long long)((end_ns - start_ns) / 1000000u),
                       (unsigned long long)((waited_ns - start_ns) / 1000000u),
                       (unsigned long long)((targets_ns - waited_ns) / 1000000u),
                       (unsigned long long)((encoded_ns - targets_ns) / 1000000u),
                       (unsigned long long)((end_ns - encoded_ns) / 1000000u), pass_count, width, height);
        Sys_Log(note);
    }
    return true;
}
/* Reads the render target back as tightly packed RGB rows from the top, in memory the caller frees with SDL_free. The
 * download buffer is the API's 32 bit size, so a target past a billion pixels is refused and not cut. */
static bool capture_rgb(unsigned char **out_rgb, uint32_t *out_w, uint32_t *out_h) {
    if (sys_headless || !device || !has_frame || !out_rgb || !out_w || !out_h)
        return false;
    const size_t pixels = (size_t)target_width * target_height;
    if (!pixels || pixels > UINT32_MAX / 4u)
        return false;
    const SDL_GPUTransferBufferCreateInfo info = {.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD,
                                                  .size = (uint32_t)(pixels * 4u)};
    SDL_GPUTransferBuffer *download = SDL_CreateGPUTransferBuffer(device, &info);
    if (!download)
        return false;
    SDL_GPUCommandBuffer *buffer = SDL_AcquireGPUCommandBuffer(device);
    if (!buffer) {
        SDL_ReleaseGPUTransferBuffer(device, download);
        return false;
    }
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(buffer);
    if (!copy) {
        (void)SDL_CancelGPUCommandBuffer(buffer);
        SDL_ReleaseGPUTransferBuffer(device, download);
        return false;
    }
    const SDL_GPUTextureRegion source = {
        .texture = color_target, .w = target_width, .h = target_height, .d = 1};
    const SDL_GPUTextureTransferInfo dest = {.transfer_buffer = download,
                                             .pixels_per_row = target_width,
                                             .rows_per_layer = target_height};
    SDL_DownloadFromGPUTexture(copy, &source, &dest);
    SDL_EndGPUCopyPass(copy);
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(buffer);
    bool ok = fence && SDL_WaitForGPUFences(device, true, &fence, 1);
    if (ok) {
        const unsigned char *rgba = SDL_MapGPUTransferBuffer(device, download, false);
        if (!rgba) {
            ok = false;
        } else {
            unsigned char *rgb = SDL_malloc(pixels * 3u);
            if (!rgb) {
                ok = false;
            } else {
                for (size_t i = 0; i < pixels; ++i)
                    memcpy(rgb + i * 3u, rgba + i * 4u, 3u);
                *out_rgb = rgb;
                *out_w = target_width;
                *out_h = target_height;
            }
            SDL_UnmapGPUTransferBuffer(device, download);
        }
    }
    if (fence)
        SDL_ReleaseGPUFence(device, fence);
    SDL_ReleaseGPUTransferBuffer(device, download);
    return ok;
}

bool Sys_CaptureFrameToMemory(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    return capture_rgb(rgb, width, height);
}

void Sys_FreeCapture(unsigned char *rgb) { SDL_free(rgb); }

bool Sys_CaptureFrame(const char *path) {
    if (!path || !*path)
        return false;
    unsigned char *rgb = NULL;
    uint32_t width = 0, height = 0;
    if (!capture_rgb(&rgb, &width, &height))
        return false;
    FILE *out = fopen(path, "wb");
    bool ok = out && fprintf(out, "P6\n%u %u\n255\n", width, height) >= 0 &&
              fwrite(rgb, 3, (size_t)width * height, out) == (size_t)width * height;
    if (out && fclose(out) != 0)
        ok = false;
    SDL_free(rgb);
    return ok;
}

/* The mode the swapchain presents with. Vsync is what the swapchain starts with. */
static Sys_PresentMode present_mode = SYS_PRESENT_VSYNC;

static SDL_GPUPresentMode gpu_present_mode(Sys_PresentMode mode) {
    return mode == SYS_PRESENT_MAILBOX ? SDL_GPU_PRESENTMODE_MAILBOX
           : mode == SYS_PRESENT_IMMEDIATE ? SDL_GPU_PRESENTMODE_IMMEDIATE
                                           : SDL_GPU_PRESENTMODE_VSYNC;
}

/* Only a window the device presents to has a mode to choose: an offscreen target has no swapchain. */
bool Sys_PresentModeSupported(Sys_PresentMode mode) {
    if (mode > SYS_PRESENT_IMMEDIATE || sys_headless || !device || !claimed || !sys_window)
        return false;
    return SDL_WindowSupportsGPUPresentMode(device, sys_window, gpu_present_mode(mode));
}

bool Sys_SetPresentMode(Sys_PresentMode mode) {
    if (!Sys_PresentModeSupported(mode))
        return false;
    if (!SDL_SetGPUSwapchainParameters(device, sys_window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, gpu_present_mode(mode)))
        return video_fail("set the present mode");
    present_mode = mode;
    return true;
}

Sys_PresentMode Sys_GetPresentMode(void) { return present_mode; }

bool Sys_VideoSize(uint32_t *width, uint32_t *height) {
    int w = 0, h = 0;
    if (sys_headless || !sys_window || !width || !height || !SDL_GetWindowSizeInPixels(sys_window, &w, &h) || w < 1 ||
        h < 1)
        return false;
    *width = (uint32_t)w;
    *height = (uint32_t)h;
    return true;
}

SDL_Window *Sys_Window(void) { return sys_headless ? NULL : sys_window; }

bool Sys_SetWindowSize(uint32_t width, uint32_t height) {
    if (sys_headless || !sys_window || !width || !height || width > INT32_MAX || height > INT32_MAX)
        return false;
    const bool ok = SDL_SetWindowSize(sys_window, (int)width, (int)height) && SDL_SyncWindow(sys_window);
    if (ok)
        cache_window_size((int)width, (int)height);
    return ok;
}

bool Sys_RenderTargetSize(uint32_t *width, uint32_t *height) {
    uint32_t w = 0, h = 0;
    if (!width || !height || !Sys_VideoSize(&w, &h))
        return false;
    return render_size_for(w, h, width, height);
}

bool Sys_SetRenderScale(float scale) {
    if (!isfinite(scale) || scale <= 0.0f || scale > 1024.0f)
        return false;
    render_scale = scale;
    fixed_width = fixed_height = 0;
    failed_width = 0;
    return true;
}
float Sys_GetRenderScale(void) { return render_scale; }

bool Sys_SetRenderSize(uint32_t width, uint32_t height) {
    if ((width == 0) != (height == 0))
        return false;
    if ((uint64_t)width * height > UINT64_MAX / 16u)
        return false;
    fixed_width = width;
    fixed_height = height;
    failed_width = 0;
    return true;
}

bool Sys_MsaaSupported(uint32_t samples) {
    if (samples == 1)
        return true;
    if (samples != 2 && samples != 4 && samples != 8)
        return false;
    if (sys_headless || !device)
        return false;
    return SDL_GPUTextureSupportsSampleCount(device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, sample_count_enum(samples)) &&
           SDL_GPUTextureSupportsSampleCount(device, depth_format, sample_count_enum(samples));
}
bool Sys_SetMsaa(uint32_t samples) {
    if (!Sys_MsaaSupported(samples))
        return false;
    msaa_samples = samples;
    failed_width = 0;
    return true;
}
uint32_t Sys_GetMsaa(void) { return msaa_samples; }

bool Sys_SetFramesInFlight(uint32_t frames) {
    if (frames < 1 || frames > 3 || sys_headless || !device || !claimed)
        return false;
    return SDL_SetGPUAllowedFramesInFlight(device, frames);
}

/* The memory of this process now, in bytes, or 0 when the system does not say. */
static uint64_t process_rss_bytes(void) {
#if defined(__linux__)
    FILE *statm = fopen("/proc/self/statm", "r");
    unsigned long long pages = 0, resident = 0;
    const bool read = statm && fscanf(statm, "%llu %llu", &pages, &resident) == 2;
    if (statm)
        (void)fclose(statm);
    return read ? (uint64_t)resident * 4096u : 0u;
#else
    return 0;
#endif
}

#if defined(__linux__)
/* The number in a cgroup limit file, 0 for max or a file that is not there. */
static uint64_t cgroup_limit_file(const char *path) {
    FILE *file = fopen(path, "r");
    unsigned long long value = 0;
    const bool read = file && fscanf(file, "%llu", &value) == 1;
    if (file)
        (void)fclose(file);
    return read ? value : 0u;
}
#endif

/* The most memory this process may use: the smaller of the machine's memory and the limit of its cgroup or any cgroup
 * above it (a container or a service). 0 when the system does not say. */
static uint64_t process_memory_limit_bytes(void) {
#if defined(__linux__)
    /* MemAvailable is the room the system (or the container's own meminfo) can still give, which MemTotal is not: a
     * container already holds part of its total. MemTotal bounds only a system that does not report MemAvailable. */
    uint64_t limit = 0, available = 0;
    FILE *info = fopen("/proc/meminfo", "r");
    char line[480];
    while (info && fgets(line, sizeof line, info)) {
        unsigned long long kib = 0;
        if (sscanf(line, "MemAvailable: %llu", &kib) == 1)
            available = (uint64_t)kib * 1024u;
        else if (sscanf(line, "MemTotal: %llu", &kib) == 1)
            limit = (uint64_t)kib * 1024u;
    }
    if (info)
        (void)fclose(info);
    if (available)
        limit = 0;
    char path[512] = "";
    FILE *self = fopen("/proc/self/cgroup", "r");
    if (self) {
        while (fgets(line, sizeof line, self))
            if (!strncmp(line, "0::", 3)) {
                line[strcspn(line, "\n")] = 0;
                (void)snprintf(path, sizeof path, "%s", line + 3);
            }
        (void)fclose(self);
    }
    for (;;) {
        char file[600];
        (void)snprintf(file, sizeof file, "/sys/fs/cgroup%s/memory.max", strcmp(path, "/") ? path : "");
        limit = sys_prewarm_tighter(limit, cgroup_limit_file(file));
        char *slash = strrchr(path, '/');
        if (!slash || slash == path)
            break;
        *slash = 0;
    }
    return sys_prewarm_limit(available, process_rss_bytes(), limit);
#else
    return 0;
#endif
}

/* One flat rectangle of the bar, in pixels of a w by h target, as a quad whose top edge is colour `top` and foot colour
 * `foot`. Clip space is y up, so the pixel rows are flipped. */
static void prewarm_quad(R_Vertex out[4], SysBarRect rect, uint32_t w, uint32_t h, const float top[4],
                         const float foot[4]) {
    const float x0 = 2.0f * (float)rect.x / (float)w - 1.0f;
    const float x1 = 2.0f * (float)((int64_t)rect.x + rect.width) / (float)w - 1.0f;
    const float y0 = 1.0f - 2.0f * (float)rect.y / (float)h;
    const float y1 = 1.0f - 2.0f * (float)((int64_t)rect.y + rect.height) / (float)h;
    const float xs[4] = {x0, x1, x1, x0};
    const float ys[4] = {y0, y0, y1, y1};
    for (int i = 0; i < 4; ++i) {
        out[i] = (R_Vertex){.position = {xs[i], ys[i], 0.5f}};
        memcpy(out[i].color, i < 2 ? top : foot, 4 * sizeof(float));
    }
}

/* Makes the pipelines of the common draw states for the current sample count, and draws each once. A software Vulkan
 * builds a state's shader when it first runs it, which on a slow core is seconds for each new state and stalls a frame
 * mid game. Each state is drawn in a frame of its own, a triangle of each winding on one pixel, and the frame shows the
 * loading bar (sys_progress_bar.h) on black filled to the states drawn before it, so a slow start shows smooth progress.
 * A last frame shows the full bar. */
static bool prewarm_pipelines(void);
bool Sys_PrewarmPipelines(void) {
    prewarm_no_wait = true;
    const bool ok = prewarm_pipelines();
    prewarm_no_wait = false;
    return ok;
}
static bool prewarm_pipelines(void) {
    if (sys_headless || !device || !sys_window)
        return false;
    enum { kStates = SYS_PIPELINE_STATES };
    _Static_assert((int)kBlendModes == (int)SYS_PIPELINE_BLEND_MODES,"the pipeline table has every blend mode");
    /* In table order, until the memory taken is half the room the process had. The rest are made when first used. */
    const uint64_t memory_limit = process_memory_limit_bytes();
    const uint64_t memory_start = process_rss_bytes();
    uint32_t prepared = 0;
    for (; prepared < kStates && sys_prewarm_may_continue(memory_limit, memory_start, process_rss_bytes()); ++prepared) {
        SysPipelineState wanted;
        if (!sys_pipeline_state(prepared, &wanted) ||
            !get_pipeline(wanted.depth_test, wanted.depth_write, wanted.cull, wanted.blend))
            return false;
    }
    if (prepared < kStates) {
        char note[96];
        (void)snprintf(note, sizeof note, "video: pipeline prewarm bounded by memory at %u of %u states", prepared,
                       (unsigned)kStates);
        Sys_Log(note);
    }
    int window_w = 0, window_h = 0;
    uint32_t w = 0, h = 0;
    if (!SDL_GetWindowSizeInPixels(sys_window, &window_w, &window_h) || window_w < 1 || window_h < 1 ||
        !render_size_for((uint32_t)window_w, (uint32_t)window_h, &w, &h))
        return video_fail("size the prewarm frames");
    /* Both windings, so a state that culls one side still draws the other. Clip space, covering the whole target. Black,
     * so what shows is the backdrop. */
    static const R_Vertex vertices[6] = {
        {.position = {-1.0f, -1.0f, 0.5f}, .color = {0, 0, 0, 1}}, {.position = {3.0f, -1.0f, 0.5f}, .color = {0, 0, 0, 1}},
        {.position = {-1.0f, 3.0f, 0.5f}, .color = {0, 0, 0, 1}},  {.position = {-1.0f, -1.0f, 0.5f}, .color = {0, 0, 0, 1}},
        {.position = {-1.0f, 3.0f, 0.5f}, .color = {0, 0, 0, 1}},  {.position = {3.0f, -1.0f, 0.5f}, .color = {0, 0, 0, 1}}};
    static const uint32_t indices[6] = {0, 1, 2, 3, 4, 5};
    static const uint32_t quad_indices[6] = {0, 1, 2, 0, 2, 3};
    static const R_Material material = {.texture_index = R_TEXTURE_NONE, .alpha_mode = R_ALPHA_OPAQUE};
    static const R_Batch batch = {.first_index = 0, .index_count = 6, .material_index = 0, .draw_state_index = 0};
    const R_Mesh mesh = {.vertices = vertices, .vertex_count = 6, .indices = indices, .index_count = 6,
                         .materials = &material, .material_count = 1, .batches = &batch, .batch_count = 1};
    R_DrawState *states = SDL_calloc(kStates, sizeof(*states));
    if (!states)
        return video_fail("allocate prewarm states");
    for (uint32_t i = 0; i < prepared; ++i) {
        SysPipelineState wanted;
        (void)sys_pipeline_state(i, &wanted);
        states[i] = R_DrawStateFromMaterial(&material);
        states[i].depth_test = wanted.depth_test;
        states[i].depth_write = wanted.depth_write;
        states[i].cull_mode = wanted.cull;
        states[i].blend_mode = wanted.blend;
    }
    R_DrawState flat = R_DrawStateFromMaterial(&material);
    flat.depth_test = false;
    flat.depth_write = false;
    bool ok = true;
    const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    const SysBarRect track = sys_progress_boot_track(w, h);
    /* The first frame clears the target and draws the empty bar. Each later frame carries as many states as fit in a
     * progress step of wall time (sys_prewarm_pace.h) and draws the fill over the bar, with no clear, so a slow device
     * does not clear a full target for every state. The last frame shows the full bar, after the states or when the loop
     * ran out of its time, and the states not drawn are built when first used. */
    const uint64_t loop_start_ns = Sys_Nanoseconds();
    uint32_t drawn = 0, in_frame = 0;
    uint64_t took_ns = 0, wait_start_ns = 0;
    bool first = true, last = false, out_of_time = false;
    while (ok && !last) {
        const uint32_t count =
            first || out_of_time ? 0 : sys_prewarm_batch(SYS_PREWARM_STEP_NS, took_ns, in_frame, prepared - drawn);
        last = !first && count == 0;
        const float shown = last ? 1.0f : prepared ? (float)drawn / (float)prepared : 1.0f;
        const SysProgressBar bar = sys_progress_bar(track, shown);
        R_Vertex track_vertices[4], fill_vertices[4];
        prewarm_quad(track_vertices, bar.track, w, h, sys_progress_track, sys_progress_track);
        prewarm_quad(fill_vertices, bar.fill, w, h, sys_progress_gold, sys_progress_orange);
        R_CommandList commands;
        R_Begin(&commands, black);
        R_Pass clear;
        R_PassInit(&clear);
        clear.clear_flags = first ? R_CLEAR_ALL : R_CLEAR_NONE;
        memcpy(clear.clear_color, black, sizeof black);
        ok = R_SubmitPass(&commands, &clear);
        for (uint32_t i = 0; ok && i < count; ++i) {
            R_Pass pass;
            R_PassInit(&pass);
            pass.scissor = (R_Scissor){.x = 0, .y = 0, .width = 1, .height = 1, .enabled = true};
            pass.mesh = mesh;
            pass.has_mesh = true;
            pass.draw_states = &states[drawn + i];
            pass.draw_state_count = 1;
            ok = R_SubmitPass(&commands, &pass);
        }
        const struct {
            R_Vertex *quad;
            bool shown;
        } quads[2] = {{track_vertices, first && bar.track.width > 0}, {fill_vertices, bar.fill.width > 0}};
        for (int q = 0; ok && q < 2; ++q) {
            if (!quads[q].shown)
                continue;
            R_Pass pass;
            R_PassInit(&pass);
            pass.mesh = (R_Mesh){.vertices = quads[q].quad, .vertex_count = 4, .indices = quad_indices, .index_count = 6,
                                 .materials = &material, .material_count = 1, .batches = &batch, .batch_count = 1};
            pass.has_mesh = true;
            pass.draw_states = &flat;
            pass.draw_state_count = 1;
            ok = R_SubmitPass(&commands, &pass);
        }
        const uint64_t frame_start_ns = Sys_Nanoseconds();
        if (first && wait_start_ns == 0)
            Sys_Log("video: pipeline prewarm first frame begins");
        frame_skipped = false;
        SDL_PumpEvents(); /* a window shown by the platform is ready for an image once its events are handled */
        ok = ok && Sys_Render(&commands);
        R_Free(&commands);
        if (ok && frame_skipped) {
            /* No swapchain image yet: try this frame again for a short while, then leave the rest of the prewarm lazy. */
            if (wait_start_ns == 0)
                wait_start_ns = Sys_Nanoseconds();
            if (sys_prewarm_out_of_time(Sys_Nanoseconds(), wait_start_ns, SYS_PREWARM_WINDOW_NS)) {
                Sys_Log("video: pipeline prewarm stopped, the window or the GPU gave no room for a frame");
                break;
            }
            SDL_Delay(5);
            last = false; /* the last frame is drawn again too, the loop must not end on its skipped try */
            continue;
        }
        wait_start_ns = 0;
        took_ns = Sys_Nanoseconds() - frame_start_ns;
        if (drawn == 0 && count == 0 && first) { /* the first frame builds the targets and the first shader: name its cost */
            char note[96];
            (void)snprintf(note, sizeof note, "video: pipeline prewarm first frame took %llu ms",
                           (unsigned long long)(took_ns / 1000000u));
            Sys_Log(note);
        }
        drawn += count;
        in_frame = count;
        first = false;
        if (!out_of_time && drawn < prepared &&
            sys_prewarm_out_of_time(Sys_Nanoseconds(), loop_start_ns, SYS_PREWARM_BUDGET_NS)) {
            out_of_time = true;
            char note[96];
            (void)snprintf(note, sizeof note, "video: pipeline prewarm drew %u of %u states within its time", drawn,
                           prepared);
            Sys_Log(note);
        }
    }
    SDL_free(states);
    return ok;
}

bool Sys_GetDisplayInfo(Sys_DisplayInfo *info) {
    if (!info || sys_headless || !sys_window)
        return false;
    *info = (Sys_DisplayInfo){0};
    int count = 0;
    SDL_DisplayID *displays = SDL_GetDisplays(&count);
    info->monitor_count = count > 0 ? (uint32_t)count : 0u;
    const SDL_DisplayID current = SDL_GetDisplayForWindow(sys_window);
    for (int i = 0; displays && i < count; ++i)
        if (displays[i] == current)
            info->monitor = (uint32_t)i;
    SDL_free(displays);
    const SDL_DisplayMode *mode = current ? SDL_GetCurrentDisplayMode(current) : NULL;
    if (mode) {
        info->desktop_width = mode->w > 0 ? (uint32_t)mode->w : 0u;
        info->desktop_height = mode->h > 0 ? (uint32_t)mode->h : 0u;
        info->refresh_hz = mode->refresh_rate;
    }
    info->max_texture = 0; /* SDL_GPU does not report a limit, so a target the device cannot make fails at creation */
    info->software = false; /* SDL_GPU does not name a software device */
    info->vsync_available = Sys_PresentModeSupported(SYS_PRESENT_VSYNC);
    info->vrr_available = Sys_PresentModeSupported(SYS_PRESENT_IMMEDIATE) || Sys_PresentModeSupported(SYS_PRESENT_MAILBOX);
    info->fullscreen = (SDL_GetWindowFlags(sys_window) & SDL_WINDOW_FULLSCREEN) != 0;
    info->mode = Sys_WindowModeOf(info->fullscreen, info->fullscreen && SDL_GetWindowFullscreenMode(sys_window) != NULL);
    info->paused = SDL_GetAtomicInt(&window_paused) != 0;
    return true;
}

bool Sys_SetMonitor(uint32_t monitor) {
    if (sys_headless || !sys_window)
        return false;
    int count = 0;
    SDL_DisplayID *displays = SDL_GetDisplays(&count);
    const bool ok = displays && monitor < (uint32_t)count &&
                    SDL_SetWindowPosition(sys_window, SDL_WINDOWPOS_CENTERED_DISPLAY(displays[monitor]),
                                          SDL_WINDOWPOS_CENTERED_DISPLAY(displays[monitor]));
    SDL_free(displays);
    return ok;
}

void Sys_SetLifecycleHook(Sys_LifecycleHook hook, void *context) {
    lifecycle_hook = hook;
    lifecycle_context = context;
}
uint64_t Sys_LifecycleEpoch(void) { return lifecycle_epoch; }

bool Sys_GetTopology(Sys_MonitorInfo *monitors, size_t capacity, size_t *count, char *renderer, size_t renderer_size,
                     char *adapter, size_t adapter_size) {
    if (sys_headless || !sys_window || !count)
        return false;
    int total = 0;
    SDL_DisplayID *displays = SDL_GetDisplays(&total);
    if (!displays)
        return video_fail("list displays");
    const SDL_DisplayID primary = SDL_GetPrimaryDisplay();
    *count = (size_t)total;
    for (int i = 0; monitors && (size_t)i < capacity && i < total; ++i) {
        Sys_MonitorInfo *m = &monitors[i];
        *m = (Sys_MonitorInfo){0};
        const char *name = SDL_GetDisplayName(displays[i]);
        (void)snprintf(m->name, sizeof(m->name), "%s", name ? name : "");
        const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(displays[i]);
        if (mode) {
            m->width = mode->w > 0 ? (uint32_t)mode->w : 0u;
            m->height = mode->h > 0 ? (uint32_t)mode->h : 0u;
            m->refresh_hz = mode->refresh_rate;
        }
        m->primary = displays[i] == primary;
    }
    SDL_free(displays);
    if (renderer && renderer_size) {
        const char *driver = device ? SDL_GetGPUDeviceDriver(device) : NULL;
        (void)snprintf(renderer, renderer_size, "%s", driver ? driver : "");
    }
    if (adapter && adapter_size)
        adapter[0] = '\0'; /* SDL_GPU names no adapter */
    return true;
}

bool Sys_ApplyDisplay(const Sys_DisplayRequest *request, float *applied_scale, char *error, size_t error_size) {
    if (error && error_size)
        error[0] = '\0';
    bool ok = true;
    if (!request || sys_headless || !sys_window) {
        (void)snprintf(last_error, sizeof(last_error), "video: apply display: no window");
        ok = false;
    } else if (!Sys_WindowPlanFor(request->mode, &(Sys_WindowPlan){0})) {
        (void)snprintf(last_error, sizeof(last_error), "video: apply display: no such window mode");
        ok = false;
    } else if (request->scale != 0.0f && (!isfinite(request->scale) || request->scale < 0.0f || request->scale > 1024.0f)) {
        (void)snprintf(last_error, sizeof(last_error), "video: apply display: scale out of range");
        ok = false;
    }
    if (ok) {
        const bool was_fullscreen = (SDL_GetWindowFlags(sys_window) & SDL_WINDOW_FULLSCREEN) != 0;
        SDL_DisplayMode old_mode;
        const SDL_DisplayMode *held_mode = SDL_GetWindowFullscreenMode(sys_window);
        const bool was_exclusive = held_mode != NULL;
        if (held_mode)
            old_mode = *held_mode;
        Sys_WindowPlan plan = {0};
        (void)Sys_WindowPlanFor(request->mode, &plan);
        int old_w = 0, old_h = 0;
        (void)SDL_GetWindowSize(sys_window, &old_w, &old_h);
        const float old_scale = render_scale;
        const uint32_t old_fixed_w = fixed_width, old_fixed_h = fixed_height;
        /* A window size only takes while windowed, so leave fullscreen first and enter it last. */
        ok = SDL_SetWindowFullscreen(sys_window, false) && SDL_SyncWindow(sys_window);
        if (ok && request->width && request->height)
            ok = request->width <= INT32_MAX && request->height <= INT32_MAX &&
                 SDL_SetWindowSize(sys_window, (int)request->width, (int)request->height) && SDL_SyncWindow(sys_window);
        if (ok && plan.fullscreen) {
            SDL_DisplayMode wanted;
            const SDL_DisplayID display = SDL_GetDisplayForWindow(sys_window);
            if (plan.exclusive) {
                int want_w = (int)request->width, want_h = (int)request->height;
                const SDL_DisplayMode *desktop = display ? SDL_GetDesktopDisplayMode(display) : NULL;
                if ((want_w < 1 || want_h < 1) && desktop)
                    want_w = desktop->w, want_h = desktop->h;
                ok = display && SDL_GetClosestFullscreenDisplayMode(display, want_w, want_h, 0.0f, true, &wanted);
            }
            ok = ok && SDL_SetWindowFullscreenMode(sys_window, plan.exclusive ? &wanted : NULL) &&
                 SDL_SetWindowFullscreen(sys_window, true) && SDL_SyncWindow(sys_window);
        }
        if (!ok)
            (void)video_fail("apply display window");
        if (ok && request->scale != 0.0f) {
            render_scale = request->scale;
            fixed_width = fixed_height = 0;
        }
        /* Make the render target the new state asks for now, so a size the device cannot make fails here. */
        uint32_t pixel_w = 0, pixel_h = 0, target_w = 0, target_h = 0;
        if (ok && device && Sys_VideoSize(&pixel_w, &pixel_h))
            ok = render_size_for(pixel_w, pixel_h, &target_w, &target_h) ? ensure_target(target_w, target_h)
                                                                         : video_fail("apply display render size");
        if (!ok) {
            render_scale = old_scale;
            fixed_width = old_fixed_w;
            fixed_height = old_fixed_h;
            (void)SDL_SetWindowFullscreen(sys_window, false);
            (void)SDL_SyncWindow(sys_window);
            if (old_w > 0 && old_h > 0) {
                (void)SDL_SetWindowSize(sys_window, old_w, old_h);
                (void)SDL_SyncWindow(sys_window);
            }
            (void)SDL_SetWindowFullscreenMode(sys_window, was_exclusive ? &old_mode : NULL);
            if (was_fullscreen) {
                (void)SDL_SetWindowFullscreen(sys_window, true);
                (void)SDL_SyncWindow(sys_window);
            }
        }
    }
    if (!ok && error && error_size)
        (void)snprintf(error, error_size, "%s", last_error);
    cache_window_size(0, 0);
    if (applied_scale)
        *applied_scale = render_scale;
    return ok;
}

/* Shows the last rendered target again, as a new swapchain frame, without drawing any pass. */
static bool present_masked(void) {
    if (sys_headless || !device || !has_frame || !color_target)
        return false;
    if (!claimed)
        return true; /* an offscreen target has no swapchain to blit to */
    SDL_GPUCommandBuffer *buffer = SDL_AcquireGPUCommandBuffer(device);
    if (!buffer)
        return video_fail("acquire GPU command buffer for present");
    SDL_GPUTexture *swapchain = NULL;
    uint32_t width = 0, height = 0;
    const uint64_t present_start_ns = Sys_Nanoseconds();
    /* The prewarm does not wait for an image: a window that is not shown yet may never give one. */
    if (!(prewarm_no_wait ? SDL_AcquireGPUSwapchainTexture(buffer, sys_window, &swapchain, &width, &height)
                          : SDL_WaitAndAcquireGPUSwapchainTexture(buffer, sys_window, &swapchain, &width, &height))) {
        (void)SDL_CancelGPUCommandBuffer(buffer);
        return video_fail("acquire swapchain texture for present");
    }
    if (!swapchain && prewarm_no_wait)
        frame_skipped = true;
    if (swapchain) {
        const SDL_GPUBlitInfo blit = {.source = {.texture = color_target, .w = target_width, .h = target_height},
                                      .destination = {.texture = swapchain, .w = width, .h = height},
                                      .load_op = SDL_GPU_LOADOP_DONT_CARE,
                                      .filter = Sys_ScaleLinear(target_width == width && target_height == height, sys_world_smooth)
                                                    ? SDL_GPU_FILTER_LINEAR
                                                    : SDL_GPU_FILTER_NEAREST};
        SDL_BlitGPUTexture(buffer, &blit);
    }
    if (!SDL_SubmitGPUCommandBuffer(buffer))
        return video_fail("submit present");
    const uint64_t present_end_ns = Sys_Nanoseconds();
    if (swapchain)
        sys_video_window_swap(&video_window, present_end_ns, present_end_ns - present_start_ns);
    video_window_log(present_end_ns);
    return true;
}

bool Sys_ArmCapture(void) {
    if (sys_headless || !device || armed_download)
        return false;
    armed_request = true;
    return true;
}
bool Sys_CapturePending(void) { return armed_request || armed_download != NULL; }

/* Reads the armed capture when its frame has finished on the GPU. It never waits: false means not ready yet or nothing
 * armed, and the caller asks again after a later frame. */
bool Sys_ReadArmedCapture(unsigned char **out_rgb, uint32_t *out_w, uint32_t *out_h) {
    if (!out_rgb || !out_w || !out_h || !armed_download || !armed_fence || !SDL_QueryGPUFence(device, armed_fence))
        return false;
    const size_t pixels = (size_t)armed_width * armed_height;
    bool ok = false;
    const unsigned char *rgba = SDL_MapGPUTransferBuffer(device, armed_download, false);
    unsigned char *rgb = rgba ? SDL_malloc(pixels * 3u) : NULL;
    if (rgb) {
        for (size_t i = 0; i < pixels; ++i)
            memcpy(rgb + i * 3u, rgba + i * 4u, 3u);
        *out_rgb = rgb;
        *out_w = armed_width;
        *out_h = armed_height;
        ok = true;
    }
    if (rgba)
        SDL_UnmapGPUTransferBuffer(device, armed_download);
    SDL_ReleaseGPUFence(device, armed_fence);
    SDL_ReleaseGPUTransferBuffer(device, armed_download);
    armed_fence = NULL;
    armed_download = NULL;
    return ok;
}

void Sys_VideoShutdown(void) {
    SDL_RemoveEventWatch(video_event_watch, NULL);
    if (device) {
        if (armed_fence)
            SDL_ReleaseGPUFence(device, armed_fence);
        if (armed_download)
            SDL_ReleaseGPUTransferBuffer(device, armed_download);
        sys_frame_ring_clear(&offscreen_ring, &offscreen_ring_ops);
        if (msaa_color)
            SDL_ReleaseGPUTexture(device, msaa_color);
        (void)SDL_WaitForGPUIdle(device);
        release_resources(&resources);
        if (vertex_transfer)
            SDL_ReleaseGPUTransferBuffer(device, vertex_transfer);
        if (index_transfer)
            SDL_ReleaseGPUTransferBuffer(device, index_transfer);
        if (vertex_buffer)
            SDL_ReleaseGPUBuffer(device, vertex_buffer);
        if (index_buffer)
            SDL_ReleaseGPUBuffer(device, index_buffer);
        if (normal_transfer)
            SDL_ReleaseGPUTransferBuffer(device, normal_transfer);
        if (light_transfer)
            SDL_ReleaseGPUTransferBuffer(device, light_transfer);
        if (caster_transfer)
            SDL_ReleaseGPUTransferBuffer(device, caster_transfer);
        if (normal_buffer)
            SDL_ReleaseGPUBuffer(device, normal_buffer);
        if (light_buffer)
            SDL_ReleaseGPUBuffer(device, light_buffer);
        if (caster_buffer)
            SDL_ReleaseGPUBuffer(device, caster_buffer);
        if (color_target)
            SDL_ReleaseGPUTexture(device, color_target);
        if (depth_target)
            SDL_ReleaseGPUTexture(device, depth_target);
        if (seal_copy)
            SDL_ReleaseGPUTexture(device, seal_copy);
        if (seal_pipeline)
            SDL_ReleaseGPUGraphicsPipeline(device, seal_pipeline);
        if (seal_vertex_shader)
            SDL_ReleaseGPUShader(device, seal_vertex_shader);
        if (seal_fragment_shader)
            SDL_ReleaseGPUShader(device, seal_fragment_shader);
        if (seal_sampler)
            SDL_ReleaseGPUSampler(device, seal_sampler);
        if (default_white)
            SDL_ReleaseGPUTexture(device, default_white);
        for (size_t k = 0; k < kSampleKinds; ++k)
            for (size_t dt = 0; dt < 2; ++dt)
                for (size_t dw = 0; dw < 2; ++dw)
                    for (size_t c = 0; c < 3; ++c)
                        for (size_t b = 0; b < kBlendModes; ++b)
                            if (pipelines[k][dt][dw][c][b])
                                SDL_ReleaseGPUGraphicsPipeline(device, pipelines[k][dt][dw][c][b]);
        if (vertex_shader)
            SDL_ReleaseGPUShader(device, vertex_shader);
        if (fragment_shader)
            SDL_ReleaseGPUShader(device, fragment_shader);
        for (size_t u = 0; u < 3; ++u)
            for (size_t v = 0; v < 3; ++v)
                for (size_t filter = 0; filter < 2; ++filter)
                    if (samplers[u][v][filter])
                        SDL_ReleaseGPUSampler(device, samplers[u][v][filter]);
        if (claimed)
            SDL_ReleaseWindowFromGPUDevice(device, sys_window);
        SDL_DestroyGPUDevice(device);
    } else {
        release_resources(&resources);
    }
    if (sys_window)
        SDL_DestroyWindow(sys_window);
    device = NULL;
    vertex_shader = NULL;
    fragment_shader = NULL;
    default_white = NULL;
    memset((void *)pipelines, 0, sizeof(pipelines));
    memset(samplers, 0, sizeof(samplers));
    depth_format = SDL_GPU_TEXTUREFORMAT_INVALID;
    color_target = NULL;
    depth_target = NULL;
    seal_copy = NULL;
    seal_pipeline = NULL;
    seal_vertex_shader = NULL;
    seal_fragment_shader = NULL;
    seal_sampler = NULL;
    SDL_free(seal_ranges);
    seal_ranges = NULL;
    seal_range_count = seal_range_capacity = 0;
    depth_sampled = false;
    vertex_buffer = NULL;
    index_buffer = NULL;
    vertex_transfer = NULL;
    index_transfer = NULL;
    sys_window = NULL;
    SDL_SetAtomicInt(&cached_window_w, 0);
    SDL_SetAtomicInt(&cached_window_h, 0);
    vertex_capacity = 0;
    index_capacity = 0;
    normal_buffer = NULL;
    light_buffer = NULL;
    caster_buffer = NULL;
    normal_transfer = NULL;
    light_transfer = NULL;
    caster_transfer = NULL;
    normal_capacity = 0;
    light_capacity = 0;
    caster_capacity = 0;
    target_width = 0;
    target_height = 0;
    claimed = false;
    present_mode = SYS_PRESENT_VSYNC;
    has_frame = false;
    last_stats = (R_RenderStats){0};
    has_stats = false;
    msaa_color = NULL;
    msaa_samples = 1;
    target_msaa = 1;
    render_scale = 1.0f;
    fixed_width = fixed_height = 0;
    armed_fence = NULL;
    armed_download = NULL;
    armed_request = false;
    failed_width = 0;
    SDL_free(pass_scratch);
    pass_scratch = NULL;
    pass_scratch_capacity = 0;
}

/* The guest runs with floating point traps on. A driver divides by zero and overflows on purpose, so the window and
 * render calls run with the traps masked and put the caller's environment back, whatever scope the caller is in. */
bool Sys_VideoInit(const char *title, int width, int height) {
    fenv_t saved;
    const bool held = feholdexcept(&saved) == 0;
    const bool ok = video_init_masked(title, width, height);
    if (held)
        (void)fesetenv(&saved);
    return ok;
}
bool Sys_Present(void) {
    fenv_t saved;
    const bool held = feholdexcept(&saved) == 0;
    const bool ok = present_masked();
    if (held)
        (void)fesetenv(&saved);
    return ok;
}
bool Sys_Draw(const R_CommandList *commands) {
    fenv_t saved;
    const bool held = feholdexcept(&saved) == 0;
    const bool ok = render_masked(commands);
    atomic_store(&video_stage, "idle");
    if (held)
        (void)fesetenv(&saved);
    return ok;
}
bool Sys_Render(const R_CommandList *commands) {
    frame_skipped = false;
    if (!Sys_Draw(commands))
        return false;
    /* A headless run has no window, and a draw that was skipped (the prewarm's busy GPU) has nothing to show. */
    return sys_headless || frame_skipped || Sys_Present();
}
