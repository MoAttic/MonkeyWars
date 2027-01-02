/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The OpenGL ES device for every version (sys_gpu_gl.h), in OpenGL ES 2.0 alone.
 */
#include "sys_gpu_gl.h"

#include "qcommon/com_format.h"
#include "qcommon/com_note.h"
#include "sys_local.h"
#include "sys_noise_seed.h"
#include "motech/profiler.h"
#include "motech/status.h"

#include <GLES2/gl2.h>
#include <stdatomic.h>
#include <string.h>

enum { LOG_BYTES = 1024 };

static SDL_Window *window;
static SDL_GLContext context;
/* The thread the context is current on, 0 when none. */
static _Atomic SDL_ThreadID owner;
static int swap_interval;

/** What the device counts and holds between its opening and its closing. */
static struct {
    SysGlTextures textures;
    R_RenderStats last;                            /* of the last drawn frame */
    uint64_t frames, textures_made, texture_bytes; /* since the opening, and the bytes held now with the smaller levels */
    bool has_target;
    uint32_t width, height; /* of the target */
    bool copy_wanted, copy_started; /* the capture: asked of the next frame, and on its way */
} held;

/**
 * Hands the context to the calling thread or takes it away.
 *
 * @param current True to make it current here.
 * @return True when done.
 */
static bool context_current(bool current) {
    if (!SDL_GL_MakeCurrent(window, current ? context : NULL))
        return Sys_VideoFail("hand over the GL context");
    atomic_store(&owner, current ? SDL_GetCurrentThreadID() : 0);
    return true;
}

/**
 * Makes sure that the context is current for one call.
 *
 * @param taken Receives whether the call took it from no thread and must give it back.
 * @return True when it is current here.
 */
static bool enter(bool *taken) {
    *taken = false;
    if (!context)
        return Sys_VideoFail("the GL context does not exist");
    const SDL_ThreadID holder = atomic_load(&owner);
    if (holder == SDL_GetCurrentThreadID())
        return true;
    if (holder != 0)
        return Sys_VideoFail("the GL context is held by another thread");
    *taken = context_current(true);
    return *taken;
}

/**
 * Ends what enter began.
 *
 * @param taken What enter gave.
 */
static void leave(bool taken) {
    if (taken)
        (void)context_current(false);
}

#if MOTECH_PROFILE

/* The frames whose GPU times may still be on their way, and the passes of one frame: the shadows, and for each view of a split
 * screen a scene depth, a picture and a resolve, with room to spare. */
enum { PASS_FRAMES = 8, PASS_MOST = 64 };

static MoTechGlPasses *passes;

MoTechGlPasses *Sys_GlPasses(void) { return passes; }

/**
 * Finds a function of the driver for the timer.
 *
 * @param self Unused.
 * @param name Its name.
 * @return The function, or NULL.
 */
static MoTechGlPassesFn find_function(void *self, const char *name) {
    (void)self;
    return (MoTechGlPassesFn)SDL_GL_GetProcAddress(name);
}

/** Makes the timer of the GPU passes. A context without one draws the same and says so. */
static void open_passes(void) {
    const MoTechGlPassesConfig config = {.table = MOTECH_TABLE_HEADER(MoTechGlPassesConfig),
                                         .load = find_function,
                                         .frames = PASS_FRAMES,
                                         .passes = PASS_MOST,
                                         .embedded = true};
    const int status = motech_gl_passes_create(&config, &passes);
    if (status != MOTECH_OK)
        Com_Note("video: no GPU times of the passes: %s", motech_status_name(status));
}

/** Begins the passes of a frame and hands the times that have arrived to the profiler. Says when frames begin to lose times. */
static void begin_passes(void) {
    static int before = MOTECH_OK;
    const int status = motech_gl_passes_frame(passes);
    if (status != MOTECH_OK && status != before)
        Com_Note("video: frames lose GPU times of their passes: %s", motech_status_name(status));
    before = status;
}

/** Hands the last times to the profiler and deletes the timer. */
static void close_passes(void) {
    glFinish(); /* or the last frames are not there yet */
    const int status = motech_gl_passes_collect(passes);
    if (status != MOTECH_OK)
        Com_Note("video: the last frames lost GPU times of their passes: %s", motech_status_name(status));
    motech_gl_passes_destroy(passes);
    passes = NULL;
}

#else

static inline void open_passes(void) {}
static inline void begin_passes(void) {}
static inline void close_passes(void) {}

#endif

bool Sys_GlFail(const char *stage) {
    char named[200];
    Com_Text(named, sizeof named, "%s (gl 0x%x)", stage, (unsigned)glGetError());
    return Sys_VideoFail(named);
}

/**
 * Compiles one stage.
 *
 * @param type GL_VERTEX_SHADER or GL_FRAGMENT_SHADER.
 * @param stage Its text.
 * @return The shader, or 0 with the log written.
 */
static GLuint compile(GLenum type, const SysGlStage *stage) {
    const char *const parts[2] = {stage->head, (const char *)stage->body};
    const GLint sizes[2] = {(GLint)strlen(stage->head), (GLint)stage->body_size};
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 2, parts, sizes);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok)
        return shader;
    char log[LOG_BYTES] = "";
    glGetShaderInfoLog(shader, sizeof log, NULL, log);
    Sys_Warn(log);
    glDeleteShader(shader);
    return 0;
}

unsigned Sys_GlProgram(const SysGlStage *vertex, const SysGlStage *fragment, const char *const *attributes) {
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_PIPELINE_CREATES, 1);
    const GLuint stages[2] = {compile(GL_VERTEX_SHADER, vertex), compile(GL_FRAGMENT_SHADER, fragment)};
    GLuint program = 0;
    GLint linked = 0;
    if (stages[0] && stages[1]) {
        program = glCreateProgram();
        glAttachShader(program, stages[0]);
        glAttachShader(program, stages[1]);
        for (GLuint place = 0; attributes[place]; ++place)
            glBindAttribLocation(program, place, attributes[place]);
        glLinkProgram(program);
        glGetProgramiv(program, GL_LINK_STATUS, &linked);
    }
    /* Deleting the name 0 does nothing, and a linked program keeps what it needs. */
    glDeleteShader(stages[0]);
    glDeleteShader(stages[1]);
    if (linked)
        return program;
    if (program) {
        char log[LOG_BYTES] = "";
        glGetProgramInfoLog(program, sizeof log, NULL, log);
        Sys_Warn(log);
        glDeleteProgram(program);
    }
    return 0;
}

/**
 * Uploads one RGBA8 image as a texture with its smaller levels.
 *
 * @param rgba The pixels.
 * @param width Width.
 * @param height Height.
 * @return The texture name.
 */
static GLuint upload_image(const unsigned char *rgba, uint32_t width, uint32_t height) {
    GLuint name = 0;
    glGenTextures(1, &name);
    glBindTexture(GL_TEXTURE_2D, name);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei)width, (GLsizei)height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    if (width > 1 || height > 1)
        glGenerateMipmap(GL_TEXTURE_2D);
    return name;
}

/**
 * Deletes the textures of a set that the other set does not hold at the same place, and frees the set.
 *
 * @param set The set that goes.
 * @param count Its textures.
 * @param stays The other set.
 * @param stays_count The textures of the other set.
 */
static void drop_set(SysGlTexture *set, size_t count, const SysGlTexture *stays, size_t stays_count) {
    for (size_t i = 0; i < count; ++i)
        if (i >= stays_count || set[i].name != stays[i].name)
            glDeleteTextures(1, &set[i].name);
    SDL_free(set);
}

/**
 * Adds up the RGBA8 bytes of an image and its smaller levels.
 *
 * @param width Width.
 * @param height Height.
 * @return The bytes.
 */
static uint64_t image_bytes(uint32_t width, uint32_t height) {
    uint64_t bytes = 4u * (uint64_t)width * height;
    while (width > 1 || height > 1) {
        width = SDL_max(width / 2, 1u);
        height = SDL_max(height / 2, 1u);
        bytes += 4u * (uint64_t)width * height;
    }
    return bytes;
}

/**
 * Replaces the texture set, keeping the first keep textures and every one whose serial did not change.
 *
 * @param mesh The mesh whose textures are the new set.
 * @param keep How many leading textures stay.
 * @return True when replaced.
 */
static bool upload_set(const R_Mesh *mesh, size_t keep) {
    SysGlTextures *now = &held.textures;
    if (keep > mesh->texture_count || keep > now->count)
        return Sys_VideoFail("kept textures are not in the current set");
    SysGlTexture *next = mesh->texture_count ? SDL_calloc(mesh->texture_count, sizeof *next) : NULL;
    if (mesh->texture_count && !next)
        return Sys_VideoFail("allocate texture handles");
    glActiveTexture(GL_TEXTURE0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    if (!now->white.name)
        now->white.name = upload_image((const unsigned char[4]){255, 255, 255, 255}, 1, 1);
    uint64_t made = 0, bytes = 0;
    for (size_t i = 0; i < mesh->texture_count; ++i) {
        const R_Texture *source = &mesh->textures[i];
        bytes += image_bytes(source->width, source->height);
        const bool unchanged = source->serial != 0 && i < now->count && now->set[i].serial == source->serial;
        if (i < keep || unchanged) {
            next[i] = now->set[i];
        } else {
            next[i].name = upload_image(source->rgba8, source->width, source->height);
            MOTECH_PROFILE_COUNT(MOTECH_PROFILE_TEXTURE_BYTES, image_bytes(source->width, source->height));
            ++made;
        }
        next[i].serial = source->serial;
    }
    if (glGetError() != GL_NO_ERROR) {
        drop_set(next, mesh->texture_count, now->set, now->count);
        return Sys_GlFail("upload textures");
    }
    drop_set(now->set, now->count, next, mesh->texture_count);
    now->set = next;
    now->count = mesh->texture_count;
    held.textures_made += made;
    held.texture_bytes = bytes;
    return true;
}

bool Sys_GlCompositeAt(const R_CommandList *commands, size_t *at) {
    *at = commands->pass_count;
    if (!commands->world_width)
        return true;
    for (size_t p = 0; p < commands->pass_count; ++p)
        if (commands->passes[p].composite) {
            *at = p;
            return true;
        }
    return Sys_VideoFail("a world size without a composite pass");
}

void Sys_GlPlace(const R_PassTarget *plan, int height) {
    /* GL's origin is the bottom left and the passes state theirs at the top left. */
    glViewport((GLint)plan->viewport_x, (GLint)((float)height - plan->viewport_y - plan->viewport_h),
               (GLsizei)plan->viewport_w, (GLsizei)plan->viewport_h);
    glDepthRangef(plan->min_depth, plan->max_depth);
    glEnable(GL_SCISSOR_TEST);
    glScissor((GLint)plan->scissor_x, (GLint)((int64_t)height - plan->scissor_y - (int64_t)plan->scissor_h),
              (GLsizei)plan->scissor_w, (GLsizei)plan->scissor_h);
}

void Sys_GlSceneClip(float to_clip[16], const R_Pass *pass) {
    memcpy(to_clip, pass->projection.matrix, sizeof pass->projection.matrix);
    for (size_t k = 1; k < 16; k += 4)
        to_clip[k] = -to_clip[k];
}

bool Sys_GlPassState(const R_Pass *pass, const R_PassTarget *plan, int height, float brightness) {
    const bool clears = plan->clear_color || plan->clear_depth;
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_PASSES, 1);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_CLEARS, plan->clear_color + plan->clear_depth);
    if (clears) {
        glDisable(GL_SCISSOR_TEST);
        glDepthMask(GL_TRUE);
        glClearColor(plan->color[0] * brightness, plan->color[1] * brightness, plan->color[2] * brightness, plan->color[3]);
        glClearDepthf(pass->clear_depth);
        const GLbitfield color = plan->clear_color ? GL_COLOR_BUFFER_BIT : 0u;
        const GLbitfield depth = plan->clear_depth ? GL_DEPTH_BUFFER_BIT : 0u;
        glClear(color | depth);
    }
    Sys_GlPlace(plan, height);
    return clears;
}

/**
 * Turns a capability on or off.
 *
 * @param what The capability.
 * @param on True for on.
 */
static void enable(GLenum what, bool on) {
    if (on)
        glEnable(what);
    else
        glDisable(what);
}

void Sys_GlBatchState(const R_DrawState *state, uint32_t *in_force) {
    /* The factors of each R_BLEND value: colour from, colour to, alpha from, alpha to. */
    static const GLenum factors[][4] = {
        [R_BLEND_NONE] = {GL_ONE, GL_ZERO, GL_ONE, GL_ZERO},
        [R_BLEND_ALPHA] = {GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA},
        [R_BLEND_ADDITIVE] = {GL_SRC_ALPHA, GL_ONE, GL_ONE, GL_ONE},
        [R_BLEND_PREMULTIPLIED] = {GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA},
        [R_BLEND_MULTIPLY] = {GL_DST_COLOR, GL_ZERO, GL_ZERO, GL_ONE},
        [R_BLEND_MODULATE2X] = {GL_DST_COLOR, GL_SRC_COLOR, GL_ZERO, GL_ONE},
        [R_BLEND_SCREEN] = {GL_ONE_MINUS_DST_COLOR, GL_ONE, GL_ZERO, GL_ONE},
    };
    const uint32_t depth = (uint32_t)state->depth_test | (uint32_t)state->depth_write << 1u;
    const uint32_t wanted = depth | state->cull_mode << 2u | state->blend_mode << 4u;
    if (wanted == *in_force)
        return;
    *in_force = wanted;
    enable(GL_DEPTH_TEST, state->depth_test);
    glDepthFunc(GL_LESS);
    glDepthMask(state->depth_write ? GL_TRUE : GL_FALSE);
    enable(GL_CULL_FACE, state->cull_mode != R_CULL_NONE);
    glFrontFace(GL_CCW);
    glCullFace(state->cull_mode == R_CULL_FRONT ? GL_FRONT : GL_BACK);
    enable(GL_BLEND, state->blend_mode != R_BLEND_NONE);
    const GLenum *f = factors[state->blend_mode];
    glBlendFuncSeparate(f[0], f[1], f[2], f[3]);
}

void Sys_GlPackRgb(unsigned char *packed, const unsigned char *rgba, int width, int height) {
    const size_t row = (size_t)width * 4u;
    size_t at = 0;
    for (int y = height - 1; y >= 0; --y)
        for (int x = 0; x < width; ++x, at += 3u)
            memcpy(packed + at, rgba + (size_t)y * row + (size_t)x * 4u, 3u);
}

bool Sys_GlRead(SysGlPicture *out, int width, int height) {
    const size_t pixels = (size_t)width * (size_t)height;
    unsigned char *rgba = SDL_malloc(pixels * 4u);
    unsigned char *packed = SDL_malloc(pixels * 3u);
    bool ok = rgba && packed;
    if (ok) {
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        MOTECH_PROFILE_COUNT(MOTECH_PROFILE_READBACKS, 1);
        ok = glGetError() == GL_NO_ERROR;
    }
    if (ok) {
        Sys_GlPackRgb(packed, rgba, width, height);
        *out = (SysGlPicture){packed, width, height};
    } else {
        SDL_free(packed);
    }
    SDL_free(rgba);
    return ok || Sys_VideoFail("read the picture back");
}

/**
 * Opens the context on the window and the version in it.
 *
 * @param win The window made with SDL_WINDOW_OPENGL.
 * @param headless True when there is no GL surface to make.
 * @param error Receives the reason on failure.
 * @param size The size of error.
 * @return True when the device is ready, or when headless.
 */
static bool gl_open(SDL_Window *win, bool headless, char *error, size_t size) {
    if (error && size)
        error[0] = '\0'; /* Sys_VideoFail keeps the reason */
    window = win;
    if (headless)
        return true;
    context = SDL_GL_CreateContext(window);
    if (!context)
        return Sys_VideoFail("create the OpenGL ES context");
    atomic_store(&owner, SDL_GetCurrentThreadID());
    (void)SDL_GL_SetSwapInterval(1);
    swap_interval = 1;
    Com_Note("video: GL_RENDERER=%s GL_VERSION=%s", (const char *)glGetString(GL_RENDERER),
             (const char *)glGetString(GL_VERSION));
    if (!sys_gl_version.open())
        return false;
    open_passes();
    return glGetError() == GL_NO_ERROR || Sys_GlFail("open the OpenGL ES device");
}

/** Deletes every GL object and the context. */
static void gl_close(void) {
    bool taken = false;
    if (context && enter(&taken)) {
        close_passes();
        drop_set(held.textures.set, held.textures.count, NULL, 0);
        glDeleteTextures(1, &held.textures.white.name);
        sys_gl_version.close();
        (void)context_current(false);
        SDL_GL_DestroyContext(context);
    }
    context = NULL;
    window = NULL;
    atomic_store(&owner, 0);
    held = (typeof(held)){0};
}

/**
 * Makes the context current on the calling thread, for the render thread of r_smp.
 *
 * @return True when current here, or when there is none.
 */
static bool gl_bind_thread(void) {
    bool taken = false;
    return !context || enter(&taken);
}

/** Releases the context from the calling thread when it holds it. */
static void gl_unbind_thread(void) {
    if (context && atomic_load(&owner) == SDL_GetCurrentThreadID())
        (void)context_current(false);
}

/**
 * Makes the render targets for a size and a sample count.
 *
 * @param width Target width.
 * @param height Target height.
 * @param msaa Sample count.
 * @return True when made.
 */
static bool gl_target(uint32_t width, uint32_t height, uint32_t msaa) {
    bool taken = false;
    if (!enter(&taken))
        return false;
    const uint32_t most = (uint32_t)sys_gl_version.edge_most();
    held.has_target = width <= most && height <= most ? sys_gl_version.target(width, height, msaa)
                                                      : Sys_VideoFail("render target larger than the device allows");
    held.width = width;
    held.height = height;
    leave(taken);
    return held.has_target;
}

/**
 * Replaces the texture set.
 *
 * @param mesh The mesh whose textures are the new set.
 * @param keep How many leading textures stay.
 * @return True when replaced.
 */
static bool gl_upload(const R_Mesh *mesh, size_t keep) {
    bool taken = false;
    if (!enter(&taken))
        return false;
    const bool ok = upload_set(mesh, keep);
    leave(taken);
    return ok;
}

/**
 * Draws the frame into the target, where it stays until present shows it, so a draw never waits for the display.
 *
 * @param commands The frame.
 * @return True when drawn.
 */
static bool gl_draw(const R_CommandList *commands) {
    const uint64_t start_ns = Sys_Nanoseconds();
    bool taken = false;
    if (!enter(&taken))
        return false;
    R_CommandList shown = *commands;
    R_Pass clear_pass;
    if (shown.pass_count == 0) {
        /* A frame with no pass shows its clear colour. */
        R_PassInit(&clear_pass);
        clear_pass.clear_flags = R_CLEAR_ALL;
        memcpy(clear_pass.clear_color, commands->clear, sizeof clear_pass.clear_color);
        shown.passes = &clear_pass;
        shown.pass_count = 1;
    }
    const Sys_GpuPicture picture = {.noise_seed = (float)(Sys_NoiseSeed()),
                                    .brightness = sys_brightness,
                                    .texture_filter = sys_texture_filter,
                                    .world_smooth = sys_world_smooth,
                                    .world_width = commands->world_width,
                                    .world_height = commands->world_height,
                                    .clock_passed = commands->clock_passed};
    begin_passes();
    MOTECH_PROFILE_BEGIN(draw_zone, "Frame Draw", MOTECH_PROFILE_TAG_RENDER, MOTECH_PROFILE_CPU);
    bool ok = held.has_target ? sys_gl_version.draw(&shown, &picture, &held.textures) : Sys_VideoFail("draw without a render target");
    MOTECH_PROFILE_END(draw_zone);
    if (ok && held.copy_wanted && !held.copy_started) {
        held.copy_started = sys_gl_version.copy();
        held.copy_wanted = false;
    }
    if (ok && glGetError() != GL_NO_ERROR)
        ok = Sys_GlFail("draw frame");
    leave(taken);
    if (!ok)
        return false;
    const uint64_t end_ns = Sys_Nanoseconds();
    R_ComputeStats(commands, &held.last);
    held.last.frame_us = end_ns >= start_ns ? (end_ns - start_ns) / 1000u : 0u;
    ++held.frames;
    return true;
}

bool Sys_GlWindowSize(int *width, int *height) {
    return SDL_GetWindowSizeInPixels(window, width, height) && *width > 0 && *height > 0;
}

bool Sys_GlSwap(void) { return SDL_GL_SwapWindow(window) || Sys_VideoFail("swap window"); }

/**
 * Shows the last rendered target in the window and swaps.
 *
 * @param mode The present mode: vsync waits for the display, immediate does not.
 * @return True when shown.
 */
static bool gl_present(Sys_PresentMode mode) {
    bool taken = false;
    if (!held.has_target || !enter(&taken))
        return false;
    const int wanted = mode == SYS_PRESENT_VSYNC ? 1 : 0;
    int width = 0, height = 0;
    bool ok = Sys_GlWindowSize(&width, &height);
    if (!ok) {
        (void)Sys_VideoFail("window size");
    } else if (wanted != swap_interval && !SDL_GL_SetSwapInterval(wanted)) {
        ok = Sys_VideoFail("set the swap interval");
    } else {
        swap_interval = wanted;
        ok = sys_gl_version.show(width, height);
    }
    leave(taken);
    return ok;
}

/**
 * Hands a picture to the caller.
 *
 * @param picture The picture.
 * @param rgb Receives the pixels.
 * @param width Receives the width.
 * @param height Receives the height.
 */
static void give(const SysGlPicture *picture, unsigned char **rgb, uint32_t *width, uint32_t *height) {
    *rgb = picture->rgb;
    *width = (uint32_t)picture->width;
    *height = (uint32_t)picture->height;
}

/**
 * Reads the target.
 *
 * @param rgb Receives the pixels, freed with SDL_free.
 * @param width Receives the width.
 * @param height Receives the height.
 * @return True when read.
 */
static bool gl_read_pixels(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    bool taken = false;
    const bool asked = rgb && width && height;
    if (!asked || !held.has_target || !enter(&taken))
        return false;
    SysGlPicture picture = {0};
    const bool ok = sys_gl_version.read(&picture);
    leave(taken);
    if (ok)
        give(&picture, rgb, width, height);
    return ok;
}

/**
 * Asks the next drawn frame to be copied for a later non waiting read.
 *
 * @return True when asked.
 */
static bool gl_arm_capture(void) {
    if (!context || held.copy_started)
        return false;
    held.copy_wanted = true;
    return true;
}

/**
 * Says whether an armed capture is asked for or waiting.
 *
 * @return True when pending.
 */
static bool gl_capture_pending(void) { return held.copy_wanted || held.copy_started; }

/**
 * Reads the armed capture when the GPU has finished it. It never waits: false means not ready or nothing armed.
 *
 * @param rgb Receives the pixels, freed with SDL_free.
 * @param width Receives the width.
 * @param height Receives the height.
 * @return True when read.
 */
static bool gl_read_armed(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    bool taken = false;
    const bool asked = rgb && width && height;
    if (!asked || !held.copy_started || !enter(&taken))
        return false;
    SysGlPicture picture = {0};
    const SysGlCopy at = sys_gl_version.copied(&picture);
    leave(taken);
    /* A failed copy never succeeds later, so it is over like a finished one. */
    held.copy_started = at == SYS_GL_COPY_WAITS;
    if (at == SYS_GL_COPY_DONE)
        give(&picture, rgb, width, height);
    return at == SYS_GL_COPY_DONE;
}

/**
 * Gives the stats of the last drawn frame.
 *
 * @param out Receives them.
 * @return True when a frame was drawn.
 */
static bool gl_stats(R_RenderStats *out) {
    if (!out || !held.frames)
        return false;
    *out = held.last;
    out->frames_drawn = held.frames;
    out->textures_made = held.textures_made;
    out->pipelines_made = sys_gl_version.programs_made();
    out->held_texture_bytes = held.texture_bytes;
    return true;
}

/**
 * Names the device.
 *
 * @return The name.
 */
static const char *gl_name(void) { return sys_gl_version.name; }

/**
 * Says what the device needs.
 *
 * @return The sentence of the version.
 */
static const char *gl_needs(void) { return sys_gl_version.needs; }

/**
 * Says whether the window can present with the mode. The context swaps at its swap interval: one waits for the display, zero
 * does not and is what a variable refresh display follows. Mailbox is not an interval, so this device does not offer it.
 *
 * @param mode The mode.
 * @return True for vsync and immediate on an open context.
 */
static bool gl_present_supported(Sys_PresentMode mode) {
    const bool offered = mode == SYS_PRESENT_VSYNC || mode == SYS_PRESENT_IMMEDIATE;
    return context && offered;
}

/**
 * Says whether the targets can have the sample count.
 *
 * @param samples 2, 4 or 8.
 * @return True when the version allows it.
 */
static bool gl_msaa_supported(uint32_t samples) { return context && samples <= sys_gl_version.samples_most(); }

/**
 * Says whether the version draws lit passes.
 *
 * @return True when it does.
 */
static bool gl_draws_lights(void) { return sys_gl_version.draws_lights; }

/**
 * Says whether the version shows its target through the filters of MoTech.
 *
 * @return True when it does.
 */
static bool gl_shows_filters(void) { return sys_gl_version.shows_filters; }

/**
 * A GL driver queues its own frames and offers no count to set.
 *
 * @param frames Unused.
 * @return Always false.
 */
static bool gl_frames_in_flight(uint32_t frames) {
    (void)frames;
    return false;
}

/**
 * Says whether a renderer string names a software rasteriser.
 *
 * @param renderer The string of GL_RENDERER.
 * @return True for one.
 */
static bool draws_in_software(const char *renderer) {
    static const char *const names[] = {"llvmpipe", "SwiftShader", "softpipe"};
    for (size_t i = 0; i < sizeof names / sizeof *names; ++i)
        if (strstr(renderer, names[i]))
            return true;
    return false;
}

/**
 * Describes the context: its largest target, whether it is a software rasteriser, and its version and renderer strings.
 *
 * @param out Receives the description.
 * @return True when described.
 */
static bool gl_info(Sys_GpuInfo *out) {
    bool taken = false;
    if (!out || !context || !enter(&taken))
        return false;
    *out = (Sys_GpuInfo){.max_texture = (uint32_t)sys_gl_version.edge_most()};
    const char *release = (const char *)glGetString(GL_VERSION);
    const char *renderer = (const char *)glGetString(GL_RENDERER);
    Com_Text(out->renderer, sizeof out->renderer, "%s", release ? release : "");
    Com_Text(out->adapter, sizeof out->adapter, "%s", renderer ? renderer : "");
    out->software = renderer && draws_in_software(renderer);
    leave(taken);
    return true;
}

/** Waits until the GPU finished every submitted frame. */
static void gl_wait_idle(void) {
    bool taken = false;
    if (!context || !enter(&taken))
        return;
    glFinish();
    leave(taken);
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
static bool gl_select(const char *renderer, const char *adapter, char *error, size_t size) {
    (void)adapter;
    if (!strcmp(renderer, "auto") || !strcmp(renderer, "opengl"))
        return true;
    Com_Text(error, size, "the %s renderer does not exist in the OpenGL ES backend of this build", renderer);
    return false;
}

const Sys_GpuDevice *Sys_GpuBackend(void) {
    static const Sys_GpuDevice device = {.open = gl_open,
                                         .close = gl_close,
                                         .bind_thread = gl_bind_thread,
                                         .unbind_thread = gl_unbind_thread,
                                         .target = gl_target,
                                         .upload = gl_upload,
                                         .draw = gl_draw,
                                         .present = gl_present,
                                         .read_pixels = gl_read_pixels,
                                         .stats = gl_stats,
                                         .name = gl_name,
                                         .needs = gl_needs,
                                         .present_supported = gl_present_supported,
                                         .msaa_supported = gl_msaa_supported,
                                         .draws_lights = gl_draws_lights,
                                         .shows_filters = gl_shows_filters,
                                         .frames_in_flight = gl_frames_in_flight,
                                         .info = gl_info,
                                         .arm_capture = gl_arm_capture,
                                         .capture_pending = gl_capture_pending,
                                         .read_armed = gl_read_armed,
                                         .wait_idle = gl_wait_idle,
                                         .select = gl_select};
    return &device;
}

uint64_t Sys_GpuWindowFlags(void) {
    (void)SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    (void)SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, sys_gl_version.major);
    (void)SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    /* The window has no depth of its own: a frame draws into a target of the device. */
    (void)SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    return SDL_WINDOW_RESIZABLE | SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN;
}

bool Sys_GlColoursSend(const R_WorldData *data, R_VertexRange range) {
    float *packed = SDL_malloc((size_t)range.count * SYS_GL_COLOUR_BYTES);
    if (!packed)
        return Sys_VideoFail("allocate the colours of a static mesh");
    for (size_t v = 0; v < range.count; ++v)
        memcpy(packed + v * 4u, data->vertices[range.first + v].color, SYS_GL_COLOUR_BYTES);
    glBufferSubData(GL_ARRAY_BUFFER, (GLintptr)range.first * SYS_GL_COLOUR_BYTES, (GLsizeiptr)range.count * SYS_GL_COLOUR_BYTES,
                    packed);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_VERTEX_BYTES, (uint64_t)range.count * SYS_GL_COLOUR_BYTES);
    SDL_free(packed);
    return true;
}

/**
 * Uploads a static mesh, or the colours of it that changed.
 *
 * @param data The mesh.
 * @param kept How the device keeps it.
 * @return True when the device holds it as it is.
 */
static bool sync_mesh(const R_WorldData *data, const SysGlKept *kept) {
    uint32_t buffer = 0;
    uint64_t *revision = kept->find(data->id, &buffer);
    if (!revision)
        return kept->upload(data);
    if (*revision == data->colors)
        return true;
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    for (size_t r = 0; r < data->recolored_count; ++r)
        if (!Sys_GlColoursSend(data, data->recolored[r]))
            return false;
    *revision = data->colors;
    return true;
}

bool Sys_GlKeptSync(const R_CommandList *commands, const SysGlKept *kept) {
    for (size_t p = 0; p < commands->pass_count; ++p) {
        const R_Pass *pass = &commands->passes[p];
        if (!pass->has_mesh || !pass->mesh.world_mesh)
            continue;
        const R_WorldData *data = R_WorldMeshFind(pass->mesh.world_mesh);
        if (!data)
            return Sys_VideoFail("a pass of a static mesh that is gone");
        if (!sync_mesh(data, kept))
            return false;
    }
    return true;
}
