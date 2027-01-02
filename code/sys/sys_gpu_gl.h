/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The OpenGL ES device under sys_video.c, for every version of OpenGL ES. This layer is the Sys_GpuDevice. It owns the
 * context, the thread that holds it, the texture set of the frame, the capture and the stats. A version (sys_gpu_gles2.c or
 * sys_gpu_gles3.c, one of them in a program) owns its programs, buffers and targets, and every call it gets runs with the context current.
 *
 * It uses OpenGL ES 2.0 alone. GL names are plain unsigned numbers here, so a version includes the GL header of its own.
 *
 * The GL context is current on one thread at a time. bind_thread and unbind_thread hand it over (r_smp), and a call made on a
 * thread that holds nothing takes the context for the length of the call and gives it back.
 *
 * A profile build times the GPU passes of a frame. This layer owns the timer, and a version names its passes on Sys_GlPasses with
 * MOTECH_GL_PASS_BEGIN and MOTECH_GL_PASS_END.
 */
#ifndef SYS_GPU_GL_H
#define SYS_GPU_GL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "renderer/r_present.h"
#include "renderer/r_public.h"
#include "sys_gpu.h"
#include "sys_gpu_material.h"
#include "motech_profiler_gl.h"

/** One texture of the set. */
typedef struct SysGlTexture {
    unsigned name;
    uint32_t sampling; /* how the version last set the texture to be sampled, 0 before it did */
    uint64_t serial;   /* what the texture holds (R_Texture.serial) */
} SysGlTexture;

/** The textures of the frame's table and the white image of a draw without one. */
typedef struct SysGlTextures {
    SysGlTexture *set;
    size_t count;
    SysGlTexture white;
} SysGlTextures;

/** One picture read back: tightly packed RGB rows from the top, in memory freed with SDL_free. */
typedef struct SysGlPicture {
    unsigned char *rgb;
    int width, height;
} SysGlPicture;

/** Where the copy of an armed capture stands. */
typedef enum { SYS_GL_COPY_WAITS, SYS_GL_COPY_DONE, SYS_GL_COPY_FAILED } SysGlCopy;

/** One version of OpenGL ES. A call that fails has said why through Sys_VideoFail. */
typedef struct SysGlVersion {
    const char *name;
    const char *needs; /* what the machine must offer, in a sentence for the player */
    int major;
    bool draws_lights;
    bool shows_filters; /* the target is shown through the filters of MoTech */
    /** Makes the programs, the buffers and the samplers. */
    bool (*open)(void);
    /** Deletes every object of the version and forgets every setting. */
    void (*close)(void);
    /** The largest edge of a target. */
    int (*edge_most)(void);
    /** The most samples of a target, 1 for none. */
    uint32_t (*samples_most)(void);
    /** Counts the programs made since the opening. */
    uint64_t (*programs_made)(void);
    /** Makes the targets of the picture. */
    bool (*target)(uint32_t width, uint32_t height, uint32_t samples);
    /** Draws a list with at least one pass into the target. */
    bool (*draw)(const R_CommandList *commands, const Sys_GpuPicture *picture, SysGlTextures *textures);
    /** Shows the target in the window over black, its shape kept, and swaps. */
    bool (*show)(int window_width, int window_height);
    /** Reads the target, waiting for the GPU. */
    bool (*read)(SysGlPicture *out);
    /** Starts the copy of the target that copied gives later. */
    bool (*copy)(void);
    /** Gives the copy when it is done, never waiting. A copy that is done or failed is forgotten. */
    SysGlCopy (*copied)(SysGlPicture *out);
} SysGlVersion;

/** The text of one stage: the lines a version writes for it and the body it embeds, which has no end mark. */
typedef struct SysGlStage {
    const char *head;
    const unsigned char *body;
    size_t body_size;
} SysGlStage;

/**
 * Gives the size of the window in pixels.
 * @param width Receives the width.
 * @param height Receives the height.
 * @return True when the window has pixels.
 */
[[nodiscard]] bool Sys_GlWindowSize(int *width, int *height);

/**
 * Shows what the window's own framebuffer holds.
 * @return True when swapped. False has said why.
 */
[[nodiscard]] bool Sys_GlSwap(void);

#if MOTECH_PROFILE
/**
 * Gives the timer of the GPU passes, which only a mark of a pass reads.
 * @return The timer, or NULL for a context without one.
 */
[[nodiscard]] MoTechGlPasses *Sys_GlPasses(void);
#endif

/** The version this program is built with, which the version's file defines. */
extern const SysGlVersion sys_gl_version;

/**
 * Names the GL error in a failed step and records it.
 * @param stage The step that failed.
 * @return Always false.
 */
bool Sys_GlFail(const char *stage);

/**
 * Compiles and links a program and logs what the driver says when it refuses.
 * @param vertex The vertex stage.
 * @param fragment The fragment stage.
 * @param attributes The names of the vertex attributes in the order of their places, ended by a nullptr.
 * @return The program, or 0.
 */
[[nodiscard]] unsigned Sys_GlProgram(const SysGlStage *vertex, const SysGlStage *fragment, const char *const *attributes);

/**
 * Finds the texture of a material.
 * @param textures The set.
 * @param index Index in the table of the frame, or R_TEXTURE_NONE for the white image.
 * @return The texture.
 */
static inline SysGlTexture *Sys_GlTextureOf(SysGlTextures *textures, uint32_t index) {
    return index == R_TEXTURE_NONE ? &textures->white : &textures->set[index];
}

/**
 * Finds the composite pass of a list with a world size.
 * @param commands The list.
 * @param at Receives the index of the pass, or the pass count of a list without a world size.
 * @return False, said through Sys_VideoFail, for a world size without a composite pass.
 */
[[nodiscard]] bool Sys_GlCompositeAt(const R_CommandList *commands, size_t *at);

/**
 * Sets the viewport, the depth range and the scissor of a pass. Leaves the scissor test on.
 * @param plan Where it draws.
 * @param height Height of the target.
 */
void Sys_GlPlace(const R_PassTarget *plan, int height);

/**
 * Gives the matrix that draws the scene depth with the text of a shadow tile, whose rows run from the top. The turned picture
 * has its rows and its winding as the target has them.
 * @param to_clip Receives the matrix.
 * @param pass The pass.
 */
void Sys_GlSceneClip(float to_clip[16], const R_Pass *pass);

/**
 * Sets the viewport, the depth range and the scissor of a pass and clears what it clears. Leaves the scissor test on. A clear
 * turns the depth write on, so the state of the last batch is then no longer in force.
 * @param pass The pass.
 * @param plan Where it draws.
 * @param height Height of the target.
 * @param brightness What the clear colour is multiplied by.
 * @return True when it cleared.
 */
bool Sys_GlPassState(const R_Pass *pass, const R_PassTarget *plan, int height, float brightness);

/** The number that no draw state has: nothing is in force. */
#define SYS_GL_STATE_NONE UINT32_MAX

/**
 * Sets the depth test, the culling and the blend of a batch, unless they are in force.
 * @param state The draw state.
 * @param in_force The number of the state in force, updated. SYS_GL_STATE_NONE for none.
 */
void Sys_GlBatchState(const R_DrawState *state, uint32_t *in_force);

/**
 * Packs RGBA rows from the bottom (GL order) into RGB rows from the top.
 * @param packed Receives the RGB rows.
 * @param rgba The RGBA rows.
 * @param width Width.
 * @param height Height.
 */
void Sys_GlPackRgb(unsigned char *packed, const unsigned char *rgba, int width, int height);

/**
 * Reads the bound framebuffer.
 * @param out Receives the picture.
 * @param width Its width.
 * @param height Its height.
 * @return True when read.
 */
[[nodiscard]] bool Sys_GlRead(SysGlPicture *out, int width, int height);

/** The bytes of one vertex of a colour stream. */
enum { SYS_GL_COLOUR_BYTES = 4 * sizeof(float) };

/** What Sys_GlKeptSync asks of a device. */
typedef struct SysGlKept {
    /** Finds an uploaded mesh: gives the revision its colour buffer holds, and that buffer, or NULL for one not uploaded. */
    uint64_t *(*find)(uint32_t id, uint32_t *buffer);
    /** Uploads a mesh, once. */
    bool (*upload)(const R_WorldData *data);
} SysGlKept;

/**
 * Sends the colours of a run of vertices to the bound colour buffer.
 *
 * @param data The mesh.
 * @param range The run.
 * @return True when sent.
 */
bool Sys_GlColoursSend(const R_WorldData *data, R_VertexRange range);

/**
 * Brings the static meshes of a frame to the device: uploads new ones once, and the colours that changed.
 *
 * @param commands The frame.
 * @param kept How the device keeps them.
 * @return True when every static mesh of the frame is there.
 */
bool Sys_GlKeptSync(const R_CommandList *commands, const SysGlKept *kept);

#endif
