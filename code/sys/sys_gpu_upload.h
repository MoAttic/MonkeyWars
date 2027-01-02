/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The way of new textures to the GPU, through one small staging buffer that every copy reuses. A match registers its
 * textures while its level loads (SCENE/MATCH_TEXTURES.H). That load goes in runs of at most SYS_UPLOAD_STAGING_BYTES, each
 * finished before the next takes the buffer, so its size never grows with the level. A texture that turns up later is
 * staged at once and its copy is recorded into the command buffer of the next frame drawn, before its passes read it: that
 * copy costs no submit of its own and no wait for the GPU.
 */
#ifndef SYS_GPU_UPLOAD_H
#define SYS_GPU_UPLOAD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "renderer/r_public.h"

struct SDL_GPUCommandBuffer;
struct SDL_GPUDevice;
struct SDL_GPUTexture;
struct SDL_GPUTransferBuffer;
struct SysTextureCopy;

/** The size of the staging buffer. A texture larger than it goes in several copies of whole rows. SDL keeps one more buffer
 * of this size for each frame in flight that carries a copy. */
#define SYS_UPLOAD_STAGING_BYTES UINT32_C(262144)

/** The textures made before the GPU is waited for. SDL submits a command buffer with a fence for each one, and a driver has no
 * more than about a thousand of those at once. */
#define SYS_UPLOAD_TEXTURES_AT_ONCE 256u

/** The widest texture whose row fits the staging buffer, in pixels. */
#define SYS_UPLOAD_WIDEST (SYS_UPLOAD_STAGING_BYTES / 4u)

/** The staging buffer and the copies that wait for a command buffer. Zero is empty. Only the thread that owns the device
 * touches it. */
typedef struct SysTextureUploads {
    struct SDL_GPUTransferBuffer *staging;
    unsigned char *mapped; /* the staging memory while pixels are written, else NULL */
    struct SysTextureCopy *copies;
    size_t count, capacity;
    uint32_t used; /* bytes of the staging buffer the waiting copies hold */
    uint64_t runs; /* how many runs went on their own because the buffer was full */
} SysTextureUploads;

/**
 * Counts the mip levels of a texture down to one pixel.
 *
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @return Level count, at least 1.
 */
uint32_t Sys_TextureLevels(uint32_t width, uint32_t height);

/**
 * Adds up the RGBA8 bytes of every mip level of a texture.
 *
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @return The bytes.
 */
uint64_t Sys_TextureBytes(uint32_t width, uint32_t height);

/**
 * Stages the pixels of new textures with their mip chains. The sources may go once this returns. Whenever the staging buffer
 * is full, the copies in it are finished and the buffer is used again.
 *
 * @param uploads The waiting copies.
 * @param device The device.
 * @param textures The created textures.
 * @param sources Their pixels, each at most SYS_UPLOAD_WIDEST wide.
 * @param count How many there are.
 * @return True when all are staged. After false the caller drops the textures it releases.
 */
[[nodiscard]] bool Sys_TextureUploadsStage(SysTextureUploads *uploads, struct SDL_GPUDevice *device,
                                           struct SDL_GPUTexture *const *textures, const R_Texture *sources, size_t count);

/**
 * Sends the waiting copies on their own and waits until the GPU has done all that was submitted for them, the making of their
 * textures too. With none waiting nothing is sent.
 *
 * Every submit of the device other than the frame that records the copies calls this first. SDL 3.2.28 may move the
 * staging buffer at a submit to defragment memory and does not copy its contents (VULKAN_INTERNAL_DefragmentMemory), so
 * a copy that still waits would then read other memory.
 *
 * @param uploads The waiting copies, none afterwards.
 * @param device The device.
 * @return True when the GPU is done with them.
 */
[[nodiscard]] bool Sys_TextureUploadsFinish(SysTextureUploads *uploads, struct SDL_GPUDevice *device);

/**
 * Records every waiting copy into a command buffer outside of any pass.
 *
 * @param uploads The waiting copies, none afterwards.
 * @param buffer The command buffer whose later passes read the textures.
 * @return True when recorded or when there was none. After false the copies still wait.
 */
[[nodiscard]] bool Sys_TextureUploadsRecord(SysTextureUploads *uploads, struct SDL_GPUCommandBuffer *buffer);

/**
 * Forgets the waiting copies of a texture that is about to be released.
 *
 * @param uploads The waiting copies.
 * @param texture The texture.
 */
void Sys_TextureUploadsDrop(SysTextureUploads *uploads, const struct SDL_GPUTexture *texture);

/**
 * Forgets every waiting copy and releases the staging buffer.
 *
 * @param uploads The waiting copies, empty afterwards.
 * @param device The device, still open.
 */
void Sys_TextureUploadsClear(SysTextureUploads *uploads, struct SDL_GPUDevice *device);

#endif
