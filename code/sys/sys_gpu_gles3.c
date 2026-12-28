/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Android GPU device: OpenGL ES 3.0 over the same shader bodies the desktop device compiles to SPIR-V.
 *
 * Clip depth arrives as 0 to 1 and is mapped to GL's -1 to 1 by the prologue's RW_CLIP, which also flips clip y, so a frame
 * is the same picture as the SDL_GPU device draws. Textures keep UV (0,0) at the first row. Frames render into an
 * offscreen target of the window size times the render scale (or a fixed size), optionally multisampled, resolved into a
 * plain target, and filtered to the window. A capture reads the resolved target, so it is the same on every screen. GLES
 * 3.0 has no storage buffers, so the lights and shadow tiles are RGBA32F data textures read with texelFetch, and the
 * normals of a lit pass are a vertex stream. Neither list has a fixed count.
 *
 * The GL context is current on one thread at a time. bind_thread and unbind_thread hand it over (r_smp), and a call
 * made on a thread that holds nothing takes the context for the length of the call and gives it back.
 */
#include "sys_gpu.h"
#include "sys_gpu_light.h"
#include "sys_local.h"
#include "sys_noise_seed.h"
#include "sys_video_policy.h"
#include "renderer/r_present.h"
#include "renderer/r_draw.h"
#include "renderer/r_public.h"
#include "shadow_frag.h"
#include "shadow_vert.h"
#include "triangle_frag.h"
#include "triangle_vert.h"
#include <GLES3/gl3.h>
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

static SDL_Window *window;
static SDL_GLContext context;
/* The thread the context is current on, 0 when none. */
static _Atomic SDL_ThreadID context_owner;
static GLuint program, vao, vertex_buffer, index_buffer, normal_buffer, camera_block, material_block;
static GLuint samplers[3][3][2];
/* One set of render targets. fbo holds the resolved colour (and a depth renderbuffer for the unsampled case). msaa_fbo
 * holds the multisampled colour and depth the passes draw into when MSAA is on. */
typedef struct GlTargets {
    GLuint fbo, color, depth;
    GLuint msaa_fbo, msaa_color_rb, msaa_depth_rb;
    int width, height, samples;
    bool ready;
} GlTargets;
/* full is what the capture and the present blit read. world holds the 3D picture of a frame with a world size, which the
 * frame's composite pass samples into full. */
static GlTargets full, world;
static GLuint white_texture;
static GLuint light_texture, tile_texture;
static GLsizei light_rows, tile_rows;
/* The shadow atlas: the bodies of the frame as its lights see them, one square a light and body (motech/shadow.h). */
static GLuint shadow_program, shadow_fbo, shadow_atlas, shadow_tile_block, shadow_cut_block;
static uint32_t shadow_side;
enum { kDataWidth = 1024 };
static GLuint *textures;
static uint64_t *texture_serials; /* what each texture holds (R_Texture.serial) */
static size_t texture_count;
static GLint color_location, light_location, tile_location, atlas_location, shadow_color_location;
static GLint bake_light_location, bake_visibility_location, normal_map_location;
static int max_texture_size = 4096, max_samples = 1;
static int swap_interval = 1;
static R_RenderStats last_stats;
/* The frames drawn and every scene texture made since the device opened, and the bytes of the ones it holds with their mip
 * levels. */
static uint64_t frames_drawn, textures_created, texture_bytes_held;
static bool has_stats;
/* An armed capture: a pixel pack buffer filled inside the frame, read once its fence has signalled. */
static GLuint armed_pbo;
static GLsync armed_sync;
static int armed_width, armed_height;
static bool armed_request;
/* Per pass offsets, kept across frames so a frame allocates nothing. */
static uint32_t *pass_scratch;
static size_t pass_scratch_capacity;

/**
 * Names the GL error in a failed step and records it.
 *
 * @param stage The step that failed.
 * @return Always false.
 */
static bool gl_fail(const char *stage) {
    char named[200];
    (void)snprintf(named, sizeof named, "%s (gl 0x%x)", stage, (unsigned)glGetError());
    return Sys_VideoFail(named);
}

/**
 * Makes the context current on the calling thread.
 *
 * @return True when current here.
 */
static bool context_take(void) {
    if (!context || !SDL_GL_MakeCurrent(window, context))
        return Sys_VideoFail("make the GL context current");
    atomic_store(&context_owner, SDL_GetCurrentThreadID());
    return true;
}

/**
 * Releases the context from the calling thread.
 */
static void context_release(void) {
    if (!context)
        return;
    (void)SDL_GL_MakeCurrent(window, NULL);
    atomic_store(&context_owner, 0);
}

/**
 * Holds the context for the length of one device call. A thread that already owns it keeps it, a thread that owns
 * nothing takes it and gives it back at the end, and a context held by another thread is a defect of the caller.
 */
typedef struct {
    bool temporary;
} ContextHold;

/**
 * Begins a hold.
 *
 * @param hold Receives whether the context was taken for this call only.
 * @return True when the context is current on this thread.
 */
static bool hold_begin(ContextHold *hold) {
    hold->temporary = false;
    if (!context)
        return Sys_VideoFail("the GL context does not exist");
    const SDL_ThreadID owner = atomic_load(&context_owner);
    if (owner == SDL_GetCurrentThreadID())
        return true;
    if (owner != 0)
        return Sys_VideoFail("the GL context is held by another thread");
    if (!context_take())
        return false;
    hold->temporary = true;
    return true;
}

/**
 * Ends a hold, giving the context back when it was taken for the call.
 *
 * @param hold The hold.
 */
static void hold_end(const ContextHold *hold) {
    if (hold->temporary)
        context_release();
}

/**
 * Compiles one embedded shader.
 *
 * @param type GL_VERTEX_SHADER or GL_FRAGMENT_SHADER.
 * @param bytes The shader text, not null terminated.
 * @param size Its length.
 * @return The shader, or 0 with the log written.
 */
static GLuint compile(GLenum type, const unsigned char *bytes, size_t size) {
    GLuint shader = glCreateShader(type);
    const char *source = (const char *)bytes;
    const GLint length = (GLint)size;
    glShaderSource(shader, 1, &source, &length);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof(log), NULL, log);
        Sys_Log(log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

/**
 * Links a program from two embedded shaders.
 *
 * @param vertex_bytes The vertex stage text.
 * @param vertex_size Its length.
 * @param fragment_bytes The fragment stage text.
 * @param fragment_size Its length.
 * @return The program, or 0 with the log written.
 */
static GLuint link_program(const unsigned char *vertex_bytes, size_t vertex_size, const unsigned char *fragment_bytes,
                           size_t fragment_size) {
    GLuint vertex = compile(GL_VERTEX_SHADER, vertex_bytes, vertex_size);
    GLuint fragment = compile(GL_FRAGMENT_SHADER, fragment_bytes, fragment_size);
    if (!vertex || !fragment) {
        if (vertex)
            glDeleteShader(vertex);
        if (fragment)
            glDeleteShader(fragment);
        return 0;
    }
    GLuint linked_program = glCreateProgram();
    glAttachShader(linked_program, vertex);
    glAttachShader(linked_program, fragment);
    glLinkProgram(linked_program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint linked = 0;
    glGetProgramiv(linked_program, GL_LINK_STATUS, &linked);
    if (!linked) {
        char log[1024];
        glGetProgramInfoLog(linked_program, sizeof(log), NULL, log);
        Sys_Log(log);
        glDeleteProgram(linked_program);
        return 0;
    }
    return linked_program;
}

/**
 * Deletes the textures and buffers of one set of targets. The framebuffer names stay for the next size.
 *
 * @param set The targets.
 */
static void delete_target(GlTargets *set) {
    if (set->color)
        glDeleteTextures(1, &set->color);
    if (set->depth)
        glDeleteRenderbuffers(1, &set->depth);
    if (set->msaa_color_rb)
        glDeleteRenderbuffers(1, &set->msaa_color_rb);
    if (set->msaa_depth_rb)
        glDeleteRenderbuffers(1, &set->msaa_depth_rb);
    set->color = set->depth = set->msaa_color_rb = set->msaa_depth_rb = 0;
    set->ready = false;
}

/**
 * Deletes one set of targets with its framebuffers.
 *
 * @param set The targets.
 */
static void release_targets(GlTargets *set) {
    delete_target(set);
    if (set->fbo)
        glDeleteFramebuffers(1, &set->fbo);
    if (set->msaa_fbo)
        glDeleteFramebuffers(1, &set->msaa_fbo);
    *set = (GlTargets){0};
}

/**
 * Makes the resolved target and the multisampled target.
 *
 * @param set The targets to replace.
 * @param width Target width.
 * @param height Target height.
 * @param msaa Sample count.
 * @return True when the targets are complete.
 */
static bool target_held(GlTargets *set, uint32_t width, uint32_t height, uint32_t msaa) {
    if (width > (uint32_t)max_texture_size || height > (uint32_t)max_texture_size)
        return Sys_VideoFail("render target larger than the device allows");
    delete_target(set);
    if (!set->fbo)
        glGenFramebuffers(1, &set->fbo);
    if (!set->msaa_fbo)
        glGenFramebuffers(1, &set->msaa_fbo);
    glGenTextures(1, &set->color);
    glBindTexture(GL_TEXTURE_2D, set->color);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)width, (GLsizei)height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glBindFramebuffer(GL_FRAMEBUFFER, set->fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, set->color, 0);
    glGenRenderbuffers(1, &set->depth);
    glBindRenderbuffer(GL_RENDERBUFFER, set->depth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, (GLsizei)width, (GLsizei)height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, set->depth);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        delete_target(set);
        return Sys_VideoFail("offscreen target incomplete");
    }
    if (msaa > 1) {
        glGenRenderbuffers(1, &set->msaa_color_rb);
        glBindRenderbuffer(GL_RENDERBUFFER, set->msaa_color_rb);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, (GLsizei)msaa, GL_RGBA8, (GLsizei)width, (GLsizei)height);
        glGenRenderbuffers(1, &set->msaa_depth_rb);
        glBindRenderbuffer(GL_RENDERBUFFER, set->msaa_depth_rb);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, (GLsizei)msaa, GL_DEPTH_COMPONENT24, (GLsizei)width,
                                         (GLsizei)height);
        glBindFramebuffer(GL_FRAMEBUFFER, set->msaa_fbo);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, set->msaa_color_rb);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, set->msaa_depth_rb);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            delete_target(set);
            return Sys_VideoFail("multisampled target incomplete");
        }
    }
    set->width = (int)width;
    set->height = (int)height;
    set->samples = (int)msaa;
    if (glGetError() != GL_NO_ERROR) {
        delete_target(set);
        return gl_fail("create render target");
    }
    set->ready = true;
    return true;
}

/**
 * Makes the render targets for a size and a sample count.
 *
 * @param width Target width.
 * @param height Target height.
 * @param msaa Sample count.
 * @return True when made.
 */
static bool gpu_target(uint32_t width, uint32_t height, uint32_t msaa) {
    ContextHold hold;
    if (!hold_begin(&hold))
        return false;
    const bool ok = target_held(&full, width, height, msaa);
    hold_end(&hold);
    return ok;
}

/**
 * Deletes the texture set and the white texture.
 */
static void release_textures(void) {
    if (textures && texture_count)
        glDeleteTextures((GLsizei)texture_count, textures);
    SDL_free(textures);
    SDL_free(texture_serials);
    textures = NULL;
    texture_serials = NULL;
    texture_count = 0;
    if (white_texture)
        glDeleteTextures(1, &white_texture);
    white_texture = 0;
}

/**
 * Uploads one RGBA8 image as a texture.
 *
 * @param rgba The pixels.
 * @param width Width.
 * @param height Height.
 * @return The texture name.
 */
static GLuint upload_image(const unsigned char *rgba, int width, int height) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    if (width > 1 || height > 1)
        glGenerateMipmap(GL_TEXTURE_2D);
    return texture;
}

/**
 * Replaces the texture set with mesh's textures, keeping the first keep that the current set already holds.
 *
 * @param mesh The mesh whose textures are the new set.
 * @param keep How many leading textures stay.
 * @return True when replaced.
 */
static bool upload_held(const R_Mesh *mesh, size_t keep) {
    if (keep > mesh->texture_count || keep > texture_count) {
        Sys_Log("video: kept textures are not in the current set");
        return false;
    }
    GLuint *next = NULL;
    uint64_t *serials = NULL;
    if (mesh->texture_count) {
        next = (GLuint *)SDL_calloc(mesh->texture_count, sizeof(*next));
        serials = SDL_calloc(mesh->texture_count, sizeof(*serials));
        if (!next || !serials) {
            SDL_free(next);
            SDL_free(serials);
            return Sys_VideoFail("allocate texture handles");
        }
    }
    uint64_t added = 0;
    for (size_t i = 0; i < mesh->texture_count; ++i) {
        const R_Texture *source = &mesh->textures[i];
        const bool held = source->serial != 0 && i < texture_count && texture_serials[i] == source->serial;
        serials[i] = source->serial;
        if (i < keep || held) {
            next[i] = textures[i];
            continue;
        }
        next[i] = upload_image(source->rgba8, (int)source->width, (int)source->height);
        ++added;
    }
    const unsigned char white[4] = {255, 255, 255, 255};
    GLuint next_white = upload_image(white, 1, 1);
    const bool uploaded = glGetError() == GL_NO_ERROR;
    /* What both sets hold leaves the one that goes. Deleting the name 0 does nothing. */
    GLuint *goes = uploaded ? textures : next;
    const GLuint *stays = uploaded ? next : textures;
    for (size_t i = 0; i < texture_count && i < mesh->texture_count; ++i)
        if (goes[i] == stays[i])
            goes[i] = 0;
    if (!uploaded) {
        if (mesh->texture_count)
            glDeleteTextures((GLsizei)mesh->texture_count, next);
        glDeleteTextures(1, &next_white);
        SDL_free(next);
        SDL_free(serials);
        return gl_fail("upload textures");
    }
    release_textures();
    textures = next;
    texture_serials = serials;
    texture_count = mesh->texture_count;
    white_texture = next_white;
    textures_created += added;
    texture_bytes_held = 0;
    for (size_t i = 0; i < mesh->texture_count; ++i)
        for (uint32_t w = mesh->textures[i].width, h = mesh->textures[i].height;; w = SDL_max(w / 2, 1u), h = SDL_max(h / 2, 1u)) {
            texture_bytes_held += (uint64_t)w * h * 4u;
            if (w <= 1 && h <= 1)
                break;
        }
    return true;
}

/**
 * Replaces the texture set under the context.
 *
 * @param mesh The mesh whose textures are the new set.
 * @param keep How many leading textures stay.
 * @return True when replaced.
 */
static bool gpu_upload(const R_Mesh *mesh, size_t keep) {
    ContextHold hold;
    if (!hold_begin(&hold))
        return false;
    const bool ok = upload_held(mesh, keep);
    hold_end(&hold);
    return ok;
}

/**
 * Makes a nearest sampled data texture.
 *
 * @return The texture name.
 */
static GLuint make_data_texture(void) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return texture;
}

/**
 * Makes the context, the programs, the buffers and the samplers on the window, and leaves the context current here.
 *
 * @param win The window made with SDL_WINDOW_OPENGL.
 * @param headless True when there is no GL surface to make.
 * @param error Receives the reason on failure.
 * @param size The size of error.
 * @return True when the device is ready, or when headless.
 */
static bool gpu_open(SDL_Window *win, bool headless, char *error, size_t size) {
    if (error && size)
        error[0] = '\0';
    window = win;
    if (headless)
        return true;
    context = SDL_GL_CreateContext(window);
    if (!context)
        return Sys_VideoFail("create GLES3 context");
    atomic_store(&context_owner, SDL_GetCurrentThreadID());
    (void)SDL_GL_SetSwapInterval(1);
    char message[512];
    (void)snprintf(message, sizeof(message), "video: GL_RENDERER=%s GL_VERSION=%s", (const char *)glGetString(GL_RENDERER),
                   (const char *)glGetString(GL_VERSION));
    Sys_Log(message);
    GLint limit = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
    if (limit > 0)
        max_texture_size = limit;
    glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE, &limit);
    if (limit > 0 && limit < max_texture_size)
        max_texture_size = limit;
    glGetIntegerv(GL_MAX_SAMPLES, &limit);
    max_samples = limit > 0 ? limit : 1;
    program = link_program(triangle_vert, sizeof(triangle_vert), triangle_frag, sizeof(triangle_frag));
    if (!program)
        return Sys_VideoFail("compile and link the mesh program");
    const GLuint camera_index = glGetUniformBlockIndex(program, "Camera");
    const GLuint material_index = glGetUniformBlockIndex(program, "Material");
    if (camera_index == GL_INVALID_INDEX || material_index == GL_INVALID_INDEX)
        return Sys_VideoFail("find the mesh uniform blocks");
    glUniformBlockBinding(program, camera_index, 0);
    glUniformBlockBinding(program, material_index, 1);
    color_location = glGetUniformLocation(program, "color_texture");
    light_location = glGetUniformLocation(program, "light_data");
    tile_location = glGetUniformLocation(program, "tile_data");
    atlas_location = glGetUniformLocation(program, "shadow_atlas");
    bake_light_location = glGetUniformLocation(program, "bake_light");
    bake_visibility_location = glGetUniformLocation(program, "bake_visibility");
    normal_map_location = glGetUniformLocation(program, "normal_map");
    shadow_program = link_program(shadow_vert, sizeof(shadow_vert), shadow_frag, sizeof(shadow_frag));
    if (!shadow_program)
        return Sys_VideoFail("compile and link the shadow program");
    const GLuint tile_index = glGetUniformBlockIndex(shadow_program, "Tile");
    const GLuint cut_index = glGetUniformBlockIndex(shadow_program, "Cut");
    if (tile_index == GL_INVALID_INDEX || cut_index == GL_INVALID_INDEX)
        return Sys_VideoFail("find the shadow uniform blocks");
    glUniformBlockBinding(shadow_program, tile_index, 2);
    glUniformBlockBinding(shadow_program, cut_index, 3);
    shadow_color_location = glGetUniformLocation(shadow_program, "color_texture");
    glGenBuffers(1, &shadow_tile_block);
    glGenBuffers(1, &shadow_cut_block);
    glGenFramebuffers(1, &shadow_fbo);
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vertex_buffer);
    glGenBuffers(1, &index_buffer);
    glGenBuffers(1, &normal_buffer);
    glGenBuffers(1, &camera_block);
    glGenBuffers(1, &material_block);
    glBindVertexArray(vao);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    light_texture = make_data_texture();
    tile_texture = make_data_texture();
    static const GLint wrap[3] = {GL_REPEAT, GL_CLAMP_TO_EDGE, GL_MIRRORED_REPEAT};
    for (int u = 0; u < 3; ++u)
        for (int v = 0; v < 3; ++v)
            for (int filter = 0; filter < 2; ++filter) {
                GLuint sampler = 0;
                glGenSamplers(1, &sampler);
                const bool linear = filter == R_FILTER_LINEAR;
                glSamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, linear ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST);
                glSamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, linear ? GL_LINEAR : GL_NEAREST);
                if (!linear)
                    glSamplerParameterf(sampler, GL_TEXTURE_MAX_LOD, 0.0f);
                glSamplerParameteri(sampler, GL_TEXTURE_WRAP_S, wrap[u]);
                glSamplerParameteri(sampler, GL_TEXTURE_WRAP_T, wrap[v]);
                samplers[u][v][filter] = sampler;
            }
    return glGetError() == GL_NO_ERROR || gl_fail("create pipeline state");
}

/**
 * Uploads count RGBA32F texels into a kDataWidth wide data texture, growing it by rows when it is too small.
 *
 * @param texture The data texture.
 * @param rows_held The rows it has now, updated.
 * @param texels The texels, four floats each.
 * @param count The texel count.
 * @return True when uploaded.
 */
static bool upload_data_texture(GLuint texture, GLsizei *rows_held, const float *texels, uint64_t count) {
    const uint64_t rows64 = count ? (count + kDataWidth - 1u) / kDataWidth : 1u;
    if (rows64 > (uint64_t)max_texture_size)
        return Sys_VideoFail("light data larger than a texture");
    const GLsizei rows = (GLsizei)rows64;
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, texture);
    if (rows > *rows_held) {
        GLsizei grown = *rows_held ? *rows_held : 1;
        while (grown < rows)
            grown *= 2;
        if (grown > max_texture_size)
            grown = max_texture_size;
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, kDataWidth, grown, 0, GL_RGBA, GL_FLOAT, NULL);
        *rows_held = grown;
    }
    if (!count)
        return true;
    const GLsizei full_rows = (GLsizei)(count / kDataWidth);
    const GLsizei rest = (GLsizei)(count % kDataWidth);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    if (full_rows)
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, kDataWidth, full_rows, GL_RGBA, GL_FLOAT, texels);
    if (rest)
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, full_rows, rest, 1, GL_RGBA, GL_FLOAT,
                        texels + (size_t)full_rows * kDataWidth * 4u);
    return true;
}

/**
 * Gives the source blend factor of a blend mode.
 *
 * @param mode An R_BLEND value.
 * @param color True for the colour factor, false for the alpha factor.
 * @return The GL factor.
 */
static GLenum blend_factor_src(uint32_t mode, bool color) {
    switch (mode) {
    case R_BLEND_ALPHA:
    case R_BLEND_ADDITIVE: return color ? GL_SRC_ALPHA : GL_ONE;
    case R_BLEND_PREMULTIPLIED: return GL_ONE;
    case R_BLEND_MULTIPLY:
    case R_BLEND_MODULATE2X: return color ? GL_DST_COLOR : GL_ZERO;
    case R_BLEND_SCREEN: return color ? GL_ONE_MINUS_DST_COLOR : GL_ZERO;
    default: return GL_ONE;
    }
}

/**
 * Gives the destination blend factor of a blend mode.
 *
 * @param mode An R_BLEND value.
 * @param color True for the colour factor, false for the alpha factor.
 * @return The GL factor.
 */
static GLenum blend_factor_dst(uint32_t mode, bool color) {
    switch (mode) {
    case R_BLEND_ALPHA:
    case R_BLEND_PREMULTIPLIED: return GL_ONE_MINUS_SRC_ALPHA;
    case R_BLEND_ADDITIVE: return GL_ONE;
    case R_BLEND_MULTIPLY: return color ? GL_ZERO : GL_ONE;
    case R_BLEND_MODULATE2X: return color ? GL_SRC_COLOR : GL_ONE;
    case R_BLEND_SCREEN: return GL_ONE;
    default: return GL_ZERO;
    }
}

/**
 * Draws the bodies of the frame into the shadow atlas, each tile as its light sees its body. The vertex array is bound.
 *
 * @param passes The passes, whose vertices and indices are uploaded.
 * @param pass_count Their count.
 * @param vertex_offsets Each pass's byte offset in the vertex buffer.
 * @param index_offsets Each pass's byte offset in the index buffer.
 * @param set The light set of the frame, with at least one tile.
 * @return True when drawn.
 */
static bool draw_shadows(const R_Pass *passes, size_t pass_count, const uint32_t *vertex_offsets,
                         const uint32_t *index_offsets, const R_LightSet *set) {
    glActiveTexture(GL_TEXTURE0);
    glBindFramebuffer(GL_FRAMEBUFFER, shadow_fbo);
    if (shadow_side != set->atlas_side) {
        const GLsizei side = (GLsizei)set->atlas_side;
        glDeleteTextures(1, &shadow_atlas);
        shadow_atlas = make_data_texture();
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, side, side, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadow_atlas, 0);
        const GLenum none = GL_NONE;
        glDrawBuffers(1, &none);
        glReadBuffer(GL_NONE);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            return Sys_VideoFail("make the shadow atlas");
        shadow_side = set->atlas_side;
    }
    glUseProgram(shadow_program);
    glUniform1i(shadow_color_location, 0);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE); /* both sides of a face cast, so a thin or open part leaves no hole */
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDepthRangef(0.0f, 1.0f);
    glClearDepthf(1.0f);
    glClear(GL_DEPTH_BUFFER_BIT);
    for (size_t t = 0; t < set->tile_count; ++t) {
        const MoTechShadowTile *tile = &set->tiles[t];
        const float side = (float)set->atlas_side;
        /* The prologue turns clip space over, so row 0 of the atlas is its top on this device too. */
        glViewport((GLint)(tile->offset[0] * side), (GLint)(tile->offset[1] * side), (GLsizei)(tile->scale[0] * side),
                   (GLsizei)(tile->scale[1] * side));
        for (size_t p = 0; p < pass_count; ++p) {
            const R_Pass *body = &passes[p];
            if (body->shadow_caster == 0 || !body->has_mesh || body->shadow_caster != (uint32_t)tile->caster)
                continue;
            float to_clip[16];
            R_MatrixMultiply(to_clip, tile->world_to_clip, body->model);
            glBindBuffer(GL_UNIFORM_BUFFER, shadow_tile_block);
            glBufferData(GL_UNIFORM_BUFFER, (GLsizeiptr)sizeof(to_clip), to_clip, GL_STREAM_DRAW);
            glBindBufferBase(GL_UNIFORM_BUFFER, 2, shadow_tile_block);
            glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(R_Vertex),
                                  (const void *)((size_t)vertex_offsets[p] + offsetof(R_Vertex, position)));
            glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(R_Vertex),
                                  (const void *)((size_t)vertex_offsets[p] + offsetof(R_Vertex, color)));
            glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(R_Vertex),
                                  (const void *)((size_t)vertex_offsets[p] + offsetof(R_Vertex, uv)));
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer);
            for (size_t i = 0; i < body->mesh.batch_count; ++i) {
                const R_Batch *batch = &body->mesh.batches[i];
                const uint32_t image = body->mesh.materials[batch->material_index].texture_index;
                const R_DrawState state = Sys_GpuBatchState(body, batch);
                const float cut[4] = {Sys_GpuCastCutoff(&state), 0.0f, Sys_GpuTileScale(state.tile_shift_s),
                                      Sys_GpuTileScale(state.tile_shift_t)};
                glBindBuffer(GL_UNIFORM_BUFFER, shadow_cut_block);
                glBufferData(GL_UNIFORM_BUFFER, (GLsizeiptr)sizeof(cut), cut, GL_STREAM_DRAW);
                glBindBufferBase(GL_UNIFORM_BUFFER, 3, shadow_cut_block);
                glBindTexture(GL_TEXTURE_2D, image == R_TEXTURE_NONE ? white_texture : textures[image]);
                glBindSampler(0, samplers[state.sampler.wrap_u][state.sampler.wrap_v][R_FILTER_NEAREST]);
                glDrawElements(GL_TRIANGLES, (GLsizei)batch->index_count, GL_UNSIGNED_INT,
                               (const void *)((size_t)index_offsets[p] + (size_t)batch->first_index * sizeof(uint32_t)));
            }
        }
    }
    return true;
}

/**
 * Resolves the multisampled colour of a set of targets and drops its samples. Leaves the scissor test off.
 *
 * @param set The targets.
 */
static void resolve(const GlTargets *set) {
    glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, set->msaa_fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, set->fbo);
    glBlitFramebuffer(0, 0, set->width, set->height, 0, 0, set->width, set->height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    const GLenum discard[2] = {GL_COLOR_ATTACHMENT0, GL_DEPTH_ATTACHMENT};
    glInvalidateFramebuffer(GL_READ_FRAMEBUFFER, 2, discard);
}

/**
 * Draws the frame into the target under the context.
 *
 * @param commands The frame.
 * @return True when drawn.
 */
static bool draw_held(const R_CommandList *commands) {
    const uint64_t start_ns = Sys_Nanoseconds();
    /* One noise seed for the whole frame, so every pass of it shows the same static. */
    const float noise_seed = (float)Sys_NoiseSeed();
    if (!full.ready)
        return Sys_VideoFail("draw without a render target");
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
    const int width = full.width, height = full.height;
    const bool multisampled = full.samples > 1;
    size_t composite_at = pass_count;
    if (commands->world_width) {
        for (composite_at = 0; composite_at < pass_count && !passes[composite_at].composite; ++composite_at) {
        }
        if (composite_at == pass_count)
            return Sys_VideoFail("a world size without a composite pass");
        if ((!world.ready || world.width != (int)commands->world_width ||
             world.height != (int)commands->world_height || world.samples != full.samples) &&
            !target_held(&world, commands->world_width, commands->world_height, (uint32_t)full.samples))
            return false;
    }
    /* The pass arrays live across frames and grow, so a frame allocates nothing. */
    if (pass_count > SIZE_MAX / (4u * sizeof(uint32_t)))
        return Sys_VideoFail("pass count overflows");
    if (pass_scratch_capacity < pass_count) {
        size_t next = pass_scratch_capacity ? pass_scratch_capacity : 64u;
        while (next < pass_count)
            next *= 2u;
        uint32_t *grown = (uint32_t *)SDL_realloc(pass_scratch, next * 4u * sizeof(uint32_t));
        if (!grown)
            return Sys_VideoFail("allocate pass offsets");
        pass_scratch = grown;
        pass_scratch_capacity = next;
    }
    uint32_t *offsets = pass_scratch;
    memset(offsets, 0, pass_count * 4u * sizeof(uint32_t));
    /* Per pass byte offsets into the frame's vertex, index and normal buffers. They are orphaned each frame, so the GPU
     * never waits on the last frame's copy. */
    uint32_t *vertex_offsets = offsets;
    uint32_t *index_offsets = offsets + pass_count;
    uint32_t *normal_offsets = offsets + pass_count * 2;
    uint64_t vertex_total = 0, index_total = 0, normal_total = 0;
    const R_LightSet *light_set_of_frame = NULL;
    if (!Sys_GpuFrameLights(passes, pass_count, &light_set_of_frame))
        return Sys_VideoFail("the lit passes of one frame must share one light set");
    for (size_t p = 0; p < pass_count; ++p) {
        vertex_offsets[p] = (uint32_t)vertex_total;
        index_offsets[p] = (uint32_t)index_total;
        normal_offsets[p] = (uint32_t)normal_total;
        if (!passes[p].has_mesh)
            continue;
        vertex_total += (uint64_t)passes[p].mesh.vertex_count * sizeof(R_Vertex);
        index_total += (uint64_t)passes[p].mesh.index_count * sizeof(uint32_t);
        if (passes[p].lit)
            normal_total += (uint64_t)passes[p].mesh.vertex_count * 3u * sizeof(float);
    }
    if (vertex_total > INT32_MAX || index_total > INT32_MAX || normal_total > INT32_MAX)
        return Sys_VideoFail("mesh upload larger than a GL buffer");
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)vertex_total, NULL, GL_STREAM_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)index_total, NULL, GL_STREAM_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, normal_buffer);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(normal_total ? normal_total : 4u), NULL, GL_STREAM_DRAW);
    for (size_t p = 0; p < pass_count; ++p) {
        if (!passes[p].has_mesh)
            continue;
        const R_Mesh *mesh = &passes[p].mesh;
        glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer);
        if (mesh->vertex_count)
            glBufferSubData(GL_ARRAY_BUFFER, vertex_offsets[p], (GLsizeiptr)(mesh->vertex_count * sizeof(R_Vertex)),
                            mesh->vertices);
        if (passes[p].composite) {
            for (size_t v = 0; v < mesh->vertex_count; ++v) {
                R_Vertex turned = mesh->vertices[v];
                turned.uv[1] = 1.0f - turned.uv[1];
                glBufferSubData(GL_ARRAY_BUFFER, vertex_offsets[p] + (GLintptr)(v * sizeof(R_Vertex)),
                                (GLsizeiptr)sizeof(turned), &turned);
            }
        }
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer);
        if (mesh->index_count)
            glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, index_offsets[p], (GLsizeiptr)(mesh->index_count * sizeof(uint32_t)),
                            mesh->indices);
        if (passes[p].lit && mesh->vertex_count) {
            glBindBuffer(GL_ARRAY_BUFFER, normal_buffer);
            glBufferSubData(GL_ARRAY_BUFFER, normal_offsets[p], (GLsizeiptr)(mesh->vertex_count * 3u * sizeof(float)),
                            mesh->normals);
        }
    }
    if (light_set_of_frame) {
        if (!upload_data_texture(light_texture, &light_rows, (const float *)light_set_of_frame->lights,
                                 (uint64_t)Sys_GpuLightRows(light_set_of_frame) * 4u) ||
            !upload_data_texture(tile_texture, &tile_rows, (const float *)light_set_of_frame->tiles,
                                 (uint64_t)light_set_of_frame->tile_count * 7u))
            return false;
        if (light_set_of_frame->tile_count &&
            !draw_shadows(passes, pass_count, vertex_offsets, index_offsets, light_set_of_frame))
            return false;
    } else if (!light_rows || !tile_rows) {
        if (!upload_data_texture(light_texture, &light_rows, NULL, 0) ||
            !upload_data_texture(tile_texture, &tile_rows, NULL, 0))
            return false;
    }
    glUseProgram(program);
    glUniform1i(color_location, 0);
    glUniform1i(light_location, 1);
    glUniform1i(tile_location, 2);
    glUniform1i(atlas_location, 3);
    glUniform1i(bake_light_location, 4);
    glUniform1i(bake_visibility_location, 5);
    glUniform1i(normal_map_location, 6);
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, camera_block);
    glBindBufferBase(GL_UNIFORM_BUFFER, 1, material_block);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, light_texture);
    glBindSampler(1, 0);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, tile_texture);
    glBindSampler(2, 0);
    glActiveTexture(GL_TEXTURE3);
    /* A frame with no shadow reads white, which is the depth of nothing in the way. */
    glBindTexture(GL_TEXTURE_2D, light_set_of_frame && light_set_of_frame->tile_count ? shadow_atlas : white_texture);
    glBindSampler(3, samplers[R_WRAP_CLAMP][R_WRAP_CLAMP][R_FILTER_NEAREST]);
    const bool baked = light_set_of_frame && light_set_of_frame->linear;
    glActiveTexture(GL_TEXTURE4);
    glBindTexture(GL_TEXTURE_2D, baked ? textures[light_set_of_frame->bake_light] : white_texture);
    glBindSampler(4, samplers[R_WRAP_CLAMP][R_WRAP_CLAMP][R_FILTER_LINEAR]);
    glActiveTexture(GL_TEXTURE5);
    glBindTexture(GL_TEXTURE_2D, baked ? textures[light_set_of_frame->bake_visibility] : white_texture);
    glBindSampler(5, samplers[R_WRAP_CLAMP][R_WRAP_CLAMP][R_FILTER_LINEAR]);
    glActiveTexture(GL_TEXTURE0);
    const GlTargets *set = commands->world_width ? &world : &full;
    glBindFramebuffer(GL_FRAMEBUFFER, multisampled ? set->msaa_fbo : set->fbo);
    glEnable(GL_SCISSOR_TEST);
    GLuint bound_texture = 0, bound_sampler = 0, bound_normal = 0, bound_normal_sampler = 0;
    /* The bytes of the last material block, compared as words so no float is compared through memory. */
    uint32_t bound_uniforms[SYS_MATERIAL_FLOATS];
    bool have_uniforms = false;
    for (size_t p = 0; p < pass_count; ++p) {
        const R_Pass *p_desc = &passes[p];
        if (commands->world_width && p == composite_at) {
            /* The world is done: resolve it and draw the rest over it in the full targets. */
            if (multisampled)
                resolve(&world);
            glEnable(GL_SCISSOR_TEST);
            set = &full;
            glBindFramebuffer(GL_FRAMEBUFFER, multisampled ? set->msaa_fbo : set->fbo);
        }
        R_PassTarget plan;
        R_ResolvePassTarget(p_desc, p, (uint32_t)set->width, (uint32_t)set->height, &plan);
        /* GL's origin is the bottom left and the passes state theirs at the top left. */
        glViewport((GLint)plan.viewport_x, (GLint)((float)set->height - plan.viewport_y - plan.viewport_h),
                   (GLsizei)plan.viewport_w, (GLsizei)plan.viewport_h);
        glDepthRangef(plan.min_depth, plan.max_depth);
        if (plan.clear_color || plan.clear_depth) {
            glDisable(GL_SCISSOR_TEST);
            glDepthMask(GL_TRUE);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            GLbitfield mask = 0;
            if (plan.clear_color) {
                glClearColor(plan.color[0] * sys_brightness, plan.color[1] * sys_brightness,
                             plan.color[2] * sys_brightness, plan.color[3]);
                mask |= GL_COLOR_BUFFER_BIT;
            }
            if (plan.clear_depth) {
                glClearDepthf(p_desc->clear_depth);
                mask |= GL_DEPTH_BUFFER_BIT;
            }
            glClear(mask);
            glEnable(GL_SCISSOR_TEST);
        }
        glScissor((GLint)plan.scissor_x, (GLint)((int64_t)set->height - plan.scissor_y - (int64_t)plan.scissor_h),
                  (GLsizei)plan.scissor_w, (GLsizei)plan.scissor_h);
        if (!p_desc->has_mesh)
            continue;
        const R_Mesh *mesh = &p_desc->mesh;
        const R_LightSet *light_set = p_desc->lit ? p_desc->lights : NULL;
        const uint32_t lights_used = Sys_GpuLightsUsed(light_set, p_desc->weapon_pass);
        glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(R_Vertex),
                              (const void *)((size_t)vertex_offsets[p] + offsetof(R_Vertex, position)));
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(R_Vertex),
                              (const void *)((size_t)vertex_offsets[p] + offsetof(R_Vertex, color)));
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(R_Vertex),
                              (const void *)((size_t)vertex_offsets[p] + offsetof(R_Vertex, uv)));
        if (light_set) {
            glBindBuffer(GL_ARRAY_BUFFER, normal_buffer);
            glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (const void *)(size_t)normal_offsets[p]);
            glEnableVertexAttribArray(3);
        } else {
            glDisableVertexAttribArray(3);
            glVertexAttrib3f(3, 0.0f, 0.0f, 0.0f);
        }
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer);
        /* The camera block, in the layout of the shared vertex body: projection, fog mode, model, light flags. The
         * normal offsets are the desktop device's, a GLES stream is already at the pass's first vertex. */
        float camera_uniforms[40] = {0};
        memcpy(camera_uniforms, p_desc->projection.matrix, sizeof(p_desc->projection.matrix));
        camera_uniforms[18] = Sys_GpuCameraFog(p_desc);
        camera_uniforms[19] = p_desc->fog.enabled ? 1.0f : 0.0f;
        memcpy(camera_uniforms + 20, p_desc->model, sizeof(p_desc->model));
        camera_uniforms[36] = light_set ? 1.0f : 0.0f;
        glBindBuffer(GL_UNIFORM_BUFFER, camera_block);
        glBufferData(GL_UNIFORM_BUFFER, (GLsizeiptr)sizeof(camera_uniforms), camera_uniforms, GL_STREAM_DRAW);
        glBindBufferBase(GL_UNIFORM_BUFFER, 0, camera_block);
        for (size_t i = 0; i < mesh->batch_count; ++i) {
            const R_Batch *batch = &mesh->batches[i];
            const R_Material *material = &mesh->materials[batch->material_index];
            const R_DrawState state = p_desc->draw_state_count > 0 ? p_desc->draw_states[batch->draw_state_index]
                                                                   : R_DrawStateFromMaterial(material);
            glEnable(GL_DEPTH_TEST);
            glDepthFunc(GL_LESS);
            if (!state.depth_test)
                glDisable(GL_DEPTH_TEST);
            glDepthMask(state.depth_write ? GL_TRUE : GL_FALSE);
            if (state.cull_mode == R_CULL_NONE) {
                glDisable(GL_CULL_FACE);
            } else {
                glEnable(GL_CULL_FACE);
                glFrontFace(GL_CW); /* RW_CLIP flips clip y, so the counter clockwise front of a pass turns over */
                glCullFace(state.cull_mode == R_CULL_FRONT ? GL_FRONT : GL_BACK);
            }
            if (state.blend_mode == R_BLEND_NONE) {
                glDisable(GL_BLEND);
            } else {
                glEnable(GL_BLEND);
                glBlendFuncSeparate(blend_factor_src(state.blend_mode, true), blend_factor_dst(state.blend_mode, true),
                                    blend_factor_src(state.blend_mode, false), blend_factor_dst(state.blend_mode, false));
                glBlendEquation(GL_FUNC_ADD);
            }
            /* The edge smoothing reads between the pixels of the world picture whatever filter the player chose. */
            const uint32_t pass_filter = state.combiner_mode == R_COMBINER_FXAA
                                             ? (uint32_t)R_TEXFILTER_HARDWARE
                                             : Sys_EffectiveTextureFilter(sys_texture_filter, p_desc->texture_filter);
            float three_point;
            const uint32_t sampler_filter = Sys_SampleFilter(state.sampler.filter, pass_filter, &three_point);
            const uint32_t shift_s = state.tile_shift_s, shift_t = state.tile_shift_t;
            const float scale_s = Sys_GpuTileScale(shift_s);
            const float scale_t = Sys_GpuTileScale(shift_t);
            const float body_mark = light_set ? Sys_GpuBodyMark(p_desc) : 0.0f;
            const float *camera = light_set ? light_set->camera : (const float[3]){0};
            const bool additive_fog = state.blend_mode == R_BLEND_ADDITIVE || state.blend_mode == R_BLEND_SCREEN ||
                                      state.blend_mode == R_BLEND_PREMULTIPLIED;
            /* The material block, in the layout of the shared fragment body. */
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
                                  (float)(light_set != nullptr),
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
            /* A batch that repeats the last one's uniforms, texture and sampler sets nothing again. */
            uint32_t words[SYS_MATERIAL_FLOATS];
            static_assert(sizeof words == sizeof uniforms, "one word per uniform");
            memcpy(words, uniforms, sizeof words);
            if (!have_uniforms || memcmp(bound_uniforms, words, sizeof words) != 0) {
                glBindBuffer(GL_UNIFORM_BUFFER, material_block);
                glBufferData(GL_UNIFORM_BUFFER, (GLsizeiptr)sizeof(uniforms), uniforms, GL_STREAM_DRAW);
                glBindBufferBase(GL_UNIFORM_BUFFER, 1, material_block);
                memcpy(bound_uniforms, words, sizeof words);
                have_uniforms = true;
            }
            const GLuint own =
                material->texture_index == R_TEXTURE_NONE ? white_texture : textures[material->texture_index];
            const GLuint texture = p_desc->composite ? world.color : own;
            const uint32_t shown_filter = Sys_DrawFilter(p_desc->composite && !edge_smoothing, sampler_filter, sys_world_smooth);
            const GLuint sampler = samplers[state.sampler.wrap_u][state.sampler.wrap_v][shown_filter];
            if (texture != bound_texture) {
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, texture);
                bound_texture = texture;
            }
            if (sampler != bound_sampler) {
                glBindSampler(0, sampler);
                bound_sampler = sampler;
            }
            const GLuint normal = light_set && material->normal_map ? textures[material->normal_map - 1u] : white_texture;
            /* Smooth under every texture filter, or the light would jump at the edge of a texel. */
            const GLuint normal_sampler = samplers[state.sampler.wrap_u][state.sampler.wrap_v][R_FILTER_LINEAR];
            if (normal != bound_normal) {
                glActiveTexture(GL_TEXTURE6);
                glBindTexture(GL_TEXTURE_2D, normal);
                glActiveTexture(GL_TEXTURE0);
                bound_normal = normal;
            }
            if (normal_sampler != bound_normal_sampler) {
                glBindSampler(6, normal_sampler);
                bound_normal_sampler = normal_sampler;
            }
            glDrawElements(GL_TRIANGLES, (GLsizei)batch->index_count, GL_UNSIGNED_INT,
                           (const void *)((size_t)index_offsets[p] + (size_t)batch->first_index * sizeof(uint32_t)));
        }
    }
    glDisable(GL_SCISSOR_TEST);
    glDepthMask(GL_TRUE);
    if (multisampled)
        resolve(&full);
    /* An armed capture reads the resolved frame into a pixel pack buffer, which does not wait for the GPU. A fence says
     * when the copy is done. */
    if (armed_request && !armed_pbo) {
        const uint64_t bytes = (uint64_t)width * (uint64_t)height * 4u;
        if (bytes <= INT32_MAX) {
            glGenBuffers(1, &armed_pbo);
            glBindBuffer(GL_PIXEL_PACK_BUFFER, armed_pbo);
            glBufferData(GL_PIXEL_PACK_BUFFER, (GLsizeiptr)bytes, NULL, GL_STREAM_READ);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, full.fbo);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
            armed_sync = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
            glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
            armed_width = width;
            armed_height = height;
            /* With no fence the copy can never be read, and a kept buffer would refuse every later capture. */
            if (!armed_sync) {
                glDeleteBuffers(1, &armed_pbo);
                armed_pbo = 0;
            }
        }
        armed_request = false;
    }
    /* The frame stays in the render target. present blits it to the window and swaps, once, so a draw never waits for the
     * display. */
    glBindFramebuffer(GL_FRAMEBUFFER, full.fbo);
    if (glGetError() != GL_NO_ERROR)
        return gl_fail("draw frame");
    ++frames_drawn;
    R_ComputeStats(commands, &last_stats);
    const uint64_t end_ns = Sys_Nanoseconds();
    last_stats.frame_us = end_ns >= start_ns ? (end_ns - start_ns) / 1000u : 0u;
    has_stats = true;
    return true;
}

/**
 * Draws the frame into the target.
 *
 * @param commands The frame.
 * @return True when drawn.
 */
static bool gpu_draw(const R_CommandList *commands) {
    ContextHold hold;
    if (!hold_begin(&hold))
        return false;
    const bool ok = draw_held(commands);
    hold_end(&hold);
    return ok;
}

/**
 * Packs RGBA rows from the bottom (GL order) into RGB rows from the top.
 *
 * @param packed Receives the RGB rows.
 * @param rgba The RGBA rows.
 * @param width Width.
 * @param height Height.
 */
static void pack_rgb_top_down(unsigned char *packed, const unsigned char *rgba, int width, int height) {
    const size_t row = (size_t)width * 4u;
    size_t at = 0;
    for (int y = height - 1; y >= 0; --y)
        for (int x = 0; x < width; ++x, at += 3u)
            memcpy(packed + at, rgba + (size_t)y * row + (size_t)x * 4u, 3u);
}

/**
 * Reads the resolved frame as tightly packed RGB rows from the top, in memory the caller frees with SDL_free.
 *
 * @param rgb Receives the pixels.
 * @param width Receives the width.
 * @param height Receives the height.
 * @return True when read.
 */
static bool gpu_read_pixels(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    if (!rgb || !width || !height || !full.ready)
        return false;
    ContextHold hold;
    if (!hold_begin(&hold))
        return false;
    const size_t row = (size_t)full.width * 4u;
    unsigned char *rgba = SDL_malloc(row * (size_t)full.height);
    unsigned char *packed = SDL_malloc((size_t)full.width * (size_t)full.height * 3u);
    bool ok = false;
    if (rgba && packed) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, full.fbo);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, full.width, full.height, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        ok = glGetError() == GL_NO_ERROR;
        if (ok) {
            pack_rgb_top_down(packed, rgba, full.width, full.height);
            *rgb = packed;
            *width = (uint32_t)full.width;
            *height = (uint32_t)full.height;
            packed = NULL;
        }
    }
    SDL_free(rgba);
    SDL_free(packed);
    hold_end(&hold);
    return ok;
}

/**
 * Shows the last rendered target in the window and swaps. The target keeps its aspect: a window of another aspect gets bars
 * cleared to black, never a stretch.
 *
 * @param mode The present mode: vsync waits for the display, immediate does not.
 * @return True when shown.
 */
static bool gpu_present(Sys_PresentMode mode) {
    if (!full.ready)
        return false;
    ContextHold hold;
    if (!hold_begin(&hold))
        return false;
    bool ok = false;
    int window_width = 0, window_height = 0;
    Sys_PresentRect fit;
    const int wanted_interval = mode == SYS_PRESENT_VSYNC ? 1 : 0;
    const bool sized = SDL_GetWindowSizeInPixels(window, &window_width, &window_height) && window_width > 0 && window_height > 0;
    if (!sized ||
        !Sys_PresentFit((uint32_t)full.width, (uint32_t)full.height, (uint32_t)window_width, (uint32_t)window_height, &fit)) {
        (void)Sys_VideoFail("window size");
    } else if (wanted_interval != swap_interval && !SDL_GL_SetSwapInterval(wanted_interval)) {
        (void)Sys_VideoFail("set the swap interval");
    } else {
        swap_interval = wanted_interval;
        glBindFramebuffer(GL_READ_FRAMEBUFFER, full.fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glViewport(0, 0, window_width, window_height);
        const GLint shown_w = (GLint)fit.width, shown_h = (GLint)fit.height;
        const GLint left = (GLint)fit.x, bottom = window_height - (GLint)fit.y - shown_h; /* GL counts rows from the bottom */
        if (shown_w != window_width || shown_h != window_height) {
            glDisable(GL_SCISSOR_TEST);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
        }
        glBlitFramebuffer(0, 0, full.width, full.height, left, bottom, left + shown_w, bottom + shown_h, GL_COLOR_BUFFER_BIT,
                          Sys_ScaleLinear(full.width == shown_w && full.height == shown_h, sys_world_smooth)
                              ? GL_LINEAR
                              : GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, full.fbo);
        ok = SDL_GL_SwapWindow(window) || Sys_VideoFail("swap window");
    }
    hold_end(&hold);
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
    out->held_texture_bytes = texture_bytes_held;
    return true;
}

/**
 * Names the device.
 *
 * @return The name.
 */
static const char *gpu_name(void) {
    return "OpenGL ES 3.0";
}

/**
 * Says whether the window can present with the mode. The context swaps at its swap interval: one waits for the display,
 * zero does not and is what a variable refresh display follows. Mailbox is not an interval, so this device does not offer
 * it.
 *
 * @param mode The mode.
 * @return True for vsync and immediate on an open context.
 */
static bool gpu_present_supported(Sys_PresentMode mode) {
    return context && (mode == SYS_PRESENT_VSYNC || mode == SYS_PRESENT_IMMEDIATE);
}

/**
 * Says whether the targets can have the sample count.
 *
 * @param samples 2, 4 or 8.
 * @return True when the context allows it.
 */
static bool gpu_msaa_supported(uint32_t samples) {
    return context && (GLint)samples <= max_samples;
}

/**
 * A GL driver queues its own frames and offers no count to set.
 *
 * @param frames Unused.
 * @return Always false.
 */
static bool gpu_frames_in_flight(uint32_t frames) {
    (void)frames;
    return false;
}

/**
 * Describes the context: its texture limit, whether it is a software rasteriser, and its version and renderer strings.
 *
 * @param out Receives the description.
 * @return True when described.
 */
static bool gpu_info(Sys_GpuInfo *out) {
    if (!out || !context)
        return false;
    *out = (Sys_GpuInfo){.max_texture = (uint32_t)max_texture_size};
    ContextHold hold;
    if (!hold_begin(&hold))
        return false;
    const char *version = (const char *)glGetString(GL_VERSION);
    const char *renderer = (const char *)glGetString(GL_RENDERER);
    (void)snprintf(out->renderer, sizeof(out->renderer), "%s", version ? version : "");
    (void)snprintf(out->adapter, sizeof(out->adapter), "%s", renderer ? renderer : "");
    out->software = renderer && (strstr(renderer, "llvmpipe") || strstr(renderer, "SwiftShader") || strstr(renderer, "softpipe"));
    hold_end(&hold);
    return true;
}

/**
 * Asks the next drawn frame to be copied for a later non waiting read.
 *
 * @return True when asked.
 */
static bool gpu_arm_capture(void) {
    if (!context || armed_pbo)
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
    return armed_request || armed_pbo != 0;
}

/**
 * Reads the armed capture when the GPU has finished it. It never waits: false means not ready or nothing armed.
 *
 * @param out_rgb Receives the pixels.
 * @param out_w Receives the width.
 * @param out_h Receives the height.
 * @return True when read.
 */
static bool gpu_read_armed(unsigned char **out_rgb, uint32_t *out_w, uint32_t *out_h) {
    if (!out_rgb || !out_w || !out_h || !armed_pbo || !armed_sync)
        return false;
    ContextHold hold;
    if (!hold_begin(&hold))
        return false;
    bool ok = false;
    const GLenum state = glClientWaitSync(armed_sync, 0, 0);
    /* A failed wait never succeeds later, so it releases the capture like a finished one. */
    if (state != GL_TIMEOUT_EXPIRED) {
        if (state != GL_WAIT_FAILED) {
            const size_t bytes = (size_t)armed_width * (size_t)armed_height * 4u;
            glBindBuffer(GL_PIXEL_PACK_BUFFER, armed_pbo);
            const unsigned char *mapped =
                glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, (GLsizeiptr)bytes, GL_MAP_READ_BIT);
            unsigned char *packed = mapped ? SDL_malloc((size_t)armed_width * (size_t)armed_height * 3u) : NULL;
            if (packed) {
                pack_rgb_top_down(packed, mapped, armed_width, armed_height);
                *out_rgb = packed;
                *out_w = (uint32_t)armed_width;
                *out_h = (uint32_t)armed_height;
                ok = true;
            }
            if (mapped)
                glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
            glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        }
        glDeleteSync(armed_sync);
        glDeleteBuffers(1, &armed_pbo);
        armed_sync = NULL;
        armed_pbo = 0;
    }
    hold_end(&hold);
    return ok;
}

/**
 * Makes the context current on the calling thread, for the render thread of r_smp.
 *
 * @return True when current here.
 */
static bool gpu_bind_thread(void) {
    if (!context)
        return true;
    const SDL_ThreadID owner = atomic_load(&context_owner);
    if (owner == SDL_GetCurrentThreadID())
        return true;
    if (owner != 0)
        return Sys_VideoFail("the GL context is held by another thread");
    return context_take();
}

/**
 * Releases the context from the calling thread when it holds it.
 */
static void gpu_unbind_thread(void) {
    if (context && atomic_load(&context_owner) == SDL_GetCurrentThreadID())
        context_release();
}

/**
 * Deletes every GL object, the context, and every setting the device held.
 */
static void gpu_close(void) {
    if (context) {
        ContextHold hold;
        if (hold_begin(&hold)) {
            release_textures();
            for (int u = 0; u < 3; ++u)
                for (int v = 0; v < 3; ++v)
                    for (int filter = 0; filter < 2; ++filter)
                        glDeleteSamplers(1, &samplers[u][v][filter]);
            if (armed_sync)
                glDeleteSync(armed_sync);
            if (armed_pbo)
                glDeleteBuffers(1, &armed_pbo);
            glDeleteBuffers(1, &vertex_buffer);
            glDeleteBuffers(1, &index_buffer);
            glDeleteBuffers(1, &normal_buffer);
            glDeleteBuffers(1, &camera_block);
            glDeleteBuffers(1, &material_block);
            glDeleteVertexArrays(1, &vao);
            if (program)
                glDeleteProgram(program);
            glDeleteTextures(1, &light_texture);
            glDeleteTextures(1, &tile_texture);
            glDeleteTextures(1, &shadow_atlas);
            glDeleteFramebuffers(1, &shadow_fbo);
            glDeleteBuffers(1, &shadow_tile_block);
            glDeleteBuffers(1, &shadow_cut_block);
            if (shadow_program)
                glDeleteProgram(shadow_program);
            release_targets(&full);
            release_targets(&world);
            hold_end(&hold);
        }
        (void)SDL_GL_MakeCurrent(window, NULL);
        SDL_GL_DestroyContext(context);
    }
    context = NULL;
    window = NULL;
    atomic_store(&context_owner, 0);
    program = vao = vertex_buffer = index_buffer = normal_buffer = camera_block = material_block = 0;
    light_texture = tile_texture = 0;
    light_rows = tile_rows = 0;
    shadow_program = shadow_fbo = shadow_atlas = shadow_tile_block = shadow_cut_block = 0;
    shadow_side = 0;
    full = world = (GlTargets){0};
    swap_interval = 1;
    armed_sync = NULL;
    armed_pbo = 0;
    armed_request = false;
    SDL_free(pass_scratch);
    pass_scratch = NULL;
    pass_scratch_capacity = 0;
    memset(samplers, 0, sizeof(samplers));
    last_stats = (R_RenderStats){0};
    frames_drawn = textures_created = texture_bytes_held = 0;
    has_stats = false;
}

/**
 * Waits until the GPU finished every submitted frame.
 */
static void gpu_wait_idle(void) {
    ContextHold hold;
    if (!context || !hold_begin(&hold))
        return;
    glFinish();
    hold_end(&hold);
}

/**
 * Chooses the API the next open makes. This device is OpenGL ES alone, so only auto and opengl are possible.
 *
 * @param renderer auto, opengl, vulkan or software.
 * @param adapter Unused, the caller checks the opened device against it.
 * @param error Receives the refusal.
 * @param size Size of the error buffer.
 * @return True for auto and opengl.
 */
static bool gpu_select(const char *renderer, const char *adapter, char *error, size_t size) {
    (void)adapter;
    if (!strcmp(renderer, "auto") || !strcmp(renderer, "opengl"))
        return true;
    (void)snprintf(error, size, "the %s renderer does not exist in the OpenGL ES backend of this build", renderer);
    return false;
}

static const Sys_GpuDevice gles3_device = {.open = gpu_open,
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
 * Returns the Android OpenGL ES 3.0 device.
 *
 * @return The static device table.
 */
const Sys_GpuDevice *Sys_GpuGles3(void) {
    return &gles3_device;
}

/**
 * Returns the device this platform is built with, which on Android is OpenGL ES 3.0.
 *
 * @return The static device table.
 */
const Sys_GpuDevice *Sys_GpuBackend(void) {
    return Sys_GpuGles3();
}

/**
 * Gives the window flags OpenGL ES 3.0 needs, and sets the context attributes SDL reads when the window is made: an ES
 * 3.0 profile with no depth on the window itself, since the frame draws into its own target.
 *
 * @return A resizable fullscreen OpenGL window.
 */
uint64_t Sys_GpuWindowFlags(void) {
    (void)SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    (void)SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    (void)SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    (void)SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    return SDL_WINDOW_RESIZABLE | SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN;
}
