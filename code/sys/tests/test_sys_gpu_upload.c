/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The copies of new textures (sys/sys_gpu_upload.h) over a faked SDL GPU: a texture that turns up in a match joins the frame
 * drawn next with no submit and no wait, a load of any size goes through one staging buffer of a fixed size, a texture
 * larger than that buffer arrives whole, the mip chain is right, nothing is lost or released twice, and the pixels of an
 * arena that unloads before its upload are still there to copy. */
#include "sys/sys_gpu_upload.h"

#include <SDL3/SDL_gpu.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "renderer/r_draw.h"
#include "renderer/r_level_light.h"
#include "sys/sys_thread.h"
#include "test_check.h"

enum { TEXTURES = 64, LEVELS = 12, SIDE = 64, MATCH_FRAMES = 3600, NEW_EVERY = 47, PICTURE_SIDE = 1024, REGIONS = 8192 };

/* Declares fake_<symbol> under the name the linker gives the wrapped symbol, so no C
 * identifier here is reserved. */
#define FAKE(type, symbol, ...) type fake_##symbol(__VA_ARGS__) __asm__("__wrap_" #symbol)

/* A texture of the fake keeps the pixels copied to it, so a test can read back what arrived. */
typedef struct FakeTexture {
    unsigned char *level[LEVELS];
    uint32_t width, height;
} FakeTexture;

typedef struct Region {
    SDL_GPUTexture *texture;
    SDL_GPUTextureTransferInfo from;
    SDL_GPUTextureRegion to;
} Region;

static struct {
    unsigned char staging[SYS_UPLOAD_STAGING_BYTES];
    bool staging_live, mapped, busy; /* busy: a command buffer not known to be done reads the buffer */
    int buffers_made, buffers_released, cycles;
    int waits, submits, acquires, cancels, passes_begun, passes_open, fences;
    size_t regions, copied;
    Region region[REGIONS];
    bool refuse_pass, refuse_map, refuse_create, refuse_wait, refuse_submit;
} gpu;

static FakeTexture textures[TEXTURES];
static SDL_GPUDevice *const device = (SDL_GPUDevice *)&gpu;
static int frame_commands, run_commands, pass_mark, fence_mark;

/**
 * Gives a texture of the fake as SDL names it.
 * @param i Its number.
 * @return The texture.
 */
static SDL_GPUTexture *texture(size_t i) {
    return (SDL_GPUTexture *)&textures[i];
}

FAKE(SDL_GPUTransferBuffer *, SDL_CreateGPUTransferBuffer, SDL_GPUDevice *on,
     const SDL_GPUTransferBufferCreateInfo *info);

/**
 * Makes the one staging buffer, unless the test refuses it.
 * @param on The device.
 * @param info What is asked for.
 * @return The buffer, or null when refused.
 */
SDL_GPUTransferBuffer *fake_SDL_CreateGPUTransferBuffer(SDL_GPUDevice *on,
                                                        const SDL_GPUTransferBufferCreateInfo *info) {
    Test_Check(on == device && info->usage == SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, "staging memory of the device");
    Test_Check(info->size == SYS_UPLOAD_STAGING_BYTES, "the staging buffer has its one fixed size");
    if (gpu.refuse_create)
        return nullptr;
    Test_Check(!gpu.staging_live, "there is one staging buffer at a time");
    gpu.staging_live = true;
    ++gpu.buffers_made;
    return (SDL_GPUTransferBuffer *)gpu.staging;
}

FAKE(void *, SDL_MapGPUTransferBuffer, SDL_GPUDevice *on, SDL_GPUTransferBuffer *buffer, bool cycle);

/**
 * Opens the staging buffer. Memory that a frame in flight reads has to be cycled.
 * @param on The device.
 * @param buffer The staging buffer.
 * @param cycle Whether SDL may give other memory.
 * @return The memory, or null when refused.
 */
void *fake_SDL_MapGPUTransferBuffer(SDL_GPUDevice *on, SDL_GPUTransferBuffer *buffer, bool cycle) {
    Test_Check(on == device && buffer == (SDL_GPUTransferBuffer *)gpu.staging && !gpu.mapped, "the buffer is opened once");
    if (gpu.refuse_map)
        return nullptr;
    Test_Check(cycle || !gpu.busy, "memory that a frame in flight reads is never written");
    if (cycle && gpu.busy) {
        ++gpu.cycles;
        gpu.busy = false;
    }
    gpu.mapped = true;
    return gpu.staging;
}

FAKE(void, SDL_UnmapGPUTransferBuffer, SDL_GPUDevice *on, SDL_GPUTransferBuffer *buffer);

/**
 * Closes the staging buffer.
 * @param on The device.
 * @param buffer The staging buffer.
 */
void fake_SDL_UnmapGPUTransferBuffer(SDL_GPUDevice *on, SDL_GPUTransferBuffer *buffer) {
    Test_Check(on == device && buffer == (SDL_GPUTransferBuffer *)gpu.staging && gpu.mapped, "an open buffer is closed");
    gpu.mapped = false;
}

FAKE(void, SDL_ReleaseGPUTransferBuffer, SDL_GPUDevice *on, SDL_GPUTransferBuffer *buffer);

/**
 * Releases the staging buffer, once and closed.
 * @param on The device.
 * @param buffer The staging buffer.
 */
void fake_SDL_ReleaseGPUTransferBuffer(SDL_GPUDevice *on, SDL_GPUTransferBuffer *buffer) {
    Test_Check(on == device && buffer == (SDL_GPUTransferBuffer *)gpu.staging && gpu.staging_live && !gpu.mapped,
               "a closed buffer is released once");
    gpu.staging_live = false;
    ++gpu.buffers_released;
}

FAKE(SDL_GPUCopyPass *, SDL_BeginGPUCopyPass, SDL_GPUCommandBuffer *buffer);

/**
 * Begins a copy pass, unless the test refuses it.
 * @param buffer The command buffer of the frame or of a run.
 * @return The pass, or null when refused.
 */
SDL_GPUCopyPass *fake_SDL_BeginGPUCopyPass(SDL_GPUCommandBuffer *buffer) {
    Test_Check(buffer == (SDL_GPUCommandBuffer *)&frame_commands || buffer == (SDL_GPUCommandBuffer *)&run_commands,
               "a command buffer that is open");
    if (gpu.refuse_pass)
        return nullptr;
    ++gpu.passes_begun;
    ++gpu.passes_open;
    return (SDL_GPUCopyPass *)&pass_mark;
}

FAKE(void, SDL_EndGPUCopyPass, SDL_GPUCopyPass *pass);

/**
 * Ends the copy pass. The GPU reads the staging buffer from here on.
 * @param pass The open pass.
 */
void fake_SDL_EndGPUCopyPass(SDL_GPUCopyPass *pass) {
    Test_Check(pass == (SDL_GPUCopyPass *)&pass_mark && gpu.passes_open == 1, "the open pass ends");
    --gpu.passes_open;
    gpu.busy = true;
}

/* Carries the copy out at once, which is what the GPU makes of it as long as nobody writes the memory before it is done. */
FAKE(void, SDL_UploadToGPUTexture, SDL_GPUCopyPass *pass, const SDL_GPUTextureTransferInfo *from,
     const SDL_GPUTextureRegion *to, bool cycle);

/**
 * Carries the copy out at once, which is what the GPU makes of it as long as nobody writes the
 * memory before it is done.
 * @param pass The open pass.
 * @param from Where the pixels stand.
 * @param to Where they go.
 * @param cycle Whether the texture may be cycled, which no copy here asks for.
 */
void fake_SDL_UploadToGPUTexture(SDL_GPUCopyPass *pass, const SDL_GPUTextureTransferInfo *from,
                                 const SDL_GPUTextureRegion *to, bool cycle) {
    Test_Check(pass == (SDL_GPUCopyPass *)&pass_mark && !cycle && gpu.regions < REGIONS, "a copy inside the pass");
    Test_Check(!gpu.mapped, "the pixels are written before the copy");
    const size_t bytes = (size_t)to->w * to->h * 4u;
    Test_Check(from->offset % 4u == 0 && from->offset + bytes <= SYS_UPLOAD_STAGING_BYTES, "a copy stays inside the buffer");
    Test_Check(from->pixels_per_row == to->w && from->rows_per_layer == to->h && to->x == 0 && to->d == 1, "whole rows");
    gpu.region[gpu.regions++] = (Region){to->texture, *from, *to};
    gpu.copied += bytes;
    FakeTexture *const target = (FakeTexture *)to->texture;
    if (target->level[to->mip_level])
        memcpy(target->level[to->mip_level] + (size_t)to->y * to->w * 4u, gpu.staging + from->offset, bytes);
}

FAKE(SDL_GPUCommandBuffer *, SDL_AcquireGPUCommandBuffer, SDL_GPUDevice *on);

/**
 * Gives the command buffer of a run of its own.
 * @param on The device.
 * @return The command buffer.
 */
SDL_GPUCommandBuffer *fake_SDL_AcquireGPUCommandBuffer(SDL_GPUDevice *on) {
    Test_Check(on == device, "a command buffer of the device");
    ++gpu.acquires;
    return (SDL_GPUCommandBuffer *)&run_commands;
}

FAKE(bool, SDL_CancelGPUCommandBuffer, SDL_GPUCommandBuffer *buffer);

/**
 * Counts a cancelled run.
 * @param buffer The command buffer of the run.
 * @return True.
 */
bool fake_SDL_CancelGPUCommandBuffer(SDL_GPUCommandBuffer *buffer) {
    Test_Check(buffer == (SDL_GPUCommandBuffer *)&run_commands, "only a run of its own is cancelled");
    ++gpu.cancels;
    return true;
}

FAKE(SDL_GPUFence *, SDL_SubmitGPUCommandBufferAndAcquireFence, SDL_GPUCommandBuffer *buffer);

/**
 * Counts a run that is sent, unless the test refuses it.
 * @param buffer The command buffer of the run.
 * @return Its fence, or null when refused.
 */
SDL_GPUFence *fake_SDL_SubmitGPUCommandBufferAndAcquireFence(SDL_GPUCommandBuffer *buffer) {
    Test_Check(buffer == (SDL_GPUCommandBuffer *)&run_commands, "the frame is never submitted here");
    ++gpu.submits;
    if (gpu.refuse_submit)
        return nullptr;
    ++gpu.fences;
    return (SDL_GPUFence *)&fence_mark;
}

FAKE(bool, SDL_WaitForGPUFences, SDL_GPUDevice *on, bool all, SDL_GPUFence *const *fences, Uint32 count);

/**
 * Counts a wait, after which the GPU reads the staging buffer no more.
 * @param on The device.
 * @param all Whether every fence is waited for.
 * @param fences The fence of the run.
 * @param count How many there are.
 * @return False when the test refuses it.
 */
bool fake_SDL_WaitForGPUFences(SDL_GPUDevice *on, bool all, SDL_GPUFence *const *fences, Uint32 count) {
    Test_Check(on == device && all && count == 1 && fences[0] == (SDL_GPUFence *)&fence_mark, "the fence of the run");
    ++gpu.waits;
    gpu.busy = false;
    return !gpu.refuse_wait;
}

FAKE(void, SDL_ReleaseGPUFence, SDL_GPUDevice *on, SDL_GPUFence *fence);

/**
 * Takes the fence of a run back.
 * @param on The device.
 * @param fence The fence.
 */
void fake_SDL_ReleaseGPUFence(SDL_GPUDevice *on, SDL_GPUFence *fence) {
    Test_Check(on == device && fence == (SDL_GPUFence *)&fence_mark, "the fence of the run is released");
    --gpu.fences;
}

static unsigned char pixels[PICTURE_SIDE * PICTURE_SIDE * 4];

/**
 * Gives a source over the shared pixels.
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @return The source.
 */
static R_Texture picture(uint32_t width, uint32_t height) {
    R_Texture out = {0};
    out.width = width;
    out.height = height;
    out.rgba8 = pixels;
    return out;
}

/**
 * Stages one texture.
 * @param uploads The waiting copies.
 * @param i The number of the texture.
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @return What the staging answered.
 */
static bool stage(SysTextureUploads *uploads, size_t i, uint32_t width, uint32_t height) {
    SDL_GPUTexture *const target = texture(i);
    const R_Texture source = picture(width, height);
    return Sys_TextureUploadsStage(uploads, device, &target, &source, 1);
}

/**
 * Records the waiting copies into the command buffer of the frame.
 * @param uploads The waiting copies.
 * @return What the recording answered.
 */
static bool record(SysTextureUploads *uploads) {
    return Sys_TextureUploadsRecord(uploads, (SDL_GPUCommandBuffer *)&frame_commands);
}

/**
 * Closes the uploads and checks that every buffer, fence and pass went back.
 * @param uploads The waiting copies.
 */
static void close_and_forget(SysTextureUploads *uploads) {
    Sys_TextureUploadsClear(uploads, device);
    Test_Check(uploads->count == 0 && !uploads->copies && !uploads->staging, "cleared uploads are empty");
    Test_Check(gpu.buffers_made == gpu.buffers_released && !gpu.staging_live, "the staging buffer goes back once");
    Test_Check(gpu.fences == 0 && gpu.passes_open == 0 && !gpu.mapped, "nothing is left open");
    memset(&gpu, 0, sizeof gpu);
}

/**
 * A minute of a match at 60 pictures a second in which something new comes into view every 0.8
 * seconds makes no submit and no wait.
 */
static void test_match_never_waits(void) {
    SysTextureUploads uploads = {0};
    size_t shown = 0;
    for (int frame = 0; frame < MATCH_FRAMES; ++frame) {
        const bool found = frame % NEW_EVERY == 0;
        if (found) {
            /* Catch up ticks build several frames before one is drawn, and each may show something new. */
            Test_Check(stage(&uploads, shown % TEXTURES, SIDE, SIDE), "the first is staged");
            Test_Check(stage(&uploads, (shown + 1) % TEXTURES, SIDE / 2, SIDE), "the second is staged beside it");
            shown += 2;
        }
        gpu.regions = 0;
        const int passes = gpu.passes_begun;
        Test_Check(record(&uploads) && uploads.count == 0 && uploads.used == 0, "the frame takes what waits");
        Test_Check(gpu.passes_begun - passes == (found ? 1 : 0), "a frame with nothing new opens no pass");
        Test_Check(gpu.regions == (found ? 14u : 0u), "every level of both goes with the frame that shows them");
    }
    Test_Check(gpu.waits == 0, "no copy of a match waits for a fence");
    Test_Check(gpu.submits == 0 && gpu.acquires == 0 && uploads.runs == 0, "no copy of a match is a submit of its own");
    Test_Check(gpu.buffers_made == 1 && gpu.cycles > 0, "every copy reuses one buffer, turned over behind a frame in flight");
    close_and_forget(&uploads);
}

/** The textures of a level, several times the staging buffer, go through one buffer. */
static void test_level_load_is_bounded(void) {
    SysTextureUploads uploads = {0};
    uint64_t bytes = 0;
    for (size_t i = 0; i < TEXTURES; ++i) {
        const uint32_t side = i % 2 ? 128u : 256u;
        Test_Check(stage(&uploads, i, side, side), "a texture of a level is staged");
        Test_Check(uploads.used <= SYS_UPLOAD_STAGING_BYTES, "the staging memory keeps its bound");
        bytes += Sys_TextureBytes(side, side);
    }
    Test_Check(bytes > (uint64_t)SYS_UPLOAD_STAGING_BYTES * 8u, "the level is many times the buffer");
    Test_Check(gpu.buffers_made == 1 && gpu.cycles == 0, "a load of any size takes one buffer");
    Test_Check(gpu.submits == gpu.waits && (uint64_t)gpu.submits == uploads.runs, "each full run is finished before the next");
    Test_Check(uploads.runs <= bytes / SYS_UPLOAD_STAGING_BYTES + 2u, "a run goes only when the buffer is full");
    const int waits = gpu.waits;
    Test_Check(record(&uploads) && gpu.waits == waits, "the last run goes with the frame and waits for nothing");
    Test_Check(gpu.copied == bytes, "every byte of every level is copied once");
    close_and_forget(&uploads);
}

/** One picture of 4 MiB, sixteen times the buffer, is read back level by level. */
static void test_large_texture_arrives_whole(void) {
    SysTextureUploads uploads = {0};
    for (size_t i = 0; i < sizeof pixels; ++i)
        pixels[i] = (unsigned char)(i * 7u + i / 4096u);
    uint32_t side = PICTURE_SIDE;
    const uint32_t levels = Sys_TextureLevels(PICTURE_SIDE, PICTURE_SIDE);
    for (uint32_t i = 0; i < levels; ++i, side /= 2u) {
        textures[0].level[i] = calloc((size_t)side * side, 4u);
        Test_Check(textures[0].level[i] != nullptr, "memory of the fake");
    }
    Test_Check(stage(&uploads, 0, PICTURE_SIDE, PICTURE_SIDE) && record(&uploads), "a texture past the buffer goes up");
    Test_Check(gpu.buffers_made == 1 && gpu.copied == Sys_TextureBytes(PICTURE_SIDE, PICTURE_SIDE), "through the one buffer");
    Test_Check(memcmp(textures[0].level[0], pixels, sizeof pixels) == 0, "the picture arrives byte for byte");
    side = PICTURE_SIDE;
    for (uint32_t i = 1; i < levels; ++i, side /= 2u) {
        const unsigned char *const above = textures[0].level[i - 1u];
        const size_t last = (size_t)(side / 2u) * (side / 2u) - 1u;
        const size_t corner = (size_t)side * side - 1u;
        const unsigned mean = ((unsigned)above[(corner - side - 1u) * 4u] + above[(corner - side) * 4u] +
                               above[(corner - 1u) * 4u] + above[corner * 4u] + 2u) / 4u;
        Test_Check(textures[0].level[i][last * 4u] == mean, "the last pixel of a level is the mean of the four over it");
    }
    for (uint32_t i = 0; i < levels; ++i) {
        free(textures[0].level[i]);
        textures[0].level[i] = nullptr;
    }
    Test_Check(!stage(&uploads, 1, SYS_UPLOAD_WIDEST + 1u, 1), "a row wider than the buffer is refused");
    close_and_forget(&uploads);
}

/**
 * A pixel of a level is the mean of the four over it, and the sizes of odd and thin textures are
 * right.
 */
static void test_mip_chain(void) {
    static const unsigned char wide[3 * 2 * 4] = {0,  10, 20, 255, 4,  10, 20, 255, 100, 0, 0, 0,
                                                  8,  10, 20, 255, 13, 10, 24, 255, 50,  0, 0, 2};
    static const unsigned char mean[4] = {6, 10, 21, 255};
    SysTextureUploads uploads = {0};
    SDL_GPUTexture *const target = texture(0);
    R_Texture source = picture(3, 2);
    source.rgba8 = wide;
    Test_Check(Sys_TextureLevels(3, 2) == 2 && Sys_TextureBytes(3, 2) == 28 && Sys_TextureLevels(1, 1) == 1, "the sizes");
    Test_Check(Sys_TextureLevels(1, 8) == 4 && Sys_TextureBytes(1, 8) == 60, "a thin texture halves its long side alone");
    Test_Check(Sys_TextureUploadsStage(&uploads, device, &target, &source, 1), "staged");
    Test_Check(memcmp(gpu.staging, wide, sizeof wide) == 0 && memcmp(gpu.staging + sizeof wide, mean, sizeof mean) == 0,
               "the level below is the mean of the four pixels over it");
    Test_Check(record(&uploads) && gpu.regions == 2 && gpu.region[1].texture == target, "both levels are copied");
    Test_Check(gpu.region[1].to.mip_level == 1 && gpu.region[1].to.w == 1 && gpu.region[1].to.h == 1 &&
                   gpu.region[1].from.offset == sizeof wide,
               "the second level comes from behind the first");
    close_and_forget(&uploads);
}

/** A texture released before its frame takes only its own copies along. */
static void test_released_texture_is_dropped(void) {
    SysTextureUploads uploads = {0};
    for (size_t i = 0; i < 3; ++i)
        Test_Check(stage(&uploads, i, 2, 2), "staged");
    Sys_TextureUploadsDrop(&uploads, texture(1));
    Sys_TextureUploadsDrop(&uploads, texture(9));
    Test_Check(uploads.count == 4, "both levels of the one go and an unknown texture is none");
    Test_Check(record(&uploads) && gpu.regions == 4 && gpu.region[0].texture == texture(0) &&
                   gpu.region[2].texture == texture(2),
               "the others are copied");
    Test_Check(stage(&uploads, 3, 2, 2), "staged again");
    Sys_TextureUploadsDrop(&uploads, texture(3));
    Test_Check(uploads.count == 0 && uploads.used == 0, "the buffer is empty once its last copy went");
    close_and_forget(&uploads);
}

/**
 * A submit of the device may move the staging buffer without its contents. Finishing first, as every other submit does,
 * leaves the texture with its own pixels, and with nothing waiting it sends nothing.
 */
static void test_finished_before_another_submit(void) {
    static unsigned char pixel[4] = {12, 34, 56, 255};
    SysTextureUploads uploads = {0};
    SDL_GPUTexture *const target = texture(0);
    R_Texture source = picture(1, 1);
    source.rgba8 = pixel;
    unsigned char arrived[sizeof pixel] = {0};
    textures[0].level[0] = arrived;
    Test_Check(Sys_TextureUploadsStage(&uploads, device, &target, &source, 1), "staged");
    const int sent = gpu.submits;
    Test_Check(Sys_TextureUploadsFinish(&uploads, device) && gpu.submits == sent + 1 && uploads.count == 0,
               "the waiting copy goes before the other submit");
    memset(gpu.staging, 0xCD, sizeof pixel); /* the other submit moves the buffer */
    Test_Check(memcmp(arrived, pixel, sizeof pixel) == 0, "the texture holds its own pixels");
    Test_Check(Sys_TextureUploadsFinish(&uploads, device) && gpu.submits == sent + 1, "nothing waiting, nothing sent");
    textures[0].level[0] = nullptr;
    close_and_forget(&uploads);
}

/** Every step the GPU can refuse makes the upload fail and leaves nothing open. */
static void test_refusals(void) {
    SysTextureUploads uploads = {0};
    gpu.refuse_create = true;
    Test_Check(!stage(&uploads, 0, 1, 1) && uploads.count == 0, "no staging memory");
    gpu.refuse_create = false;
    gpu.refuse_map = true;
    Test_Check(!stage(&uploads, 0, 1, 1) && uploads.count == 0, "memory that does not open");
    gpu.refuse_map = false;
    Test_Check(stage(&uploads, 0, 1, 1), "staged after the refusals");
    gpu.refuse_pass = true;
    Test_Check(!record(&uploads) && uploads.count == 1, "a copy with no pass still waits");
    Test_Check(!stage(&uploads, 1, 256, 256) && gpu.cancels == 1, "a run with no pass is cancelled");
    gpu.refuse_pass = false;
    gpu.refuse_submit = true;
    Test_Check(!stage(&uploads, 2, 512, 512), "a run that is not taken fails");
    gpu.refuse_submit = false;
    gpu.refuse_wait = true;
    Test_Check(!stage(&uploads, 3, 512, 512), "a run that does not finish fails");
    close_and_forget(&uploads);
}

enum { ARENA_SIDE = 256, ARENA_BYTES = ARENA_SIDE * ARENA_SIDE * 4, ARENA_IMAGES = 2, ARENA_ROUNDS = 8 };

/** The light of an arena that the worker reads for its preview. */
typedef struct Arena {
    uint32_t number; /* 1 and up */
    R_LevelLight *light;
} Arena;

/**
 * Gives one byte of an image of an arena. No two images of any arenas are alike.
 * @param number The arena.
 * @param image 0 for its light and 1 for its visibility.
 * @param i The byte.
 * @return Its value.
 */
static unsigned char arena_byte(uint32_t number, uint32_t image, size_t i) {
    if (i % 4u == 0)
        return (unsigned char)number;
    if (i % 4u == 1u)
        return (unsigned char)((number >> 8u) * 2u + image);
    return (unsigned char)(i * 7u + number);
}

/**
 * Makes an image of an arena.
 * @param number The arena.
 * @param image Which of its images.
 * @return The image. The bake owns it.
 */
static Pack_Image arena_image(uint32_t number, uint32_t image) {
    Pack_Image out = {.width = ARENA_SIDE, .height = ARENA_SIDE};
    out.rgba = malloc(ARENA_BYTES);
    Test_Check(out.rgba != nullptr, "memory for an image of an arena");
    for (size_t i = 0; i < ARENA_BYTES; ++i)
        out.rgba[i] = arena_byte(number, image, i);
    return out;
}

/**
 * Worker body: reads the light of an arena, which registers its images.
 * @param context The Arena.
 * @return The status of the light.
 */
static int read_arena(void *context) {
    Arena *const arena = context;
    const Pack_LightProfile profile = {0};
    Pack_BakedLight bake = {.exposure = 1.0f, .ceiling = 1.0f, .piece_count = 1, .light_scale = 1.0f};
    bake.pieces = calloc(1, sizeof *bake.pieces);
    bake.light = arena_image(arena->number, 0);
    bake.visibility = arena_image(arena->number, 1);
    bake.air = (Pack_LightProbes){.step = {1.0f, 1.0f, 1.0f}, .count = {1, 1, 1}, .sky_scale = 1.0f, .bounce_scale = 1.0f};
    bake.air.probes = calloc(37, 1);
    Test_Check(bake.pieces && bake.air.probes, "memory for a small bake");
    return R_LevelLightMake(arena->number, &profile, &bake, &arena->light);
}

/**
 * Has the worker read the next arena, to its end.
 * @param arena The arena. Its light left before.
 */
static void next_arena(Arena *arena) {
    ++arena->number;
    arena->light = nullptr;
    Sys_Thread *const worker = Sys_ThreadStart("arena", read_arena, arena);
    Test_Check(worker != nullptr, "the worker starts");
    Test_Check(Sys_ThreadJoin(worker) == MOTECH_OK && arena->light, "the light of the arena is made");
}

/**
 * Brings the table up to the registry, as a frame does before its upload.
 * @param build The table.
 */
static void table_up(R_Build *build) {
    R_CommandList none = {0};
    Test_Check(R_BuildPasses(&none, build, nullptr, 0, 64, 64, nullptr, R_TEXFILTER_HARDWARE), "the table is built");
    Test_Check(build->table_changed && build->first_new == 0 && build->table_count == ARENA_IMAGES,
               "both images of the arena are new to the table");
}

/**
 * Uploads the new textures of the table and checks what arrives.
 * @param uploads The waiting copies.
 * @param build The table.
 * @param number The arena the table was built with, or 0 for places that were empty then.
 */
static void table_upload(SysTextureUploads *uploads, const R_Build *build, uint32_t number) {
    static unsigned char arrived[ARENA_IMAGES][ARENA_BYTES];
    SDL_GPUTexture *targets[ARENA_IMAGES];
    memset(arrived, 0xee, sizeof arrived);
    for (size_t i = 0; i < ARENA_IMAGES; ++i) {
        textures[i] = (FakeTexture){.level = {arrived[i]}};
        targets[i] = texture(i);
    }
    gpu.regions = 0;
    Test_Check(Sys_TextureUploadsStage(uploads, device, targets, build->table, ARENA_IMAGES) && record(uploads),
               "the table is uploaded");
    size_t wrong = 0;
    for (uint32_t image = 0; image < ARENA_IMAGES; ++image) {
        const size_t bytes = number ? ARENA_BYTES : 4u;
        Test_Check((size_t)build->table[image].width * build->table[image].height * 4u == bytes, "the size of the source");
        for (size_t i = 0; i < bytes; ++i)
            wrong += arrived[image][i] == (number ? arena_byte(number, image, i) : 0u) ? 0u : 1u;
        textures[image] = (FakeTexture){0};
    }
    Test_Check(wrong == 0, "the pixels that arrive are those the table was built with");
}

/**
 * The cursor runs over the arenas of the map page. Between the table of a frame and its upload one arena unloads and the
 * worker registers the next in its place, both for a table that names the images of an arena and for one that names the empty
 * places of an arena that left. The upload copies what the table was built with every time.
 */
static void test_arena_cycling_keeps_its_sources(void) {
    SysTextureUploads uploads = {0};
    R_Build build = {0};
    Arena arena = {0};
    R_RegistryClear();
    next_arena(&arena);
    for (int round = 0; round < ARENA_ROUNDS; ++round) {
        table_up(&build);
        const uint32_t named = arena.number;
        R_LevelLightFree(arena.light);
        next_arena(&arena);
        table_upload(&uploads, &build, named);

        R_LevelLightFree(arena.light);
        table_up(&build);
        next_arena(&arena);
        table_upload(&uploads, &build, 0);
    }
    table_up(&build);
    R_LevelLightFree(arena.light);
    R_RegistryClear();
    table_upload(&uploads, &build, arena.number);
    R_BuildRelease(&build);
    close_and_forget(&uploads);
}

/**
 * Runs the tests.
 * @return EXIT_SUCCESS. A failed check stops the program.
 */
int main(void) {
    test_match_never_waits();
    test_level_load_is_bounded();
    test_large_texture_arrives_whole();
    test_mip_chain();
    test_released_texture_is_dropped();
    test_finished_before_another_submit();
    test_refusals();
    test_arena_cycling_keeps_its_sources();
    puts("sys_gpu_upload: ok");
    return EXIT_SUCCESS;
}
