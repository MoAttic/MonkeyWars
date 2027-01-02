/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The desktop GPU device: SDL_GPU over the shared shader bodies, Direct3D 12 with DXIL on Windows and Vulkan
 * with SPIR-V elsewhere.
 *
 * It holds every SDL_GPU object of the video path: the device, the shaders and pipelines, the colour and depth targets,
 * the mesh and lighting buffers, the texture set, and the armed capture. sys_video.c drives it through Sys_GpuDevice. The
 * SDL3 GPU device of MoTech shares the SDL_GPUDevice and takes the swapchain: it shows the full target (sys_video_show.h).
 */
#include "sys_crash.h"
#include "sys_frame_ring.h"
#include "sys_gpu.h"
#include "sys_gpu_material.h"
#include "sys_gpu_order.h"
#include "sys_gpu_plan.h"
#include "sys_gpu_share.h"
#include "sys_gpu_sdl_program.h"
#include "sys_gpu_upload.h"
#include "sys_local.h"
#include "sys_noise_seed.h"
#include "sys_pipeline_states.h"
#include "sys_prewarm_budget.h"
#include "sys_video_policy.h"
#include "sys_video_show.h"
#include "sys_video_window.h"
#include "qcommon/com_format.h"
#include "qcommon/com_note.h"
#include "renderer/r_present.h"
#include "renderer/r_draw.h"
#include "renderer/r_lights.h"
#include "renderer/r_public.h"
#include "shadow_frag.h"
#include "shadow_solid_frag.h"
#include "shadow_vert.h"
#include "triangle_flat_frag.h"
#include "triangle_fxaa_frag.h"
#include "triangle_glyph_frag.h"
#include "triangle_lit_high_frag.h"
#include "triangle_lit_low_frag.h"
#include "triangle_lit_medium_frag.h"
#include "triangle_lit_program_frag.h"
#include "triangle_plain_frag.h"
#include "triangle_program_frag.h"
#include "triangle_vert.h"
#include "triangle_wall_high_frag.h"
#include "triangle_wall_high_solid_frag.h"
#include "triangle_wall_low_frag.h"
#include "triangle_wall_low_solid_frag.h"
#include "triangle_wall_medium_frag.h"
#include "triangle_wall_medium_solid_frag.h"
#include "triangle_wall_program_frag.h"
#include "triangle_wall_program_solid_frag.h"
#include "motech/profiler.h"
#include "motech/status.h"
#include "motech_sdl3_gpu.h"
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include <SDL3/SDL_vulkan.h>
#include <math.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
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
/* The MoTech device over the same SDL_GPUDevice, which shows the picture. */
static MoTechSdl3Gpu *presenter;
/* The largest edge that the open device makes and the MoTech device shows. */
static uint32_t max_edge;
static SDL_GPUShader *vertex_shader;
/* The mesh fragment stage of each program (sys_gpu_sdl_program.h). */
static SDL_GPUShader *fragment_shaders[SYS_SDL_PROGRAMS];
/* A pipeline and the samplers it has run with, one bit for each sys_sampler_slot. */
typedef struct {
    SDL_GPUGraphicsPipeline *pipeline;
    uint32_t samplers_run;
} PipelineSlot;
/* By fragment program, depth test, depth write, cull and blend, for the sample count of the target. Made when first used or by
 * prewarm, and released when the sample count changes. A state that tests no depth never writes it, so it shares the
 * pipeline of the same state with the write off. */
static PipelineSlot pipelines[SYS_SDL_PROGRAMS][2][2][SYS_PIPELINE_CULL_MODES][SYS_PIPELINE_BLEND_MODES];
/* A mesh the device keeps (R_WorldData): everything uploaded once. Its colours stand with its vertices as in a frame's own, so
 * it is drawn with the same pipelines, which the prewarm has built before a match. A recolour sends the vertices it changed. */
typedef struct KeptBuffers {
    uint32_t id;
    uint64_t colors; /* the revision of the colours that the vertices hold */
    SDL_GPUBuffer *vertices, *indices, *normals;
} KeptBuffers;
static KeptBuffers *kept_buffers;
static size_t kept_count, kept_capacity;
/* The passes of a frame with their kept meshes resolved. */
static R_Pass *resolved_passes;
static size_t resolved_capacity;
/* Every batch of the passes of a picture, planned once before the command buffer is acquired, and the pipeline of each. Both
 * live across pictures and grow to the largest. */
static Sys_GpuPlans batch_plans;
static SDL_GPUGraphicsPipeline **batch_pipelines;
static size_t batch_pipeline_capacity;
/* What SDL calls each R_CULL value. */
static const SDL_GPUCullMode cull_modes[SYS_PIPELINE_CULL_MODES] = {SDL_GPU_CULLMODE_NONE, SDL_GPU_CULLMODE_FRONT,
                                                                    SDL_GPU_CULLMODE_BACK};
/* Zeros the first run of a pipeline binds as its vertices and storage. */
enum { RUN_ONCE_BYTES = 256 };
_Static_assert(RUN_ONCE_BYTES >= 3 * sizeof(R_Vertex), "the first run draws one triangle");
static SDL_GPUBuffer *run_once_buffer;
/* One set of render targets. With MSAA the passes draw into msaa and depth and resolve into color. */
typedef struct GpuTargets {
    SDL_GPUTexture *color, *depth, *msaa;
    SDL_GPUTexture *scene_depth; /* what soft draws fade near (sys_gpu_depth.h), made by the first frame that has one */
    uint32_t width, height, samples;
} GpuTargets;
/* No pass cycles a target or the shadow atlas (SDL's cycle flag). The frames run in order on one queue, so a frame draws
 * over the last one once that is read, and the memory holds one copy of each and not one for every frame in flight.
 * full is what the capture and the present blit read. world holds the 3D picture of a frame with a world size, which the
 * frame's composite pass samples into full. */
static GpuTargets full, world;
static uint32_t target_msaa = 1;
/* An armed capture: a download made inside the frame that draws, read once its fence has signalled. */
static SDL_GPUTransferBuffer *armed_download;
static SDL_GPUFence *armed_fence;
static uint32_t armed_width, armed_height;
static bool armed_request;
/* Per pass offsets and the casting passes, kept across frames so a frame allocates nothing. */
static uint32_t *pass_scratch;
static float *pass_away; /* as many as the capacity of pass_scratch */
static size_t pass_scratch_capacity;
enum { PASS_ARRAYS = 8 }; /* the arrays of a frame in pass_scratch */
/* Where the arrays of the passes of a picture stand in the buffer that is filled. */
static Sys_GpuShares array_places;
static SDL_GPUSampler *samplers[3][3][2];
typedef struct {
    SDL_GPUTexture **textures;
    uint64_t *serials; /* what each texture holds (R_Texture.serial) */
    size_t texture_count;
} RenderResources;
static RenderResources resources;
/* The new textures of the set whose pixels the next frame drawn carries to the GPU. */
static SysTextureUploads texture_uploads;
/* Every scene texture and pipeline made since the device opened, and the bytes of the scene textures it holds. The render
 * thread makes pipelines while the frame thread reads the counts. */
static _Atomic uint64_t frames_drawn, textures_created, pipelines_created, texture_bytes_held;
static SDL_GPUTexture *default_white;
/* The images a mesh fragment body reads: the image, the shadow atlas, the baked light, its visibility, the normal map, then
 * the image and the normal map that those of the surface fade into, and the depth of the scene. */
enum { MESH_IMAGES = 8 };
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
static uint32_t shadow_side;
/* What draws depth alone into a texture that a shader can read, by cull mode: the shadow atlas, which culls nothing, and the
 * depth of the scene. */
static SDL_GPUTextureFormat readable_depth_format;
enum { DEPTH_CUTOUT, DEPTH_SOLID, DEPTH_KINDS }; /* whether the surface leaves texels out or keeps them all */
static SDL_GPUGraphicsPipeline *depth_pipelines[DEPTH_KINDS][SYS_PIPELINE_CULL_MODES];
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
    Com_Note("%s", line);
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
 * Releases a colour target that nothing borrows.
 *
 * @param texture The target.
 */
static void release_shown(const SysShowTexture *texture) {
    SDL_ReleaseGPUTexture(device, texture->object);
}

/**
 * Releases one set of targets and leaves it empty. SDL keeps a released texture alive until the frames using
 * it are done, and a colour target on loan stays until its loan has ended.
 *
 * @param set The targets.
 */
static void release_targets(GpuTargets *set) {
    if (set->color)
        Sys_ShowDrop(&(SysShowTexture){.object = set->color});
    if (set->depth)
        SDL_ReleaseGPUTexture(device, set->depth);
    if (set->msaa)
        SDL_ReleaseGPUTexture(device, set->msaa);
    if (set->scene_depth)
        SDL_ReleaseGPUTexture(device, set->scene_depth);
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
    const bool base_missing = !made.color || !made.depth;
    const bool msaa_missing = msaa > 1 && !made.msaa;
    if (base_missing || msaa_missing) {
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
            if (set->textures && set->textures[i]) {
                Sys_TextureUploadsDrop(&texture_uploads, set->textures[i]);
                SDL_ReleaseGPUTexture(device, set->textures[i]);
            }
    }
    SDL_free((void *)set->textures);
    SDL_free(set->serials);
    *set = (RenderResources){0};
}

/**
 * Takes the textures two sets share out of one of them, so releasing it leaves them to the other.
 *
 * @param set The set that is released next.
 * @param other The set that keeps them.
 */
static void leave_shared(RenderResources *set, const RenderResources *other) {
    if (!set->textures || !other->textures)
        return;
    for (size_t i = 0; i < set->texture_count && i < other->texture_count; ++i)
        if (set->textures[i] == other->textures[i])
            set->textures[i] = NULL;
}

/**
 * Tells whether the current set holds a texture of the next one at its place.
 *
 * @param mesh The mesh whose textures are the next set.
 * @param place The place.
 * @param keep How many leading textures the caller says stay.
 * @return True for a texture that stays on the GPU.
 */
static bool texture_stays(const R_Mesh *mesh, size_t place, size_t keep) {
    const uint64_t serial = mesh->textures[place].serial;
    if (place < keep)
        return true;
    return serial != 0 && place < resources.texture_count && resources.serials[place] == serial;
}

/** An upload longer than this is a stall the player sees: three frames at 60 Hz. */
static const uint64_t UPLOAD_SLOW_NS = (uint64_t)50 * 1000000u;

/**
 * Logs one line for a slow upload, so the next stall names itself.
 *
 * @param added How many textures went up.
 * @param bytes Their bytes with every mip level.
 * @param took_ns How long the upload took.
 */
static void upload_report(size_t added, uint64_t bytes, uint64_t took_ns) {
    if (took_ns <= UPLOAD_SLOW_NS)
        return;
    Com_Note("video: slow upload: %zu textures, %llu bytes, %llu ms", added, (unsigned long long)bytes,
             (unsigned long long)(took_ns / 1000000u));
}

/**
 * Logs one line for a load that filled the staging buffer: what the whole set takes on the GPU and in staging memory.
 *
 * @param added How many textures went up.
 * @param runs How many full staging buffers the load sent.
 */
static void load_report(size_t added, uint64_t runs) {
    if (runs == 0)
        return;
    const uint64_t bytes = texture_bytes_held;
    Com_Note("video: texture load: %zu new, %zu held, %llu bytes on the GPU, %llu runs of %u staging bytes", added,
             resources.texture_count, (unsigned long long)bytes, (unsigned long long)runs,
             (unsigned)SYS_UPLOAD_STAGING_BYTES);
}

/**
 * Makes the textures of the next set that the current one lacks, and stages their pixels in groups.
 *
 * @param mesh The mesh whose textures the next set takes.
 * @param keep How many leading textures the caller says stay.
 * @param next The next set, its arrays made. Receives the textures of both kinds.
 * @param added Receives how many were made.
 * @param added_bytes Receives their bytes with every mip level.
 * @return True when all are made and staged.
 */
static bool make_new_textures(const R_Mesh *mesh, size_t keep, RenderResources *next, size_t *added, uint64_t *added_bytes) {
    if (!next->textures || !next->serials)
        return next->texture_count == 0;
    R_Texture sources[SYS_UPLOAD_TEXTURES_AT_ONCE];
    SDL_GPUTexture *targets[SYS_UPLOAD_TEXTURES_AT_ONCE];
    size_t grouped = 0;
    for (size_t i = 0; i < next->texture_count; ++i) {
        const R_Texture *source = &mesh->textures[i];
        next->serials[i] = source->serial;
        if (texture_stays(mesh, i, keep)) {
            next->textures[i] = resources.textures ? resources.textures[i] : NULL;
            continue;
        }
        if (grouped == SYS_UPLOAD_TEXTURES_AT_ONCE) {
            if (!Sys_TextureUploadsStage(&texture_uploads, device, targets, sources, grouped) ||
                !Sys_TextureUploadsFinish(&texture_uploads, device))
                return false;
            grouped = 0;
        }
        Sys_CrashProgress();
        const SDL_GPUTextureCreateInfo info = {.type = SDL_GPU_TEXTURETYPE_2D,
                                               .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                                               .usage = sampled_usage,
                                               .width = source->width,
                                               .height = source->height,
                                               .layer_count_or_depth = 1,
                                               .num_levels = Sys_TextureLevels(source->width, source->height),
                                               .sample_count = SDL_GPU_SAMPLECOUNT_1};
        next->textures[i] = SDL_CreateGPUTexture(device, &info);
        if (!next->textures[i])
            return Sys_VideoFail("create scene texture");
        ++textures_created;
        ++*added;
        *added_bytes += Sys_TextureBytes(source->width, source->height);
        sources[grouped] = *source;
        targets[grouped++] = next->textures[i];
    }
    return !grouped || Sys_TextureUploadsStage(&texture_uploads, device, targets, sources, grouped);
}

/**
 * Replaces the texture set with mesh's textures. The first keep textures, and each one after them whose serial the current
 * set holds at the same place, stay on the GPU. Only the others are created and staged, so a registry that grows or takes a
 * released place again costs the new textures, not the whole table. The next frame drawn carries the last copies.
 *
 * @param mesh The mesh whose textures are the new set.
 * @param keep How many leading textures stay.
 * @return True when the set was replaced.
 */
static bool gpu_upload(const R_Mesh *mesh, size_t keep) {
    if (!device)
        return Sys_VideoFail("set render resources before GPU initialization");
    if (keep > resources.texture_count || keep > mesh->texture_count) {
        Sys_Warn("video: kept textures are not in the current set");
        return false;
    }
    Sys_VideoStageSet("texture upload");
    const uint64_t started_ns = Sys_Nanoseconds();
    const uint64_t runs_before = texture_uploads.runs;
    RenderResources next = {0};
    size_t added = 0;
    uint64_t added_bytes = 0;
    bool ok = true;
    if (mesh->texture_count) {
        next.textures = (SDL_GPUTexture **)SDL_calloc(mesh->texture_count, sizeof(*next.textures));
        next.serials = SDL_calloc(mesh->texture_count, sizeof(*next.serials));
        ok = next.textures && next.serials;
        if (!ok)
            (void)Sys_VideoFail("allocate texture handles");
        next.texture_count = ok ? mesh->texture_count : 0;
    }
    if (!ok || !make_new_textures(mesh, keep, &next, &added, &added_bytes)) {
        leave_shared(&next, &resources);
        release_resources(&next);
        Sys_VideoStageSet("idle");
        return false;
    }
    RenderResources old = resources;
    resources = next;
    leave_shared(&old, &resources);
    release_resources(&old);
    uint64_t held = 0;
    for (size_t i = 0; i < mesh->texture_count; ++i)
        held += Sys_TextureBytes(mesh->textures[i].width, mesh->textures[i].height);
    texture_bytes_held = held;
    upload_report(added, added_bytes, Sys_Nanoseconds() - started_ns);
    load_report(added, texture_uploads.runs - runs_before);
    Sys_VideoStageSet("idle");
    return true;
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
 * Draws one triangle with a pipeline and a sampler into targets of its own and waits for it. A software Vulkan compiles a
 * shader variant when it first runs it, so this puts each compile in a submit of its own: no frame carries many of them,
 * and each one that finishes is progress the hang watchdog sees.
 *
 * @param pipeline The pipeline, built for the current sample count.
 * @param sampler The sampler the draws will use it with.
 * @return True when the GPU ran it.
 */
static bool run_once(SDL_GPUGraphicsPipeline *pipeline, SDL_GPUSampler *sampler) {
    if (!Sys_TextureUploadsFinish(&texture_uploads, device))
        return false;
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
            SDL_PushGPUVertexUniformData(buffer, 0, zeros, SYS_CAMERA_FLOATS * sizeof(float));
            SDL_PushGPUFragmentUniformData(buffer, 0, zeros, sizeof(zeros));
            SDL_BindGPUGraphicsPipeline(pass, pipeline);
            const SDL_GPUBufferBinding vertices = {.buffer = run_once_buffer};
            SDL_BindGPUVertexBuffers(pass, 0, &vertices, 1);
            SDL_BindGPUVertexStorageBuffers(pass, 0, &run_once_buffer, 1);
            SDL_GPUBuffer *const storage[2] = {run_once_buffer, run_once_buffer};
            SDL_BindGPUFragmentStorageBuffers(pass, 0, storage, 2);
            const SDL_GPUTextureSamplerBinding white = {.texture = default_white, .sampler = sampler};
            const SDL_GPUTextureSamplerBinding image[MESH_IMAGES] = {white, white, white, white, white, white, white, white};
            SDL_BindGPUFragmentSamplers(pass, 0, image, MESH_IMAGES);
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
 * @param program The SysSdlProgram that the draw runs.
 * @param depth_test Depth test on.
 * @param depth_write Depth write on, only true with the depth test on.
 * @param cull_mode An R_CULL value.
 * @param blend_mode An R_BLEND value.
 * @return The pipeline, or NULL when the device refused it.
 */
static SDL_GPUGraphicsPipeline *create_pipeline(uint32_t program, bool depth_test, bool depth_write,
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
    SDL_GPUColorTargetDescription target = {.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                                            .blend_state = blend_state_of(blend_mode)};
    const SDL_GPUGraphicsPipelineCreateInfo info = {
        .vertex_shader = vertex_shader,
        .fragment_shader = fragment_shaders[program],
        .vertex_input_state = {.vertex_buffer_descriptions = &buffer_description,
                               .num_vertex_buffers = 1,
                               .vertex_attributes = attributes,
                               .num_vertex_attributes = 3},
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        .rasterizer_state = {.fill_mode = SDL_GPU_FILLMODE_FILL,
                             .cull_mode = cull_modes[cull_mode],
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
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_PIPELINE_CREATES, 1);
    Sys_VideoStageSet("idle");
    if (!pipeline) {
        (void)Sys_VideoFail("create material pipeline");
        return NULL;
    }
    Sys_CrashProgress();
    /* A software Vulkan compiles each pipeline on the calling thread, so the first draw of every state is a stall. The
     * count and the time are on the log, so a slow level is told from a slow driver. */
    static uint64_t pipeline_ns_total;
    const uint64_t took_ns = Sys_Nanoseconds() - created_ns;
    pipeline_ns_total += took_ns;
    const uint64_t pipelines_made = ++pipelines_created;
    if (!Sys_VideoPrewarming()) { /* a state the prewarm table lacks: the first frame that draws it waited for it */
        Com_Note("video: pipeline made in play, program %u, depth test %d, depth write %d, cull %u, blend %u, %.1f ms",
                 program, depth_test, depth_write, (unsigned)cull_mode, (unsigned)blend_mode,
                 (double)took_ns / 1e6);
    }
    if (took_ns >= (uint64_t)250 * 1000000u) {
        Com_Note("video: pipeline %llu took %llu ms (total %llu ms)", (unsigned long long)pipelines_made,
                 (unsigned long long)(took_ns / 1000000u), (unsigned long long)(pipeline_ns_total / 1000000u));
    }
    return pipeline;
}

/**
 * Gives the pipeline of a draw state, building it when it is first asked for and running it once for each sampler it is
 * first asked for with.
 *
 * @param program The SysSdlProgram that the draw runs.
 * @param depth_test Depth test on.
 * @param depth_write Depth write on, which only counts with the depth test on.
 * @param cull_mode An R_CULL value.
 * @param blend_mode An R_BLEND value.
 * @param sampler_slot The sys_sampler_slot of the draw's sampler.
 * @return The pipeline, or NULL when the state is out of range or the device refused it.
 */
static SDL_GPUGraphicsPipeline *get_pipeline(uint32_t program, bool depth_test, bool depth_write, uint32_t cull_mode,
                                             uint32_t blend_mode, uint32_t sampler_slot) {
    const uint32_t dt = depth_test ? 1u : 0u;
    const uint32_t dw = depth_test && depth_write ? 1u : 0u;
    const bool unknown_shape = program >= SYS_SDL_PROGRAMS || cull_mode > R_CULL_BACK;
    const bool unknown_use = blend_mode > R_BLEND_SCREEN || sampler_slot >= SYS_PIPELINE_SAMPLERS;
    if (unknown_shape || unknown_use)
        return NULL;
    PipelineSlot *slot = &pipelines[program][dt][dw][cull_mode][blend_mode];
    if (!slot->pipeline) {
        if (!device || !vertex_shader || !fragment_shaders[program])
            return NULL;
        slot->pipeline = create_pipeline(program, depth_test, dw != 0, cull_mode, blend_mode);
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
 * Makes the pipelines that draw depth alone, one for each cull mode and for each kind of surface.
 *
 * @return True when they are ready.
 */
static bool create_depth_pipelines(void) {
    static const SDL_GPUTextureFormat formats[] = {SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTUREFORMAT_D24_UNORM,
                                                   SDL_GPU_TEXTUREFORMAT_D16_UNORM};
    readable_depth_format = SDL_GPU_TEXTUREFORMAT_INVALID;
    for (size_t i = 0; i < SDL_arraysize(formats) && readable_depth_format == SDL_GPU_TEXTUREFORMAT_INVALID; ++i)
        if (SDL_GPUTextureSupportsFormat(device, formats[i], SDL_GPU_TEXTURETYPE_2D, depth_usage | sampled_usage))
            readable_depth_format = formats[i];
    if (readable_depth_format == SDL_GPU_TEXTUREFORMAT_INVALID)
        return Sys_VideoFail("find a depth format a shader can read");
    SDL_GPUShader *vert = create_shader(shadow_vert, sizeof(shadow_vert), SDL_GPU_SHADERSTAGE_VERTEX, 1, 0, 0);
    SDL_GPUShader *const frags[DEPTH_KINDS] = {
        [DEPTH_CUTOUT] = create_shader(shadow_frag, sizeof(shadow_frag), SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1, 0),
        [DEPTH_SOLID] = create_shader(shadow_solid_frag, sizeof(shadow_solid_frag), SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 0, 0)};
    bool ready = vert && frags[DEPTH_CUTOUT] && frags[DEPTH_SOLID];
    if (ready) {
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
        SDL_GPUGraphicsPipelineCreateInfo info = {
            .vertex_shader = vert,
            .vertex_input_state = {.vertex_buffer_descriptions = &buffer_description,
                                   .num_vertex_buffers = 1,
                                   .vertex_attributes = attributes,
                                   .num_vertex_attributes = 2},
            .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
            .rasterizer_state = {.fill_mode = SDL_GPU_FILLMODE_FILL, .front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE},
            .depth_stencil_state = {.compare_op = SDL_GPU_COMPAREOP_LESS,
                                    .enable_depth_test = true,
                                    .enable_depth_write = true},
            .target_info = {.depth_stencil_format = readable_depth_format, .has_depth_stencil_target = true}};
        for (uint32_t at = 0; at < DEPTH_KINDS * SYS_PIPELINE_CULL_MODES; ++at) {
            const uint32_t kind = at / SYS_PIPELINE_CULL_MODES, cull = at % SYS_PIPELINE_CULL_MODES;
            info.fragment_shader = frags[kind];
            info.rasterizer_state.cull_mode = cull_modes[cull];
            depth_pipelines[kind][cull] = SDL_CreateGPUGraphicsPipeline(device, &info);
            MOTECH_PROFILE_COUNT(MOTECH_PROFILE_PIPELINE_CREATES, 1);
            ready = ready && depth_pipelines[kind][cull];
        }
    }
    if (vert)
        SDL_ReleaseGPUShader(device, vert);
    for (size_t kind = 0; kind < DEPTH_KINDS; ++kind)
        if (frags[kind])
            SDL_ReleaseGPUShader(device, frags[kind]);
    return ready || Sys_VideoFail("create the depth pipelines");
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
 * Creates the device for the build's shader format and the selected driver, and leaves it NULL when SDL refuses.
 */
static void create_device(void) {
    SDL_PropertiesID properties = SDL_CreateProperties();
    (void)SDL_SetBooleanProperty(properties, SHADER_FORMAT_PROPERTY, true);
    if (selected_driver[0])
        (void)SDL_SetStringProperty(properties, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, selected_driver);
    Com_Note("video: creating the GPU device");
    device = SDL_CreateGPUDeviceWithProperties(properties);
    SDL_DestroyProperties(properties);
}

/**
 * Reads and logs the largest edge the open device makes and shows.
 *
 * @return True when the edge is known.
 */
static bool read_size_limit(void) {
    /* Direct3D 12 and Metal fix the edge of a 2D texture at 16384. */
    const char *api = SDL_GetGPUDeviceDriver(device);
    const uint32_t made = api && !strcmp(api, "vulkan") ? vulkan_edge() : 16384u;
    if (!made)
        return Sys_VideoFail("read the GPU size limit");
    max_edge = SDL_min(made, Sys_ShowEdge());
    Com_Note("video: the GPU makes targets up to %u pixels a side", max_edge);
    return true;
}

/**
 * Claims the window for the device, unless the video driver is offscreen.
 *
 * @param driver The current video driver, or NULL.
 * @return True when claimed, or when there is nothing to claim.
 */
static bool claim_window(const char *driver) {
    /* An offscreen window has no presentation surface. Render and read back the same targets without asking the driver
     * for a swapchain. */
    if (driver && strcmp(driver, "offscreen") == 0)
        return true;
    Com_Note("video: claiming the window");
    if (!SDL_ClaimWindowForGPUDevice(device, window))
        return Sys_VideoFail("claim GPU window");
    claimed = true;
    /* Two frames queued is enough to keep the GPU busy and bounds the targets a cycling pass leaves behind. */
    (void)SDL_SetGPUAllowedFramesInFlight(device, 2);
    return true;
}

/**
 * Makes the MoTech device that shows the picture. It takes the swapchain of a claimed window. A window of the offscreen
 * driver has none, so its shows reach nobody and only a capture of one reads them.
 *
 * @return True when made.
 */
static bool open_presenter(void) {
    const MoTechSdl3GpuHost host = {
        .table = MOTECH_TABLE_HEADER(MoTechSdl3GpuHost), .device = device, .window = claimed ? window : nullptr};
    char reason[256] = "";
    if (motech_sdl3_gpu_create(&host, &presenter, reason, sizeof reason) != MOTECH_OK) {
        char named[320];
        Com_Text(named, sizeof named, "make the MoTech SDL3 GPU device: %s", reason);
        return Sys_VideoFail(named);
    }
    return Sys_ShowOpen(motech_sdl3_gpu_api(presenter), release_shown);
}

/**
 * Releases the mesh shaders and forgets them.
 */
static void release_shaders(void) {
    if (vertex_shader) {
        SDL_ReleaseGPUShader(device, vertex_shader);
        vertex_shader = NULL;
    }
    for (size_t program = 0; program < SYS_SDL_PROGRAMS; ++program)
        if (fragment_shaders[program]) {
            SDL_ReleaseGPUShader(device, fragment_shaders[program]);
            fragment_shaders[program] = NULL;
        }
}

/**
 * Makes the vertex shader and every fragment program of the mesh, or none of them. Each one reads the mesh images and two
 * storage buffers, and those of the walls a second uniform block with their lights.
 *
 * @return True when all stand.
 */
static bool create_mesh_shaders(void) {
    static const struct {
        const unsigned char *bytes;
        size_t size;
    } programs[SYS_SDL_PROGRAMS] = {
        [MOTECH_FRAGMENT_LIT_COMBINER] = {triangle_lit_program_frag, sizeof triangle_lit_program_frag},
        [MOTECH_FRAGMENT_PLAIN] = {triangle_plain_frag, sizeof triangle_plain_frag},
        [MOTECH_FRAGMENT_COMBINER] = {triangle_program_frag, sizeof triangle_program_frag},
        [MOTECH_FRAGMENT_GLYPH] = {triangle_glyph_frag, sizeof triangle_glyph_frag},
        [MOTECH_FRAGMENT_SMOOTHING] = {triangle_fxaa_frag, sizeof triangle_fxaa_frag},
        [MOTECH_FRAGMENT_LIT_1] = {triangle_lit_low_frag, sizeof triangle_lit_low_frag},
        [MOTECH_FRAGMENT_LIT_4] = {triangle_lit_medium_frag, sizeof triangle_lit_medium_frag},
        [MOTECH_FRAGMENT_LIT_9] = {triangle_lit_high_frag, sizeof triangle_lit_high_frag},
        [MOTECH_FRAGMENT_FLAT] = {triangle_flat_frag, sizeof triangle_flat_frag},
        [SYS_SDL_WALL_COMBINER] = {triangle_wall_program_frag, sizeof triangle_wall_program_frag},
        [SYS_SDL_WALL_COMBINER_SOLID] = {triangle_wall_program_solid_frag, sizeof triangle_wall_program_solid_frag},
        [SYS_SDL_WALL_1] = {triangle_wall_low_frag, sizeof triangle_wall_low_frag},
        [SYS_SDL_WALL_1_SOLID] = {triangle_wall_low_solid_frag, sizeof triangle_wall_low_solid_frag},
        [SYS_SDL_WALL_4] = {triangle_wall_medium_frag, sizeof triangle_wall_medium_frag},
        [SYS_SDL_WALL_4_SOLID] = {triangle_wall_medium_solid_frag, sizeof triangle_wall_medium_solid_frag},
        [SYS_SDL_WALL_9] = {triangle_wall_high_frag, sizeof triangle_wall_high_frag},
        [SYS_SDL_WALL_9_SOLID] = {triangle_wall_high_solid_frag, sizeof triangle_wall_high_solid_frag}};
    vertex_shader = create_shader(triangle_vert, sizeof(triangle_vert), SDL_GPU_SHADERSTAGE_VERTEX, 1, 0, 1);
    bool shaders_ready = vertex_shader != NULL;
    for (size_t at = 0; at < SYS_SDL_PROGRAMS; ++at) {
        fragment_shaders[at] =
            create_shader(programs[at].bytes, programs[at].size, SDL_GPU_SHADERSTAGE_FRAGMENT,
                          at >= SYS_SDL_WALL_COMBINER ? 2 : 1, MESH_IMAGES, 2);
        shaders_ready = shaders_ready && fragment_shaders[at] != NULL;
    }
    if (!shaders_ready) {
        (void)Sys_VideoFail("create mesh shaders");
        release_shaders();
        return false;
    }
    return true;
}

/**
 * Makes one material sampler. A linear one falls back to less anisotropy, then to none.
 *
 * @param u The address mode across.
 * @param v The address mode down.
 * @param filter An R_FILTER value.
 * @return The sampler, or NULL.
 */
static SDL_GPUSampler *create_sampler(SDL_GPUSamplerAddressMode u, SDL_GPUSamplerAddressMode v, uint32_t filter) {
    const bool linear = filter == R_FILTER_LINEAR;
    const SDL_GPUFilter quality = linear ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
    const SDL_GPUSamplerMipmapMode mipmap =
        linear ? SDL_GPU_SAMPLERMIPMAPMODE_LINEAR : SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    const float max_lod = linear ? 1000.0f : 0.0f;
    SDL_GPUSamplerCreateInfo sampler_info = {.min_filter = quality,
                                             .mag_filter = quality,
                                             .mipmap_mode = mipmap,
                                             .address_mode_u = u,
                                             .address_mode_v = v,
                                             .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
                                             .min_lod = 0.0f,
                                             .max_lod = max_lod,
                                             .enable_anisotropy = linear,
                                             .max_anisotropy = linear ? 16.0f : 1.0f};
    SDL_GPUSampler *sampler = SDL_CreateGPUSampler(device, &sampler_info);
    if (!sampler && linear) {
        sampler_info.max_anisotropy = 4.0f;
        sampler = SDL_CreateGPUSampler(device, &sampler_info);
    }
    if (!sampler && linear) {
        sampler_info.enable_anisotropy = false;
        sampler_info.max_anisotropy = 1.0f;
        sampler = SDL_CreateGPUSampler(device, &sampler_info);
    }
    return sampler;
}

/**
 * Makes the sampler of every wrap and filter.
 *
 * @return True when all stand.
 */
static bool create_samplers(void) {
    const SDL_GPUSamplerAddressMode address[3] = {SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
                                                  SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
                                                  SDL_GPU_SAMPLERADDRESSMODE_MIRRORED_REPEAT};
    for (uint32_t u = 0; u < 3; ++u)
        for (uint32_t v = 0; v < 3; ++v)
            for (uint32_t filter = 0; filter < 2; ++filter) {
                samplers[u][v][filter] = create_sampler(address[u], address[v], filter);
                if (!samplers[u][v][filter])
                    return Sys_VideoFail("create material sampler");
            }
    return true;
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
    create_device();
    if (!device)
        return Sys_VideoFail("create GPU device");
    if (!claim_window(driver) || !open_presenter() || !read_size_limit())
        return false;
    depth_format = SDL_GPUTextureSupportsFormat(device, SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTURETYPE_2D,
                                                depth_usage)
                       ? SDL_GPU_TEXTUREFORMAT_D32_FLOAT
                       : SDL_GPU_TEXTUREFORMAT_D24_UNORM;
    if (!create_mesh_shaders())
        return false;
    if (!create_fixed_resources() || !create_depth_pipelines())
        return false;
    return create_samplers();
}

/**
 * Copies one array of every mesh pass into its transfer buffer: the indices or the vertices. An array of several passes is
 * copied for the first of them.
 *
 * @param transfer The transfer buffer of that array.
 * @param passes The passes.
 * @param pass_count Their count.
 * @param offsets Each pass's byte offset in the buffer.
 * @param indexed True for the indices, false for the vertices.
 * @return True when copied.
 */
static bool stage_mesh(SDL_GPUTransferBuffer *transfer, const R_Pass *passes, size_t pass_count,
                       const uint32_t *offsets, bool indexed) {
    unsigned char *mapped = SDL_MapGPUTransferBuffer(device, transfer, true);
    if (!mapped)
        return Sys_VideoFail(indexed ? "map index upload" : "map vertex upload");
    for (size_t p = 0, at = 0; p < pass_count; ++p) {
        if (!passes[p].has_mesh || passes[p].mesh.world_mesh || offsets[p] != at)
            continue;
        const R_Mesh *mesh = &passes[p].mesh;
        const void *source = indexed ? (const void *)mesh->indices : (const void *)mesh->vertices;
        const size_t bytes =
            indexed ? mesh->index_count * sizeof(uint32_t) : mesh->vertex_count * sizeof(R_Vertex);
        memcpy(mapped + at, source, bytes);
        at += bytes;
    }
    SDL_UnmapGPUTransferBuffer(device, transfer);
    return true;
}

/**
 * Gives one array of every mesh pass its place: the indices or the vertices.
 *
 * @param passes The passes.
 * @param pass_count Their count.
 * @param offsets Receives each pass's byte offset.
 * @param total Receives the bytes of all arrays.
 * @param indexed True for the indices, false for the vertices.
 * @return False without memory.
 */
static bool place_mesh(const R_Pass *passes, size_t pass_count, uint32_t *offsets, uint64_t *total, bool indexed) {
    *total = 0;
    if (!Sys_GpuSharesBegin(&array_places, pass_count))
        return false;
    for (size_t p = 0; p < pass_count; ++p) {
        const R_Mesh *mesh = &passes[p].mesh;
        if (!passes[p].has_mesh || mesh->world_mesh)
            continue;
        const void *array = indexed ? (const void *)mesh->indices : (const void *)mesh->vertices;
        const uint64_t bytes =
            indexed ? (uint64_t)mesh->index_count * sizeof(uint32_t) : (uint64_t)mesh->vertex_count * sizeof(R_Vertex);
        offsets[p] = (uint32_t)Sys_GpuSharePlace(&array_places, array, bytes, total);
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
    uint64_t vertex_total = 0, index_total = 0;
    if (!place_mesh(passes, pass_count, vertex_offsets, &vertex_total, false) ||
        !place_mesh(passes, pass_count, index_offsets, &index_total, true))
        return Sys_VideoFail("allocate the places of the meshes");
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
    if (!stage_mesh(vertex_transfer, passes, pass_count, vertex_offsets, false))
        return false;
    if (!stage_mesh(index_transfer, passes, pass_count, index_offsets, true))
        return false;
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(buffer);
    if (!copy)
        return Sys_VideoFail("begin mesh upload pass");
    const SDL_GPUTransferBufferLocation vertex_source = {.transfer_buffer = vertex_transfer};
    const SDL_GPUTransferBufferLocation index_source = {.transfer_buffer = index_transfer};
    const SDL_GPUBufferRegion vertex_dest = {.buffer = vertex_buffer, .size = total_vertex_bytes};
    const SDL_GPUBufferRegion index_dest = {.buffer = index_buffer, .size = total_index_bytes};
    SDL_UploadToGPUBuffer(copy, &vertex_source, &vertex_dest, true);
    SDL_UploadToGPUBuffer(copy, &index_source, &index_dest, true);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_VERTEX_BYTES, (uint64_t)total_vertex_bytes + total_index_bytes);
    SDL_EndGPUCopyPass(copy);
    return true;
}

/**
 * Releases the buffers of a kept mesh.
 *
 * @param kept The mesh.
 */
static void release_kept(KeptBuffers *kept) {
    SDL_GPUBuffer *const buffers[3] = {kept->vertices, kept->indices, kept->normals};
    for (size_t i = 0; i < 3; ++i)
        if (buffers[i])
            SDL_ReleaseGPUBuffer(device, buffers[i]);
    *kept = (KeptBuffers){0};
}

/**
 * Finds the buffers of a kept mesh.
 *
 * @param id The mesh.
 * @return Them, or NULL.
 */
static const KeptBuffers *kept_of(uint32_t id) {
    for (size_t i = 0; i < kept_count; ++i)
        if (kept_buffers[i].id == id)
            return &kept_buffers[i];
    return NULL;
}

/**
 * Makes the buffers of a kept mesh and records its one upload.
 *
 * @param buffer The command buffer the copy joins.
 * @param data The mesh.
 * @param out Receives the buffers.
 * @return True when recorded.
 */
static bool upload_kept(SDL_GPUCommandBuffer *buffer, const R_WorldData *data, KeptBuffers *out) {
    enum { PARTS = 3 };
    const uint64_t sizes[PARTS] = {(uint64_t)data->vertex_count * sizeof(R_Vertex),
                                   (uint64_t)data->index_count * sizeof(uint32_t),
                                   (uint64_t)data->vertex_count * sizeof *data->normals};
    const uint64_t total = sizes[0] + sizes[1] + sizes[2];
    if (total > UINT32_MAX)
        return Sys_VideoFail("a static mesh larger than a GPU buffer");
    const SDL_GPUBufferUsageFlags usages[PARTS] = {vertex_usage, index_usage, storage_usage};
    SDL_GPUBuffer **const targets[PARTS] = {&out->vertices, &out->indices, &out->normals};
    for (size_t i = 0; i < PARTS; ++i) {
        const SDL_GPUBufferCreateInfo info = {.usage = usages[i], .size = (uint32_t)sizes[i]};
        *targets[i] = SDL_CreateGPUBuffer(device, &info);
        if (!*targets[i])
            return Sys_VideoFail("create a static mesh buffer");
    }
    const SDL_GPUTransferBufferCreateInfo info = {.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = (uint32_t)total};
    SDL_GPUTransferBuffer *transfer = SDL_CreateGPUTransferBuffer(device, &info);
    unsigned char *mapped = transfer ? SDL_MapGPUTransferBuffer(device, transfer, false) : NULL;
    SDL_GPUCopyPass *copy = NULL;
    if (mapped) {
        memcpy(mapped, data->vertices, (size_t)sizes[0]);
        memcpy(mapped + sizes[0], data->indices, (size_t)sizes[1]);
        memcpy(mapped + sizes[0] + sizes[1], data->normals, (size_t)sizes[2]);
        SDL_UnmapGPUTransferBuffer(device, transfer);
        copy = SDL_BeginGPUCopyPass(buffer);
    }
    if (copy) {
        uint32_t at = 0;
        for (size_t i = 0; i < PARTS; ++i) {
            const SDL_GPUTransferBufferLocation from = {.transfer_buffer = transfer, .offset = at};
            const SDL_GPUBufferRegion to = {.buffer = *targets[i], .size = (uint32_t)sizes[i]};
            SDL_UploadToGPUBuffer(copy, &from, &to, false);
            at += (uint32_t)sizes[i];
        }
        SDL_EndGPUCopyPass(copy);
        MOTECH_PROFILE_COUNT(MOTECH_PROFILE_VERTEX_BYTES, total);
    }
    if (transfer)
        SDL_ReleaseGPUTransferBuffer(device, transfer);
    return copy ? true : Sys_VideoFail("upload a static mesh");
}

/**
 * Records the upload of the vertices of every recoloured range of a kept mesh.
 *
 * @param buffer The command buffer the copy joins.
 * @param data The mesh.
 * @param kept Its buffers.
 * @return True when recorded.
 */
static bool upload_colours(SDL_GPUCommandBuffer *buffer, const R_WorldData *data, const KeptBuffers *kept) {
    uint64_t total = 0;
    for (size_t r = 0; r < data->recolored_count; ++r)
        total += (uint64_t)data->recolored[r].count * sizeof(R_Vertex);
    if (!total)
        return true;
    if (total > UINT32_MAX)
        return Sys_VideoFail("a recolour larger than a GPU buffer");
    const SDL_GPUTransferBufferCreateInfo info = {.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = (uint32_t)total};
    SDL_GPUTransferBuffer *transfer = SDL_CreateGPUTransferBuffer(device, &info);
    unsigned char *mapped = transfer ? SDL_MapGPUTransferBuffer(device, transfer, false) : NULL;
    SDL_GPUCopyPass *copy = NULL;
    if (mapped) {
        size_t at = 0;
        for (size_t r = 0; r < data->recolored_count; ++r) {
            const size_t size = (size_t)data->recolored[r].count * sizeof(R_Vertex);
            memcpy(mapped + at, data->vertices + data->recolored[r].first, size);
            at += size;
        }
        SDL_UnmapGPUTransferBuffer(device, transfer);
        copy = SDL_BeginGPUCopyPass(buffer);
    }
    if (copy) {
        uint32_t at = 0;
        for (size_t r = 0; r < data->recolored_count; ++r) {
            const uint32_t size = data->recolored[r].count * (uint32_t)sizeof(R_Vertex);
            const SDL_GPUTransferBufferLocation from = {.transfer_buffer = transfer, .offset = at};
            const SDL_GPUBufferRegion to = {
                .buffer = kept->vertices, .offset = data->recolored[r].first * (uint32_t)sizeof(R_Vertex), .size = size};
            SDL_UploadToGPUBuffer(copy, &from, &to, false); /* not cycled: the rest of the buffer stays */
            at += size;
        }
        SDL_EndGPUCopyPass(copy);
        MOTECH_PROFILE_COUNT(MOTECH_PROFILE_VERTEX_BYTES, total);
    }
    if (transfer)
        SDL_ReleaseGPUTransferBuffer(device, transfer);
    return copy ? true : Sys_VideoFail("upload the colours of a static mesh");
}

/**
 * Finds the buffers of a static mesh.
 *
 * @param id The mesh.
 * @return Its buffers, or NULL for one that is not uploaded.
 */
static KeptBuffers *find_kept(uint32_t id) {
    for (size_t i = 0; i < kept_count; ++i)
        if (kept_buffers[i].id == id)
            return &kept_buffers[i];
    return NULL;
}

/**
 * Uploads the colours of a static mesh that changed.
 *
 * @param buffer The command buffer the copy joins.
 * @param data The mesh.
 * @param kept Its buffers.
 * @return True when they hold its colours.
 */
static bool recolour_kept(SDL_GPUCommandBuffer *buffer, const R_WorldData *data, KeptBuffers *kept) {
    if (kept->colors != data->colors && !upload_colours(buffer, data, kept))
        return false;
    kept->colors = data->colors;
    return true;
}

/**
 * Uploads a static mesh, once.
 *
 * @param buffer The command buffer the copy joins.
 * @param data The mesh.
 * @return True when it is on the device.
 */
static bool add_kept(SDL_GPUCommandBuffer *buffer, const R_WorldData *data) {
    if (kept_count == kept_capacity) {
        const size_t next = kept_capacity ? kept_capacity * 2u : 8u;
        KeptBuffers *grown = SDL_realloc(kept_buffers, next * sizeof *grown);
        if (!grown)
            return Sys_VideoFail("allocate the static meshes");
        kept_buffers = grown;
        kept_capacity = next;
    }
    KeptBuffers made = {.id = data->id, .colors = data->colors};
    if (!upload_kept(buffer, data, &made)) {
        release_kept(&made);
        return false;
    }
    kept_buffers[kept_count++] = made;
    return true;
}

/**
 * Brings the kept buffers to the meshes the passes name: releases those of meshes that are gone, uploads new ones once
 * and recoloured ranges when their colours changed.
 *
 * @param buffer The command buffer the copies join.
 * @param passes The passes.
 * @param pass_count Their count.
 * @return True when every kept mesh of the passes is on the device.
 */
static bool sync_kept(SDL_GPUCommandBuffer *buffer, const R_Pass *passes, size_t pass_count) {
    for (size_t i = 0; i < kept_count;) {
        if (R_WorldMeshFind(kept_buffers[i].id)) {
            ++i;
            continue;
        }
        release_kept(&kept_buffers[i]);
        kept_buffers[i] = kept_buffers[--kept_count];
    }
    for (size_t p = 0; p < pass_count; ++p) {
        if (!passes[p].has_mesh || !passes[p].mesh.world_mesh)
            continue;
        const R_WorldData *data = R_WorldMeshFind(passes[p].mesh.world_mesh);
        if (!data)
            return Sys_VideoFail("a pass of a static mesh that is gone");
        KeptBuffers *kept = find_kept(data->id);
        const bool there = kept ? recolour_kept(buffer, data, kept) : add_kept(buffer, data);
        if (!there)
            return false;
    }
    return true;
}

/* The bytes of the frame's lighting arrays. The lists of the draws go behind the lights, in one buffer. */
typedef struct LightingBytes {
    uint64_t normal, light, list, tile;
} LightingBytes;

/**
 * Places the normals of every lit pass back to back, and those of several passes once.
 *
 * @param passes The passes.
 * @param pass_count Their count.
 * @param normal_lo Receives the low 16 bits of each pass's first normal.
 * @param normal_hi Receives the rest.
 * @param total Receives the floats all the normals take.
 * @return False without memory.
 */
static bool place_normals(const R_Pass *passes, size_t pass_count, uint32_t *normal_lo, uint32_t *normal_hi, uint64_t *total) {
    *total = 0;
    if (!Sys_GpuSharesBegin(&array_places, pass_count))
        return false;
    for (size_t p = 0; p < pass_count; ++p) {
        normal_lo[p] = 0;
        normal_hi[p] = 0;
        if (!passes[p].lit || !passes[p].has_mesh || passes[p].mesh.world_mesh)
            continue;
        const uint64_t place =
            Sys_GpuSharePlace(&array_places, passes[p].mesh.normals, (uint64_t)passes[p].mesh.vertex_count * 3u, total);
        normal_lo[p] = (uint32_t)(place & 0xFFFFu);
        normal_hi[p] = (uint32_t)(place >> 16u);
    }
    return true;
}

/**
 * Gives the size a storage buffer needs. A buffer is made even for nothing, so a pass that is not lit still has storage
 * buffers to bind.
 *
 * @param bytes The bytes of its array, at most UINT32_MAX.
 * @return The size.
 */
static uint32_t storage_size(uint64_t bytes) {
    return bytes > 64u ? (uint32_t)bytes : 64u;
}

/**
 * Grows the three lighting buffers to hold their arrays.
 *
 * @param bytes The bytes of the arrays.
 * @return True when all hold them.
 */
static bool grow_lighting(const LightingBytes *bytes) {
    return grow_pair(&normal_buffer, &normal_transfer, &normal_capacity, storage_size(bytes->normal), storage_usage) &&
           grow_pair(&light_buffer, &light_transfer, &light_capacity, storage_size(bytes->light + bytes->list), storage_usage) &&
           grow_pair(&tile_buffer, &tile_transfer, &tile_capacity, storage_size(bytes->tile), storage_usage);
}

/**
 * Copies the normals of every lit pass into their transfer buffer, those of several passes for the first of them.
 *
 * @param passes The passes.
 * @param pass_count Their count.
 * @param normal_lo The low 16 bits of each pass's first normal.
 * @param normal_hi The rest.
 * @return True when copied.
 */
static bool stage_normals(const R_Pass *passes, size_t pass_count, const uint32_t *normal_lo, const uint32_t *normal_hi) {
    unsigned char *mapped = SDL_MapGPUTransferBuffer(device, normal_transfer, true);
    if (!mapped)
        return Sys_VideoFail("map normal upload");
    for (size_t p = 0, at = 0; p < pass_count; ++p) {
        if (!passes[p].lit || !passes[p].has_mesh || passes[p].mesh.world_mesh)
            continue;
        if ((((uint64_t)normal_hi[p] << 16u) | normal_lo[p]) != at)
            continue;
        const size_t floats = passes[p].mesh.vertex_count * 3u;
        memcpy(mapped + at * sizeof(float), passes[p].mesh.normals, floats * sizeof(float));
        at += floats;
    }
    SDL_UnmapGPUTransferBuffer(device, normal_transfer);
    return true;
}

/**
 * Copies one array of the light set into its transfer buffer.
 *
 * @param transfer The transfer buffer.
 * @param source The array.
 * @param bytes Its bytes.
 * @param failure What to report when the buffer does not map.
 * @return True when copied.
 */
static bool stage_rows(SDL_GPUTransferBuffer *transfer, const void *source, size_t bytes, const char *failure) {
    unsigned char *mapped = SDL_MapGPUTransferBuffer(device, transfer, true);
    if (!mapped)
        return Sys_VideoFail(failure);
    memcpy(mapped, source, bytes);
    SDL_UnmapGPUTransferBuffer(device, transfer);
    return true;
}

/**
 * Copies the lights of the set and the lists of the draws behind them into the transfer buffer of the lights.
 *
 * @param set The light set.
 * @param bytes The bytes of the arrays.
 * @return True when copied.
 */
static bool stage_lights(const R_LightSet *set, const LightingBytes *bytes) {
    size_t rows = 0;
    const float *lists = Sys_GpuPlansRows(&batch_plans, &rows);
    unsigned char *mapped = SDL_MapGPUTransferBuffer(device, light_transfer, true);
    if (!mapped)
        return Sys_VideoFail("map light upload");
    memcpy(mapped, set->lights, (size_t)bytes->light);
    if (lists)
        memcpy(mapped + bytes->light, lists, (size_t)bytes->list);
    SDL_UnmapGPUTransferBuffer(device, light_transfer);
    return true;
}

/**
 * Copies every lighting array that has bytes into its transfer buffer.
 *
 * @param passes The passes.
 * @param pass_count Their count.
 * @param set The light set of the lit passes, or NULL.
 * @param bytes The bytes of the arrays.
 * @param normal_lo The low 16 bits of each pass's first normal.
 * @param normal_hi The rest.
 * @return True when copied.
 */
static bool stage_lighting(const R_Pass *passes, size_t pass_count, const R_LightSet *set, const LightingBytes *bytes,
                           const uint32_t *normal_lo, const uint32_t *normal_hi) {
    if (bytes->normal && !stage_normals(passes, pass_count, normal_lo, normal_hi))
        return false;
    if (bytes->light && !stage_lights(set, bytes))
        return false;
    if (bytes->tile && !stage_rows(tile_transfer, set->tiles, (size_t)bytes->tile, "map shadow tile upload"))
        return false;
    return true;
}

/**
 * Records the upload of one lighting array, when it has bytes.
 *
 * @param copy The copy pass.
 * @param source The transfer buffer.
 * @param target The GPU buffer.
 * @param bytes The bytes of the array.
 */
static void record_upload(SDL_GPUCopyPass *copy, SDL_GPUTransferBuffer *source, SDL_GPUBuffer *target,
                          uint64_t bytes) {
    if (!bytes)
        return;
    const SDL_GPUTransferBufferLocation from = {.transfer_buffer = source};
    const SDL_GPUBufferRegion to = {.buffer = target, .size = (uint32_t)bytes};
    SDL_UploadToGPUBuffer(copy, &from, &to, true);
}

/**
 * Uploads the frame's lighting: the normals of every lit pass back to back, and the one light set the lit passes share, with
 * the lists of the planned draws behind its lights.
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
    if (!Sys_GpuFrameLights(passes, pass_count, &set))
        return Sys_VideoFail("the lit passes of one frame must share one light set");
    uint64_t normal_floats = 0;
    if (!place_normals(passes, pass_count, normal_lo, normal_hi, &normal_floats))
        return Sys_VideoFail("allocate the places of the normals");
    size_t list_rows = 0;
    (void)Sys_GpuPlansRows(&batch_plans, &list_rows);
    const LightingBytes bytes = {.normal = normal_floats * sizeof(float),
                                 .light = (uint64_t)Sys_GpuLightRows(set) * sizeof(MoTechLightRow),
                                 .list = (uint64_t)list_rows * 4u * sizeof(float),
                                 .tile = set ? (uint64_t)set->tile_count * sizeof(MoTechShadowTile) : 0};
    if (bytes.normal > UINT32_MAX || bytes.light + bytes.list > UINT32_MAX || bytes.tile > UINT32_MAX)
        return Sys_VideoFail("lighting upload larger than a GPU buffer");
    if (!grow_lighting(&bytes))
        return false;
    if (!bytes.normal && !bytes.light && !bytes.tile)
        return true;
    if (!stage_lighting(passes, pass_count, set, &bytes, normal_lo, normal_hi))
        return false;
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(buffer);
    if (!copy)
        return Sys_VideoFail("begin lighting upload pass");
    record_upload(copy, normal_transfer, normal_buffer, bytes.normal);
    record_upload(copy, light_transfer, light_buffer, bytes.light + bytes.list);
    record_upload(copy, tile_transfer, tile_buffer, bytes.tile);
    SDL_EndGPUCopyPass(copy);
    return true;
}

/**
 * Gives a texture of the set.
 *
 * @param index Its index, R_TEXTURE_NONE for the white image.
 * @return The texture.
 */
static SDL_GPUTexture *texture_of(uint32_t index) {
    return index == R_TEXTURE_NONE ? default_white : resources.textures[index];
}

/* The images a batch binds, their samplers and the light set whose images stand beside them. All pointers, so two are equal
 * when their memory is. */
typedef struct BatchImages {
    SDL_GPUTexture *texture, *next, *normal, *next_normal, *scene_depth;
    SDL_GPUSampler *sampler, *relief;
    const R_LightSet *lights;
} BatchImages;

/**
 * Finds the images of a batch. A surface without a normal map, a fade or a soft end gets the white image, which its shader never
 * reads.
 *
 * @param pass The pass.
 * @param plan Plan of the batch.
 * @param set Light set of the pass, or NULL when it is not lit.
 * @param target The targets it draws into.
 * @return The images.
 */
static BatchImages batch_images(const R_Pass *pass, const Sys_GpuBatchPlan *plan, const R_LightSet *set,
                                const GpuTargets *target) {
    const R_MaterialImages *shown = &plan->images;
    const R_SamplerState *wrap = &plan->state.sampler;
    const bool fades = shown->share > 0.0f;
    const bool mapped = set && shown->normal_map != 0;
    BatchImages images = {.texture = pass->composite ? world.color : texture_of(shown->texture),
                          .next = default_white,
                          .normal = default_white,
                          .next_normal = default_white,
                          .scene_depth = default_white,
                          .sampler = samplers[wrap->wrap_u][wrap->wrap_v][plan->shown_filter],
                          /* Smooth under every texture filter, or the light would jump at the edge of a texel. */
                          .relief = samplers[wrap->wrap_u][wrap->wrap_v][R_FILTER_LINEAR],
                          .lights = set};
    if (plan->state.soft > 0.0f)
        images.scene_depth = target->scene_depth;
    if (fades)
        images.next = texture_of(shown->next_texture);
    if (mapped)
        images.normal = texture_of(shown->normal_map - 1u);
    if (mapped && fades)
        images.next_normal = texture_of(shown->next_normal - 1u);
    return images;
}

/**
 * Binds the images of a batch and those of its light set.
 *
 * @param pass The render pass.
 * @param images The images.
 */
static void bind_images(SDL_GPURenderPass *pass, const BatchImages *images) {
    const R_LightSet *set = images->lights;
    /* A frame with no shadow reads white, which is the depth of nothing in the way. */
    SDL_GPUTexture *shadow = set && set->tile_count ? shadow_atlas : default_white;
    const bool baked = set && set->linear;
    SDL_GPUTexture *bake_light = baked ? texture_of(set->bake_light) : default_white;
    SDL_GPUTexture *bake_visibility = baked ? texture_of(set->bake_visibility) : default_white;
    SDL_GPUSampler *smooth = samplers[R_WRAP_CLAMP][R_WRAP_CLAMP][R_FILTER_LINEAR];
    SDL_GPUSampler *exact = samplers[R_WRAP_CLAMP][R_WRAP_CLAMP][R_FILTER_NEAREST];
    const SDL_GPUTextureSamplerBinding bindings[MESH_IMAGES] = {
        {.texture = images->texture, .sampler = images->sampler},
        {.texture = shadow, .sampler = exact},
        {.texture = bake_light, .sampler = smooth},
        {.texture = bake_visibility, .sampler = smooth},
        {.texture = images->normal, .sampler = images->relief},
        {.texture = images->next, .sampler = images->sampler},
        {.texture = images->next_normal, .sampler = images->relief},
        {.texture = images->scene_depth, .sampler = exact}};
    SDL_BindGPUFragmentSamplers(pass, 0, bindings, MESH_IMAGES);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_TEXTURE_BINDS, MESH_IMAGES);
}

/* What a depth pass has bound: a batch that repeats it pushes and binds nothing. */
typedef struct DepthBound {
    SDL_GPUGraphicsPipeline *pipeline; /* NULL before the first batch */
    float cut[4]; /* the block of shadow.frag: the least alpha that casts, nothing, then the scale of the image */
    SDL_GPUTexture *texture; /* NULL before the first batch that leaves texels out */
    SDL_GPUSampler *sampler;
} DepthBound;

/* Where the arrays of each pass start in the buffers of the frame, in bytes. */
typedef struct PassPlaces {
    const uint32_t *vertices, *indices;
} PassPlaces;

/**
 * Pushes the cutoff and binds the image of a batch in a depth pass where they differ from those of the batch before.
 *
 * @param buffer The command buffer of the pass.
 * @param pass The render pass.
 * @param body The pass that holds the batch.
 * @param batch A batch of its mesh.
 * @param clock_passed Of the list, by which animated images move.
 * @param bound What is bound. Receives what is bound after it.
 */
static void bind_cut(SDL_GPUCommandBuffer *buffer, SDL_GPURenderPass *pass, const R_Pass *body, const R_Batch *batch,
                        float clock_passed, DepthBound *bound) {
    const R_DrawState state = Sys_GpuBatchState(body, batch);
    const DepthBound wanted = {
        .pipeline = bound->pipeline,
        .cut = {Sys_GpuCastCutoff(&state), 0.0f, Sys_GpuTileScale(state.tile_shift_s), Sys_GpuTileScale(state.tile_shift_t)},
        .texture = texture_of(R_MaterialCaster(&body->mesh.materials[batch->material_index], clock_passed)),
        .sampler = samplers[state.sampler.wrap_u][state.sampler.wrap_v][R_FILTER_NEAREST]};
    const bool first = !bound->texture;
    const bool scaled = wanted.cut[2] != bound->cut[2] || wanted.cut[3] != bound->cut[3];
    if (first || scaled || wanted.cut[0] != bound->cut[0]) {
        SDL_PushGPUFragmentUniformData(buffer, 0, wanted.cut, sizeof(wanted.cut));
        MOTECH_PROFILE_COUNT(MOTECH_PROFILE_UNIFORM_BYTES, sizeof(wanted.cut));
    }
    if (first || wanted.texture != bound->texture || wanted.sampler != bound->sampler) {
        const SDL_GPUTextureSamplerBinding binding = {.texture = wanted.texture, .sampler = wanted.sampler};
        SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
        MOTECH_PROFILE_COUNT(MOTECH_PROFILE_TEXTURE_BINDS, 1);
    }
    *bound = wanted;
}

/**
 * Makes a depth texture that a shader can read.
 *
 * @param width Its width in pixels.
 * @param height Its height in pixels.
 * @return The texture, or NULL when the device refused it.
 */
static SDL_GPUTexture *make_readable_depth(uint32_t width, uint32_t height) {
    const SDL_GPUTextureCreateInfo info = {.type = SDL_GPU_TEXTURETYPE_2D,
                                           .format = readable_depth_format,
                                           .usage = depth_usage | sampled_usage,
                                           .width = width,
                                           .height = height,
                                           .layer_count_or_depth = 1,
                                           .num_levels = 1,
                                           .sample_count = SDL_GPU_SAMPLECOUNT_1};
    return SDL_CreateGPUTexture(device, &info);
}

/**
 * Begins a pass that clears a depth texture and draws depth alone into it.
 *
 * @param buffer The command buffer the pass joins.
 * @param texture The texture.
 * @return The pass, or NULL.
 */
static SDL_GPURenderPass *begin_depth_pass(SDL_GPUCommandBuffer *buffer, SDL_GPUTexture *texture) {
    const SDL_GPUDepthStencilTargetInfo depth = {.texture = texture,
                                                 .clear_depth = 1.0f,
                                                 .load_op = SDL_GPU_LOADOP_CLEAR,
                                                 .store_op = SDL_GPU_STOREOP_STORE,
                                                 .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
                                                 .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE};
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_PASSES, 1);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_CLEARS, 1);
    return SDL_BeginGPURenderPass(buffer, NULL, 0, &depth);
}

/**
 * Binds the vertices and indices of a pass.
 *
 * @param pass The render pass.
 * @param vertex_offset Byte offset of the vertices in the vertex buffer.
 * @param index_offset Byte offset of the indices in the index buffer.
 */
static void bind_mesh(SDL_GPURenderPass *pass, uint32_t vertex_offset, uint32_t index_offset) {
    const SDL_GPUBufferBinding vertices = {.buffer = vertex_buffer, .offset = vertex_offset};
    const SDL_GPUBufferBinding indices = {.buffer = index_buffer, .offset = index_offset};
    SDL_BindGPUVertexBuffers(pass, 0, &vertices, 1);
    SDL_BindGPUIndexBuffer(pass, &indices, SDL_GPU_INDEXELEMENTSIZE_32BIT);
}

/**
 * Binds the buffers of a kept mesh, which sync_kept uploaded.
 *
 * @param pass The render pass.
 * @param id The mesh.
 */
static void bind_kept(SDL_GPURenderPass *pass, uint32_t id) {
    const KeptBuffers *kept = kept_of(id);
    const SDL_GPUBufferBinding vertices = {.buffer = kept->vertices};
    const SDL_GPUBufferBinding indices = {.buffer = kept->indices};
    SDL_BindGPUVertexBuffers(pass, 0, &vertices, 1);
    SDL_BindGPUIndexBuffer(pass, &indices, SDL_GPU_INDEXELEMENTSIZE_32BIT);
}

/**
 * Makes the shadow atlas of a size, unless it has that size already.
 *
 * @param side Its edge in pixels.
 * @return True when the atlas stands.
 */
static bool make_atlas(uint32_t side) {
    if (shadow_side == side)
        return true;
    SDL_GPUTexture *made = make_readable_depth(side, side);
    if (!made)
        return Sys_VideoFail("create the shadow atlas");
    if (shadow_atlas)
        SDL_ReleaseGPUTexture(device, shadow_atlas);
    shadow_atlas = made;
    shadow_side = side;
    return true;
}

/**
 * Draws the depth of one batch, but for the texels that its surface leaves out. The buffers of the frame are bound at their
 * start, or those of the kept mesh of the pass.
 *
 * @param buffer The command buffer of the pass.
 * @param pass The render pass.
 * @param passes The passes.
 * @param at The one that holds the batch.
 * @param batch The batch.
 * @param places Where the arrays of each pass start.
 * @param clock_passed Of the list, by which animated images move.
 * @param cull Which sides of a face draw, an R_CULL_ value.
 * @param bound What is bound, updated.
 */
static void draw_batch_depth(SDL_GPUCommandBuffer *buffer, SDL_GPURenderPass *pass, const R_Pass *passes, size_t at,
                             const R_Batch *batch, PassPlaces places, float clock_passed, uint32_t cull, DepthBound *bound) {
    const R_DrawState state = Sys_GpuBatchState(&passes[at], batch);
    const bool solid = !(Sys_GpuCastCutoff(&state) > 0.0f);
    SDL_GPUGraphicsPipeline *const wanted = depth_pipelines[solid ? DEPTH_SOLID : DEPTH_CUTOUT][cull];
    if (wanted != bound->pipeline)
        SDL_BindGPUGraphicsPipeline(pass, wanted);
    bound->pipeline = wanted;
    const bool kept = passes[at].mesh.world_mesh != 0;
    const uint32_t first_index = kept ? passes[at].mesh.first_index : places.indices[at] / (uint32_t)sizeof(uint32_t);
    const int32_t first_vertex = kept ? 0 : (int32_t)(places.vertices[at] / (uint32_t)sizeof(R_Vertex));
    if (!solid)
        bind_cut(buffer, pass, &passes[at], batch, clock_passed, bound);
    SDL_DrawGPUIndexedPrimitives(pass, batch->index_count, 1, first_index + batch->first_index, first_vertex, 0);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_DRAWS, 1);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_INDICES, batch->index_count);
}

/**
 * Draws the solid surfaces of the scene, depth alone, into the texture that the soft draws of the same passes read.
 *
 * @param buffer The command buffer the pass joins.
 * @param passes The passes, whose vertices and indices are uploaded.
 * @param from The pass that clears the depth.
 * @param end The end of the passes to draw (Sys_GpuSceneEnd).
 * @param set The targets of the passes.
 * @param places Where the arrays of each pass start.
 * @param clock_passed Of the list, by which animated images move.
 * @return True when drawn, or when no pass draws soft.
 */
static bool draw_scene_depth(SDL_GPUCommandBuffer *buffer, const R_Pass *passes, size_t from, size_t end, GpuTargets *set,
                             PassPlaces places, float clock_passed) {
    if (end == from)
        return true;
    if (!set->scene_depth)
        set->scene_depth = make_readable_depth(set->width, set->height);
    if (!set->scene_depth)
        return Sys_VideoFail("create the scene depth");
    SDL_GPURenderPass *pass = begin_depth_pass(buffer, set->scene_depth);
    if (!pass)
        return Sys_VideoFail("begin the scene depth pass");
    DepthBound bound = {0};
    uint32_t held = UINT32_MAX; /* the kept mesh that is bound, 0 for the buffers of the frame */
    for (size_t p = from; p < end; ++p) {
        const R_Pass *body = &passes[p];
        if (!Sys_GpuPassInScene(body))
            continue;
        if (body->mesh.world_mesh != held) {
            held = body->mesh.world_mesh;
            if (held)
                bind_kept(pass, held);
            else
                bind_mesh(pass, 0, 0);
        }
        R_PassTarget plan;
        R_ResolvePassTarget(body, p, set->width, set->height, &plan);
        const SDL_GPUViewport viewport = {.x = plan.viewport_x, .y = plan.viewport_y, .w = plan.viewport_w, .h = plan.viewport_h,
                                          .min_depth = plan.min_depth, .max_depth = plan.max_depth};
        const SDL_Rect scissor = {.x = plan.scissor_x, .y = plan.scissor_y, .w = (int)plan.scissor_w, .h = (int)plan.scissor_h};
        SDL_SetGPUViewport(pass, &viewport);
        SDL_SetGPUScissor(pass, &scissor);
        SDL_PushGPUVertexUniformData(buffer, 0, body->projection.matrix, sizeof(body->projection.matrix));
        for (size_t i = 0; i < body->mesh.batch_count; ++i) {
            const R_Batch *batch = &body->mesh.batches[i];
            const R_DrawState state = Sys_GpuBatchState(body, batch);
            if (!Sys_GpuBatchSolid(&state))
                continue;
            draw_batch_depth(buffer, pass, passes, p, batch, places, clock_passed, state.cull_mode, &bound);
        }
    }
    SDL_EndGPURenderPass(pass);
    return true;
}

/**
 * Draws the bodies of the frame into the shadow atlas, each tile as its light sees its body.
 *
 * @param buffer The command buffer the pass joins.
 * @param passes The passes, whose vertices and indices are uploaded.
 * @param pass_count Their count.
 * @param places Where the arrays of each pass start.
 * @param casters Room for one number a pass.
 * @param clock_passed Of the list, by which animated images move.
 * @return True when drawn, or when the frame has no tile.
 */
static bool draw_shadows(SDL_GPUCommandBuffer *buffer, const R_Pass *passes, size_t pass_count, PassPlaces places,
                         uint32_t *casters, float clock_passed) {
    const R_LightSet *set = NULL;
    if (!Sys_GpuFrameLights(passes, pass_count, &set) || !set || set->tile_count == 0)
        return true;
    if (!make_atlas(set->atlas_side))
        return false;
    SDL_GPURenderPass *pass = begin_depth_pass(buffer, shadow_atlas);
    if (!pass)
        return Sys_VideoFail("begin the shadow pass");
    /* The bodies of the frame lie in the same two buffers, and each draw names its place in them. */
    uint32_t held = UINT32_MAX; /* the kept mesh that is bound, 0 for the buffers of the frame */
    const size_t caster_count = Sys_GpuCasters(passes, pass_count, casters);
    DepthBound bound = {0};
    for (size_t t = 0; t < set->tile_count; ++t) {
        const MoTechShadowTile *tile = &set->tiles[t];
        const float side = (float)set->atlas_side;
        const SDL_GPUViewport viewport = {.x = tile->offset[0] * side,
                                          .y = tile->offset[1] * side,
                                          .w = tile->scale * side,
                                          .h = tile->scale * side,
                                          .min_depth = 0.0f,
                                          .max_depth = 1.0f};
        const SDL_Rect scissor = {(int)viewport.x, (int)viewport.y, (int)viewport.w, (int)viewport.h};
        SDL_SetGPUViewport(pass, &viewport);
        SDL_SetGPUScissor(pass, &scissor);
        for (size_t c = 0; c < caster_count; ++c) {
            const uint32_t p = casters[c];
            const R_Pass *body = &passes[p];
            if (body->shadow_caster != (uint32_t)tile->caster)
                continue;
            if (body->mesh.world_mesh != held) {
                held = body->mesh.world_mesh;
                if (held)
                    bind_kept(pass, held);
                else
                    bind_mesh(pass, 0, 0);
            }
            float to_clip[16];
            R_MatrixMultiply(to_clip, tile->world_to_clip, body->model);
            SDL_PushGPUVertexUniformData(buffer, 0, to_clip, sizeof(to_clip));
            for (size_t i = 0; i < body->mesh.batch_count; ++i)
                /* Both sides of a face cast, so a thin or open part leaves no hole. */
                draw_batch_depth(buffer, pass, passes, p, &body->mesh.batches[i], places, clock_passed, R_CULL_NONE, &bound);
        }
    }
    SDL_EndGPURenderPass(pass);
    return true;
}

/**
 * Gives the pipeline of a program in the state of a batch, built and run with the batch's sampler.
 *
 * @param program The SysSdlProgram.
 * @param plan The plan of the batch.
 * @return The pipeline, or NULL when the device refused it.
 */
static SDL_GPUGraphicsPipeline *planned_pipeline(uint32_t program, const Sys_GpuBatchPlan *plan) {
    return get_pipeline(program, plan->state.depth_test, plan->state.depth_write, plan->state.cull_mode, plan->state.blend_mode,
                        sys_sampler_slot(plan->state.sampler.wrap_u, plan->state.sampler.wrap_v, plan->sampler_filter));
}

/**
 * Gives the pipeline of a batch. A lit state of the prewarm has no level and so no wall in it. Where walls draw in that state,
 * it builds their pipelines too, or the first picture of a match would wait for them.
 *
 * @param pass The pass, which has a mesh.
 * @param plan The plan of a batch of its mesh.
 * @return The pipeline, or NULL when the device refused one.
 */
static SDL_GPUGraphicsPipeline *batch_pipeline(const R_Pass *pass, const Sys_GpuBatchPlan *plan) {
    const R_LightSet *light_set = pass->lit ? pass->lights : NULL;
    const bool warms_walls = light_set && Sys_VideoPrewarming() && Sys_SdlWallState(&plan->state);
    for (uint32_t solid = 0; warms_walls && solid < 2; ++solid)
        if (!planned_pipeline(Sys_SdlWallProgram(Sys_GpuBodyOf(plan, light_set), solid != 0), plan))
            return NULL;
    const size_t near_rows = light_set ? Sys_GpuNearRows(&batch_plans, light_set, plan) : 0;
    return planned_pipeline(Sys_SdlProgramOf(plan, light_set, near_rows), plan);
}

/**
 * Grows the pipelines to hold one for each batch of a picture.
 *
 * @param wanted The batches.
 * @return True when there is room.
 */
static bool reserve_batch_pipelines(size_t wanted) {
    if (wanted <= batch_pipeline_capacity)
        return true;
    const size_t next = wanted + wanted / 2u;
    if (next > SIZE_MAX / sizeof *batch_pipelines)
        return Sys_VideoFail("more batches than memory can number");
    SDL_GPUGraphicsPipeline **grown = SDL_realloc((void *)batch_pipelines, next * sizeof *grown);
    if (!grown)
        return Sys_VideoFail("allocate the pipelines of the batches");
    batch_pipelines = grown;
    batch_pipeline_capacity = next;
    return true;
}

/**
 * Plans every batch of a frame, and builds and runs every pipeline it draws with, before its command buffer is acquired: a
 * first run is a submit of its own and never sits inside a frame being recorded.
 *
 * @param passes The passes.
 * @param pass_count Their count.
 * @param picture What the picture gives each batch.
 * @return True when every batch is planned and its pipeline is ready.
 */
static bool plan_batches(const R_Pass *passes, size_t pass_count, const Sys_GpuPicture *picture) {
    const R_LightSet *set = NULL;
    if (!Sys_GpuFrameLights(passes, pass_count, &set))
        return Sys_VideoFail("the lit passes of one frame must share one light set");
    if (!Sys_GpuPlansMake(&batch_plans, passes, pass_count, set, picture))
        return Sys_VideoFail("plan the draws of the frame");
    if (!reserve_batch_pipelines(batch_plans.count))
        return false;
    size_t draw = 0;
    for (size_t p = 0; p < pass_count; ++p) {
        const size_t batches = passes[p].has_mesh ? passes[p].mesh.batch_count : 0;
        for (size_t i = 0; i < batches; ++i, ++draw) {
            batch_pipelines[draw] = batch_pipeline(&passes[p], &batch_plans.plans[draw]);
            if (!batch_pipelines[draw])
                return false;
        }
    }
    return true;
}

/**
 * Tells whether two viewports are the same.
 *
 * @param a A viewport.
 * @param b Another one.
 * @return True when they are.
 */
static bool same_viewport(const SDL_GPUViewport *a, const SDL_GPUViewport *b) {
    const bool placed = a->x == b->x && a->y == b->y;
    const bool sized = a->w == b->w && a->h == b->h;
    const bool ranged = a->min_depth == b->min_depth && a->max_depth == b->max_depth;
    return placed && sized && ranged;
}

/**
 * Tells whether two scissors are the same.
 *
 * @param a A scissor.
 * @param b Another one.
 * @return True when they are.
 */
static bool same_scissor(const SDL_Rect *a, const SDL_Rect *b) {
    const bool placed = a->x == b->x && a->y == b->y;
    const bool sized = a->w == b->w && a->h == b->h;
    return placed && sized;
}

/* What every list pass of one frame reads. */
typedef struct FramePlan {
    const R_CommandList *commands;
    const R_Pass *passes;
    size_t pass_count;
    size_t composite_at; /* the pass count when the frame has no world size */
    const Sys_GpuPicture *picture;
    uint32_t *vertex_offsets, *index_offsets, *normal_lo, *normal_hi, *casters;
    uint32_t *order, *first_draws; /* the pass to draw at each place, and the number of the first batch of each pass */
    uint32_t *waits;               /* room for the order */
} FramePlan;

/* What the passes of one frame have open and bound, so a repeat sets nothing. */
typedef struct PassEncoder {
    SDL_GPUCommandBuffer *buffer;
    SDL_GPURenderPass *pass; /* NULL before the first list pass */
    size_t group_end;        /* the list pass that opens the next render pass */
    size_t next_draw;        /* the number of the batch that is drawn next */
    SDL_GPUGraphicsPipeline *bound_pipeline;
    BatchImages bound_images;
    float bound_uniforms[SYS_MATERIAL_FLOATS];
    bool have_uniforms;
    uint32_t near_row, near_count; /* the list whose lights the block of the walls holds, without one a count of 0 */
    /* The pass state set last: a list pass that repeats it sets nothing. */
    SDL_GPUViewport set_viewport;
    SDL_Rect set_scissor;
    uint32_t set_camera[40]; /* the bits of the camera block, so a repeat is told exactly */
    bool have_viewport, have_scissor, have_camera, have_storage;
    SDL_GPUBuffer *bound_normals;
    SysVideoFrame *counts;
} PassEncoder;

/* One list pass as it is drawn. */
typedef struct ListPass {
    const R_Pass *desc;
    const R_LightSet *lights; /* NULL when it is not lit */
    GpuTargets *set;
    R_PassTarget target;
} ListPass;

/**
 * Opens the render pass that serves the list passes from one that opens a group up to the next.
 *
 * @param encoder The encoder, with no render pass open.
 * @param list The list pass that opens the group.
 * @param set_end The end of the passes of its set of targets.
 * @return True when the render pass is open.
 */
static bool start_render_pass(PassEncoder *encoder, const ListPass *list, size_t set_end) {
    const GpuTargets *set = list->set;
    const R_PassTarget *plan = &list->target;
    const bool goes_on = encoder->group_end < set_end;
    /* With MSAA the passes draw into the multisampled texture and resolve into full.color. A later pass loads
     * the multisampled samples back, so every pass but the last stores them as well as resolving. */
    const bool multisampled = set->msaa != NULL;
    SDL_GPUStoreOp color_store = SDL_GPU_STOREOP_STORE;
    if (multisampled)
        color_store = goes_on ? SDL_GPU_STOREOP_RESOLVE_AND_STORE : SDL_GPU_STOREOP_RESOLVE;
    const SDL_GPULoadOp color_load = plan->clear_color ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
    const SDL_GPULoadOp depth_load = plan->clear_depth ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
    SDL_GPUTexture *color_texture = multisampled ? set->msaa : set->color;
    const SDL_GPUColorTargetInfo color = {
        .texture = color_texture,
        .resolve_texture = multisampled ? set->color : NULL,
        .clear_color = {.r = plan->color[0] * sys_brightness,
                        .g = plan->color[1] * sys_brightness,
                        .b = plan->color[2] * sys_brightness,
                        .a = plan->color[3]},
        .load_op = color_load,
        .store_op = color_store};
    const SDL_GPUDepthStencilTargetInfo depth = {
        .texture = set->depth,
        .clear_depth = list->desc->clear_depth,
        .load_op = depth_load,
        .store_op = goes_on ? SDL_GPU_STOREOP_STORE : SDL_GPU_STOREOP_DONT_CARE,
        .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
        .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE};
    encoder->pass = SDL_BeginGPURenderPass(encoder->buffer, &color, 1, &depth);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_PASSES, 1);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_CLEARS, plan->clear_color + plan->clear_depth);
    return encoder->pass != NULL;
}

/**
 * Ends the open render pass, draws the scene depth when the list pass clears depth, and opens the next render pass.
 *
 * @param encoder The encoder.
 * @param frame The frame.
 * @param p The list pass that opens the group.
 * @param list That pass.
 * @return NULL, or the stage that failed.
 */
static const char *begin_group(PassEncoder *encoder, const FramePlan *frame, size_t p, const ListPass *list) {
    /* The passes of one set of targets: the world's end at the composite pass. */
    const size_t set_end = list->set == &world ? frame->composite_at : frame->pass_count;
    if (encoder->pass) {
        SDL_EndGPURenderPass(encoder->pass);
        encoder->pass = NULL;
    }
    encoder->group_end = p + 1;
    while (encoder->group_end < set_end &&
           (frame->passes[encoder->group_end].clear_flags & (uint32_t)R_CLEAR_ALL) == 0)
        ++encoder->group_end;
    encoder->bound_pipeline = NULL;
    encoder->bound_images = (BatchImages){0};
    encoder->have_uniforms = false;
    encoder->have_viewport = encoder->have_scissor = encoder->have_storage = false;
    const PassPlaces places = {.vertices = frame->vertex_offsets, .indices = frame->index_offsets};
    if (list->target.clear_depth &&
        !draw_scene_depth(encoder->buffer, frame->passes, p, Sys_GpuSceneEnd(frame->passes, p, set_end), list->set,
                          places, frame->commands->clock_passed))
        return "draw the scene depth";
    encoder->have_camera = false; /* the scene depth has a vertex block of its own */
    return start_render_pass(encoder, list, set_end) ? NULL : "begin GPU render pass";
}

/**
 * Sets the viewport and the scissor of a list pass where they differ from those set last.
 *
 * @param encoder The encoder, with a render pass open.
 * @param plan Where the list pass draws.
 */
static void apply_view(PassEncoder *encoder, const R_PassTarget *plan) {
    const SDL_GPUViewport vp = {.x = plan->viewport_x,
                                .y = plan->viewport_y,
                                .w = plan->viewport_w,
                                .h = plan->viewport_h,
                                .min_depth = plan->min_depth,
                                .max_depth = plan->max_depth};
    if (!encoder->have_viewport || !same_viewport(&vp, &encoder->set_viewport)) {
        SDL_SetGPUViewport(encoder->pass, &vp);
        encoder->set_viewport = vp;
        encoder->have_viewport = true;
        ++encoder->counts->state_sets;
    }
    const SDL_Rect sc = {
        .x = plan->scissor_x, .y = plan->scissor_y, .w = (int)plan->scissor_w, .h = (int)plan->scissor_h};
    if (!encoder->have_scissor || !same_scissor(&sc, &encoder->set_scissor)) {
        SDL_SetGPUScissor(encoder->pass, &sc);
        encoder->set_scissor = sc;
        encoder->have_scissor = true;
        ++encoder->counts->state_sets;
    }
}

/**
 * Pushes the camera block of a list pass and binds the storage buffers, where they are not in place already.
 *
 * @param encoder The encoder, with a render pass open.
 * @param frame The frame.
 * @param p The list pass.
 * @param list That pass.
 */
static void apply_camera(PassEncoder *encoder, const FramePlan *frame, size_t p, const ListPass *list) {
    float camera_uniforms[SYS_CAMERA_FLOATS];
    Sys_GpuCameraUniforms(camera_uniforms, list->desc, list->lights);
    camera_uniforms[37] = (float)frame->normal_lo[p];
    camera_uniforms[38] = (float)frame->normal_hi[p];
    /* Pushed uniforms stay with the command buffer, so a new render pass keeps them. Bindings do not. */
    uint32_t camera_bits[SYS_CAMERA_FLOATS];
    _Static_assert(sizeof(camera_bits) == sizeof(camera_uniforms), "one word for each camera float");
    memcpy(camera_bits, camera_uniforms, sizeof(camera_bits));
    if (!encoder->have_camera || memcmp(encoder->set_camera, camera_bits, sizeof(camera_bits)) != 0) {
        SDL_PushGPUVertexUniformData(encoder->buffer, 0, camera_uniforms, sizeof(camera_uniforms));
        MOTECH_PROFILE_COUNT(MOTECH_PROFILE_UNIFORM_BYTES, sizeof(camera_uniforms));
        memcpy(encoder->set_camera, camera_bits, sizeof(camera_bits));
        encoder->have_camera = true;
        ++encoder->counts->uniform_pushes;
    }
    const uint32_t id = list->desc->has_mesh ? list->desc->mesh.world_mesh : 0;
    SDL_GPUBuffer *const normals = id ? kept_of(id)->normals : normal_buffer;
    if (!encoder->have_storage || encoder->bound_normals != normals) {
        SDL_BindGPUVertexStorageBuffers(encoder->pass, 0, &normals, 1);
        encoder->bound_normals = normals;
    }
    if (!encoder->have_storage) {
        SDL_GPUBuffer *const light_bindings[2] = {light_buffer, tile_buffer};
        SDL_BindGPUFragmentStorageBuffers(encoder->pass, 0, light_bindings, 2);
        encoder->have_storage = true;
        ++encoder->counts->state_sets;
    }
}

/**
 * Pushes the lights of a wall for its program, when the block does not hold them already. Equal lists of a picture lie in one
 * place, so the row and the count name what the block holds.
 *
 * @param encoder The encoder.
 * @param set The light set of the draw, or NULL.
 * @param plan The plan of the draw.
 */
static void push_near(PassEncoder *encoder, const R_LightSet *set, const Sys_GpuBatchPlan *plan) {
    if (!set || plan->role != SYS_ROLE_WALL)
        return;
    if (encoder->near_row == plan->reaching_row && encoder->near_count == plan->reaching_count)
        return;
    const size_t rows = Sys_GpuNearRows(&batch_plans, set, plan);
    if (rows > SYS_GPU_NEAR_ROWS)
        return; /* it draws with the lit body */
    float block[SYS_GPU_NEAR_FLOATS];
    Sys_GpuNearFill(block, &batch_plans, set, plan);
    const uint32_t bytes = (uint32_t)(rows * SYS_GPU_ROW_FLOATS * sizeof *block);
    SDL_PushGPUFragmentUniformData(encoder->buffer, 1, block, bytes);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_UNIFORM_BYTES, bytes);
    ++encoder->counts->uniform_pushes;
    encoder->near_row = plan->reaching_row;
    encoder->near_count = plan->reaching_count;
}

/**
 * Draws one batch of a list pass, binding only what differs from the batch before.
 *
 * @param encoder The encoder, with a render pass open and the mesh bound.
 * @param frame The frame.
 * @param list The list pass.
 * @param batch A batch of its mesh, the one after that of the call before.
 */
static void draw_batch(PassEncoder *encoder, const FramePlan *frame, const ListPass *list, const R_Batch *batch) {
    const size_t draw = encoder->next_draw++;
    const Sys_GpuBatchPlan *plan = &batch_plans.plans[draw];
    SDL_GPUGraphicsPipeline *const pipeline = batch_pipelines[draw];
    float uniforms[SYS_MATERIAL_FLOATS];
    Sys_GpuMaterialUniforms(uniforms, list->desc, batch, plan, list->lights, frame->picture);
    /* A batch that repeats the last one's uniforms, pipeline, texture and sampler pushes and binds nothing,
     * so a run of draws of one material costs the draw call alone. */
    if (!encoder->have_uniforms || memcmp((const unsigned char *)encoder->bound_uniforms,
                                          (const unsigned char *)uniforms, sizeof(uniforms)) != 0) {
        SDL_PushGPUFragmentUniformData(encoder->buffer, 0, uniforms, sizeof(uniforms));
        MOTECH_PROFILE_COUNT(MOTECH_PROFILE_UNIFORM_BYTES, sizeof(uniforms));
        ++encoder->counts->uniform_pushes;
        memcpy(encoder->bound_uniforms, uniforms, sizeof(uniforms));
        encoder->have_uniforms = true;
    }
    push_near(encoder, list->lights, plan);
    const bool pipeline_changed = pipeline != encoder->bound_pipeline;
    if (pipeline_changed) {
        SDL_BindGPUGraphicsPipeline(encoder->pass, pipeline);
        MOTECH_PROFILE_COUNT(MOTECH_PROFILE_PIPELINE_CHANGES, 1);
        ++encoder->counts->pipeline_binds;
        encoder->bound_pipeline = pipeline;
    }
    const BatchImages wanted_images = batch_images(list->desc, plan, list->lights, list->set);
    if (pipeline_changed || memcmp(&wanted_images, &encoder->bound_images, sizeof wanted_images) != 0) {
        bind_images(encoder->pass, &wanted_images);
        ++encoder->counts->sampler_binds;
        encoder->bound_images = wanted_images;
    }
    const uint32_t from = list->desc->mesh.world_mesh ? list->desc->mesh.first_index : 0;
    SDL_DrawGPUIndexedPrimitives(encoder->pass, batch->index_count, 1, from + batch->first_index, 0, 0);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_DRAWS, 1);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_INDICES, batch->index_count);
}

/**
 * Draws the mesh of a list pass.
 *
 * @param encoder The encoder, with a render pass open.
 * @param frame The frame.
 * @param p The list pass.
 * @param list That pass, which has a mesh.
 */
static void draw_mesh(PassEncoder *encoder, const FramePlan *frame, size_t p, const ListPass *list) {
    const R_Mesh *mesh = &list->desc->mesh;
    encoder->counts->batches += (uint32_t)mesh->batch_count;
    if (mesh->world_mesh) {
        bind_kept(encoder->pass, mesh->world_mesh);
    } else {
        encoder->counts->upload_bytes +=
            (uint64_t)mesh->vertex_count * sizeof(R_Vertex) + (uint64_t)mesh->index_count * sizeof(uint32_t);
        bind_mesh(encoder->pass, frame->vertex_offsets[p], frame->index_offsets[p]);
    }
    for (size_t i = 0; i < mesh->batch_count; ++i)
        draw_batch(encoder, frame, list, &mesh->batches[i]);
}

/**
 * Draws one list pass, in the open render pass or in a new one when it asks for a clear.
 *
 * @param encoder The encoder.
 * @param frame The frame.
 * @param p The list pass.
 * @return NULL, or the stage that failed.
 */
static const char *draw_list_pass(PassEncoder *encoder, const FramePlan *frame, size_t p) {
    ListPass list = {.desc = &frame->passes[p]};
    const bool in_world = frame->commands->world_width && p < frame->composite_at;
    list.set = in_world ? &world : &full;
    R_ResolvePassTarget(list.desc, p, list.set->width, list.set->height, &list.target);
    if (!encoder->pass || list.target.clear_color || list.target.clear_depth) {
        const char *failed = begin_group(encoder, frame, p, &list);
        if (failed)
            return failed;
    }
    apply_view(encoder, &list.target);
    /* A lit pass: the light set it shares and how much of it shines on this pass. The weapon pass takes every light
     * and the others the world lights. A pass that is not lit binds the same buffers and never reads them. */
    list.lights = list.desc->lit && list.desc->has_mesh ? list.desc->lights : NULL;
    apply_camera(encoder, frame, p, &list);
    if (list.desc->has_mesh)
        draw_mesh(encoder, frame, p, &list);
    return NULL;
}

/**
 * Finds the composite pass of a frame with a world size and makes the world targets that size.
 *
 * @param frame The frame. Receives where the composite pass is.
 * @return NULL, or the stage that failed.
 */
static const char *prepare_world(FramePlan *frame) {
    const R_CommandList *commands = frame->commands;
    frame->composite_at = frame->pass_count;
    if (!commands->world_width)
        return NULL;
    size_t at = 0;
    while (at < frame->pass_count && !frame->passes[at].composite)
        ++at;
    frame->composite_at = at;
    if (at == frame->pass_count)
        return "a world size without a composite pass";
    const bool resized = world.width != commands->world_width || world.height != commands->world_height;
    const bool stale = resized || world.samples != target_msaa;
    if (stale && !make_targets(&world, commands->world_width, commands->world_height, target_msaa))
        return "make the world targets";
    return NULL;
}

/**
 * Grows the per pass arrays to a pass count. They live across frames, so a frame allocates nothing.
 *
 * @param pass_count The passes of the frame.
 * @return NULL, or the stage that failed.
 */
static const char *reserve_pass_scratch(size_t pass_count) {
    if (pass_count > SIZE_MAX / (PASS_ARRAYS * sizeof(uint32_t)))
        return "pass count overflows";
    if (pass_scratch_capacity >= pass_count)
        return NULL;
    size_t next = pass_scratch_capacity ? pass_scratch_capacity : 64u;
    while (next < pass_count)
        next *= 2u;
    uint32_t *grown = (uint32_t *)SDL_realloc(pass_scratch, next * PASS_ARRAYS * sizeof(uint32_t));
    if (!grown)
        return "allocate pass offsets";
    pass_scratch = grown;
    float *away = (float *)SDL_realloc(pass_away, next * sizeof(float));
    if (!away)
        return "allocate pass distances";
    pass_away = away;
    pass_scratch_capacity = next;
    return NULL;
}

/**
 * Uploads the meshes and the lighting of a frame and draws its shadows.
 *
 * @param buffer The command buffer.
 * @param frame The frame. Receives its per pass arrays.
 * @return NULL, or the stage that failed.
 */
static const char *upload_frame(SDL_GPUCommandBuffer *buffer, FramePlan *frame) {
    const size_t pass_count = frame->pass_count;
    const char *failed = reserve_pass_scratch(pass_count);
    if (failed)
        return failed;
    uint32_t *offsets = pass_scratch;
    memset(offsets, 0, pass_count * 4u * sizeof(uint32_t));
    frame->vertex_offsets = offsets;
    frame->index_offsets = offsets + pass_count;
    frame->normal_lo = offsets + pass_count * 2;
    frame->normal_hi = offsets + pass_count * 3;
    frame->casters = offsets + pass_count * 4;
    frame->order = offsets + pass_count * 5;
    frame->first_draws = offsets + pass_count * 6;
    frame->waits = offsets + pass_count * 7;
    if (!upload_passes(buffer, frame->passes, pass_count, frame->vertex_offsets, frame->index_offsets))
        return "upload mesh";
    if (!sync_kept(buffer, frame->passes, pass_count))
        return "upload static meshes";
    if (!upload_lighting(buffer, frame->passes, pass_count, frame->normal_lo, frame->normal_hi))
        return "upload lighting";
    const PassPlaces places = {.vertices = frame->vertex_offsets, .indices = frame->index_offsets};
    if (!draw_shadows(buffer, frame->passes, pass_count, places, frame->casters, frame->commands->clock_passed))
        return "draw shadows";
    return NULL;
}

/**
 * Records the uploads, the shadows and every list pass of a frame.
 *
 * @param buffer The command buffer.
 * @param frame The frame.
 * @param counts Receives what was set and bound.
 * @return NULL, or the stage that failed.
 */
static const char *encode_frame(SDL_GPUCommandBuffer *buffer, FramePlan *frame, SysVideoFrame *counts) {
    const char *failed = upload_frame(buffer, frame);
    if (failed)
        return failed;
    /* One GPU render pass serves every list pass until one asks for a clear. Native lists make one pass per draw and only
     * the first clears, so a frame is one GPU render pass, not one per draw. Viewport, scissor and the per pass uniforms
     * are set for each list pass inside it. */
    PassEncoder encoder = {.buffer = buffer, .counts = counts};
    uint32_t draws = 0;
    for (size_t p = 0; p < frame->pass_count; ++p) {
        frame->first_draws[p] = draws;
        draws += frame->passes[p].has_mesh ? (uint32_t)frame->passes[p].mesh.batch_count : 0u;
    }
    const Sys_GpuOrderRoom room = {.away = pass_away, .waits = frame->waits};
    Sys_GpuOrder(frame->order, &room, frame->passes, frame->pass_count);
    for (size_t at = 0; at < frame->pass_count; ++at) {
        const size_t p = frame->order[at];
        encoder.next_draw = frame->first_draws[p];
        failed = draw_list_pass(&encoder, frame, p);
        if (failed)
            return failed;
        Sys_CrashProgress();
    }
    if (encoder.pass)
        SDL_EndGPURenderPass(encoder.pass);
    return NULL;
}

/**
 * Records the copy of the frame into a download buffer when a capture is armed, so reading it later never waits on the
 * GPU.
 *
 * @param buffer The command buffer.
 * @param width The frame's width.
 * @param height Its height.
 * @return The download buffer, or NULL when this frame is not captured.
 */
static SDL_GPUTransferBuffer *encode_capture(SDL_GPUCommandBuffer *buffer, uint32_t width, uint32_t height) {
    if (!armed_request || armed_download)
        return NULL;
    armed_request = false;
    const uint64_t bytes = (uint64_t)width * height * 4u;
    if (bytes > UINT32_MAX)
        return NULL;
    const SDL_GPUTransferBufferCreateInfo download_info = {.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD,
                                                           .size = (uint32_t)bytes};
    SDL_GPUTransferBuffer *download = SDL_CreateGPUTransferBuffer(device, &download_info);
    SDL_GPUCopyPass *copy = download ? SDL_BeginGPUCopyPass(buffer) : NULL;
    if (copy) {
        const SDL_GPUTextureRegion source = {.texture = full.color, .w = width, .h = height, .d = 1};
        const SDL_GPUTextureTransferInfo dest = {
            .transfer_buffer = download, .pixels_per_row = width, .rows_per_layer = height};
        SDL_DownloadFromGPUTexture(copy, &source, &dest);
        MOTECH_PROFILE_COUNT(MOTECH_PROFILE_READBACKS, 1);
        SDL_EndGPUCopyPass(copy);
    } else if (download) {
        SDL_ReleaseGPUTransferBuffer(device, download);
        download = NULL;
    }
    return download;
}

/**
 * Submits a drawn frame. A captured one keeps its fence for the read, any other hands it to the frame ring.
 *
 * @param buffer The command buffer.
 * @param download The capture's download buffer, or NULL.
 * @param width The frame's width.
 * @param height Its height.
 * @return True when submitted.
 */
static bool submit_frame(SDL_GPUCommandBuffer *buffer, SDL_GPUTransferBuffer *download, uint32_t width,
                         uint32_t height) {
    if (!download) {
        SDL_GPUFence *frame_fence = SDL_SubmitGPUCommandBufferAndAcquireFence(buffer);
        const bool submitted = frame_fence != NULL;
        sys_frame_ring_end(&offscreen_ring, frame_fence);
        return submitted;
    }
    armed_fence = SDL_SubmitGPUCommandBufferAndAcquireFence(buffer);
    const bool submitted = armed_fence != NULL;
    if (submitted) {
        armed_download = download;
        armed_width = width;
        armed_height = height;
    } else {
        SDL_ReleaseGPUTransferBuffer(device, download);
    }
    sys_frame_ring_end(&offscreen_ring, NULL); /* the capture owns this frame's fence */
    return submitted;
}

/* When a frame reached each of its stages, in nanoseconds. */
typedef struct FrameTimes {
    uint64_t start, waited, acquired, encoded;
} FrameTimes;

/**
 * Keeps the stats of a submitted frame, adds it to the window report and names a slow one.
 *
 * @param commands The frame.
 * @param times When it reached its stages.
 * @param counts What was set and bound. Receives the rest of the frame's numbers.
 */
static void record_frame(const R_CommandList *commands, const FrameTimes *times, SysVideoFrame *counts) {
    R_ComputeStats(commands, &last_stats);
    const uint64_t end_ns = Sys_Nanoseconds();
    last_stats.frame_us = end_ns >= times->start ? (end_ns - times->start) / 1000u : 0u;
    has_stats = true;
    ++frames_drawn;
    /* A frame with no pass is drawn as one. */
    const size_t pass_count = commands->pass_count ? commands->pass_count : 1;
    const uint64_t targets_ns = times->acquired;
    counts->passes = (uint32_t)pass_count;
    counts->triangles = last_stats.triangle_count;
    counts->ring_ns = times->waited - times->start;
    counts->acquire_ns = times->acquired - times->waited;
    counts->targets_ns = targets_ns - times->acquired;
    counts->encode_ns = times->encoded - targets_ns;
    counts->submit_ns = end_ns - times->encoded;
    sys_video_window_frame(&video_window, end_ns, counts);
    video_window_log(end_ns);
    /* A frame that takes over a second names the stage that took it, so a driver that compiles or stalls inside one
     * call is told from a frame that is only large. */
    if (end_ns - times->start >= (uint64_t)1000 * 1000000u) {
        Com_Note("video: slow frame %llu ms: ring wait %llu, encode %llu, submit %llu, %zu passes, %ux%u",
                 (unsigned long long)((end_ns - times->start) / 1000000u),
                 (unsigned long long)((times->waited - times->start) / 1000000u),
                 (unsigned long long)((times->encoded - targets_ns) / 1000000u),
                 (unsigned long long)((end_ns - times->encoded) / 1000000u), pass_count, full.width, full.height);
    }
}

/**
 * Draws the frame into the target.
 *
 * @param commands The frame, validated by the caller.
 * @return True when the frame was submitted, or skipped for the prewarm.
 */
static bool gpu_draw(const R_CommandList *commands) {
    FrameTimes times = {.start = Sys_Nanoseconds()};
    R_Pass clear_pass;
    R_CommandList resolved;
    if (!R_ListResolve(commands, &resolved, &resolved_passes, &resolved_capacity))
        return Sys_VideoFail("resolve the static meshes of the frame");
    const R_Pass *passes = resolved.passes;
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
    times.waited = Sys_Nanoseconds();
    SysVideoFrame frame_counts = {0};
    const Sys_GpuPicture picture = {.noise_seed = (float)(Sys_NoiseSeed()),
                                    .brightness = sys_brightness,
                                    .texture_filter = sys_texture_filter,
                                    .world_smooth = sys_world_smooth,
                                    .world_width = commands->world_width,
                                    .world_height = commands->world_height,
                                    .clock_passed = commands->clock_passed};
    if (!plan_batches(passes, pass_count, &picture))
        return Sys_VideoFail("prepare material pipelines");
    Sys_VideoStageSet("acquire command buffer");
    SDL_GPUCommandBuffer *buffer = SDL_AcquireGPUCommandBuffer(device);
    if (!buffer)
        return Sys_VideoFail("acquire GPU command buffer");
    if (!Sys_TextureUploadsRecord(&texture_uploads, buffer))
        return submit_after_acquire_failed(buffer, "upload textures");
    const uint32_t width = full.width, height = full.height;
    FramePlan frame = {.commands = commands, .passes = passes, .pass_count = pass_count, .picture = &picture};
    const char *failed = prepare_world(&frame);
    if (failed)
        return submit_after_acquire_failed(buffer, failed);
    times.acquired = Sys_Nanoseconds();
    Sys_VideoStageSet("encode passes");
    failed = encode_frame(buffer, &frame, &frame_counts);
    if (failed)
        return submit_after_acquire_failed(buffer, failed);
    SDL_GPUTransferBuffer *arm_download = encode_capture(buffer, width, height);
    times.encoded = Sys_Nanoseconds();
    Sys_VideoStageSet("submit");
    if (!submit_frame(buffer, arm_download, width, height))
        return Sys_VideoFail("submit rendered GPU frame");
    record_frame(commands, &times, &frame_counts);
    return true;
}

/**
 * Copies the whole full target into a download buffer in a submit of its own.
 *
 * @param download The download buffer, large enough for the target.
 * @return The submit's fence, or NULL when nothing was submitted.
 */
static SDL_GPUFence *submit_download(SDL_GPUTransferBuffer *download) {
    if (!Sys_TextureUploadsFinish(&texture_uploads, device))
        return NULL;
    SDL_GPUCommandBuffer *buffer = SDL_AcquireGPUCommandBuffer(device);
    if (!buffer)
        return NULL;
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(buffer);
    if (!copy) {
        (void)SDL_CancelGPUCommandBuffer(buffer);
        return NULL;
    }
    const SDL_GPUTextureRegion source = {.texture = full.color, .w = full.width, .h = full.height, .d = 1};
    const SDL_GPUTextureTransferInfo dest = {
        .transfer_buffer = download, .pixels_per_row = full.width, .rows_per_layer = full.height};
    SDL_DownloadFromGPUTexture(copy, &source, &dest);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_READBACKS, 1);
    SDL_EndGPUCopyPass(copy);
    return SDL_SubmitGPUCommandBufferAndAcquireFence(buffer);
}

/**
 * Turns the RGBA pixels of a finished download into tightly packed RGB, in memory the caller frees with SDL_free.
 *
 * @param download The download buffer.
 * @param pixels Its pixel count.
 * @param out_rgb Receives the pixels, untouched on failure.
 * @return True when read.
 */
static bool read_rgb(SDL_GPUTransferBuffer *download, size_t pixels, unsigned char **out_rgb) {
    const unsigned char *rgba = SDL_MapGPUTransferBuffer(device, download, false);
    if (!rgba)
        return false;
    unsigned char *rgb = SDL_malloc(pixels * 3u);
    if (rgb) {
        for (size_t i = 0; i < pixels; ++i)
            memcpy(rgb + i * 3u, rgba + i * 4u, 3u);
        *out_rgb = rgb;
    }
    SDL_UnmapGPUTransferBuffer(device, download);
    return rgb != NULL;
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
    const bool no_target = !device || !full.color;
    const bool no_out = !out_rgb || !out_w || !out_h;
    if (no_target || no_out)
        return false;
    const size_t pixels = (size_t)full.width * full.height;
    if (!pixels || pixels > UINT32_MAX / 4u)
        return false;
    const SDL_GPUTransferBufferCreateInfo info = {.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD,
                                                  .size = (uint32_t)(pixels * 4u)};
    SDL_GPUTransferBuffer *download = SDL_CreateGPUTransferBuffer(device, &info);
    if (!download)
        return false;
    SDL_GPUFence *fence = submit_download(download);
    const bool finished = fence && SDL_WaitForGPUFences(device, true, &fence, 1);
    const bool ok = finished && read_rgb(download, pixels, out_rgb);
    if (ok) {
        *out_w = full.width;
        *out_h = full.height;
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
    const bool out_of_reach = mode > SYS_PRESENT_IMMEDIATE || !device;
    const bool unshown = !claimed || !window;
    if (out_of_reach || unshown)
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
 * Sets how the next show takes the swapchain of a claimed window, or how large the output of an offscreen one is.
 *
 * @param mode The present mode, applied to the swapchain when it changed.
 * @param width Width of the window in pixels.
 * @param height Height of the window in pixels.
 * @return True when set.
 */
static bool aim_presenter(Sys_PresentMode mode, int width, int height) {
    if (!claimed)
        return motech_sdl3_gpu_set_output(presenter, width, height) == MOTECH_OK ||
               Sys_VideoFail("set the size of the offscreen output");
    if (mode != applied_mode) {
        if (!SDL_SetGPUSwapchainParameters(device, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, gpu_present_mode(mode)))
            return Sys_VideoFail("set the present mode");
        applied_mode = mode;
    }
    /* The prewarm does not wait for an image: a window that is not shown yet may never give one. */
    return motech_sdl3_gpu_set_wait(presenter, !Sys_VideoPrewarming()) == MOTECH_OK ||
           Sys_VideoFail("set the wait for a swapchain image");
}

/**
 * Tells the shared body when a prewarm frame reached no window, so it draws that frame again.
 *
 * @param shown True when the picture went to the window.
 */
static void note_unshown(bool shown) {
    if (!shown && claimed && Sys_VideoPrewarming())
        Sys_VideoFrameSkipped();
}

/**
 * Shows the last rendered target again, as a new swapchain frame, without drawing any pass. The MoTech device takes the
 * swapchain image and presents it. The target keeps its aspect: a window of another aspect gets black bars, never a stretch.
 *
 * @param mode The present mode, applied to the swapchain when it changed.
 * @return True when shown, or when the window has no pixels to show it on.
 */
static bool gpu_present(Sys_PresentMode mode) {
    if (!device || !full.color)
        return false;
    int width = 0, height = 0;
    if (!SDL_GetWindowSizeInPixels(window, &width, &height))
        return Sys_VideoFail("read the window size for present");
    if (width < 1 || height < 1) {
        note_unshown(false);
        return true;
    }
    if (!aim_presenter(mode, width, height))
        return false;
    const SysShowTexture picture = {.object = full.color, .width = full.width, .height = full.height};
    const uint64_t shown_before = motech_sdl3_gpu_presented(presenter);
    if (!Sys_TextureUploadsFinish(&texture_uploads, device))
        return false;
    const uint64_t start_ns = Sys_Nanoseconds();
    if (!Sys_Show(&picture, (uint32_t)width, (uint32_t)height))
        return false;
    Sys_CrashProgress();
    const uint64_t end_ns = Sys_Nanoseconds();
    const bool shown = motech_sdl3_gpu_presented(presenter) != shown_before;
    if (shown)
        sys_video_window_swap(&video_window, end_ns, end_ns - start_ns);
    note_unshown(shown);
    video_window_log(end_ns);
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
 * Says whether the device draws lit passes.
 *
 * @return True.
 */
static bool gpu_draws_lights(void) { return true; }

/**
 * Says whether the target is shown through the filters of MoTech.
 *
 * @return True.
 */
static bool gpu_shows_filters(void) { return true; }

/**
 * Sets how many frames the swapchain queues.
 *
 * @param frames 1 to 3.
 * @return True when set.
 */
static bool gpu_frames_in_flight(uint32_t frames) {
    const bool out_of_range = frames < 1 || frames > 3;
    const bool no_swapchain = !device || !claimed;
    if (out_of_range || no_swapchain)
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
    const bool wants_vulkan = !strcmp(renderer, "vulkan") || !strcmp(renderer, "software");
    if (!strcmp(renderer, "auto")) {
        selected_driver[0] = '\0';
    } else if (shader_format == spirv_format && wants_vulkan) {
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
    const bool no_out = !out_rgb || !out_w || !out_h;
    const bool unarmed = !armed_download || !armed_fence;
    if (no_out || unarmed || !SDL_QueryGPUFence(device, armed_fence))
        return false;
    const bool ok = read_rgb(armed_download, (size_t)armed_width * armed_height, out_rgb);
    if (ok) {
        *out_w = armed_width;
        *out_h = armed_height;
    }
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
    out->frames_drawn = frames_drawn;
    out->textures_made = textures_created;
    out->pipelines_made = pipelines_created;
    out->held_texture_bytes = texture_bytes_held;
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
 * Says what the device needs: SDL_GPU draws with Direct3D 12 on Windows and with Vulkan elsewhere.
 *
 * @return The sentence.
 */
static const char *gpu_needs(void) {
#ifdef SDL_PLATFORM_WINDOWS
    return "MonkeyWars needs Direct3D 12. Update Windows and the graphics driver.";
#else
    return "MonkeyWars needs Vulkan. Update the graphics driver.";
#endif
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
 * Logs how many scene textures the device made, to set beside the count of the last load: what is over was made in play.
 */
static void close_report(void) {
    if (textures_created)
        Com_Note("video: %llu scene textures made, %zu held at the close", (unsigned long long)textures_created,
                 resources.texture_count);
    frames_drawn = textures_created = pipelines_created = texture_bytes_held = 0;
}

/**
 * Releases a transfer buffer that exists.
 *
 * @param transfer The buffer, or NULL.
 */
static void release_transfer(SDL_GPUTransferBuffer *transfer) {
    if (transfer)
        SDL_ReleaseGPUTransferBuffer(device, transfer);
}

/**
 * Releases a GPU buffer that exists.
 *
 * @param buffer The buffer, or NULL.
 */
static void release_buffer(SDL_GPUBuffer *buffer) {
    if (buffer)
        SDL_ReleaseGPUBuffer(device, buffer);
}

/**
 * Releases the mesh and lighting buffers and their transfer buffers.
 */
static void release_frame_buffers(void) {
    release_transfer(vertex_transfer);
    release_transfer(index_transfer);
    release_buffer(vertex_buffer);
    release_buffer(index_buffer);
    release_transfer(normal_transfer);
    release_transfer(light_transfer);
    release_transfer(tile_transfer);
    release_buffer(normal_buffer);
    release_buffer(light_buffer);
    release_buffer(tile_buffer);
}

/**
 * Releases every pipeline, the shadow atlas and the first run buffer.
 */
static void release_drawing_objects(void) {
    release_pipelines();
    for (size_t at = 0; at < DEPTH_KINDS * SYS_PIPELINE_CULL_MODES; ++at) {
        SDL_GPUGraphicsPipeline *const made = depth_pipelines[at / SYS_PIPELINE_CULL_MODES][at % SYS_PIPELINE_CULL_MODES];
        if (made)
            SDL_ReleaseGPUGraphicsPipeline(device, made);
    }
    if (shadow_atlas)
        SDL_ReleaseGPUTexture(device, shadow_atlas);
    release_buffer(run_once_buffer);
}

/**
 * Releases every sampler.
 */
static void release_samplers(void) {
    for (size_t u = 0; u < 3; ++u)
        for (size_t v = 0; v < 3; ++v)
            for (size_t filter = 0; filter < 2; ++filter)
                if (samplers[u][v][filter])
                    SDL_ReleaseGPUSampler(device, samplers[u][v][filter]);
}

/**
 * Waits for the open device, releases every object it made and destroys it.
 */
static void destroy_device(void) {
    for (size_t i = 0; i < kept_count; ++i)
        release_kept(&kept_buffers[i]);
    if (armed_fence)
        SDL_ReleaseGPUFence(device, armed_fence);
    release_transfer(armed_download);
    sys_frame_ring_clear(&offscreen_ring, &offscreen_ring_ops);
    (void)SDL_WaitForGPUIdle(device);
    close_report();
    Sys_TextureUploadsClear(&texture_uploads, device);
    release_resources(&resources);
    release_frame_buffers();
    release_targets(&full);
    release_targets(&world);
    Sys_ShowClose();
    motech_sdl3_gpu_destroy(presenter);
    if (default_white)
        SDL_ReleaseGPUTexture(device, default_white);
    release_drawing_objects();
    release_shaders();
    release_samplers();
    if (claimed)
        SDL_ReleaseWindowFromGPUDevice(device, window);
    SDL_DestroyGPUDevice(device);
}

/**
 * Forgets every object and setting of the video path.
 */
static void forget_device(void) {
    device = NULL;
    presenter = NULL;
    window = NULL;
    vertex_shader = NULL;
    memset((void *)fragment_shaders, 0, sizeof(fragment_shaders));
    default_white = NULL;
    run_once_buffer = NULL;
    memset((void *)depth_pipelines, 0, sizeof(depth_pipelines));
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
    SDL_free(pass_away);
    pass_away = NULL;
    pass_scratch_capacity = 0;
    Sys_GpuSharesFree(&array_places);
    SDL_free(kept_buffers);
    kept_buffers = NULL;
    kept_count = kept_capacity = 0;
    Sys_GpuPlansFree(&batch_plans);
    SDL_free((void *)batch_pipelines);
    batch_pipelines = NULL;
    batch_pipeline_capacity = 0;
    free(resolved_passes);
    resolved_passes = NULL;
    resolved_capacity = 0;
}

/**
 * Releases every GPU object and the device, and forgets every setting of the video path it held.
 */
static void gpu_close(void) {
    if (device)
        destroy_device();
    else
        release_resources(&resources);
    forget_device();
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
                                         .needs = gpu_needs,
                                         .present_supported = gpu_present_supported,
                                         .msaa_supported = gpu_msaa_supported,
                                         .draws_lights = gpu_draws_lights,
                                         .shows_filters = gpu_shows_filters,
                                         .frames_in_flight = gpu_frames_in_flight,
                                         .info = gpu_info,
                                         .arm_capture = gpu_arm_capture,
                                         .capture_pending = gpu_capture_pending,
                                         .read_armed = gpu_read_armed,
                                         .wait_idle = gpu_wait_idle,
                                         .select = gpu_select};

/**
 * Returns the device this platform is built with, which on the desktop is SDL_GPU.
 *
 * @return The static device table.
 */
const Sys_GpuDevice *Sys_GpuBackend(void) {
    return &sdl_device;
}

/**
 * Gives the window flags SDL_GPU needs: a resizable window with no API surface of its own.
 *
 * @return The SDL window flags.
 */
uint64_t Sys_GpuWindowFlags(void) {
    return SDL_WINDOW_RESIZABLE;
}
