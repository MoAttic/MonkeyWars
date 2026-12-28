/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_gpu_upload.h"

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_stdinc.h>
#include <string.h>

#include "sys_crash.h"
#include "sys_gpu.h"

enum { PIXEL_BYTES = 4, FIRST_COPIES = 32 };

/** Rows of one mip level that wait in the staging buffer. */
typedef struct SysTextureCopy {
    SDL_GPUTexture *texture;
    uint32_t offset; /* in the staging buffer */
    uint32_t level, top;
    uint32_t width, rows;
} SysTextureCopy;

/** One mip level in RGBA8. */
typedef struct Level {
    uint32_t width, height;
} Level;

static uint32_t half_of(uint32_t side) {
    return side > 1u ? side >> 1u : 1u;
}

static Level level_below(Level level) {
    return (Level){half_of(level.width), half_of(level.height)};
}

static size_t level_bytes(Level level) {
    return (size_t)level.width * level.height * PIXEL_BYTES;
}

uint32_t Sys_TextureLevels(uint32_t width, uint32_t height) {
    uint32_t levels = 1;
    for (uint32_t span = width > height ? width : height; span > 1u; span >>= 1u)
        ++levels;
    return levels;
}

uint64_t Sys_TextureBytes(uint32_t width, uint32_t height) {
    const uint32_t levels = Sys_TextureLevels(width, height);
    Level level = {width, height};
    uint64_t total = 0;
    for (uint32_t i = 0; i < levels; ++i) {
        total += level_bytes(level);
        level = level_below(level);
    }
    return total;
}

/** Writes the level below another: each pixel is the mean of the four over it. An edge of one pixel counts twice. */
static void halve(const unsigned char *from, Level size, unsigned char *out) {
    const Level small = level_below(size);
    for (uint32_t y = 0; y < small.height; ++y) {
        const size_t top = (size_t)SDL_min(y * 2u, size.height - 1u) * size.width;
        const size_t bottom = (size_t)SDL_min(y * 2u + 1u, size.height - 1u) * size.width;
        for (uint32_t x = 0; x < small.width; ++x) {
            const size_t left = SDL_min(x * 2u, size.width - 1u);
            const size_t right = SDL_min(x * 2u + 1u, size.width - 1u);
            for (size_t c = 0; c < PIXEL_BYTES; ++c) {
                const unsigned sum = (unsigned)from[(top + left) * PIXEL_BYTES + c] + from[(top + right) * PIXEL_BYTES + c] +
                                     from[(bottom + left) * PIXEL_BYTES + c] + from[(bottom + right) * PIXEL_BYTES + c];
                *out++ = (unsigned char)((sum + 2u) >> 2u);
            }
        }
    }
}

static void close_staging(SysTextureUploads *uploads, SDL_GPUDevice *device) {
    if (!uploads->mapped)
        return;
    SDL_UnmapGPUTransferBuffer(device, uploads->staging);
    uploads->mapped = NULL;
}

/** Opens the staging buffer for writing behind the waiting copies. With none waiting a frame in flight may still read the
 * buffer, and SDL then gives another of its size. */
static bool open_staging(SysTextureUploads *uploads, SDL_GPUDevice *device) {
    if (uploads->mapped)
        return true;
    if (!uploads->staging) {
        const SDL_GPUTransferBufferCreateInfo info = {.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
                                                      .size = SYS_UPLOAD_STAGING_BYTES};
        uploads->staging = SDL_CreateGPUTransferBuffer(device, &info);
        if (!uploads->staging)
            return Sys_VideoFail("allocate the texture staging buffer");
    }
    uploads->mapped = SDL_MapGPUTransferBuffer(device, uploads->staging, uploads->count == 0);
    return uploads->mapped || Sys_VideoFail("map the texture staging buffer");
}

static void record_one(SDL_GPUCopyPass *pass, SDL_GPUTransferBuffer *staging, const SysTextureCopy *copy) {
    const SDL_GPUTextureTransferInfo from = {.transfer_buffer = staging,
                                             .offset = copy->offset,
                                             .pixels_per_row = copy->width,
                                             .rows_per_layer = copy->rows};
    const SDL_GPUTextureRegion to = {.texture = copy->texture,
                                     .mip_level = copy->level,
                                     .y = copy->top,
                                     .w = copy->width,
                                     .h = copy->rows,
                                     .d = 1};
    SDL_UploadToGPUTexture(pass, &from, &to, false);
}

bool Sys_TextureUploadsRecord(SysTextureUploads *uploads, SDL_GPUCommandBuffer *buffer) {
    if (uploads->count == 0)
        return true;
    SDL_GPUCopyPass *const pass = SDL_BeginGPUCopyPass(buffer);
    if (!pass)
        return Sys_VideoFail("begin texture upload pass");
    for (size_t i = 0; i < uploads->count; ++i)
        record_one(pass, uploads->staging, &uploads->copies[i]);
    SDL_EndGPUCopyPass(pass);
    uploads->count = 0;
    uploads->used = 0;
    return true;
}

/** Sends the waiting copies on their own and waits for them, so the next run takes the same memory. SDL also keeps a
 * descriptor set cache for every command buffer outstanding at once and frees none, and a software Vulkan holds a page of
 * memory for each set: a run left outstanding would make the next frame take one more cache. */
static bool finish(SysTextureUploads *uploads, SDL_GPUDevice *device) {
    close_staging(uploads, device);
    SDL_GPUCommandBuffer *const buffer = SDL_AcquireGPUCommandBuffer(device);
    if (!buffer)
        return Sys_VideoFail("acquire texture upload command");
    if (!Sys_TextureUploadsRecord(uploads, buffer)) {
        if (!SDL_CancelGPUCommandBuffer(buffer))
            return Sys_VideoFail("cancel texture upload command");
        return false;
    }
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(buffer);
    if (!fence)
        return Sys_VideoFail("submit texture upload");
    const bool done = SDL_WaitForGPUFences(device, true, &fence, 1);
    SDL_ReleaseGPUFence(device, fence);
    Sys_CrashProgress();
    ++uploads->runs;
    return done || Sys_VideoFail("wait for texture upload");
}

/** Gives the place of the next copy, or NULL when there is no memory for it. */
static SysTextureCopy *next_copy(SysTextureUploads *uploads) {
    if (uploads->count < uploads->capacity)
        return &uploads->copies[uploads->count];
    const size_t next = uploads->capacity ? uploads->capacity * 2u : FIRST_COPIES;
    SysTextureCopy *const grown = SDL_realloc(uploads->copies, next * sizeof *grown);
    if (!grown) {
        (void)Sys_VideoFail("allocate the waiting texture copies");
        return NULL;
    }
    uploads->copies = grown;
    uploads->capacity = next;
    return &grown[uploads->count];
}

/** Stages one mip level in as many pieces of whole rows as the staging buffer asks for. */
static bool stage_level(SysTextureUploads *uploads, SDL_GPUDevice *device, SDL_GPUTexture *texture, uint32_t number,
                        Level level, const unsigned char *pixels) {
    const uint32_t row = level.width * PIXEL_BYTES;
    for (uint32_t top = 0; top < level.height;) {
        const uint32_t room = (SYS_UPLOAD_STAGING_BYTES - uploads->used) / row;
        if (room == 0) {
            if (!finish(uploads, device))
                return false;
            continue;
        }
        SysTextureCopy *const copy = next_copy(uploads);
        if (!copy || !open_staging(uploads, device))
            return false;
        const uint32_t rows = SDL_min(room, level.height - top);
        const size_t bytes = (size_t)rows * row;
        memcpy(uploads->mapped + uploads->used, pixels + (size_t)top * row, bytes);
        *copy = (SysTextureCopy){.texture = texture,
                                 .offset = uploads->used,
                                 .level = number,
                                 .top = top,
                                 .width = level.width,
                                 .rows = rows};
        ++uploads->count;
        uploads->used += (uint32_t)bytes;
        top += rows;
    }
    return true;
}

/** Stages a whole texture. The levels below the first are made in memory of their own, a third of the picture. */
static bool stage_one(SysTextureUploads *uploads, SDL_GPUDevice *device, SDL_GPUTexture *texture, const R_Texture *source) {
    Level level = {source->width, source->height};
    if (level.width > SYS_UPLOAD_WIDEST)
        return Sys_VideoFail("texture wider than the staging buffer");
    if (!stage_level(uploads, device, texture, 0, level, source->rgba8))
        return false;
    const uint32_t levels = Sys_TextureLevels(level.width, level.height);
    if (levels == 1)
        return true;
    unsigned char *const chain = SDL_malloc((size_t)Sys_TextureBytes(level.width, level.height) - level_bytes(level));
    if (!chain)
        return Sys_VideoFail("allocate the mip levels of a texture");
    const unsigned char *above = source->rgba8;
    unsigned char *below = chain;
    bool staged = true;
    for (uint32_t number = 1; number < levels && staged; ++number) {
        halve(above, level, below);
        level = level_below(level);
        staged = stage_level(uploads, device, texture, number, level, below);
        above = below;
        below += level_bytes(level);
        Sys_CrashProgress();
    }
    SDL_free(chain);
    return staged;
}

bool Sys_TextureUploadsStage(SysTextureUploads *uploads, SDL_GPUDevice *device, SDL_GPUTexture *const *textures,
                             const R_Texture *sources, size_t count) {
    bool staged = true;
    for (size_t i = 0; i < count && staged; ++i)
        staged = stage_one(uploads, device, textures[i], &sources[i]);
    close_staging(uploads, device);
    return staged;
}

void Sys_TextureUploadsDrop(SysTextureUploads *uploads, const SDL_GPUTexture *texture) {
    size_t kept = 0;
    for (size_t i = 0; i < uploads->count; ++i)
        if (uploads->copies[i].texture != texture)
            uploads->copies[kept++] = uploads->copies[i];
    uploads->count = kept;
    if (kept == 0)
        uploads->used = 0;
}

void Sys_TextureUploadsClear(SysTextureUploads *uploads, SDL_GPUDevice *device) {
    close_staging(uploads, device);
    if (uploads->staging)
        SDL_ReleaseGPUTransferBuffer(device, uploads->staging);
    SDL_free(uploads->copies);
    *uploads = (SysTextureUploads){0};
}
