/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The desktop GPU device: SDL_GPU over the shared shader bodies, Direct3D 12 with DXIL on Windows and Vulkan
 * with SPIR-V elsewhere.
 *
 * It holds every SDL_GPU object of the video path: the device, the shaders and pipelines, the colour and depth targets,
 * the mesh and lighting buffers, the texture set, and the armed capture. sys_video.c drives it through Sys_GpuDevice.
 */
#include "sys_crash.h"
#include "sys_frame_ring.h"
#include "sys_gpu.h"
#include "sys_gpu_light.h"
#include "sys_local.h"
#include "sys_noise_seed.h"
#include "sys_pipeline_states.h"
#include "sys_prewarm_budget.h"
#include "sys_video_policy.h"
#include "sys_video_window.h"
#include "renderer/r_present.h"
#include "renderer/r_draw.h"
#include "renderer/r_lights.h"
#include "renderer/r_public.h"
#include "shadow_frag.h"
#include "shadow_vert.h"
#include "triangle_frag.h"
#include "triangle_fxaa_frag.h"
#include "triangle_glyph_frag.h"
#include "triangle_lit_high_frag.h"
#include "triangle_lit_low_frag.h"
#include "triangle_lit_medium_frag.h"
#include "triangle_plain_frag.h"
#include "triangle_program_frag.h"
#include "triangle_vert.h"
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include <SDL3/SDL_vulkan.h>
#include <math.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* The one shader format this build embeds (cmake/shaders.cmake), and so the one SDL_GPU driver it can open. */
#ifdef SDL_PLATFORM_WINDOWS
#define SHADER_FORMAT SDL_GPU_SHADERFORMAT_DXIL
#define SHADER_FORMAT_PROPERTY SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXIL_BOOLEAN
#else
#define SHADER_FORMAT SDL_GPU_SHADERFORMAT_SPIRV
#define SHADER_FORMAT_PROPERTY SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN
#endif

static SDL_GPUDevice *device;
/* The largest image and framebuffer edge the open device makes. */
static uint32_t max_edge;
static SDL_GPUShader *vertex_shader;
/* The mesh fragment stage in the sizes of triangle.frag: the whole body, the plain body, the combiner program body, the
 * glyph body, the edge smoothing body of the composite and the lit bodies (lights and their shadows), one for each
 * count of texels a shadow edge reads. */
typedef enum {
    FRAG_FULL = 0,
    FRAG_PLAIN,
    FRAG_PROGRAM,
    FRAG_GLYPH,
    FRAG_FXAA,
    FRAG_LIT_LOW,
    FRAG_LIT_MEDIUM,
    FRAG_LIT_HIGH,
    FRAG_VARIANTS
} FragVariant;
static SDL_GPUShader *fragment_shaders[FRAG_VARIANTS];
/* A pipeline and the samplers it has run with, one bit for each sys_sampler_slot. */
typedef struct {
    SDL_GPUGraphicsPipeline *pipeline;
    uint32_t samplers_run;
} PipelineSlot;
/* By fragment body, depth test, depth write, cull and blend, for the sample count of the target. Made when first used or by
 * prewarm, and released when the sample count changes. A state that tests no depth never writes it, so it shares the
 * pipeline of the same state with the write off. */
static PipelineSlot pipelines[FRAG_VARIANTS][2][2][SYS_PIPELINE_CULL_MODES][SYS_PIPELINE_BLEND_MODES];
/* Zeros the first run of a pipeline binds as its vertices and storage. */
enum { RUN_ONCE_BYTES = 256 };
_Static_assert(RUN_ONCE_BYTES >= 3 * sizeof(R_Vertex), "the first run draws one triangle");
static SDL_GPUBuffer *run_once_buffer;
/* One set of render targets. With MSAA the passes draw into msaa and depth and resolve into color. */
typedef struct GpuTargets {
    SDL_GPUTexture *color, *depth, *msaa;
    uint32_t width, height, samples;
} GpuTargets;
/* full is what the capture and the present blit read. world holds the 3D picture of a frame with a world size, which the
 * frame's composite pass samples into full. */
static GpuTargets full, world;
static uint32_t target_msaa = 1;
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
} RenderResources;
static RenderResources resources;
static SDL_GPUTexture *default_white;
static SDL_GPUTextureFormat depth_format;
/* SDL's flags, each read here once. SDL writes them as (1u << 0), whose int shift count bugprone-signed-bitwise
 * reads as a signed operand, so the check is off for these lines alone. */
/* NOLINTBEGIN(bugprone-signed-bitwise) */
static const SDL_GPUTextureUsageFlags color_usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
static const SDL_GPUTextureUsageFlags depth_usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
static const SDL_GPUTextureUsageFlags sampled_usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
static const SDL_GPUBufferUsageFlags vertex_usage = SDL_GPU_BUFFERUSAGE_VERTEX;
static const SDL_GPUBufferUsageFlags index_usage = SDL_GPU_BUFFERUSAGE_INDEX;
static const SDL_GPUBufferUsageFlags storage_usage = SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ;
static const SDL_GPUShaderFormat shader_format = SHADER_FORMAT;
static const SDL_GPUShaderFormat spirv_format = SDL_GPU_SHADERFORMAT_SPIRV;
/* NOLINTEND(bugprone-signed-bitwise) */
static SDL_GPUBuffer *vertex_buffer;
static SDL_GPUBuffer *index_buffer;
static SDL_GPUTransferBuffer *vertex_transfer;
static SDL_GPUTransferBuffer *index_transfer;
static uint32_t vertex_capacity;
static uint32_t index_capacity;
/* The shadow atlas: the bodies of the frame as its lights see them, one square a light and body (motech/shadow.h). */
static SDL_GPUTexture *shadow_atlas;
static SDL_GPUTextureFormat shadow_format;
static uint32_t shadow_side;
static SDL_GPUGraphicsPipeline *shadow_pipeline;
/* The lit passes' normals, and the frame's lights and shadow tiles, as storage buffers. They always exist, a few bytes
 * when nothing is lit, so every pass has something bound. None has a fixed count. */
static SDL_GPUBuffer *normal_buffer;
static SDL_GPUBuffer *light_buffer;
static SDL_GPUBuffer *tile_buffer;
static SDL_GPUTransferBuffer *normal_transfer;
static SDL_GPUTransferBuffer *light_transfer;
static SDL_GPUTransferBuffer *tile_transfer;
static uint32_t normal_capacity;
static uint32_t light_capacity;
static uint32_t tile_capacity;
static SDL_Window *window;
static bool claimed;
/* The SDL_GPU driver the next open asks for, empty for the first one SDL finds. */
static char selected_driver[16];
static Sys_PresentMode applied_mode = SYS_PRESENT_VSYNC;
/* The present modes the claimed window can show on the display it was on when they were read. */
static bool present_modes[SYS_PRESENT_IMMEDIATE + 1];
static bool present_modes_read;
static SDL_DisplayID present_modes_display;
/* The frames in flight of an offscreen target, which has no swapchain to pace the loop (sys_frame_ring.h). */
static SysFrameRing offscreen_ring;
static bool has_stats;
static R_RenderStats last_stats;
/* What the GPU path did over the last few seconds, written to the log (sys_video_window.h). */
static SysVideoWindow video_window;

/**
 * Waits for the GPU fence of a frame in the offscreen ring.
 *
 * @param context Unused.
 * @param fence The fence.
 * @return True when the fence signalled.
 */
static bool offscreen_wait(void *context, void *fence) {
    (void)context;
    SDL_GPUFence *waited = fence;
    return SDL_WaitForGPUFences(device, true, &waited, 1);
}

/**
 * Releases the fence of a frame in the offscreen ring.
 *
 * @param context Unused.
 * @param fence The fence.
 */
static void offscreen_release(void *context, void *fence) {
    (void)context;
    SDL_ReleaseGPUFence(device, fence);
}

/**
 * Asks whether the fence of a frame in the offscreen ring signalled, without waiting.
 *
 * @param context Unused.
 * @param fence The fence.
 * @return True when it signalled.
 */
static bool offscreen_signaled(void *context, void *fence) {
    (void)context;
    return SDL_QueryGPUFence(device, fence);
}
static const SysFrameRingOps offscreen_ring_ops = {offscreen_wait, offscreen_release, NULL, offscreen_signaled};

/**
 * Logs the window report when its interval is due.
 *
 * @param now_ns The time now in nanoseconds.
 */
static void video_window_log(uint64_t now_ns) {
    if (!sys_video_window_due(&video_window, now_ns))
        return;
    char line[640];
    (void)sys_video_window_report(&video_window, now_ns, line, sizeof line);
    Sys_Log(line);
}

/**
 * Ends a frame that failed after its command buffer was acquired: the buffer is submitted so SDL gets it back.
 *
 * @param buffer The acquired command buffer.
 * @param stage What failed.
 * @return Always false.
 */
static bool submit_after_acquire_failed(SDL_GPUCommandBuffer *buffer, const char *stage) {
    (void)Sys_VideoFail(stage);
    if (!SDL_SubmitGPUCommandBuffer(buffer))
        (void)Sys_VideoFail("submit acquired swapchain after failure");
    return false;
}

/**
 * Makes one shader of the build's format.
 *
 * @param bytes The shader bytes.
 * @param size Their byte count.
 * @param stage Vertex or fragment.
 * @param uniforms Uniform buffer count.
 * @param samplers_count Sampler count.
 * @param storage_buffers Storage buffer count.
 * @return The shader, or NULL.
 */
static SDL_GPUShader *create_shader(const unsigned char *bytes, size_t size, SDL_GPUShaderStage stage,
                                    uint32_t uniforms, uint32_t samplers_count, uint32_t storage_buffers) {
    const SDL_GPUShaderCreateInfo info = {.code_size = size,
                                          .code = bytes,
                                          .entrypoint = "main",
                                          .format = shader_format,
                                          .stage = stage,
                                          .num_uniform_buffers = uniforms,
                                          .num_samplers = samplers_count,
                                          .num_storage_buffers = storage_buffers};
    return SDL_CreateGPUShader(device, &info);
}

/**
 * Maps a sample count to SDL's enum.
 *
 * @param samples 1, 2, 4 or 8.
 * @return The enum.
 */
static SDL_GPUSampleCount sample_count_enum(uint32_t samples) {
    if (samples == 8)
        return SDL_GPU_SAMPLECOUNT_8;
    if (samples == 4)
        return SDL_GPU_SAMPLECOUNT_4;
    return samples == 2 ? SDL_GPU_SAMPLECOUNT_2 : SDL_GPU_SAMPLECOUNT_1;
}

/**
 * Releases every mesh pipeline, so the table is empty.
 */
static void release_pipelines(void) {
    PipelineSlot *slots = &pipelines[0][0][0][0][0];
    for (size_t i = 0; i < sizeof pipelines / sizeof *slots; ++i)
        if (slots[i].pipeline)
            SDL_ReleaseGPUGraphicsPipeline(device, slots[i].pipeline);
    memset(pipelines, 0, sizeof(pipelines));
}

/**
 * Releases one set of targets and leaves it empty. SDL keeps a released texture alive until the frames using it are done.
 *
 * @param set The targets.
 */
static void release_targets(GpuTargets *set) {
    if (set->color)
        SDL_ReleaseGPUTexture(device, set->color);
    if (set->depth)
        SDL_ReleaseGPUTexture(device, set->depth);
    if (set->msaa)
        SDL_ReleaseGPUTexture(device, set->msaa);
    *set = (GpuTargets){0};
}

/**
 * Makes the colour, depth and multisample targets for a size, replacing the old ones only when all exist.
 *
 * @param set The targets to replace.
 * @param width Target width in pixels.
 * @param height Target height in pixels.
 * @param msaa Sample count.
 * @return True when the targets were made.
 */
static bool make_targets(GpuTargets *set, uint32_t width, uint32_t height, uint32_t msaa) {
    if (!device)
        return Sys_VideoFail("make render targets without a GPU device");
    if ((uint64_t)width * height > (UINT64_MAX / 16u))
        return Sys_VideoFail("render target size overflows");
    const SDL_GPUTextureCreateInfo color_info = {.type = SDL_GPU_TEXTURETYPE_2D,
                                                 .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                                                 .usage = color_usage | sampled_usage,
                                                 .width = width,
                                                 .height = height,
                                                 .layer_count_or_depth = 1,
                                                 .num_levels = 1,
                                                 .sample_count = SDL_GPU_SAMPLECOUNT_1};
    SDL_GPUTextureCreateInfo depth_info = color_info;
    depth_info.format = depth_format;
    depth_info.usage = depth_usage;
    depth_info.sample_count = sample_count_enum(msaa);
    SDL_GPUTextureCreateInfo msaa_info = color_info;
    msaa_info.usage = color_usage;
    msaa_info.sample_count = sample_count_enum(msaa);
    GpuTargets made = {.color = SDL_CreateGPUTexture(device, &color_info),
                       .depth = SDL_CreateGPUTexture(device, &depth_info),
                       .msaa = msaa > 1 ? SDL_CreateGPUTexture(device, &msaa_info) : NULL,
                       .width = width,
                       .height = height,
                       .samples = msaa};
    if (!made.color || !made.depth || (msaa > 1 && !made.msaa)) {
        release_targets(&made);
        return Sys_VideoFail("create render targets");
    }
    release_targets(set);
    *set = made;
    return true;
}

/**
 * Makes the targets a frame presents from.
 *
 * @param width Target width in pixels.
 * @param height Target height in pixels.
 * @param msaa Sample count.
 * @return True when the targets were made.
 */
static bool gpu_target(uint32_t width, uint32_t height, uint32_t msaa) {
    if (!make_targets(&full, width, height, msaa))
        return false;
    /* A pipeline is built for one sample count. SDL keeps a released one alive until the frames using it are done. */
    if (msaa != target_msaa)
        release_pipelines();
    target_msaa = msaa;
    return true;
}

/**
 * Grows a GPU buffer and its transfer buffer to hold bytes, doubling.
 *
 * @param gpu The GPU buffer.
 * @param transfer Its upload transfer buffer.
 * @param capacity The size both have now.
 * @param bytes The size needed.
 * @param usage What the GPU buffer is for.
 * @return True when both hold bytes.
 */
static bool grow_pair(SDL_GPUBuffer **gpu, SDL_GPUTransferBuffer **transfer, uint32_t *capacity, uint32_t bytes,
                      SDL_GPUBufferUsageFlags usage) {
    if (bytes <= *capacity)
        return true;
    /* Doubled in 64 bits and cut to the API's 32 bit size: a 32 bit doubling past 2 GiB wraps to zero and never ends. */
    uint64_t wide = *capacity ? *capacity : 4096u;
    while (wide < bytes)
        wide *= 2u;
    const uint32_t next = wide > UINT32_MAX ? UINT32_MAX : (uint32_t)wide;
    const SDL_GPUBufferCreateInfo buffer_info = {.usage = usage, .size = next};
    const SDL_GPUTransferBufferCreateInfo transfer_info = {.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = next};
    SDL_GPUBuffer *new_gpu = SDL_CreateGPUBuffer(device, &buffer_info);
    SDL_GPUTransferBuffer *new_transfer = SDL_CreateGPUTransferBuffer(device, &transfer_info);
    if (!new_gpu || !new_transfer) {
        if (new_gpu)
            SDL_ReleaseGPUBuffer(device, new_gpu);
        if (new_transfer)
            SDL_ReleaseGPUTransferBuffer(device, new_transfer);
        return Sys_VideoFail("grow mesh GPU buffer");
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

/**
 * Releases a texture set.
 *
 * @param set The set, left empty.
 */
static void release_resources(RenderResources *set) {
    if (device) {
        for (size_t i = 0; i < set->texture_count; ++i)
            if (set->textures && set->textures[i])
                SDL_ReleaseGPUTexture(device, set->textures[i]);
    }
    SDL_free((void *)set->textures);
    *set = (RenderResources){0};
}

/**
 * Frees a set under construction. Its first keep textures belong to the set it was built from, so they stay.
 *
 * @param set The set under construction.
 * @param keep How many leading textures it shares with the current set.
 */
static void release_new_resources(RenderResources *set, size_t keep) {
    if (set->textures)
        for (size_t i = 0; i < keep && i < set->texture_count; ++i)
            set->textures[i] = NULL;
    release_resources(set);
}

/**
 * Replaces the texture set with mesh's textures. The first keep textures are the ones the current set already holds, in
 * the same order and unchanged, so they stay on the GPU and only the textures after them are created and uploaded. A
 * registry that only grows then costs the new textures, not the whole table.
 *
 * @param mesh The mesh whose textures are the new set.
 * @param keep How many leading textures stay.
 * @return True when the set was replaced.
 */
/**
 * Returns the number of mipmap levels for a 2D texture.
 * @param width Base width in pixels.
 * @param height Base height in pixels.
 * @return Level count, at least 1.
 */
static uint32_t mip_levels_for(uint32_t width, uint32_t height) {
    uint32_t levels = 1;
    uint32_t span = width > height ? width : height;
    while (span > 1u) {
        span >>= 1u;
        ++levels;
    }
    return levels;
}

/**
 * Computes the total RGBA8 byte size of a texture's full mipmap chain.
 * @param width Base width in pixels.
 * @param height Base height in pixels.
 * @return Total byte count across all mip levels.
 */
static size_t mip_chain_bytes(uint32_t width, uint32_t height) {
    size_t total = 0;
    uint32_t w = width, h = height;
    for (;;) {
        total += (size_t)w * (size_t)h * 4u;
        if (w <= 1u && h <= 1u)
            break;
        w = w > 1u ? w >> 1u : 1u;
        h = h > 1u ? h >> 1u : 1u;
    }
    return total;
}

/**
 * Generates the next RGBA8 mip level by 2x2 box filtering.
 * @param src Source mip level RGBA8 bytes.
 * @param sw Source width in pixels.
 * @param sh Source height in pixels.
 * @param dst Destination mip level RGBA8 bytes.
 * @param dw Destination width in pixels.
 * @param dh Destination height in pixels.
 */
static void mip_downsample_rgba8(const unsigned char *src, uint32_t sw, uint32_t sh, unsigned char *dst, uint32_t dw,
                                 uint32_t dh) {
    for (uint32_t y = 0; y < dh; ++y) {
        const uint32_t sy0 = y * 2u < sh ? y * 2u : sh - 1u;
        const uint32_t sy1 = sy0 + 1u < sh ? sy0 + 1u : sy0;
        for (uint32_t x = 0; x < dw; ++x) {
            const uint32_t sx0 = x * 2u < sw ? x * 2u : sw - 1u;
            const uint32_t sx1 = sx0 + 1u < sw ? sx0 + 1u : sx0;
            const unsigned char *p00 = src + ((size_t)sy0 * sw + sx0) * 4u;
            const unsigned char *p10 = src + ((size_t)sy0 * sw + sx1) * 4u;
            const unsigned char *p01 = src + ((size_t)sy1 * sw + sx0) * 4u;
            const unsigned char *p11 = src + ((size_t)sy1 * sw + sx1) * 4u;
            unsigned char *o = dst + ((size_t)y * dw + x) * 4u;
            for (int c = 0; c < 4; ++c)
                o[c] = (unsigned char)(((unsigned)p00[c] + p10[c] + p01[c] + p11[c] + 2u) >> 2u);
        }
    }
}

/**
 * Copies a run of textures, with their mip chains, to the GPU through one transfer buffer.
 *
 * @param set The set holding a created texture for each of them.
 * @param mesh The mesh whose textures they are.
 * @param first The first texture of the run.
 * @param end One past its last.
 * @param image_bytes The size of their mip chains, not zero.
 * @return True when the GPU finished the copy.
 */
static bool copy_textures(const RenderResources *set, const R_Mesh *mesh, size_t first, size_t end,
                          uint32_t image_bytes) {
    const SDL_GPUTransferBufferCreateInfo upload_info = {.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
                                                         .size = image_bytes};
    SDL_GPUTransferBuffer *upload = SDL_CreateGPUTransferBuffer(device, &upload_info);
    if (!upload)
        return Sys_VideoFail("allocate texture upload");
    unsigned char *mapped = SDL_MapGPUTransferBuffer(device, upload, false);
    if (!mapped) {
        (void)Sys_VideoFail("map texture upload");
        SDL_ReleaseGPUTransferBuffer(device, upload);
        return false;
    }
    size_t offset = 0;
    for (size_t i = first; i < end; ++i) {
        const R_Texture *source = &mesh->textures[i];
        uint32_t lw = source->width, lh = source->height;
        const size_t base_bytes = (size_t)lw * lh * 4u;
        unsigned char *prev = mapped + offset;
        memcpy(prev, source->rgba8, base_bytes);
        offset += base_bytes;
        while (lw > 1u || lh > 1u) {
            const uint32_t nw = lw > 1u ? lw >> 1u : 1u;
            const uint32_t nh = lh > 1u ? lh >> 1u : 1u;
            unsigned char *curr = mapped + offset;
            mip_downsample_rgba8(prev, lw, lh, curr, nw, nh);
            Sys_CrashProgress();
            prev = curr;
            lw = nw;
            lh = nh;
            offset += (size_t)lw * lh * 4u;
        }
    }
    SDL_UnmapGPUTransferBuffer(device, upload);
    SDL_GPUCommandBuffer *buffer = SDL_AcquireGPUCommandBuffer(device);
    if (!buffer) {
        (void)Sys_VideoFail("acquire texture upload command");
        SDL_ReleaseGPUTransferBuffer(device, upload);
        return false;
    }
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(buffer);
    if (!copy) {
        (void)Sys_VideoFail("begin texture upload pass");
        (void)SDL_CancelGPUCommandBuffer(buffer);
        SDL_ReleaseGPUTransferBuffer(device, upload);
        return false;
    }
    offset = 0;
    for (size_t i = first; i < end; ++i) {
        const R_Texture *source = &mesh->textures[i];
        uint32_t lw = source->width, lh = source->height;
        const uint32_t levels = mip_levels_for(lw, lh);
        Sys_CrashProgress();
        for (uint32_t level = 0; level < levels; ++level) {
            const SDL_GPUTextureTransferInfo from = {.transfer_buffer = upload,
                                                     .offset = (uint32_t)offset,
                                                     .pixels_per_row = lw,
                                                     .rows_per_layer = lh};
            const SDL_GPUTextureRegion to = {.texture = set->textures[i], .mip_level = level, .w = lw, .h = lh, .d = 1};
            SDL_UploadToGPUTexture(copy, &from, &to, false);
            offset += (size_t)lw * lh * 4u;
            lw = lw > 1u ? lw >> 1u : 1u;
            lh = lh > 1u ? lh >> 1u : 1u;
        }
    }
    SDL_EndGPUCopyPass(copy);
    /* Every run is waited for. SDL keeps a descriptor set cache, with pools of 128 sets for each layout, for every command
     * buffer outstanding at once and frees none, and a software Vulkan holds a page of memory for each set. An upload left
     * outstanding makes the next frame take one more cache. */
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(buffer);
    const bool uploaded = fence && SDL_WaitForGPUFences(device, true, &fence, 1);
    if (fence)
        SDL_ReleaseGPUFence(device, fence);
    if (!uploaded)
        (void)Sys_VideoFail("submit texture upload");
    SDL_ReleaseGPUTransferBuffer(device, upload);
    Sys_CrashProgress();
    return uploaded;
}

/**
 * Copies the textures after the first keep to the GPU, in runs that each take a bounded amount of staging memory.
 *
 * @param set The set holding a created texture for each of them.
 * @param mesh The mesh whose textures they are.
 * @param keep How many leading textures are on the GPU already.
 * @return True when every copy finished.
 */
static bool copy_new_textures(const RenderResources *set, const R_Mesh *mesh, size_t keep) {
    size_t first = keep;
    while (first < set->texture_count) {
        uint64_t held = 0;
        size_t end = first;
        while (end < set->texture_count) {
            const uint64_t next = mip_chain_bytes(mesh->textures[end].width, mesh->textures[end].height);
            if (!sys_upload_fits(held, next))
                break;
            held += next;
            ++end;
        }
        /* A run past the bound is one texture alone, and its size was held to the API's 32 bits when it was made. */
        if (!copy_textures(set, mesh, first, end, (uint32_t)held))
            return false;
        first = end;
    }
    return true;
}

/** An upload longer than this is a stall the player sees: three frames at 60 Hz. */
static const uint64_t UPLOAD_SLOW_NS = (uint64_t)50 * 1000000u;

/**
 * Logs one line for a slow upload, so the next stall names itself.
 *
 * @param mesh The mesh whose textures went up.
 * @param keep How many leading textures were on the GPU already.
 * @param took_ns How long the upload took.
 */
static void upload_report(const R_Mesh *mesh, size_t keep, uint64_t took_ns) {
    if (took_ns <= UPLOAD_SLOW_NS)
        return;
    uint64_t bytes = 0;
    for (size_t i = keep; i < mesh->texture_count; ++i)
        bytes += mip_chain_bytes(mesh->textures[i].width, mesh->textures[i].height);
    char note[160];
    if (snprintf(note, sizeof note, "video: slow upload: %zu textures, %llu bytes, %llu ms", mesh->texture_count - keep,
                 (unsigned long long)bytes, (unsigned long long)(took_ns / 1000000u)) > 0)
        Sys_Log(note);
}

static bool gpu_upload(const R_Mesh *mesh, size_t keep) {
    Sys_VideoStageSet("texture upload");
    const uint64_t started_ns = Sys_Nanoseconds();
    bool ok = false;
    do {
        if (!device) {
            (void)Sys_VideoFail("set render resources before GPU initialization");
            break;
        }
        if (keep > resources.texture_count || keep > mesh->texture_count) {
            Sys_Log("video: kept textures are not in the current set");
            break;
        }
        RenderResources next = {.texture_count = mesh->texture_count};
        if (next.texture_count) {
            next.textures = (SDL_GPUTexture **)SDL_calloc(next.texture_count, sizeof(*next.textures));
            if (!next.textures) {
                (void)Sys_VideoFail("allocate texture handles");
                break;
            }
        }
        for (size_t i = 0; i < keep; ++i)
            next.textures[i] = resources.textures[i];
        bool made = true;
        for (size_t i = keep; i < next.texture_count && made; ++i) {
            const R_Texture *source = &mesh->textures[i];
            Sys_CrashProgress();
            /* The upload buffer size and the offsets into it are 32 bit in the API. A texture past that is refused, and
             * not cut to a size that would write past the buffer. */
            if (mip_chain_bytes(source->width, source->height) > UINT32_MAX) {
                (void)Sys_VideoFail("texture larger than one GPU upload");
                made = false;
                break;
            }
            const SDL_GPUTextureCreateInfo info = {.type = SDL_GPU_TEXTURETYPE_2D,
                                                   .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                                                   .usage = sampled_usage,
                                                   .width = source->width,
                                                   .height = source->height,
                                                   .layer_count_or_depth = 1,
                                                   .num_levels = mip_levels_for(source->width, source->height),
                                                   .sample_count = SDL_GPU_SAMPLECOUNT_1};
            next.textures[i] = SDL_CreateGPUTexture(device, &info);
            if (!next.textures[i]) {
                (void)Sys_VideoFail("create scene texture");
                made = false;
            }
        }
        if (!made) {
            release_new_resources(&next, keep);
            break;
        }
        if (!copy_new_textures(&next, mesh, keep)) {
            release_new_resources(&next, keep);
            break;
        }
        RenderResources old = resources;
        resources = next;
        /* The kept textures moved to the new set. The rest of the old set is released. */
        if (old.textures)
            for (size_t i = 0; i < keep; ++i)
                old.textures[i] = NULL;
        release_resources(&old);
        upload_report(mesh, keep, Sys_Nanoseconds() - started_ns);
        ok = true;
    } while (false);
    Sys_VideoStageSet("idle");
    return ok;
}

/**
 * Gives the blend state of a blend mode.
 *
 * @param blend_mode An R_BLEND value.
 * @return The state, blending off for R_BLEND_NONE.
 */
static SDL_GPUColorTargetBlendState blend_state_of(uint32_t blend_mode) {
    switch (blend_mode) {
    case R_BLEND_ALPHA:
        return (SDL_GPUColorTargetBlendState){.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA,
                                              .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
                                              .color_blend_op = SDL_GPU_BLENDOP_ADD,
                                              .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                                              .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
                                              .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
                                              .enable_blend = true};
    case R_BLEND_ADDITIVE:
        return (SDL_GPUColorTargetBlendState){.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA,
                                              .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                                              .color_blend_op = SDL_GPU_BLENDOP_ADD,
                                              .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                                              .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                                              .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
                                              .enable_blend = true};
    case R_BLEND_PREMULTIPLIED:
        return (SDL_GPUColorTargetBlendState){.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                                              .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
                                              .color_blend_op = SDL_GPU_BLENDOP_ADD,
                                              .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                                              .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
                                              .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
                                              .enable_blend = true};
    case R_BLEND_MULTIPLY:
    case R_BLEND_MODULATE2X:
        return (SDL_GPUColorTargetBlendState){
            .src_color_blendfactor = SDL_GPU_BLENDFACTOR_DST_COLOR,
            .dst_color_blendfactor =
                blend_mode == R_BLEND_MULTIPLY ? SDL_GPU_BLENDFACTOR_ZERO : SDL_GPU_BLENDFACTOR_SRC_COLOR,
            .color_blend_op = SDL_GPU_BLENDOP_ADD,
            .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO,
            .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
            .enable_blend = true};
    case R_BLEND_SCREEN:
        return (SDL_GPUColorTargetBlendState){.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_COLOR,
                                              .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                                              .color_blend_op = SDL_GPU_BLENDOP_ADD,
                                              .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO,
                                              .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                                              .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
                                              .enable_blend = true};
    default:
        return (SDL_GPUColorTargetBlendState){0};
    }
}

/**
 * Picks the smallest fragment body that holds what a draw asks for: the glyph body for a glyph, the edge smoothing
 * body for its composite, the plain body for a
 * draw with no combiner program, no lights and no volumetric fog, the program body for a combiner program with neither, the
 * lit body of the shadow tier for a draw with lights and no program, and the whole body for the rest.
 *
 * @param state The draw's state.
 * @param lights The lights of the pass, or NULL when it is not lit.
 * @param volumetric_fog True when the pass draws volumetric fog.
 * @return The body.
 */
static FragVariant fragment_variant_of(const R_DrawState *state, const R_LightSet *lights, bool volumetric_fog) {
    if (state->combiner_mode == R_COMBINER_GLYPH)
        return FRAG_GLYPH;
    if (state->combiner_mode == R_COMBINER_FXAA)
        return FRAG_FXAA;
    const bool program = state->combiner_mode > R_COMBINER_DECAL;
    if (volumetric_fog || (program && lights))
        return FRAG_FULL;
    if (!lights)
        return program ? FRAG_PROGRAM : FRAG_PLAIN;
    if (lights->shadow_quality == R_SHADOW_HIGH)
        return FRAG_LIT_HIGH;
    const bool soft_low = lights->shadow_quality == R_SHADOW_LOW && lights->soft;
    return lights->shadow_quality == R_SHADOW_MEDIUM || soft_low ? FRAG_LIT_MEDIUM : FRAG_LIT_LOW;
}

/**
 * Draws one triangle with a pipeline and a sampler into targets of its own and waits for it. A software Vulkan compiles a
 * shader variant when it first runs it, so this puts each compile in a submit of its own: no frame carries many of them,
 * and each one that finishes is progress the hang watchdog sees.
 *
 * @param pipeline The pipeline, built for the current sample count.
 * @param sampler The sampler the draws will use it with.
 * @return True when the GPU ran it.
 */
static bool run_once(SDL_GPUGraphicsPipeline *pipeline, SDL_GPUSampler *sampler) {
    SDL_GPUTextureCreateInfo info = {.type = SDL_GPU_TEXTURETYPE_2D,
                                     .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                                     .usage = color_usage,
                                     .width = 4,
                                     .height = 4,
                                     .layer_count_or_depth = 1,
                                     .num_levels = 1,
                                     .sample_count = sample_count_enum(target_msaa)};
    SDL_GPUTexture *color = SDL_CreateGPUTexture(device, &info);
    info.format = depth_format;
    info.usage = depth_usage;
    SDL_GPUTexture *depth = SDL_CreateGPUTexture(device, &info);
    SDL_GPUCommandBuffer *buffer = color && depth ? SDL_AcquireGPUCommandBuffer(device) : NULL;
    bool ok = false;
    if (buffer) {
        const SDL_GPUColorTargetInfo color_info = {
            .texture = color, .load_op = SDL_GPU_LOADOP_DONT_CARE, .store_op = SDL_GPU_STOREOP_DONT_CARE};
        const SDL_GPUDepthStencilTargetInfo depth_info = {.texture = depth,
                                                          .load_op = SDL_GPU_LOADOP_DONT_CARE,
                                                          .store_op = SDL_GPU_STOREOP_DONT_CARE,
                                                          .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
                                                          .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE};
        SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(buffer, &color_info, 1, &depth_info);
        if (pass) {
            static const float zeros[SYS_MATERIAL_FLOATS];
            SDL_PushGPUVertexUniformData(buffer, 0, zeros, 40 * sizeof(float));
            SDL_PushGPUFragmentUniformData(buffer, 0, zeros, sizeof(zeros));
            SDL_BindGPUGraphicsPipeline(pass, pipeline);
            const SDL_GPUBufferBinding vertices = {.buffer = run_once_buffer};
            SDL_BindGPUVertexBuffers(pass, 0, &vertices, 1);
            SDL_BindGPUVertexStorageBuffers(pass, 0, &run_once_buffer, 1);
            SDL_GPUBuffer *const storage[2] = {run_once_buffer, run_once_buffer};
            SDL_BindGPUFragmentStorageBuffers(pass, 0, storage, 2);
            const SDL_GPUTextureSamplerBinding white = {.texture = default_white, .sampler = sampler};
            const SDL_GPUTextureSamplerBinding image[5] = {white, white, white, white, white};
            SDL_BindGPUFragmentSamplers(pass, 0, image, 5);
            SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
            SDL_EndGPURenderPass(pass);
            SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(buffer);
            ok = fence && SDL_WaitForGPUFences(device, true, &fence, 1);
            if (fence)
                SDL_ReleaseGPUFence(device, fence);
        } else {
            (void)SDL_CancelGPUCommandBuffer(buffer);
        }
    }
    if (color)
        SDL_ReleaseGPUTexture(device, color);
    if (depth)
        SDL_ReleaseGPUTexture(device, depth);
    if (!ok)
        return Sys_VideoFail("run a material pipeline for the first time");
    Sys_CrashProgress();
    return true;
}

/**
 * Builds the pipeline of a draw state for the current sample count.
 *
 * @param variant The fragment body the draw runs.
 * @param depth_test Depth test on.
 * @param depth_write Depth write on, only true with the depth test on.
 * @param cull_mode An R_CULL value.
 * @param blend_mode An R_BLEND value.
 * @return The pipeline, or NULL when the device refused it.
 */
static SDL_GPUGraphicsPipeline *create_pipeline(FragVariant variant, bool depth_test, bool depth_write,
                                                uint32_t cull_mode, uint32_t blend_mode) {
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
    static const SDL_GPUCullMode cull_map[3] = {SDL_GPU_CULLMODE_NONE, SDL_GPU_CULLMODE_FRONT, SDL_GPU_CULLMODE_BACK};
    SDL_GPUColorTargetDescription target = {.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                                            .blend_state = blend_state_of(blend_mode)};
    const SDL_GPUGraphicsPipelineCreateInfo info = {
        .vertex_shader = vertex_shader,
        .fragment_shader = fragment_shaders[variant],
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
        .multisample_state = {.sample_count = sample_count_enum(target_msaa)},
        .target_info = {.color_target_descriptions = &target,
                        .num_color_targets = 1,
                        .depth_stencil_format = depth_format,
                        .has_depth_stencil_target = true}};
    const uint64_t created_ns = Sys_Nanoseconds();
    Sys_VideoStageSet("create material pipeline");
    SDL_GPUGraphicsPipeline *pipeline = SDL_CreateGPUGraphicsPipeline(device, &info);
    Sys_VideoStageSet("idle");
    if (!pipeline) {
        (void)Sys_VideoFail("create material pipeline");
        return NULL;
    }
    Sys_CrashProgress();
    /* A software Vulkan compiles each pipeline on the calling thread, so the first draw of every state is a stall. The
     * count and the time are on the log, so a slow level is told from a slow driver. */
    static uint32_t pipelines_made;
    static uint64_t pipeline_ns_total;
    const uint64_t took_ns = Sys_Nanoseconds() - created_ns;
    pipeline_ns_total += took_ns;
    ++pipelines_made;
    if (took_ns >= (uint64_t)250 * 1000000u) {
        char note[160];
        if (snprintf(note, sizeof note, "video: pipeline %u took %llu ms (total %llu ms)", pipelines_made,
                     (unsigned long long)(took_ns / 1000000u),
                     (unsigned long long)(pipeline_ns_total / 1000000u)) > 0)
            Sys_Log(note);
    }
    return pipeline;
}

/**
 * Gives the pipeline of a draw state, building it when it is first asked for and running it once for each sampler it is
 * first asked for with.
 *
 * @param variant The fragment body the draw runs.
 * @param depth_test Depth test on.
 * @param depth_write Depth write on, which only counts with the depth test on.
 * @param cull_mode An R_CULL value.
 * @param blend_mode An R_BLEND value.
 * @param sampler_slot The sys_sampler_slot of the draw's sampler.
 * @return The pipeline, or NULL when the state is out of range or the device refused it.
 */
static SDL_GPUGraphicsPipeline *get_pipeline(FragVariant variant, bool depth_test, bool depth_write, uint32_t cull_mode,
                                             uint32_t blend_mode, uint32_t sampler_slot) {
    const uint32_t dt = depth_test ? 1u : 0u;
    const uint32_t dw = depth_test && depth_write ? 1u : 0u;
    if ((unsigned)variant >= FRAG_VARIANTS || cull_mode > R_CULL_BACK || blend_mode > R_BLEND_SCREEN ||
        sampler_slot >= SYS_PIPELINE_SAMPLERS)
        return NULL;
    PipelineSlot *slot = &pipelines[variant][dt][dw][cull_mode][blend_mode];
    if (!slot->pipeline) {
        if (!device || !vertex_shader || !fragment_shaders[variant])
            return NULL;
        slot->pipeline = create_pipeline(variant, depth_test, dw != 0, cull_mode, blend_mode);
        if (!slot->pipeline)
            return NULL;
    }
    if (!(slot->samplers_run & (1u << sampler_slot))) {
        Sys_VideoStageSet("run material pipeline");
        if (!run_once(slot->pipeline, (&samplers[0][0][0])[sampler_slot]))
            return NULL;
        slot->samplers_run |= 1u << sampler_slot;
    }
    return slot->pipeline;
}

/**
 * Makes the one pixel white texture a material without a texture samples, and the zeroed buffer the first run of a
 * pipeline binds.
 *
 * @return True when both are uploaded.
 */
static bool create_fixed_resources(void) {
    const SDL_GPUTextureCreateInfo white_info = {.type = SDL_GPU_TEXTURETYPE_2D,
                                                 .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                                                 .usage = sampled_usage,
                                                 .width = 1,
                                                 .height = 1,
                                                 .layer_count_or_depth = 1,
                                                 .num_levels = 1,
                                                 .sample_count = SDL_GPU_SAMPLECOUNT_1};
    default_white = SDL_CreateGPUTexture(device, &white_info);
    if (!default_white)
        return Sys_VideoFail("create default white texture");
    const SDL_GPUBufferCreateInfo zero_info = {
        .usage = vertex_usage | storage_usage, .size = RUN_ONCE_BYTES};
    run_once_buffer = SDL_CreateGPUBuffer(device, &zero_info);
    if (!run_once_buffer)
        return Sys_VideoFail("create first run buffer");
    const SDL_GPUTransferBufferCreateInfo upload_info = {.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
                                                         .size = RUN_ONCE_BYTES + 4u};
    SDL_GPUTransferBuffer *upload = SDL_CreateGPUTransferBuffer(device, &upload_info);
    if (!upload)
        return Sys_VideoFail("create default white upload");
    unsigned char *mapped = SDL_MapGPUTransferBuffer(device, upload, false);
    if (!mapped) {
        SDL_ReleaseGPUTransferBuffer(device, upload);
        return Sys_VideoFail("map default white upload");
    }
    memset(mapped, 0, RUN_ONCE_BYTES);
    memset(mapped + RUN_ONCE_BYTES, 255, 4);
    SDL_UnmapGPUTransferBuffer(device, upload);
    SDL_GPUCommandBuffer *buffer = SDL_AcquireGPUCommandBuffer(device);
    if (!buffer) {
        SDL_ReleaseGPUTransferBuffer(device, upload);
        return Sys_VideoFail("acquire default white command");
    }
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(buffer);
    if (!copy) {
        (void)SDL_CancelGPUCommandBuffer(buffer);
        SDL_ReleaseGPUTransferBuffer(device, upload);
        return Sys_VideoFail("begin default white copy pass");
    }
    const SDL_GPUTransferBufferLocation zeros = {.transfer_buffer = upload};
    const SDL_GPUBufferRegion zero_dest = {.buffer = run_once_buffer, .size = RUN_ONCE_BYTES};
    SDL_UploadToGPUBuffer(copy, &zeros, &zero_dest, false);
    const SDL_GPUTextureTransferInfo from = {
        .transfer_buffer = upload, .offset = RUN_ONCE_BYTES, .pixels_per_row = 1, .rows_per_layer = 1};
    const SDL_GPUTextureRegion to = {.texture = default_white, .w = 1, .h = 1, .d = 1};
    SDL_UploadToGPUTexture(copy, &from, &to, false);
    SDL_EndGPUCopyPass(copy);
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(buffer);
    bool uploaded = fence && SDL_WaitForGPUFences(device, true, &fence, 1);
    if (fence)
        SDL_ReleaseGPUFence(device, fence);
    SDL_ReleaseGPUTransferBuffer(device, upload);
    if (!uploaded)
        return Sys_VideoFail("upload default white texture");
    return true;
}

/**
 * Makes the pipeline that draws a body into the shadow atlas, depth only.
 *
 * @return True when it is ready.
 */
static bool create_shadow_pipeline(void) {
    static const SDL_GPUTextureFormat formats[] = {SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTUREFORMAT_D24_UNORM,
                                                   SDL_GPU_TEXTUREFORMAT_D16_UNORM};
    shadow_format = SDL_GPU_TEXTUREFORMAT_INVALID;
    for (size_t i = 0; i < SDL_arraysize(formats) && shadow_format == SDL_GPU_TEXTUREFORMAT_INVALID; ++i)
        if (SDL_GPUTextureSupportsFormat(device, formats[i], SDL_GPU_TEXTURETYPE_2D, depth_usage | sampled_usage))
            shadow_format = formats[i];
    if (shadow_format == SDL_GPU_TEXTUREFORMAT_INVALID)
        return Sys_VideoFail("find a depth format a shader can read");
    SDL_GPUShader *vert = create_shader(shadow_vert, sizeof(shadow_vert), SDL_GPU_SHADERSTAGE_VERTEX, 1, 0, 0);
    SDL_GPUShader *frag = create_shader(shadow_frag, sizeof(shadow_frag), SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1, 0);
    if (vert && frag) {
        const SDL_GPUVertexBufferDescription buffer_description = {
            .slot = 0, .pitch = sizeof(R_Vertex), .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX};
        const SDL_GPUVertexAttribute attributes[2] = {{.location = 0,
                                                       .buffer_slot = 0,
                                                       .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
                                                       .offset = offsetof(R_Vertex, position)},
                                                      {.location = 2,
                                                       .buffer_slot = 0,
                                                       .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
                                                       .offset = offsetof(R_Vertex, uv)}};
        /* Both sides of a face cast, so a thin or open part leaves no hole. */
        const SDL_GPUGraphicsPipelineCreateInfo info = {
            .vertex_shader = vert,
            .fragment_shader = frag,
            .vertex_input_state = {.vertex_buffer_descriptions = &buffer_description,
                                   .num_vertex_buffers = 1,
                                   .vertex_attributes = attributes,
                                   .num_vertex_attributes = 2},
            .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
            .rasterizer_state = {.fill_mode = SDL_GPU_FILLMODE_FILL, .cull_mode = SDL_GPU_CULLMODE_NONE},
            .depth_stencil_state = {.compare_op = SDL_GPU_COMPAREOP_LESS,
                                    .enable_depth_test = true,
                                    .enable_depth_write = true},
            .target_info = {.depth_stencil_format = shadow_format, .has_depth_stencil_target = true}};
        shadow_pipeline = SDL_CreateGPUGraphicsPipeline(device, &info);
    }
    if (vert)
        SDL_ReleaseGPUShader(device, vert);
    if (frag)
        SDL_ReleaseGPUShader(device, frag);
    return shadow_pipeline || Sys_VideoFail("create the shadow pipeline");
}

/**
 * Reads the image and framebuffer edge of the Vulkan devices the GPU layer may pick. SDL_GPU reports no limit, so the
 * loader it already holds is asked directly.
 *
 * @return The edge, or 0 when no device answered.
 */
static uint32_t vulkan_edge(void) {
    enum { kDevices = 16 };
    if (!SDL_Vulkan_LoadLibrary(NULL))
        return 0;
    const PFN_vkGetInstanceProcAddr resolve = (PFN_vkGetInstanceProcAddr)SDL_Vulkan_GetVkGetInstanceProcAddr();
    const PFN_vkCreateInstance create = resolve ? (PFN_vkCreateInstance)resolve(VK_NULL_HANDLE, "vkCreateInstance") : NULL;
    const VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_0};
    const VkInstanceCreateInfo wanted = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app};
    VkInstance instance = VK_NULL_HANDLE;
    Sys_DeviceEdge found[kDevices];
    uint32_t count = 0;
    if (create && create(&wanted, NULL, &instance) == VK_SUCCESS) {
        const PFN_vkDestroyInstance destroy = (PFN_vkDestroyInstance)resolve(instance, "vkDestroyInstance");
        const PFN_vkEnumeratePhysicalDevices enumerate =
            (PFN_vkEnumeratePhysicalDevices)resolve(instance, "vkEnumeratePhysicalDevices");
        const PFN_vkGetPhysicalDeviceProperties describe =
            (PFN_vkGetPhysicalDeviceProperties)resolve(instance, "vkGetPhysicalDeviceProperties");
        VkPhysicalDevice physical[kDevices];
        uint32_t listed = kDevices;
        const VkResult result = enumerate && describe ? enumerate(instance, &listed, physical) : VK_ERROR_UNKNOWN;
        if (result == VK_SUCCESS || result == VK_INCOMPLETE) {
            static const Sys_DeviceRank ranks[] = {
                [VK_PHYSICAL_DEVICE_TYPE_OTHER] = SYS_DEVICE_OTHER,
                [VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU] = SYS_DEVICE_INTEGRATED,
                [VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU] = SYS_DEVICE_DISCRETE,
                [VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU] = SYS_DEVICE_VIRTUAL,
                [VK_PHYSICAL_DEVICE_TYPE_CPU] = SYS_DEVICE_CPU};
            for (uint32_t i = 0; i < listed; ++i) {
                VkPhysicalDeviceProperties properties;
                describe(physical[i], &properties);
                const VkPhysicalDeviceLimits *limits = &properties.limits;
                uint32_t edge = limits->maxImageDimension2D;
                edge = limits->maxFramebufferWidth < edge ? limits->maxFramebufferWidth : edge;
                edge = limits->maxFramebufferHeight < edge ? limits->maxFramebufferHeight : edge;
                const uint32_t type = (uint32_t)properties.deviceType;
                found[count++] = (Sys_DeviceEdge){
                    .rank = type < sizeof ranks / sizeof ranks[0] ? ranks[type] : SYS_DEVICE_OTHER, .edge = edge};
            }
        }
        if (destroy)
            destroy(instance, NULL);
    }
    SDL_Vulkan_UnloadLibrary();
    return Sys_PickedDeviceEdge(found, count);
}

/**
 * Makes the device, its shaders, the white texture and the samplers. Pipelines are built when first asked for.
 *
 * @param win The window the device presents to.
 * @param headless True when there is no GPU surface to make.
 * @param error Receives the reason on failure.
 * @param size The size of error.
 * @return True when the device is ready, or when headless.
 */
static bool gpu_open(SDL_Window *win, bool headless, char *error, size_t size) {
    if (error && size)
        error[0] = '\0';
    window = win;
    if (headless)
        return true; /* Input and audio need a window, but the dummy driver has no GPU surface. */
    const char *driver = SDL_GetCurrentVideoDriver();
    SDL_PropertiesID properties = SDL_CreateProperties();
    (void)SDL_SetBooleanProperty(properties, SHADER_FORMAT_PROPERTY, true);
    if (selected_driver[0])
        (void)SDL_SetStringProperty(properties, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, selected_driver);
    Sys_Log("video: creating the GPU device");
    device = SDL_CreateGPUDeviceWithProperties(properties);
    SDL_DestroyProperties(properties);
    if (!device)
        return Sys_VideoFail("create GPU device");
    /* Direct3D 12 and Metal fix the edge of a 2D texture at 16384. */
    const char *api = SDL_GetGPUDeviceDriver(device);
    max_edge = api && !strcmp(api, "vulkan") ? vulkan_edge() : 16384u;
    if (!max_edge)
        return Sys_VideoFail("read the GPU size limit");
    char limit[96];
    if (snprintf(limit, sizeof limit, "video: the GPU makes targets up to %u pixels a side", max_edge) > 0)
        Sys_Log(limit);
    /* An offscreen window has no presentation surface. Render and read back the same targets without asking the driver
     * for a swapchain. */
    if (!driver || strcmp(driver, "offscreen") != 0) {
        Sys_Log("video: claiming the window");
        if (!SDL_ClaimWindowForGPUDevice(device, window))
            return Sys_VideoFail("claim GPU window");
        claimed = true;
        /* Two frames queued is enough to keep the GPU busy and bounds the targets a cycling pass leaves behind. */
        (void)SDL_SetGPUAllowedFramesInFlight(device, 2);
    }
    depth_format = SDL_GPUTextureSupportsFormat(device, SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTURETYPE_2D,
                                                depth_usage)
                       ? SDL_GPU_TEXTUREFORMAT_D32_FLOAT
                       : SDL_GPU_TEXTUREFORMAT_D24_UNORM;
    vertex_shader = create_shader(triangle_vert, sizeof(triangle_vert), SDL_GPU_SHADERSTAGE_VERTEX, 1, 0, 1);
    fragment_shaders[FRAG_FULL] = create_shader(triangle_frag, sizeof(triangle_frag), SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 5, 2);
    fragment_shaders[FRAG_PLAIN] =
        create_shader(triangle_plain_frag, sizeof(triangle_plain_frag), SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 5, 2);
    fragment_shaders[FRAG_PROGRAM] =
        create_shader(triangle_program_frag, sizeof(triangle_program_frag), SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 5, 2);
    fragment_shaders[FRAG_GLYPH] =
        create_shader(triangle_glyph_frag, sizeof(triangle_glyph_frag), SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 5, 2);
    fragment_shaders[FRAG_FXAA] =
        create_shader(triangle_fxaa_frag, sizeof(triangle_fxaa_frag), SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 5, 2);
    fragment_shaders[FRAG_LIT_LOW] = create_shader(triangle_lit_low_frag, sizeof(triangle_lit_low_frag),
                                                    SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 5, 2);
    fragment_shaders[FRAG_LIT_MEDIUM] = create_shader(triangle_lit_medium_frag, sizeof(triangle_lit_medium_frag),
                                                    SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 5, 2);
    fragment_shaders[FRAG_LIT_HIGH] = create_shader(triangle_lit_high_frag, sizeof(triangle_lit_high_frag),
                                                    SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 5, 2);
    bool shaders_ready = vertex_shader != NULL;
    for (size_t v = 0; v < FRAG_VARIANTS; ++v)
        shaders_ready = shaders_ready && fragment_shaders[v] != NULL;
    if (!shaders_ready) {
        (void)Sys_VideoFail("create mesh shaders");
        if (vertex_shader) {
            SDL_ReleaseGPUShader(device, vertex_shader);
            vertex_shader = NULL;
        }
        for (size_t v = 0; v < FRAG_VARIANTS; ++v)
            if (fragment_shaders[v]) {
                SDL_ReleaseGPUShader(device, fragment_shaders[v]);
                fragment_shaders[v] = NULL;
            }
        return false;
    }
    if (!create_fixed_resources() || !create_shadow_pipeline())
        return false;
    const SDL_GPUSamplerAddressMode address[3] = {SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
                                                  SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
                                                  SDL_GPU_SAMPLERADDRESSMODE_MIRRORED_REPEAT};
    for (uint32_t u = 0; u < 3; ++u)
        for (uint32_t v = 0; v < 3; ++v)
            for (uint32_t filter = 0; filter < 2; ++filter) {
                const bool linear = filter == R_FILTER_LINEAR;
                const SDL_GPUFilter quality = linear ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
                const SDL_GPUSamplerMipmapMode mipmap =
                    linear ? SDL_GPU_SAMPLERMIPMAPMODE_LINEAR : SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
                const float max_lod = linear ? 1000.0f : 0.0f;
                SDL_GPUSamplerCreateInfo sampler_info = {
                    .min_filter = quality,
                    .mag_filter = quality,
                    .mipmap_mode = mipmap,
                    .address_mode_u = address[u],
                    .address_mode_v = address[v],
                    .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
                    .min_lod = 0.0f,
                    .max_lod = max_lod,
                    .enable_anisotropy = linear,
                    .max_anisotropy = linear ? 16.0f : 1.0f};
                samplers[u][v][filter] = SDL_CreateGPUSampler(device, &sampler_info);
                if (!samplers[u][v][filter] && linear) {
                    sampler_info.max_anisotropy = 4.0f;
                    samplers[u][v][filter] = SDL_CreateGPUSampler(device, &sampler_info);
                }
                if (!samplers[u][v][filter] && linear) {
                    sampler_info.enable_anisotropy = false;
                    sampler_info.max_anisotropy = 1.0f;
                    samplers[u][v][filter] = SDL_CreateGPUSampler(device, &sampler_info);
                }
                if (!samplers[u][v][filter])
                    return Sys_VideoFail("create material sampler");
            }
    return true;
}

/**
 * Uploads every pass's vertices and indices into the frame's two buffers.
 *
 * @param buffer The command buffer the copy joins.
 * @param passes The passes.
 * @param pass_count Their count.
 * @param vertex_offsets Receives each pass's byte offset in the vertex buffer.
 * @param index_offsets Receives each pass's byte offset in the index buffer.
 * @return True when uploaded.
 */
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
        return Sys_VideoFail("mesh upload larger than a GPU buffer");
    const uint32_t total_vertex_bytes = (uint32_t)vertex_total;
    const uint32_t total_index_bytes = (uint32_t)index_total;
    if (!total_vertex_bytes && !total_index_bytes)
        return true;
    if (!grow_pair(&vertex_buffer, &vertex_transfer, &vertex_capacity, total_vertex_bytes, vertex_usage) ||
        !grow_pair(&index_buffer, &index_transfer, &index_capacity, total_index_bytes, index_usage))
        return false;
    unsigned char *vertices = SDL_MapGPUTransferBuffer(device, vertex_transfer, true);
    if (!vertices)
        return Sys_VideoFail("map vertex upload");
    for (size_t p = 0; p < pass_count; ++p) {
        if (!passes[p].has_mesh)
            continue;
        const size_t bytes = passes[p].mesh.vertex_count * sizeof(R_Vertex);
        memcpy(vertices + vertex_offsets[p], passes[p].mesh.vertices, bytes);
    }
    SDL_UnmapGPUTransferBuffer(device, vertex_transfer);
    unsigned char *indices = SDL_MapGPUTransferBuffer(device, index_transfer, true);
    if (!indices)
        return Sys_VideoFail("map index upload");
    for (size_t p = 0; p < pass_count; ++p) {
        if (!passes[p].has_mesh)
            continue;
        const size_t bytes = passes[p].mesh.index_count * sizeof(uint32_t);
        memcpy(indices + index_offsets[p], passes[p].mesh.indices, bytes);
    }
    SDL_UnmapGPUTransferBuffer(device, index_transfer);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(buffer);
    if (!copy)
        return Sys_VideoFail("begin mesh upload pass");
    const SDL_GPUTransferBufferLocation vertex_source = {.transfer_buffer = vertex_transfer};
    const SDL_GPUTransferBufferLocation index_source = {.transfer_buffer = index_transfer};
    const SDL_GPUBufferRegion vertex_dest = {.buffer = vertex_buffer, .size = total_vertex_bytes};
    const SDL_GPUBufferRegion index_dest = {.buffer = index_buffer, .size = total_index_bytes};
    SDL_UploadToGPUBuffer(copy, &vertex_source, &vertex_dest, true);
    SDL_UploadToGPUBuffer(copy, &index_source, &index_dest, true);
    SDL_EndGPUCopyPass(copy);
    return true;
}

/**
 * Uploads the frame's lighting: the normals of every lit pass back to back, and the one light set the lit passes share.
 * normal_lo and normal_hi get each pass's first normal, in floats, as the low 16 bits and the rest, which the vertex
 * shader puts back together, so no offset is held in a float that cannot count it. The buffers are the API's 32 bit
 * size, so a frame past 4 GiB of one kind is refused.
 *
 * @param buffer The command buffer the copy joins.
 * @param passes The passes.
 * @param pass_count Their count.
 * @param normal_lo Receives the low 16 bits of each pass's first normal.
 * @param normal_hi Receives the rest.
 * @return True when uploaded.
 */
static bool upload_lighting(SDL_GPUCommandBuffer *buffer, const R_Pass *passes, size_t pass_count, uint32_t *normal_lo,
                            uint32_t *normal_hi) {
    const R_LightSet *set = NULL;
    uint64_t normal_floats = 0;
    if (!Sys_GpuFrameLights(passes, pass_count, &set))
        return Sys_VideoFail("the lit passes of one frame must share one light set");
    for (size_t p = 0; p < pass_count; ++p) {
        normal_lo[p] = 0;
        normal_hi[p] = 0;
        if (!passes[p].lit || !passes[p].has_mesh)
            continue;
        normal_lo[p] = (uint32_t)(normal_floats & 0xFFFFu);
        normal_hi[p] = (uint32_t)(normal_floats >> 16u);
        normal_floats += (uint64_t)passes[p].mesh.vertex_count * 3u;
    }
    const uint64_t normal_bytes = normal_floats * sizeof(float);
    const uint64_t light_bytes = (uint64_t)Sys_GpuLightRows(set) * sizeof(MoTechLightRow);
    const uint64_t tile_bytes = set ? (uint64_t)set->tile_count * sizeof(MoTechShadowTile) : 0;
    if (normal_bytes > UINT32_MAX || light_bytes > UINT32_MAX || tile_bytes > UINT32_MAX)
        return Sys_VideoFail("lighting upload larger than a GPU buffer");
    /* A buffer is made even for nothing, so a pass that is not lit still has storage buffers to bind. */
    const uint32_t normal_needed = normal_bytes > 64u ? (uint32_t)normal_bytes : 64u;
    const uint32_t light_needed = light_bytes > 64u ? (uint32_t)light_bytes : 64u;
    if (!grow_pair(&normal_buffer, &normal_transfer, &normal_capacity, normal_needed,
                   storage_usage) ||
        !grow_pair(&light_buffer, &light_transfer, &light_capacity, light_needed,
                   storage_usage) ||
        !grow_pair(&tile_buffer, &tile_transfer, &tile_capacity, tile_bytes > 64u ? (uint32_t)tile_bytes : 64u,
                   storage_usage))
        return false;
    if (!normal_bytes && !light_bytes && !tile_bytes)
        return true;
    if (normal_bytes) {
        unsigned char *mapped = SDL_MapGPUTransferBuffer(device, normal_transfer, true);
        if (!mapped)
            return Sys_VideoFail("map normal upload");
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
            return Sys_VideoFail("map light upload");
        memcpy(mapped, set->lights, (size_t)light_bytes);
        SDL_UnmapGPUTransferBuffer(device, light_transfer);
    }
    if (tile_bytes) {
        unsigned char *mapped = SDL_MapGPUTransferBuffer(device, tile_transfer, true);
        if (!mapped)
            return Sys_VideoFail("map shadow tile upload");
        memcpy(mapped, set->tiles, (size_t)tile_bytes);
        SDL_UnmapGPUTransferBuffer(device, tile_transfer);
    }
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(buffer);
    if (!copy)
        return Sys_VideoFail("begin lighting upload pass");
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
    if (tile_bytes) {
        const SDL_GPUTransferBufferLocation from = {.transfer_buffer = tile_transfer};
        const SDL_GPUBufferRegion to = {.buffer = tile_buffer, .size = (uint32_t)tile_bytes};
        SDL_UploadToGPUBuffer(copy, &from, &to, true);
    }
    SDL_EndGPUCopyPass(copy);
    return true;
}

/**
 * Draws the bodies of the frame into the shadow atlas, each tile as its light sees its body.
 *
 * @param buffer The command buffer the pass joins.
 * @param passes The passes, whose vertices and indices are uploaded.
 * @param pass_count Their count.
 * @param vertex_offsets Each pass's byte offset in the vertex buffer.
 * @param index_offsets Each pass's byte offset in the index buffer.
 * @return True when drawn, or when the frame has no tile.
 */
static bool draw_shadows(SDL_GPUCommandBuffer *buffer, const R_Pass *passes, size_t pass_count,
                         const uint32_t *vertex_offsets, const uint32_t *index_offsets) {
    const R_LightSet *set = NULL;
    if (!Sys_GpuFrameLights(passes, pass_count, &set) || !set || set->tile_count == 0)
        return true;
    if (shadow_side != set->atlas_side) {
        const SDL_GPUTextureCreateInfo info = {.type = SDL_GPU_TEXTURETYPE_2D,
                                               .format = shadow_format,
                                               .usage = depth_usage | sampled_usage,
                                               .width = set->atlas_side,
                                               .height = set->atlas_side,
                                               .layer_count_or_depth = 1,
                                               .num_levels = 1,
                                               .sample_count = SDL_GPU_SAMPLECOUNT_1};
        SDL_GPUTexture *made = SDL_CreateGPUTexture(device, &info);
        if (!made)
            return Sys_VideoFail("create the shadow atlas");
        if (shadow_atlas)
            SDL_ReleaseGPUTexture(device, shadow_atlas);
        shadow_atlas = made;
        shadow_side = set->atlas_side;
    }
    const SDL_GPUDepthStencilTargetInfo depth = {.texture = shadow_atlas,
                                                 .clear_depth = 1.0f,
                                                 .load_op = SDL_GPU_LOADOP_CLEAR,
                                                 .store_op = SDL_GPU_STOREOP_STORE,
                                                 .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
                                                 .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
                                                 .cycle = true};
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(buffer, NULL, 0, &depth);
    if (!pass)
        return Sys_VideoFail("begin the shadow pass");
    SDL_BindGPUGraphicsPipeline(pass, shadow_pipeline);
    for (size_t t = 0; t < set->tile_count; ++t) {
        const MoTechShadowTile *tile = &set->tiles[t];
        const float side = (float)set->atlas_side;
        const SDL_GPUViewport viewport = {.x = tile->offset[0] * side,
                                          .y = tile->offset[1] * side,
                                          .w = tile->scale[0] * side,
                                          .h = tile->scale[1] * side,
                                          .min_depth = 0.0f,
                                          .max_depth = 1.0f};
        const SDL_Rect scissor = {(int)viewport.x, (int)viewport.y, (int)viewport.w, (int)viewport.h};
        SDL_SetGPUViewport(pass, &viewport);
        SDL_SetGPUScissor(pass, &scissor);
        for (size_t p = 0; p < pass_count; ++p) {
            const R_Pass *body = &passes[p];
            if (body->shadow_caster == 0 || !body->has_mesh || body->shadow_caster != (uint32_t)tile->caster)
                continue;
            float to_clip[16];
            R_MatrixMultiply(to_clip, tile->world_to_clip, body->model);
            SDL_PushGPUVertexUniformData(buffer, 0, to_clip, sizeof(to_clip));
            const SDL_GPUBufferBinding vertices = {.buffer = vertex_buffer, .offset = vertex_offsets[p]};
            const SDL_GPUBufferBinding indices = {.buffer = index_buffer, .offset = index_offsets[p]};
            SDL_BindGPUVertexBuffers(pass, 0, &vertices, 1);
            SDL_BindGPUIndexBuffer(pass, &indices, SDL_GPU_INDEXELEMENTSIZE_32BIT);
            for (size_t i = 0; i < body->mesh.batch_count; ++i) {
                const R_Batch *batch = &body->mesh.batches[i];
                const uint32_t image = body->mesh.materials[batch->material_index].texture_index;
                const R_DrawState state = Sys_GpuBatchState(body, batch);
                const float cut[4] = {Sys_GpuCastCutoff(&state), 0.0f, Sys_GpuTileScale(state.tile_shift_s),
                                      Sys_GpuTileScale(state.tile_shift_t)};
                SDL_PushGPUFragmentUniformData(buffer, 0, cut, sizeof(cut));
                const SDL_GPUTextureSamplerBinding binding = {
                    .texture = image == R_TEXTURE_NONE ? default_white : resources.textures[image],
                    .sampler = samplers[state.sampler.wrap_u][state.sampler.wrap_v][R_FILTER_NEAREST]};
                SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
                SDL_DrawGPUIndexedPrimitives(pass, batch->index_count, 1, batch->first_index, 0, 0);
            }
        }
    }
    SDL_EndGPURenderPass(pass);
    return true;
}

/* How one batch is drawn: its state, and the filter its sampler and shader use. */
typedef struct {
    R_DrawState state;
    uint32_t sampler_filter;
    float three_point;
} BatchPlan;

/**
 * Plans a batch of a pass and gives its pipeline, built and run with the batch's sampler.
 *
 * @param pass The pass, which has a mesh.
 * @param batch A batch of its mesh.
 * @param plan Receives the plan.
 * @return The pipeline, or NULL when the device refused it.
 */
static SDL_GPUGraphicsPipeline *batch_pipeline(const R_Pass *pass, const R_Batch *batch, BatchPlan *plan) {
    plan->state = pass->draw_state_count > 0 ? pass->draw_states[batch->draw_state_index]
                                             : R_DrawStateFromMaterial(&pass->mesh.materials[batch->material_index]);
    const R_LightSet *light_set = pass->lit ? pass->lights : NULL;
    const FragVariant variant =
        fragment_variant_of(&plan->state, light_set,
                            pass->fog.enabled && pass->fog.mode == R_FOG_VOLUMETRIC);
    /* A material that asks for the linear filter is sampled as the pass says: by the hardware filter, by the three point
     * filter in the shader over a point sample, or by point. */
    /* The edge smoothing reads between the pixels of the world picture whatever filter the player chose. */
    const uint32_t pass_filter = plan->state.combiner_mode == R_COMBINER_FXAA
                                     ? (uint32_t)R_TEXFILTER_HARDWARE
                                     : Sys_EffectiveTextureFilter(sys_texture_filter, pass->texture_filter);
    plan->sampler_filter = plan->state.sampler.filter;
    plan->three_point = 0.0f;
    if (plan->sampler_filter == R_FILTER_LINEAR && pass_filter == R_TEXFILTER_THREE_POINT) {
        plan->sampler_filter = R_FILTER_NEAREST;
        plan->three_point = 1.0f;
    } else if (pass_filter == R_TEXFILTER_POINT) {
        plan->sampler_filter = R_FILTER_NEAREST;
    }
    return get_pipeline(variant, plan->state.depth_test, plan->state.depth_write, plan->state.cull_mode,
                        plan->state.blend_mode,
                        sys_sampler_slot(plan->state.sampler.wrap_u, plan->state.sampler.wrap_v, plan->sampler_filter));
}

/**
 * Builds and runs every pipeline a frame draws with, before its command buffer is acquired: a first run is a submit of its
 * own and never sits inside a frame being recorded.
 *
 * @param passes The passes.
 * @param pass_count Their count.
 * @return True when every pipeline is ready.
 */
static bool prepare_pipelines(const R_Pass *passes, size_t pass_count) {
    for (size_t p = 0; p < pass_count; ++p) {
        if (!passes[p].has_mesh)
            continue;
        for (size_t i = 0; i < passes[p].mesh.batch_count; ++i) {
            BatchPlan plan;
            if (!batch_pipeline(&passes[p], &passes[p].mesh.batches[i], &plan))
                return false;
        }
    }
    return true;
}

/**
 * Draws the frame into the target.
 *
 * @param commands The frame, validated by the caller.
 * @return True when the frame was submitted, or skipped for the prewarm.
 */
static bool gpu_draw(const R_CommandList *commands) {
    const uint64_t start_ns = Sys_Nanoseconds();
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
    if (!device || !full.color)
        return Sys_VideoFail("render without GPU device");
    /* A draw takes no swapchain image: the picture goes to the window in present, once. So the draws are paced here, by
     * the frame two submits back, and the swapchain's wait never holds a draw. */
    Sys_VideoStageSet("wait for the frame in flight");
    if (Sys_VideoPrewarming() && !sys_frame_ring_ready(&offscreen_ring, &offscreen_ring_ops)) {
        /* The GPU is still on a frame two submits back. The prewarm does not wait for it, it tries again. */
        Sys_VideoFrameSkipped();
        return true;
    }
    if (!sys_frame_ring_begin(&offscreen_ring, &offscreen_ring_ops))
        return Sys_VideoFail("wait for the frame in flight");
    Sys_CrashProgress();
    const uint64_t waited_ns = Sys_Nanoseconds();
    SysVideoFrame frame_counts = {0};
    if (!prepare_pipelines(passes, pass_count))
        return Sys_VideoFail("prepare material pipelines");
    /* One noise seed for the whole frame, so every pass of it shows the same static. */
    const float noise_seed = (float)Sys_NoiseSeed();
    Sys_VideoStageSet("acquire command buffer");
    SDL_GPUCommandBuffer *buffer = SDL_AcquireGPUCommandBuffer(device);
    if (!buffer)
        return Sys_VideoFail("acquire GPU command buffer");
    const uint32_t width = full.width, height = full.height;
    size_t composite_at = pass_count;
    if (commands->world_width) {
        for (composite_at = 0; composite_at < pass_count && !passes[composite_at].composite; ++composite_at) {
        }
        if (composite_at == pass_count)
            return submit_after_acquire_failed(buffer, "a world size without a composite pass");
        if ((world.width != commands->world_width || world.height != commands->world_height ||
             world.samples != target_msaa) &&
            !make_targets(&world, commands->world_width, commands->world_height, target_msaa))
            return submit_after_acquire_failed(buffer, "make the world targets");
    }
    const uint64_t acquired_ns = Sys_Nanoseconds();
    const uint64_t targets_ns = acquired_ns;
    Sys_VideoStageSet("encode passes");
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
    if (!draw_shadows(buffer, passes, pass_count, vertex_offsets, index_offsets))
        return submit_after_acquire_failed(buffer, "draw shadows");
    /* One GPU render pass serves every list pass until one asks for a clear. Native lists make one pass per draw and only
     * the first clears, so a frame is one GPU render pass, not one per draw. Viewport, scissor and the per pass uniforms
     * are set for each list pass inside it. */
    SDL_GPURenderPass *pass = NULL;
    size_t group_end = 0;
    SDL_GPUGraphicsPipeline *bound_pipeline = NULL;
    SDL_GPUTexture *bound_texture = NULL, *bound_normal = NULL;
    SDL_GPUSampler *bound_sampler = NULL;
    const R_LightSet *bound_lights = NULL;
    float bound_uniforms[SYS_MATERIAL_FLOATS];
    bool have_uniforms = false;
    /* The pass state set last: a list pass that repeats it sets nothing. */
    SDL_GPUViewport set_viewport = {0};
    SDL_Rect set_scissor = {0};
    uint32_t set_camera[40] = {0}; /* the bits of the camera block, so a repeat is told exactly */
    bool have_viewport = false, have_scissor = false, have_camera = false, have_storage = false;
    for (size_t p = 0; p < pass_count; ++p) {
        const R_Pass *p_desc = &passes[p];
        const bool in_world = commands->world_width && p < composite_at;
        const GpuTargets *set = in_world ? &world : &full;
        /* The passes of one set of targets: the world's end at the composite pass. */
        const size_t set_end = in_world ? composite_at : pass_count;
        const bool set_start = p == 0 || (commands->world_width && p == composite_at);
        R_PassTarget plan;
        R_ResolvePassTarget(p_desc, p, set->width, set->height, &plan);
        const bool clear_color = plan.clear_color;
        const bool clear_depth = plan.clear_depth;
        if (!pass || clear_color || clear_depth) {
            if (pass) {
                SDL_EndGPURenderPass(pass);
                pass = NULL;
            }
            group_end = p + 1;
            while (group_end < set_end && (passes[group_end].clear_flags & (uint32_t)R_CLEAR_ALL) == 0)
                ++group_end;
            bound_pipeline = NULL;
            bound_texture = NULL;
            bound_sampler = NULL;
            have_uniforms = false;
            have_viewport = have_scissor = have_storage = false;
            /* With MSAA the passes draw into the multisampled texture and resolve into full.color. A later pass loads
             * the multisampled samples back, so every pass but the last stores them as well as resolving. */
            const bool multisampled = set->msaa != NULL;
            SDL_GPUStoreOp color_store = SDL_GPU_STOREOP_STORE;
            if (multisampled)
                color_store = group_end < set_end ? SDL_GPU_STOREOP_RESOLVE_AND_STORE : SDL_GPU_STOREOP_RESOLVE;
            const SDL_GPULoadOp color_load = clear_color ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
            const SDL_GPULoadOp depth_load = clear_depth ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
            SDL_GPUTexture *color_texture = multisampled ? set->msaa : set->color;
            const SDL_GPUColorTargetInfo color = {
                .texture = color_texture,
                .resolve_texture = multisampled ? set->color : NULL,
                .clear_color = {.r = plan.color[0] * sys_brightness,
                                .g = plan.color[1] * sys_brightness,
                                .b = plan.color[2] * sys_brightness,
                                .a = plan.color[3]},
                .load_op = color_load,
                .store_op = color_store,
                .cycle = set_start && clear_color,
                .cycle_resolve_texture = multisampled && set_start && clear_color};
            const SDL_GPUDepthStencilTargetInfo depth = {
                .texture = set->depth,
                .clear_depth = p_desc->clear_depth,
                .load_op = depth_load,
                .store_op = group_end < set_end ? SDL_GPU_STOREOP_STORE : SDL_GPU_STOREOP_DONT_CARE,
                .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
                .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
                .cycle = set_start && clear_depth};
            pass = SDL_BeginGPURenderPass(buffer, &color, 1, &depth);
            if (!pass)
                return submit_after_acquire_failed(buffer, "begin GPU render pass");
        }
        const SDL_GPUViewport vp = {.x = plan.viewport_x,
                                    .y = plan.viewport_y,
                                    .w = plan.viewport_w,
                                    .h = plan.viewport_h,
                                    .min_depth = plan.min_depth,
                                    .max_depth = plan.max_depth};
        if (!have_viewport || vp.x != set_viewport.x || vp.y != set_viewport.y || vp.w != set_viewport.w ||
            vp.h != set_viewport.h || vp.min_depth != set_viewport.min_depth || vp.max_depth != set_viewport.max_depth) {
            SDL_SetGPUViewport(pass, &vp);
            set_viewport = vp;
            have_viewport = true;
            ++frame_counts.state_sets;
        }
        const SDL_Rect sc = {.x = plan.scissor_x, .y = plan.scissor_y, .w = (int)plan.scissor_w, .h = (int)plan.scissor_h};
        if (!have_scissor || sc.x != set_scissor.x || sc.y != set_scissor.y || sc.w != set_scissor.w ||
            sc.h != set_scissor.h) {
            SDL_SetGPUScissor(pass, &sc);
            set_scissor = sc;
            have_scissor = true;
            ++frame_counts.state_sets;
        }
        /* A lit pass: the light set it shares and how much of it shines on this pass. The weapon pass takes every light
         * and the others the world lights. A pass that is not lit binds the same buffers and never reads them. */
        const R_LightSet *light_set = p_desc->lit && p_desc->has_mesh ? p_desc->lights : NULL;
        const uint32_t lights_used = Sys_GpuLightsUsed(light_set, p_desc->weapon_pass);
        float camera_uniforms[40] = {0};
        memcpy(camera_uniforms, p_desc->projection.matrix, sizeof(p_desc->projection.matrix));
        camera_uniforms[18] = Sys_GpuCameraFog(p_desc);
        camera_uniforms[19] = p_desc->fog.enabled ? 1.0f : 0.0f;
        memcpy(camera_uniforms + 20, p_desc->model, sizeof(p_desc->model));
        camera_uniforms[36] = light_set ? 1.0f : 0.0f;
        camera_uniforms[37] = (float)normal_lo[p];
        camera_uniforms[38] = (float)normal_hi[p];
        /* Pushed uniforms stay with the command buffer, so a new render pass keeps them. Bindings do not. */
        uint32_t camera_bits[40];
        _Static_assert(sizeof(camera_bits) == sizeof(camera_uniforms), "one word for each camera float");
        memcpy(camera_bits, camera_uniforms, sizeof(camera_bits));
        if (!have_camera || memcmp(set_camera, camera_bits, sizeof(camera_bits)) != 0) {
            SDL_PushGPUVertexUniformData(buffer, 0, camera_uniforms, sizeof(camera_uniforms));
            memcpy(set_camera, camera_bits, sizeof(camera_bits));
            have_camera = true;
            ++frame_counts.uniform_pushes;
        }
        if (!have_storage) {
            SDL_BindGPUVertexStorageBuffers(pass, 0, &normal_buffer, 1);
            SDL_GPUBuffer *const light_bindings[2] = {light_buffer, tile_buffer};
            SDL_BindGPUFragmentStorageBuffers(pass, 0, light_bindings, 2);
            have_storage = true;
            ++frame_counts.state_sets;
        }
        if (p_desc->has_mesh) {
            const R_Mesh *mesh = &p_desc->mesh;
            frame_counts.batches += (uint32_t)mesh->batch_count;
            frame_counts.upload_bytes +=
                (uint64_t)mesh->vertex_count * sizeof(R_Vertex) + (uint64_t)mesh->index_count * sizeof(uint32_t);
            const SDL_GPUBufferBinding vertices = {.buffer = vertex_buffer, .offset = vertex_offsets[p]};
            const SDL_GPUBufferBinding indices = {.buffer = index_buffer, .offset = index_offsets[p]};
            SDL_BindGPUVertexBuffers(pass, 0, &vertices, 1);
            SDL_BindGPUIndexBuffer(pass, &indices, SDL_GPU_INDEXELEMENTSIZE_32BIT);
            for (size_t i = 0; i < mesh->batch_count; ++i) {
                const R_Batch *batch = &mesh->batches[i];
                const R_Material *material = &mesh->materials[batch->material_index];
                BatchPlan plan_of_batch;
                SDL_GPUGraphicsPipeline *pipeline = batch_pipeline(p_desc, batch, &plan_of_batch);
                if (!pipeline) {
                    SDL_EndGPURenderPass(pass);
                    return submit_after_acquire_failed(buffer, "select material pipeline");
                }
                const R_DrawState state = plan_of_batch.state;
                const uint32_t sampler_filter = plan_of_batch.sampler_filter;
                const float three_point = plan_of_batch.three_point;
                /* The tile shift of the guest tile: 1 to 10 shifts the coordinate right, 11 to 15 left by 16 minus it. */
                const uint32_t shift_s = state.tile_shift_s, shift_t = state.tile_shift_t;
                const float scale_s = Sys_GpuTileScale(shift_s);
                const float scale_t = Sys_GpuTileScale(shift_t);
                const float body_mark = light_set ? Sys_GpuBodyMark(p_desc) : 0.0f;
                const float light_enabled = (float)(light_set != nullptr);
                const float *camera = light_set ? light_set->camera : (const float[3]){0};
                const bool additive_fog = state.blend_mode == R_BLEND_ADDITIVE || state.blend_mode == R_BLEND_SCREEN ||
                                          state.blend_mode == R_BLEND_PREMULTIPLIED;
                const bool edge_smoothing = state.combiner_mode == R_COMBINER_FXAA;
                float uniforms[SYS_MATERIAL_FLOATS] = {state.alpha_cutoff,
                                      (float)state.alpha_compare,
                                      0.0f, /* 2 to 7: Sys_GpuFogUniforms */
                                      0.0f,
                                      0.0f,
                                      0.0f,
                                      0.0f,
                                      0.0f,
                                      (float)state.combiner_mode,
                                      Sys_DrawHard(edge_smoothing, three_point, sys_world_smooth),
                                      state.glyph_shadow_strength,
                                      p_desc->composite ? 1.0f : sys_brightness,
                                      light_enabled,
                                      noise_seed,
                                      body_mark,
                                      (float)(light_set && p_desc->weapon_pass),
                                      camera[0],
                                      camera[1],
                                      camera[2],
                                      (float)additive_fog,
                                      (float)(lights_used & 0xFFFFu),
                                      (float)(lights_used >> 16u),
                                      0.0f,
                                      0.0f,
                                      (float)p_desc->fog.mix,
                                      (float)(state.two_cycle != 0),
                                      scale_s,
                                      scale_t};
                memcpy(uniforms + 28, state.prim_color, sizeof(state.prim_color));
                memcpy(uniforms + 32, state.env_color, sizeof(state.env_color));
                for (size_t k = 0; k < R_COMBINE_SLOTS; ++k)
                    uniforms[36 + k] = (float)state.combine[k];
                memcpy(uniforms + 52, state.tint_color, sizeof(state.tint_color));
                uniforms[55] = state.tint_amount;
                Sys_GpuFogUniforms(uniforms, p_desc, light_set);
                if (light_set) {
                    Sys_GpuRigUniforms(uniforms, light_set, p_desc);
                    Sys_GpuOwnLightUniforms(uniforms, p_desc, material);
                }
                /* A batch that repeats the last one's uniforms, pipeline, texture and sampler pushes and binds nothing,
                 * so a run of draws of one material costs the draw call alone. */
                if (!have_uniforms || memcmp((const unsigned char *)bound_uniforms, (const unsigned char *)uniforms, sizeof(uniforms)) != 0) {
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
                SDL_GPUTexture *own = material->texture_index == R_TEXTURE_NONE
                                          ? default_white
                                          : resources.textures[material->texture_index];
                SDL_GPUTexture *texture = p_desc->composite ? world.color : own;
                const uint32_t shown_filter =
                    Sys_DrawFilter(p_desc->composite && !edge_smoothing, sampler_filter, sys_world_smooth);
                SDL_GPUSampler *sampler = samplers[state.sampler.wrap_u][state.sampler.wrap_v][shown_filter];
                SDL_GPUTexture *normal = light_set && material->normal_map ? resources.textures[material->normal_map - 1u]
                                                                           : default_white;
                if (pipeline_changed || texture != bound_texture || normal != bound_normal || sampler != bound_sampler ||
                    light_set != bound_lights) {
                    /* A frame with no shadow reads white, which is the depth of nothing in the way. */
                    const bool baked = light_set && light_set->linear;
                    SDL_GPUTexture *shadow = light_set && light_set->tile_count ? shadow_atlas : default_white;
                    SDL_GPUTexture *bake_light = baked ? resources.textures[light_set->bake_light] : default_white;
                    SDL_GPUSampler *smooth = samplers[R_WRAP_CLAMP][R_WRAP_CLAMP][R_FILTER_LINEAR];
                    const SDL_GPUTextureSamplerBinding bindings[5] = {
                        {.texture = texture, .sampler = sampler},
                        {.texture = shadow,
                         .sampler = samplers[R_WRAP_CLAMP][R_WRAP_CLAMP][R_FILTER_NEAREST]},
                        {.texture = bake_light, .sampler = smooth},
                        {.texture = baked ? resources.textures[light_set->bake_visibility] : default_white,
                         .sampler = smooth},
                        /* Smooth under every texture filter, or the light would jump at the edge of a texel. */
                        {.texture = normal,
                         .sampler = samplers[state.sampler.wrap_u][state.sampler.wrap_v][R_FILTER_LINEAR]}};
                    SDL_BindGPUFragmentSamplers(pass, 0, bindings, 5);
                    ++frame_counts.sampler_binds;
                    bound_texture = texture;
                    bound_normal = normal;
                    bound_sampler = sampler;
                    bound_lights = light_set;
                }
                SDL_DrawGPUIndexedPrimitives(pass, batch->index_count, 1, batch->first_index, 0, 0);
            }
        }
        Sys_CrashProgress();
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
                const SDL_GPUTextureRegion source = {.texture = full.color, .w = width, .h = height, .d = 1};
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
    Sys_VideoStageSet("submit");
    bool submitted;
    if (arm_download) {
        armed_fence = SDL_SubmitGPUCommandBufferAndAcquireFence(buffer);
        submitted = armed_fence != NULL;
        if (submitted) {
            armed_download = arm_download;
            armed_width = width;
            armed_height = height;
        } else {
            SDL_ReleaseGPUTransferBuffer(device, arm_download);
        }
        sys_frame_ring_end(&offscreen_ring, NULL); /* the capture owns this frame's fence */
    } else {
        SDL_GPUFence *frame_fence = SDL_SubmitGPUCommandBufferAndAcquireFence(buffer);
        submitted = frame_fence != NULL;
        sys_frame_ring_end(&offscreen_ring, frame_fence);
    }
    if (!submitted)
        return Sys_VideoFail("submit rendered GPU frame");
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
    if (end_ns - start_ns >= (uint64_t)1000 * 1000000u) {
        char note[256];
        if (snprintf(note, sizeof note,
                     "video: slow frame %llu ms: ring wait %llu, encode %llu, submit %llu, %zu passes, %ux%u",
                     (unsigned long long)((end_ns - start_ns) / 1000000u),
                     (unsigned long long)((waited_ns - start_ns) / 1000000u),
                     (unsigned long long)((encoded_ns - targets_ns) / 1000000u),
                     (unsigned long long)((end_ns - encoded_ns) / 1000000u), pass_count, width, height) > 0)
            Sys_Log(note);
    }
    return true;
}

/**
 * Reads the render target back as tightly packed RGB rows from the top, in memory the caller frees with SDL_free. The
 * download buffer is the API's 32 bit size, so a target past a billion pixels is refused and not cut.
 *
 * @param out_rgb Receives the pixels.
 * @param out_w Receives the width.
 * @param out_h Receives the height.
 * @return True when read.
 */
static bool gpu_read_pixels(unsigned char **out_rgb, uint32_t *out_w, uint32_t *out_h) {
    if (!device || !full.color || !out_rgb || !out_w || !out_h)
        return false;
    const size_t pixels = (size_t)full.width * full.height;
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
    const SDL_GPUTextureRegion source = {.texture = full.color, .w = full.width, .h = full.height, .d = 1};
    const SDL_GPUTextureTransferInfo dest = {
        .transfer_buffer = download, .pixels_per_row = full.width, .rows_per_layer = full.height};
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
                *out_w = full.width;
                *out_h = full.height;
            }
            SDL_UnmapGPUTransferBuffer(device, download);
        }
    }
    if (fence)
        SDL_ReleaseGPUFence(device, fence);
    SDL_ReleaseGPUTransferBuffer(device, download);
    return ok;
}

/**
 * Maps a present mode to SDL's.
 *
 * @param mode The mode.
 * @return The SDL present mode.
 */
static SDL_GPUPresentMode gpu_present_mode(Sys_PresentMode mode) {
    if (mode == SYS_PRESENT_MAILBOX)
        return SDL_GPU_PRESENTMODE_MAILBOX;
    return mode == SYS_PRESENT_IMMEDIATE ? SDL_GPU_PRESENTMODE_IMMEDIATE : SDL_GPU_PRESENTMODE_VSYNC;
}

/**
 * Says whether the window can present with the mode. Only a window the device presents to has a mode to choose: an
 * offscreen target has no swapchain. SDL asks the driver for the whole surface again at each question, which on Wayland
 * waits for the compositor several times, so the answers are read once and again only when the window changes display.
 *
 * @param mode The mode.
 * @return True when supported.
 */
static bool gpu_present_supported(Sys_PresentMode mode) {
    if (mode > SYS_PRESENT_IMMEDIATE || !device || !claimed || !window)
        return false;
    const SDL_DisplayID display = SDL_GetDisplayForWindow(window);
    if (!present_modes_read || display != present_modes_display) {
        for (Sys_PresentMode each = SYS_PRESENT_VSYNC; each <= SYS_PRESENT_IMMEDIATE; ++each)
            present_modes[each] = SDL_WindowSupportsGPUPresentMode(device, window, gpu_present_mode(each));
        present_modes_display = display;
        present_modes_read = true;
    }
    return present_modes[mode];
}

/**
 * Shows the last rendered target again, as a new swapchain frame, without drawing any pass.
 *
 * @param mode The present mode, applied to the swapchain when it changed.
 * @return True when shown, or when there is no swapchain to show it on.
 */
static bool gpu_present(Sys_PresentMode mode) {
    if (!device || !full.color)
        return false;
    if (!claimed)
        return true; /* an offscreen target has no swapchain to blit to */
    if (mode != applied_mode) {
        if (!SDL_SetGPUSwapchainParameters(device, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, gpu_present_mode(mode)))
            return Sys_VideoFail("set the present mode");
        applied_mode = mode;
    }
    SDL_GPUCommandBuffer *buffer = SDL_AcquireGPUCommandBuffer(device);
    if (!buffer)
        return Sys_VideoFail("acquire GPU command buffer for present");
    SDL_GPUTexture *swapchain = NULL;
    uint32_t width = 0, height = 0;
    const uint64_t present_start_ns = Sys_Nanoseconds();
    /* The prewarm does not wait for an image: a window that is not shown yet may never give one. */
    if (!(Sys_VideoPrewarming() ? SDL_AcquireGPUSwapchainTexture(buffer, window, &swapchain, &width, &height)
                                : SDL_WaitAndAcquireGPUSwapchainTexture(buffer, window, &swapchain, &width, &height))) {
        (void)SDL_CancelGPUCommandBuffer(buffer);
        return Sys_VideoFail("acquire swapchain texture for present");
    }
    Sys_CrashProgress();
    if (!swapchain && Sys_VideoPrewarming())
        Sys_VideoFrameSkipped();
    if (swapchain) {
        /* The target keeps its aspect: a swapchain of another aspect gets bars cleared to black, never a stretch. */
        Sys_PresentRect fit;
        int window_w = 0, window_h = 0;
        if (!SDL_GetWindowSizeInPixels(window, &window_w, &window_h) || window_w < 1 || window_h < 1 ||
            !Sys_PresentInto(full.width, full.height, (uint32_t)window_w, (uint32_t)window_h, width, height, &fit)) {
            (void)SDL_CancelGPUCommandBuffer(buffer);
            return Sys_VideoFail("fit the target to the swapchain of an empty size");
        }
        const bool whole = fit.width == width && fit.height == height;
        const bool exact_size = full.width == fit.width && full.height == fit.height;
        const SDL_GPUFilter filter = Sys_ScaleLinear(exact_size, sys_world_smooth) ? SDL_GPU_FILTER_LINEAR
                                                                                  : SDL_GPU_FILTER_NEAREST;
        const SDL_GPUBlitInfo blit = {
            .source = {.texture = full.color, .w = full.width, .h = full.height},
            .destination = {.texture = swapchain, .x = fit.x, .y = fit.y, .w = fit.width, .h = fit.height},
            .load_op = whole ? SDL_GPU_LOADOP_DONT_CARE : SDL_GPU_LOADOP_CLEAR,
            .clear_color = {0.0f, 0.0f, 0.0f, 1.0f},
            .filter = filter};
        SDL_BlitGPUTexture(buffer, &blit);
    }
    if (!SDL_SubmitGPUCommandBuffer(buffer))
        return Sys_VideoFail("submit present");
    const uint64_t present_end_ns = Sys_Nanoseconds();
    if (swapchain)
        sys_video_window_swap(&video_window, present_end_ns, present_end_ns - present_start_ns);
    video_window_log(present_end_ns);
    return true;
}

/**
 * Says whether the target and its depth can have the sample count.
 *
 * @param samples 2, 4 or 8.
 * @return True when supported.
 */
static bool gpu_msaa_supported(uint32_t samples) {
    if (!device)
        return false;
    return SDL_GPUTextureSupportsSampleCount(device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, sample_count_enum(samples)) &&
           SDL_GPUTextureSupportsSampleCount(device, depth_format, sample_count_enum(samples));
}

/**
 * Sets how many frames the swapchain queues.
 *
 * @param frames 1 to 3.
 * @return True when set.
 */
static bool gpu_frames_in_flight(uint32_t frames) {
    if (frames < 1 || frames > 3 || !device || !claimed)
        return false;
    return SDL_SetGPUAllowedFramesInFlight(device, frames);
}

/**
 * Describes the device. SDL_GPU names no adapter or software device.
 *
 * @param out Receives the description.
 * @return True when described.
 */
static bool gpu_info(Sys_GpuInfo *out) {
    if (!out)
        return false;
    *out = (Sys_GpuInfo){.max_texture = device ? max_edge : 0u};
    const char *driver = device ? SDL_GetGPUDeviceDriver(device) : NULL;
    SDL_strlcpy(out->renderer, driver ? driver : "", sizeof(out->renderer));
    return true;
}

/**
 * Waits until the GPU finished every submitted frame.
 */
static void gpu_wait_idle(void) {
    if (device)
        (void)SDL_WaitForGPUIdle(device);
}

/**
 * Chooses the driver the next open asks for. SDL_GPU has no OpenGL driver and no software switch: software asks for the
 * Vulkan driver and the caller checks that the device says it is software. A DXIL build holds no Vulkan shaders, so it
 * takes auto alone.
 *
 * @param renderer auto, opengl, vulkan or software.
 * @param adapter auto or a name the caller matches against the adapter the open device reports.
 * @param error Receives the refusal.
 * @param size Size of the error buffer.
 * @return True when the choice can be made.
 */
static bool gpu_select(const char *renderer, const char *adapter, char *error, size_t size) {
    (void)adapter; /* SDL_GPU 3.2 takes no adapter, so the caller checks the opened device against it. */
    if (!strcmp(renderer, "auto")) {
        selected_driver[0] = '\0';
    } else if (shader_format == spirv_format &&
               (!strcmp(renderer, "vulkan") || !strcmp(renderer, "software"))) {
        SDL_strlcpy(selected_driver, "vulkan", sizeof selected_driver);
    } else {
        if (snprintf(error, size, "the %s renderer does not exist in the SDL_GPU backend of this build", renderer) < 0)
            error[0] = '\0';
        return false;
    }
    return true;
}

/**
 * Asks the next drawn frame to be copied for a later non waiting read.
 *
 * @return True when asked.
 */
static bool gpu_arm_capture(void) {
    if (!device || armed_download)
        return false;
    armed_request = true;
    return true;
}

/**
 * Says whether an armed capture is asked for or waiting.
 *
 * @return True when pending.
 */
static bool gpu_capture_pending(void) {
    return armed_request || armed_download != NULL;
}

/**
 * Reads the armed capture when its frame has finished on the GPU. It never waits: false means not ready yet or nothing
 * armed, and the caller asks again after a later frame.
 *
 * @param out_rgb Receives the pixels.
 * @param out_w Receives the width.
 * @param out_h Receives the height.
 * @return True when read.
 */
static bool gpu_read_armed(unsigned char **out_rgb, uint32_t *out_w, uint32_t *out_h) {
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

/**
 * Gives the stats of the last drawn frame.
 *
 * @param out Receives them.
 * @return True when a frame was drawn.
 */
static bool gpu_stats(R_RenderStats *out) {
    if (!out || !has_stats)
        return false;
    *out = last_stats;
    return true;
}

/**
 * Names the device.
 *
 * @return The name.
 */
static const char *gpu_name(void) {
    return "SDL_GPU";
}

/**
 * SDL_GPU has no per thread context: every thread may record and submit, so there is nothing to bind.
 *
 * @return Always true.
 */
static bool gpu_bind_thread(void) {
    return true;
}

/**
 * SDL_GPU has no per thread context, so there is nothing to release.
 */
static void gpu_unbind_thread(void) {
    return;
}

/**
 * Releases every GPU object and the device, and forgets every setting of the video path it held.
 */
static void gpu_close(void) {
    if (device) {
        if (armed_fence)
            SDL_ReleaseGPUFence(device, armed_fence);
        if (armed_download)
            SDL_ReleaseGPUTransferBuffer(device, armed_download);
        sys_frame_ring_clear(&offscreen_ring, &offscreen_ring_ops);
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
        if (tile_transfer)
            SDL_ReleaseGPUTransferBuffer(device, tile_transfer);
        if (normal_buffer)
            SDL_ReleaseGPUBuffer(device, normal_buffer);
        if (light_buffer)
            SDL_ReleaseGPUBuffer(device, light_buffer);
        if (tile_buffer)
            SDL_ReleaseGPUBuffer(device, tile_buffer);
        release_targets(&full);
        release_targets(&world);
        if (default_white)
            SDL_ReleaseGPUTexture(device, default_white);
        release_pipelines();
        if (shadow_pipeline)
            SDL_ReleaseGPUGraphicsPipeline(device, shadow_pipeline);
        if (shadow_atlas)
            SDL_ReleaseGPUTexture(device, shadow_atlas);
        if (run_once_buffer)
            SDL_ReleaseGPUBuffer(device, run_once_buffer);
        if (vertex_shader)
            SDL_ReleaseGPUShader(device, vertex_shader);
        for (size_t v = 0; v < FRAG_VARIANTS; ++v)
            if (fragment_shaders[v])
                SDL_ReleaseGPUShader(device, fragment_shaders[v]);
        for (size_t u = 0; u < 3; ++u)
            for (size_t v = 0; v < 3; ++v)
                for (size_t filter = 0; filter < 2; ++filter)
                    if (samplers[u][v][filter])
                        SDL_ReleaseGPUSampler(device, samplers[u][v][filter]);
        if (claimed)
            SDL_ReleaseWindowFromGPUDevice(device, window);
        SDL_DestroyGPUDevice(device);
    } else {
        release_resources(&resources);
    }
    device = NULL;
    window = NULL;
    vertex_shader = NULL;
    memset((void *)fragment_shaders, 0, sizeof(fragment_shaders));
    default_white = NULL;
    run_once_buffer = NULL;
    shadow_pipeline = NULL;
    shadow_atlas = NULL;
    shadow_side = 0;
    memset(samplers, 0, sizeof(samplers));
    depth_format = SDL_GPU_TEXTUREFORMAT_INVALID;
    vertex_buffer = NULL;
    index_buffer = NULL;
    vertex_transfer = NULL;
    index_transfer = NULL;
    normal_buffer = NULL;
    light_buffer = NULL;
    tile_buffer = NULL;
    normal_transfer = NULL;
    light_transfer = NULL;
    tile_transfer = NULL;
    vertex_capacity = index_capacity = 0;
    normal_capacity = light_capacity = tile_capacity = 0;
    full = world = (GpuTargets){0};
    target_msaa = 1;
    claimed = false;
    present_modes_read = false;
    applied_mode = SYS_PRESENT_VSYNC;
    has_stats = false;
    last_stats = (R_RenderStats){0};
    armed_fence = NULL;
    armed_download = NULL;
    armed_request = false;
    SDL_free(pass_scratch);
    pass_scratch = NULL;
    pass_scratch_capacity = 0;
}

static const Sys_GpuDevice sdl_device = {.open = gpu_open,
                                         .close = gpu_close,
                                         .bind_thread = gpu_bind_thread,
                                         .unbind_thread = gpu_unbind_thread,
                                         .target = gpu_target,
                                         .upload = gpu_upload,
                                         .draw = gpu_draw,
                                         .present = gpu_present,
                                         .read_pixels = gpu_read_pixels,
                                         .stats = gpu_stats,
                                         .name = gpu_name,
                                         .present_supported = gpu_present_supported,
                                         .msaa_supported = gpu_msaa_supported,
                                         .frames_in_flight = gpu_frames_in_flight,
                                         .info = gpu_info,
                                         .arm_capture = gpu_arm_capture,
                                         .capture_pending = gpu_capture_pending,
                                         .read_armed = gpu_read_armed,
                                         .wait_idle = gpu_wait_idle,
                                         .select = gpu_select};

/**
 * Returns the desktop SDL_GPU device.
 *
 * @return The static device table.
 */
const Sys_GpuDevice *Sys_GpuSdl(void) {
    return &sdl_device;
}

/**
 * Returns the device this platform is built with, which on the desktop is SDL_GPU.
 *
 * @return The static device table.
 */
const Sys_GpuDevice *Sys_GpuBackend(void) {
    return Sys_GpuSdl();
}

/**
 * Gives the window flags SDL_GPU needs: a resizable window with no API surface of its own.
 *
 * @return The SDL window flags.
 */
uint64_t Sys_GpuWindowFlags(void) {
    return SDL_WINDOW_RESIZABLE;
}
