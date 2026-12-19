/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_present.h"
#include "renderer/r_public.h"
#include "sys_local.h"
#include "triangle_frag.h"
#include "triangle_vert.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>

SDL_Window *sys_window;
static SDL_GPUDevice *device;
static SDL_GPUShader *vertex_shader;
static SDL_GPUShader *fragment_shader;
static SDL_GPUGraphicsPipeline *pipelines[2][2][3][4];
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
static bool has_frame;
static R_RenderStats last_stats;
static bool has_stats;
static bool video_fail(const char *stage) {
    char message[512];
    const char *detail = SDL_GetError();
    (void)snprintf(message, sizeof(message), "video: %s: %s", stage,
                   detail && *detail ? detail : "no SDL error detail");
    Sys_Log(message);
    return false;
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

static bool ensure_target(uint32_t width, uint32_t height) {
    if (color_target && width == target_width && height == target_height)
        return true;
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
    SDL_GPUTexture *new_color = SDL_CreateGPUTexture(device, &color_info);
    SDL_GPUTexture *new_depth = SDL_CreateGPUTexture(device, &depth_info);
    if (!new_color || !new_depth) {
        if (new_color)
            SDL_ReleaseGPUTexture(device, new_color);
        if (new_depth)
            SDL_ReleaseGPUTexture(device, new_depth);
        return video_fail("create render targets");
    }
    if (color_target)
        SDL_ReleaseGPUTexture(device, color_target);
    if (depth_target)
        SDL_ReleaseGPUTexture(device, depth_target);
    color_target = new_color;
    depth_target = new_depth;
    target_width = width;
    target_height = height;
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
bool Sys_UpdateRenderResources(const R_Mesh *mesh, size_t keep) {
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
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(buffer);
    bool uploaded = fence && SDL_WaitForGPUFences(device, true, &fence, 1);
    if (!uploaded)
        (void)video_fail("submit or wait for texture upload");
    if (fence)
        SDL_ReleaseGPUFence(device, fence);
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
    if (cull_mode > R_CULL_BACK || blend_mode > R_BLEND_PREMULTIPLIED)
        return NULL;
    if (pipelines[dt][dw][cull_mode][blend_mode])
        return pipelines[dt][dw][cull_mode][blend_mode];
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
        .multisample_state = {.sample_count = SDL_GPU_SAMPLECOUNT_1},
        .target_info = {.color_target_descriptions = &target,
                        .num_color_targets = 1,
                        .depth_stencil_format = depth_format,
                        .has_depth_stencil_target = true}};
    SDL_GPUGraphicsPipeline *pipeline = SDL_CreateGPUGraphicsPipeline(device, &info);
    if (!pipeline) {
        (void)video_fail("create material pipeline");
        return NULL;
    }
    pipelines[dt][dw][cull_mode][blend_mode] = pipeline;
    return pipeline;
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

bool Sys_VideoInit(const char *title, int width, int height) {
    sys_window = SDL_CreateWindow(title, width, height, SDL_WINDOW_RESIZABLE);
    if (!sys_window)
        return video_fail("create window");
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
    return true;
}
bool Sys_SetFullscreen(bool fullscreen) {
    return sys_headless || (sys_window && SDL_SetWindowFullscreen(sys_window, fullscreen));
}

float Sys_VideoAspect(void) {
    if (sys_headless || !sys_window)
        return 16.0f / 9.0f;
    int width = 0;
    int height = 0;
    if (!SDL_GetWindowSizeInPixels(sys_window, &width, &height) || width < 1 || height < 1)
        return target_height ? (float)target_width / (float)target_height : 16.0f / 9.0f;
    return (float)width / (float)height;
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
        if (!resources.ready || passes[p].mesh.textures != resources.source_textures ||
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

bool Sys_Render(const R_CommandList *commands) {
    const uint64_t start_ns = Sys_Nanoseconds();
    if (!R_Validate(commands)) {
        Sys_Log("video: invalid render command list");
        return false;
    }
    R_Pass legacy_pass;
    const R_Pass *passes = commands->passes;
    size_t pass_count = commands->pass_count;
    if (pass_count == 0) {
        R_PassInit(&legacy_pass);
        legacy_pass.clear_flags = R_CLEAR_ALL;
        memcpy(legacy_pass.clear_color, commands->clear, sizeof(legacy_pass.clear_color));
        memcpy(legacy_pass.projection.matrix, commands->view_projection,
               sizeof(legacy_pass.projection.matrix));
        legacy_pass.mesh = commands->mesh;
        legacy_pass.has_mesh = commands->has_mesh;
        passes = &legacy_pass;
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
    SDL_GPUCommandBuffer *buffer = SDL_AcquireGPUCommandBuffer(device);
    if (!buffer)
        return video_fail("acquire GPU command buffer");
    SDL_GPUTexture *swapchain = NULL;
    uint32_t width = 0;
    uint32_t height = 0;
    if (!claimed) {
        int w, h;
        if (!SDL_GetWindowSizeInPixels(sys_window, &w, &h)) {
            (void)SDL_CancelGPUCommandBuffer(buffer);
            return video_fail("get offscreen target size");
        }
        width = (uint32_t)w;
        height = (uint32_t)h;
    } else if (!SDL_WaitAndAcquireGPUSwapchainTexture(buffer, sys_window, &swapchain, &width, &height)) {
        (void)video_fail("acquire swapchain texture");
        (void)SDL_CancelGPUCommandBuffer(buffer);
        return false;
    }
    if (claimed && !swapchain) {
        if (!SDL_SubmitGPUCommandBuffer(buffer))
            return video_fail("submit without swapchain texture");
        return true;
    }
    if (!ensure_target(width, height))
        return submit_after_acquire_failed(buffer, "prepare render targets");
    uint32_t *offsets = (uint32_t *)SDL_calloc(pass_count * 4, sizeof(uint32_t));
    if (!offsets)
        return submit_after_acquire_failed(buffer, "allocate pass offsets");
    uint32_t *vertex_offsets = offsets;
    uint32_t *index_offsets = offsets + pass_count;
    uint32_t *normal_lo = offsets + pass_count * 2;
    uint32_t *normal_hi = offsets + pass_count * 3;
    if (!upload_passes(buffer, passes, pass_count, vertex_offsets, index_offsets)) {
        SDL_free(offsets);
        return submit_after_acquire_failed(buffer, "upload mesh");
    }
    if (!upload_lighting(buffer, passes, pass_count, normal_lo, normal_hi)) {
        SDL_free(offsets);
        return submit_after_acquire_failed(buffer, "upload lighting");
    }
    for (size_t p = 0; p < pass_count; ++p) {
        const R_Pass *p_desc = &passes[p];
        R_PassTarget plan;
        R_ResolvePassTarget(p_desc, p, width, height, &plan);
        const bool clear_color = plan.clear_color;
        const bool clear_depth = plan.clear_depth;
        const SDL_GPUColorTargetInfo color = {
            .texture = color_target,
            .clear_color = {.r = plan.color[0], .g = plan.color[1], .b = plan.color[2], .a = plan.color[3]},
            .load_op = clear_color ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD,
            .store_op = SDL_GPU_STOREOP_STORE,
            .cycle = p == 0 && clear_color};
        const SDL_GPUDepthStencilTargetInfo depth = {
            .texture = depth_target,
            .clear_depth = p_desc->clear_depth,
            .load_op = clear_depth ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD,
            .store_op = p + 1 < pass_count ? SDL_GPU_STOREOP_STORE : SDL_GPU_STOREOP_DONT_CARE,
            .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
            .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
            .cycle = p == 0 && clear_depth};
        SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(buffer, &color, 1, &depth);
        if (!pass) {
            SDL_free(offsets);
            return submit_after_acquire_failed(buffer, "begin GPU render pass");
        }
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
        if (p_desc->has_mesh) {
            const R_Mesh *mesh = &p_desc->mesh;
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
                    SDL_free(offsets);
                    return submit_after_acquire_failed(buffer, "select material pipeline");
                }
                const float fog_mode_flag = !p_desc->fog.enabled
                                                ? 0.0f
                                                : (p_desc->fog.mode == R_FOG_VERTEX_FACTOR ? 2.0f
                                                                                           : 1.0f);
                /* A material that asks for the linear filter is sampled as the pass says: by the hardware filter, by the
                 * three point filter in the shader over a point sample, or by point. */
                uint32_t sampler_filter = state.sampler.filter;
                float three_point = 0.0f;
                if (sampler_filter == R_FILTER_LINEAR && p_desc->texture_filter == R_TEXFILTER_THREE_POINT) {
                    sampler_filter = R_FILTER_NEAREST;
                    three_point = 1.0f;
                } else if (p_desc->texture_filter == R_TEXFILTER_POINT) {
                    sampler_filter = R_FILTER_NEAREST;
                }
                float uniforms[24] = {
                    state.alpha_cutoff,
                    state.alpha_compare == R_ALPHA_COMPARE_THRESHOLD ? 1.0f : 0.0f,
                    p_desc->fog.near_plane,
                    p_desc->fog.far_plane,
                    p_desc->fog.color[0],
                    p_desc->fog.color[1],
                    p_desc->fog.color[2],
                    fog_mode_flag,
                    (float)state.combiner_mode,
                    three_point,
                    state.glyph_shadow_strength,
                    0.0f,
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
                    (float)(casters_used >> 16)};
                SDL_PushGPUFragmentUniformData(buffer, 0, uniforms, sizeof(uniforms));
                SDL_BindGPUGraphicsPipeline(pass, pipeline);
                SDL_GPUTexture *white_tex = resources.white ? resources.white : default_white;
                SDL_GPUTexture *texture = material->texture_index == R_TEXTURE_NONE
                                              ? white_tex
                                              : resources.textures[material->texture_index];
                const SDL_GPUTextureSamplerBinding binding = {
                    .texture = texture,
                    .sampler =
                        samplers[state.sampler.wrap_u][state.sampler.wrap_v][sampler_filter]};
                SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
                SDL_DrawGPUIndexedPrimitives(pass, batch->index_count, 1, batch->first_index, 0, 0);
            }
        }
        SDL_EndGPURenderPass(pass);
    }
    SDL_free(offsets);
    const SDL_GPUBlitInfo blit = {.source = {.texture = color_target, .w = width, .h = height},
                                  .destination = {.texture = swapchain, .w = width, .h = height},
                                  .load_op = SDL_GPU_LOADOP_DONT_CARE,
                                  .filter = SDL_GPU_FILTER_NEAREST};
    if (swapchain)
        SDL_BlitGPUTexture(buffer, &blit);
    has_frame = SDL_SubmitGPUCommandBuffer(buffer);
    if (!has_frame)
        return video_fail("submit rendered GPU frame");
    R_ComputeStats(commands, &last_stats);
    const uint64_t end_ns = Sys_Nanoseconds();
    last_stats.frame_us = end_ns >= start_ns ? (end_ns - start_ns) / 1000u : 0u;
    has_stats = true;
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

bool Sys_SetWindowSize(uint32_t width, uint32_t height) {
    if (sys_headless || !sys_window || !width || !height || width > INT32_MAX || height > INT32_MAX)
        return false;
    return SDL_SetWindowSize(sys_window, (int)width, (int)height) && SDL_SyncWindow(sys_window);
}

void Sys_VideoShutdown(void) {
    if (device) {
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
        if (default_white)
            SDL_ReleaseGPUTexture(device, default_white);
        for (size_t dt = 0; dt < 2; ++dt)
            for (size_t dw = 0; dw < 2; ++dw)
                for (size_t c = 0; c < 3; ++c)
                    for (size_t b = 0; b < 4; ++b)
                        if (pipelines[dt][dw][c][b])
                            SDL_ReleaseGPUGraphicsPipeline(device, pipelines[dt][dw][c][b]);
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
    vertex_buffer = NULL;
    index_buffer = NULL;
    vertex_transfer = NULL;
    index_transfer = NULL;
    sys_window = NULL;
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
}
