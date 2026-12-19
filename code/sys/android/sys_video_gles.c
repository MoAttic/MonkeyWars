/* SPDX-License-Identifier: GPL-3.0-or-later */
/* OpenGL ES 3.0 video backend for Android: the same Sys_* video seam as code/sys/sys_video.c, drawing the
 * same R_CommandList. Clip depth arrives as 0..1 (SDL_GPU convention) and is remapped to GL's -1..1 in the
 * vertex shader; textures keep UV (0,0) at the first row. Frames render at the size given to Sys_VideoInit into an
 * offscreen target, which is then scaled (aspect kept, black bars) to the window; Sys_CaptureFrame reads the
 * target, so a capture is the same on every screen. */
#include "sys/sys_local.h"
#include "renderer/r_public.h"
#include <GLES3/gl3.h>
#include <stdio.h>
#include <string.h>

SDL_Window *sys_window;
static SDL_GLContext context;
static GLuint program, vao, vertex_buffer, index_buffer;
static GLint u_view_projection, u_material, u_texture;
static GLuint samplers[3][3][2];
static GLuint target_fbo, target_color, target_depth;
static GLuint white_texture;
static GLuint *textures;
static size_t texture_count;
static const R_Texture *source_textures;
static bool resources_ready;
static int target_width, target_height; /* the fixed render size asked of Sys_VideoInit */
static int requested_width, requested_height;
static bool has_frame;
static R_RenderStats last_stats;
static bool has_stats;

static const char *const vertex_source =
    "#version 300 es\n"
    "layout(location = 0) in vec3 position;\n"
    "layout(location = 1) in vec4 color;\n"
    "layout(location = 2) in vec2 uv;\n"
    "uniform mat4 view_projection;\n"
    "out vec4 vertex_color;\n"
    "out vec2 vertex_uv;\n"
    "void main() {\n"
    "    vec4 p = view_projection * vec4(position, 1.0);\n"
    "    p.z = 2.0 * p.z - p.w;\n"
    "    gl_Position = p;\n"
    "    vertex_color = color;\n"
    "    vertex_uv = uv;\n"
    "}\n";
static const char *const fragment_source =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec4 vertex_color;\n"
    "in vec2 vertex_uv;\n"
    "uniform sampler2D color_texture;\n"
    "uniform vec4 material;\n"
    "out vec4 output_color;\n"
    "void main() {\n"
    "    vec4 shaded = texture(color_texture, vertex_uv) * vertex_color;\n"
    "    if (material.y == 1.0 && shaded.a < material.x)\n"
    "        discard;\n"
    "    output_color = shaded;\n"
    "}\n";

static bool video_fail(const char *stage) {
    char message[512];
    const char *detail = SDL_GetError();
    (void)snprintf(message, sizeof(message), "video: %s: %s (gl 0x%x)", stage,
                   detail && *detail ? detail : "no SDL error detail", (unsigned)glGetError());
    Sys_Log(message);
    return false;
}
static GLuint compile(GLenum type, const char *source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(shader, sizeof(log), NULL, log);
        Sys_Log(log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}
static bool ensure_target(int width, int height) {
    if (target_fbo && width == target_width && height == target_height)
        return true;
    if (target_color)
        glDeleteTextures(1, &target_color);
    if (target_depth)
        glDeleteRenderbuffers(1, &target_depth);
    if (!target_fbo)
        glGenFramebuffers(1, &target_fbo);
    glGenTextures(1, &target_color);
    glBindTexture(GL_TEXTURE_2D, target_color);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glGenRenderbuffers(1, &target_depth);
    glBindRenderbuffer(GL_RENDERBUFFER, target_depth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
    glBindFramebuffer(GL_FRAMEBUFFER, target_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target_color, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, target_depth);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        return video_fail("offscreen target incomplete");
    target_width = width;
    target_height = height;
    return true;
}
static void release_textures(void) {
    if (textures && texture_count)
        glDeleteTextures((GLsizei)texture_count, textures);
    SDL_free(textures);
    textures = NULL;
    texture_count = 0;
    if (white_texture)
        glDeleteTextures(1, &white_texture);
    white_texture = 0;
    source_textures = NULL;
    resources_ready = false;
}
static GLuint upload(const unsigned char *rgba, int width, int height) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    return texture;
}
/* The GLES backend replaces the whole set: keep only says the first textures are unchanged. */
bool Sys_UpdateRenderResources(const R_Mesh *mesh, size_t keep) {
    (void)keep;
    return Sys_SetRenderResources(mesh);
}
bool Sys_SetRenderResources(const R_Mesh *mesh) {
    if (!R_ValidateMesh(mesh)) {
        Sys_Log("video: invalid mesh resources");
        return false;
    }
    if (sys_headless) {
        source_textures = mesh->textures;
        texture_count = mesh->texture_count;
        resources_ready = true;
        return true;
    }
    if (!context)
        return video_fail("set render resources before GL initialization");
    GLuint *next = NULL;
    if (mesh->texture_count) {
        next = (GLuint *)SDL_calloc(mesh->texture_count, sizeof(*next));
        if (!next)
            return video_fail("allocate texture handles");
    }
    for (size_t i = 0; i < mesh->texture_count; ++i)
        next[i] = upload(mesh->textures[i].rgba8, (int)mesh->textures[i].width,
                         (int)mesh->textures[i].height);
    const unsigned char white[4] = {255, 255, 255, 255};
    GLuint next_white = upload(white, 1, 1);
    if (glGetError() != GL_NO_ERROR) {
        glDeleteTextures((GLsizei)mesh->texture_count, next);
        glDeleteTextures(1, &next_white);
        SDL_free(next);
        return video_fail("upload textures");
    }
    release_textures();
    textures = next;
    texture_count = mesh->texture_count;
    white_texture = next_white;
    source_textures = mesh->textures;
    resources_ready = true;
    return true;
}
bool Sys_VideoInit(const char *title, int width, int height) {
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    requested_width = width;
    requested_height = height;
    sys_window = SDL_CreateWindow(title, width, height,
                                  SDL_WINDOW_RESIZABLE | SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);
    if (!sys_window)
        return video_fail("create window");
    context = SDL_GL_CreateContext(sys_window);
    if (!context)
        return video_fail("create GLES3 context");
    (void)SDL_GL_SetSwapInterval(1);
    char message[512];
    (void)snprintf(message, sizeof(message), "video: GL_RENDERER=%s GL_VERSION=%s",
                   (const char *)glGetString(GL_RENDERER), (const char *)glGetString(GL_VERSION));
    Sys_Log(message);
    GLuint vertex = compile(GL_VERTEX_SHADER, vertex_source);
    GLuint fragment = compile(GL_FRAGMENT_SHADER, fragment_source);
    if (!vertex || !fragment)
        return video_fail("compile shaders");
    program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint linked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked)
        return video_fail("link program");
    u_view_projection = glGetUniformLocation(program, "view_projection");
    u_material = glGetUniformLocation(program, "material");
    u_texture = glGetUniformLocation(program, "color_texture");
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vertex_buffer);
    glGenBuffers(1, &index_buffer);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(R_Vertex),
                          (const void *)offsetof(R_Vertex, position));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(R_Vertex),
                          (const void *)offsetof(R_Vertex, color));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(R_Vertex),
                          (const void *)offsetof(R_Vertex, uv));
    static const GLint wrap[3] = {GL_REPEAT, GL_CLAMP_TO_EDGE, GL_MIRRORED_REPEAT};
    for (int u = 0; u < 3; ++u)
        for (int v = 0; v < 3; ++v)
            for (int filter = 0; filter < 2; ++filter) {
                GLuint sampler = 0;
                glGenSamplers(1, &sampler);
                const GLint quality = filter == R_FILTER_LINEAR ? GL_LINEAR : GL_NEAREST;
                glSamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, quality);
                glSamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, quality);
                glSamplerParameteri(sampler, GL_TEXTURE_WRAP_S, wrap[u]);
                glSamplerParameteri(sampler, GL_TEXTURE_WRAP_T, wrap[v]);
                samplers[u][v][filter] = sampler;
            }
    return glGetError() == GL_NO_ERROR || video_fail("create pipeline state");
}
bool Sys_SetFullscreen(bool fullscreen) {
    return sys_headless || (sys_window && SDL_SetWindowFullscreen(sys_window, fullscreen));
}
float Sys_VideoAspect(void) {
    if (requested_width > 0 && requested_height > 0)
        return (float)requested_width / (float)requested_height;
    return 16.0f / 9.0f;
}
bool Sys_Render(const R_CommandList *commands) {
    if (!R_Validate(commands)) {
        Sys_Log("video: invalid render command list");
        return false;
    }
    /* This backend draws the one mesh of a list and not render passes. A list of passes is refused, and not drawn as a
     * cleared frame that reports success. Passes (native draws, fog, lights, the filters) need this backend to grow. */
    if (commands->pass_count > 0) {
        Sys_Log("video: the GLES backend does not draw render passes yet");
        return false;
    }
    if (commands->has_mesh &&
        (!resources_ready || commands->mesh.textures != source_textures ||
         commands->mesh.texture_count != texture_count)) {
        Sys_Log("video: mesh texture resources were not loaded");
        return false;
    }
    if (sys_headless)
        return true;
    int window_width = 0, window_height = 0;
    if (!SDL_GetWindowSizeInPixels(sys_window, &window_width, &window_height) || window_width < 1 ||
        window_height < 1)
        return video_fail("window size");
    const int width = requested_width, height = requested_height;
    if (!ensure_target(width, height))
        return false;
    glBindFramebuffer(GL_FRAMEBUFFER, target_fbo);
    glViewport(0, 0, width, height);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glClearColor(commands->clear[0], commands->clear[1], commands->clear[2], commands->clear[3]);
    glClearDepthf(1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (commands->has_mesh) {
        const R_Mesh *mesh = &commands->mesh;
        glUseProgram(program);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(mesh->vertex_count * sizeof(R_Vertex)),
                     mesh->vertices, GL_STREAM_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(mesh->index_count * sizeof(uint32_t)),
                     mesh->indices, GL_STREAM_DRAW);
        glUniformMatrix4fv(u_view_projection, 1, GL_FALSE, commands->view_projection);
        glUniform1i(u_texture, 0);
        glActiveTexture(GL_TEXTURE0);
        for (size_t i = 0; i < mesh->batch_count; ++i) {
            const R_Batch *batch = &mesh->batches[i];
            const R_Material *material = &mesh->materials[batch->material_index];
            glUniform4f(u_material, material->alpha_cutoff, (float)material->alpha_mode, 0.0f,
                        0.0f);
            const bool blend = material->alpha_mode == R_ALPHA_BLEND;
            if (blend) {
                glEnable(GL_BLEND);
                glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE,
                                    GL_ONE_MINUS_SRC_ALPHA);
            } else {
                glDisable(GL_BLEND);
            }
            glDepthMask(blend ? GL_FALSE : GL_TRUE);
            glBindTexture(GL_TEXTURE_2D, material->texture_index == R_TEXTURE_NONE
                                             ? white_texture
                                             : textures[material->texture_index]);
            glBindSampler(0, samplers[material->wrap_u][material->wrap_v][material->filter]);
            glDrawElements(GL_TRIANGLES, (GLsizei)batch->index_count, GL_UNSIGNED_INT,
                           (const void *)((size_t)batch->first_index * sizeof(uint32_t)));
        }
        glDepthMask(GL_TRUE);
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, target_fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    int fit_width = window_width, fit_height = window_width * height / width;
    if (fit_height > window_height) {
        fit_height = window_height;
        fit_width = window_height * width / height;
    }
    const int x0 = (window_width - fit_width) / 2, y0 = (window_height - fit_height) / 2;
    glBlitFramebuffer(0, 0, width, height, x0, y0, x0 + fit_width, y0 + fit_height,
                      GL_COLOR_BUFFER_BIT, fit_width == width ? GL_NEAREST : GL_LINEAR);
    glBindFramebuffer(GL_FRAMEBUFFER, target_fbo);
    has_frame = true;
    if (glGetError() != GL_NO_ERROR)
        return video_fail("draw frame");
    if (!SDL_GL_SwapWindow(sys_window))
        return video_fail("swap window");
    R_ComputeStats(commands, &last_stats);
    has_stats = true;
    return true;
}
bool Sys_GetRenderStats(R_RenderStats *stats) {
    if (!stats || !has_stats)
        return false;
    *stats = last_stats;
    return true;
}
/* The frame as tightly packed RGB rows from the top, in memory the caller frees with Sys_FreeCapture. */
bool Sys_CaptureFrameToMemory(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    if (sys_headless || !context || !has_frame || !rgb || !width || !height || target_width < 1 || target_height < 1)
        return false;
    const size_t row = (size_t)target_width * 4u;
    unsigned char *rgba = SDL_malloc(row * (size_t)target_height);
    unsigned char *packed = SDL_malloc((size_t)target_width * (size_t)target_height * 3u);
    if (!rgba || !packed) {
        SDL_free(rgba);
        SDL_free(packed);
        return false;
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, target_fbo);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, target_width, target_height, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    const bool ok = glGetError() == GL_NO_ERROR;
    if (ok) {
        size_t at = 0;
        for (int y = target_height - 1; y >= 0; --y) /* GL rows run bottom-up */
            for (int x = 0; x < target_width; ++x, at += 3u)
                memcpy(packed + at, rgba + (size_t)y * row + (size_t)x * 4u, 3u);
        *rgb = packed;
        *width = (uint32_t)target_width;
        *height = (uint32_t)target_height;
    } else {
        SDL_free(packed);
    }
    SDL_free(rgba);
    return ok;
}
void Sys_FreeCapture(unsigned char *rgb) { SDL_free(rgb); }
bool Sys_CaptureFrame(const char *path) {
    if (!path || !*path)
        return false;
    unsigned char *rgb = NULL;
    uint32_t width = 0, height = 0;
    if (!Sys_CaptureFrameToMemory(&rgb, &width, &height))
        return false;
    FILE *out = fopen(path, "wb");
    bool ok = out && fprintf(out, "P6\n%u %u\n255\n", width, height) >= 0 &&
              fwrite(rgb, 3, (size_t)width * height, out) == (size_t)width * height;
    if (out && fclose(out) != 0)
        ok = false;
    SDL_free(rgb);
    return ok;
}

/* The context swaps at its swap interval: one waits for the display, zero does not. Mailbox is not an interval, so this
 * backend does not offer it. */
static Sys_PresentMode present_mode = SYS_PRESENT_VSYNC;
bool Sys_PresentModeSupported(Sys_PresentMode mode) {
    return !sys_headless && context && (mode == SYS_PRESENT_VSYNC || mode == SYS_PRESENT_IMMEDIATE);
}
bool Sys_SetPresentMode(Sys_PresentMode mode) {
    if (!Sys_PresentModeSupported(mode) || !SDL_GL_SetSwapInterval(mode == SYS_PRESENT_VSYNC ? 1 : 0))
        return false;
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
    if (context) {
        release_textures();
        for (int u = 0; u < 3; ++u)
            for (int v = 0; v < 3; ++v)
                for (int filter = 0; filter < 2; ++filter)
                    glDeleteSamplers(1, &samplers[u][v][filter]);
        glDeleteBuffers(1, &vertex_buffer);
        glDeleteBuffers(1, &index_buffer);
        glDeleteVertexArrays(1, &vao);
        glDeleteProgram(program);
        if (target_color)
            glDeleteTextures(1, &target_color);
        if (target_depth)
            glDeleteRenderbuffers(1, &target_depth);
        if (target_fbo)
            glDeleteFramebuffers(1, &target_fbo);
        SDL_GL_DestroyContext(context);
    } else {
        release_textures();
    }
    if (sys_window)
        SDL_DestroyWindow(sys_window);
    context = NULL;
    sys_window = NULL;
    program = vao = vertex_buffer = index_buffer = 0;
    target_fbo = target_color = target_depth = 0;
    target_width = target_height = 0;
    requested_width = requested_height = 0;
    memset(samplers, 0, sizeof(samplers));
    has_frame = false;
    last_stats = (R_RenderStats){0};
    has_stats = false;
}
