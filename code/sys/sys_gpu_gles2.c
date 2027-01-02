/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Tiny version of the OpenGL ES device (sys_gpu_gl.h): OpenGL ES 2.0 for VideoCore IV under Mesa's vc4 driver, over
 * the same shader bodies as every other device.
 *
 * It differs from OpenGL ES 3.0 in these points:
 * - A program is made for one draw state, with the state as constants (sys_gles2_state.h). Programs are kept.
 * - The GPU reads 16 bit indices alone, so batches are cut into runs (sys_gpu_index.h).
 * - Uniforms belong to a program, so each program remembers what it was given and takes only what changed.
 * - A wrap and a filter belong to a texture, which remembers them the same way (SysGlTexture.sampling).
 * - It draws no dynamic lights and refuses a lit pass. The baked light of the levels is in the vertex colours.
 * - A target has one sample. The edge smoothing of the composite needs none.
 *
 * VideoCore IV draws in tiles. The depth of a target is never read after its last pass, so it is discarded there, and the GPU
 * does not write it to memory.
 */
#include "qcommon/com_screen.h"
#include "sys_gles2_state.h"
#include "sys_gpu_gl.h"
#include "sys_gpu_index.h"
#include "sys_gpu_order.h"
#include "sys_local.h"
#include "depth_es2_frag.h"
#include "depth_es2_vert.h"
#include "triangle_es2_frag.h"
#include "triangle_es2_vert.h"
#include "motech/profiler.h"
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <stdlib.h>
#include <string.h>

/* The members of the material block that a body without lights reads: where each starts in it. All are one vec4. */
enum { MEMBERS = 11 };
static const struct {
    const char *name;
    size_t at;
} members[MEMBERS] = {{"material.parameters", 0}, {"material.fog_color", 4}, {"material.combiner", 8},
                      {"material.light_info", 12}, {"material.extra", 24},    {"material.prim_color", 28},
                      {"material.env_color", 32},  {"material.tint", 52},     {"material.room", SYS_MATERIAL_ROOM},
                      {"material.fade", SYS_MATERIAL_FADE},   {"material.soft", SYS_MATERIAL_SOFT}};

/* One program and the uniforms it holds. */
typedef struct Program {
    SysGles2State state;
    GLuint name;
    GLint view_projection, model, fog_params, texels_a_pixel, scene_texel;
    GLint places[MEMBERS];
    uint32_t given[MEMBERS][4]; /* as words, so no float is compared through memory */
    uint64_t pass;              /* the pass whose camera it holds */
} Program;

/* One set of render targets. */
typedef struct Target {
    GLuint fbo, depth;
    SysGlTexture color;
    GLuint scene_fbo;
    SysGlTexture scene_depth; /* what soft draws fade near (sys_gpu_depth.h), made by the first frame that has one */
    int width, height;
} Target;

/* The program that draws depth alone, for the scene depth. */
typedef struct DepthProgram {
    GLuint name;
    GLint to_clip, cut;
} DepthProgram;

/* A mesh the device keeps (R_WorldData): everything uploaded once, the colours in a buffer of their own, so a recolour
 * sends colours alone. Its indices are cut once into 16 bit runs, each at the place of its 32 bit indices. */
typedef struct KeptBuffers {
    uint32_t id;
    uint64_t colors; /* the revision the colour buffer holds */
    GLuint vertices, colours, indices;
    Sys_GpuIndexRun *runs;
    size_t run_count;
} KeptBuffers;

/* One draw call: where its indices start in the index buffer, in indices, and its run. */
typedef struct Draw {
    size_t first;
    Sys_GpuIndexRun run;
} Draw;

/* An array that is kept across frames and grows, so a frame allocates nothing. */
typedef struct Grown {
    void *items;
    size_t count, capacity;
} Grown;

static struct {
    Grown programs; /* of Program */
    DepthProgram depth;
    size_t used;    /* the program in use, SIZE_MAX for none */
    uint64_t pass;  /* counts every pass drawn since the opening */
    GLuint vertices, indices;
    Grown offsets;  /* of size_t: where the vertices of each pass start in the buffer, in bytes */
    Grown draws;    /* of Draw: of every batch of each pass, the passes as the frame has them */
    Grown firsts;   /* of size_t: the first draw of each pass */
    Sys_GpuOrder order; /* in which the passes of the frame draw */
    Grown shorts;   /* of uint16_t: the indices of every draw */
    size_t pointed; /* where the vertex attributes point, SIZE_MAX for nowhere */
    Grown kept;     /* of KeptBuffers */
    const KeptBuffers *source; /* whose buffers are bound, NULL for those of the frame */
    R_Pass *resolved; /* the passes of a frame with their kept meshes resolved */
    size_t resolved_capacity;
    /* full is what the capture and the present read. world holds the 3D picture of a frame with a world size, which the frame's
     * composite pass samples into full. */
    Target full, world;
    int edge_most;
    SysGlPicture copy;
    PFNGLDISCARDFRAMEBUFFEREXTPROC discard;
} gl;

/**
 * Gives room for more items at the end of an array and counts them in.
 *
 * @param array The array.
 * @param more How many.
 * @param size Bytes of one.
 * @return The first new item, or NULL with the cause said.
 */
static void *grow(Grown *array, size_t more, size_t size) {
    if (more > SIZE_MAX / 2 / size - array->count) {
        (void)Sys_VideoFail("a frame larger than memory");
        return NULL;
    }
    const size_t wanted = array->count + more;
    if (wanted > array->capacity) {
        const size_t capacity = wanted + wanted / 2;
        void *items = SDL_realloc(array->items, capacity * size);
        if (!items) {
            (void)Sys_VideoFail("allocate the arrays of a frame");
            return NULL;
        }
        array->items = items;
        array->capacity = capacity;
    }
    unsigned char *first = (unsigned char *)array->items + array->count * size;
    array->count = wanted;
    return first;
}

/**
 * Deletes the images of a target. The framebuffer name stays for the next size.
 *
 * @param target The target.
 */
static void drop_images(Target *target) {
    glDeleteTextures(1, &target->color.name);
    glDeleteTextures(1, &target->scene_depth.name);
    glDeleteRenderbuffers(1, &target->depth);
    target->color = target->scene_depth = (SysGlTexture){0};
    target->depth = 0;
}

/**
 * Makes the colour and the depth of a target.
 *
 * @param target The target to replace.
 * @param width Width.
 * @param height Height.
 * @return True when the target is complete.
 */
static bool make_target(Target *target, uint32_t width, uint32_t height) {
    drop_images(target);
    if (!target->fbo) {
        glGenFramebuffers(1, &target->fbo);
        glGenFramebuffers(1, &target->scene_fbo);
    }
    target->width = (int)width;
    target->height = (int)height;
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(1, &target->color.name);
    glBindTexture(GL_TEXTURE_2D, target->color.name);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, target->width, target->height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glBindFramebuffer(GL_FRAMEBUFFER, target->fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target->color.name, 0);
    glGenRenderbuffers(1, &target->depth);
    glBindRenderbuffer(GL_RENDERBUFFER, target->depth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24_OES, target->width, target->height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, target->depth);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE && glGetError() == GL_NO_ERROR)
        return true;
    drop_images(target);
    target->width = target->height = 0;
    return Sys_GlFail("create render target");
}

/**
 * Makes the target of the picture.
 *
 * @param width Width.
 * @param height Height.
 * @param samples Sample count, 1 alone.
 * @return True when made.
 */
static bool es2_target(uint32_t width, uint32_t height, uint32_t samples) {
    if (samples > 1)
        return Sys_VideoFail("the OpenGL ES 2.0 device draws one sample a pixel");
    return make_target(&gl.full, width, height);
}

/**
 * Makes the program of the scene depth.
 *
 * @return True when made.
 */
static bool make_depth_program(void) {
    static const char *const attributes[] = {"position", "color", "uv", NULL};
    const GLuint name = Sys_GlProgram(&(SysGlStage){"#version 100\n", depth_es2_vert, sizeof depth_es2_vert},
                                      &(SysGlStage){"#version 100\n", depth_es2_frag, sizeof depth_es2_frag}, attributes);
    gl.depth = (DepthProgram){.name = name};
    if (!name)
        return Sys_VideoFail("compile and link the program of the scene depth");
    gl.depth.to_clip = glGetUniformLocation(name, "tile.to_clip");
    gl.depth.cut = glGetUniformLocation(name, "material.cut");
    return true;
}

/**
 * Makes the buffers and checks what the context must have.
 *
 * @return True when the context can draw.
 */
static bool es2_open(void) {
    static const char *const needed[] = {"GL_OES_depth24", "GL_OES_depth_texture", "GL_OES_texture_npot", "GL_EXT_discard_framebuffer"};
    for (size_t i = 0; i < sizeof needed / sizeof *needed; ++i)
        if (!SDL_GL_ExtensionSupported(needed[i])) {
            Sys_Warn(needed[i]);
            return Sys_VideoFail("the OpenGL ES 2.0 context lacks an extension, named in the log");
        }
    gl.discard = (PFNGLDISCARDFRAMEBUFFEREXTPROC)SDL_GL_GetProcAddress("glDiscardFramebufferEXT");
    if (!gl.discard)
        return Sys_VideoFail("find glDiscardFramebufferEXT");
    GLint texture_edge = 0, buffer_edge = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &texture_edge);
    glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE, &buffer_edge);
    gl.edge_most = texture_edge < buffer_edge ? texture_edge : buffer_edge;
    gl.used = SIZE_MAX;
    glGenBuffers(1, &gl.vertices);
    glGenBuffers(1, &gl.indices);
    for (GLuint place = 0; place < 3; ++place)
        glEnableVertexAttribArray(place);
    return make_depth_program();
}

/**
 * Makes the program of a state.
 *
 * @param state The state.
 * @return True when it stands at the end of the programs.
 */
static bool make_program(const SysGles2State *state) {
    static const char *const attributes[] = {"position", "color", "uv", NULL};
    char head[SYS_GLES2_TEXT_BYTES];
    if (!Sys_Gles2StateText(head, sizeof head, state))
        return Sys_VideoFail("write the lines of a draw state");
    const GLuint name = Sys_GlProgram(&(SysGlStage){"#version 100\n", triangle_es2_vert, sizeof triangle_es2_vert},
                                      &(SysGlStage){head, triangle_es2_frag, sizeof triangle_es2_frag}, attributes);
    if (!name) {
        Sys_Warn(head);
        return Sys_VideoFail("compile and link the program of a draw state, named in the log");
    }
    Program *made = grow(&gl.programs, 1, sizeof *made);
    if (!made) {
        glDeleteProgram(name);
        return false;
    }
    *made = (Program){.state = *state,
                      .name = name,
                      .view_projection = glGetUniformLocation(name, "camera.view_projection"),
                      .model = glGetUniformLocation(name, "camera.model"),
                      .fog_params = glGetUniformLocation(name, "camera.fog_params"),
                      .texels_a_pixel = glGetUniformLocation(name, "texels_a_pixel"),
                      .scene_texel = glGetUniformLocation(name, "scene_texel")};
    for (size_t m = 0; m < MEMBERS; ++m)
        made->places[m] = glGetUniformLocation(name, members[m].name);
    /* A new program holds zero in every uniform, as given does, and reads its image from unit 0, the next one from unit 1 and
     * the depth of the scene from unit 2. */
    glUseProgram(name);
    glUniform1i(glGetUniformLocation(name, "next_texture"), 1);
    glUniform1i(glGetUniformLocation(name, "scene_depth"), 2);
    gl.used = SIZE_MAX;
    return true;
}

/**
 * Puts the program of a state in use, and makes it at the first draw that asks for it.
 *
 * @param state The state.
 * @return The program, or NULL when the driver refused it.
 */
static Program *use_program(const SysGles2State *state) {
    const Program *programs = gl.programs.items;
    size_t at = gl.used;
    if (at >= gl.programs.count || memcmp(&programs[at].state, state, sizeof *state) != 0)
        for (at = 0; at < gl.programs.count && memcmp(&programs[at].state, state, sizeof *state) != 0;)
            ++at;
    if (at == gl.programs.count && !make_program(state))
        return NULL;
    Program *found = (Program *)gl.programs.items + at;
    if (at != gl.used)
        glUseProgram(found->name);
    gl.used = at;
    return found;
}

/**
 * Gives a program the camera of the pass, once a pass.
 *
 * @param program The program in use.
 * @param camera The camera block (Sys_GpuCameraUniforms).
 */
static void give_camera(Program *program, const float *camera) {
    if (program->pass == gl.pass)
        return;
    program->pass = gl.pass;
    glUniformMatrix4fv(program->view_projection, 1, GL_FALSE, camera);
    glUniform4fv(program->fog_params, 1, camera + 16);
    glUniformMatrix4fv(program->model, 1, GL_FALSE, camera + 20);
}

/**
 * Gives a program the members of the material block that it reads and does not hold yet.
 *
 * @param program The program in use.
 * @param block The block (Sys_GpuMaterialUniforms).
 */
static void give_material(Program *program, const float *block) {
    for (size_t m = 0; m < MEMBERS; ++m) {
        uint32_t words[4];
        if (program->places[m] < 0)
            continue;
        memcpy(words, block + members[m].at, sizeof words);
        if (memcmp(words, program->given[m], sizeof words) == 0)
            continue;
        memcpy(program->given[m], words, sizeof words);
        glUniform4fv(program->places[m], 1, block + members[m].at);
        MOTECH_PROFILE_COUNT(MOTECH_PROFILE_UNIFORM_BYTES, sizeof words);
    }
}

/**
 * Gives the glyph program how many texels a pixel of a batch spans.
 *
 * @param program The program in use.
 * @param mesh The mesh of the batch.
 * @param batch The batch.
 * @param camera The camera block of the pass.
 * @param plan Where the pass draws.
 * @param block The material block of the batch.
 */
static void give_span(const Program *program, const R_Mesh *mesh, const R_Batch *batch, const float *camera,
                      const R_PassTarget *plan, const float *block) {
    const uint32_t *index = mesh->indices + batch->first_index;
    const R_Vertex *const corners[3] = {mesh->vertices + index[0], mesh->vertices + index[1], mesh->vertices + index[2]};
    float span[2];
    Sys_Gles2GlyphSpan(span, corners, camera, (const float[2]){plan->viewport_w, plan->viewport_h}, block + SYS_MATERIAL_IMAGE);
    glUniform2fv(program->texels_a_pixel, 1, span);
}

/**
 * Binds an image and sets how it is sampled, when that differs from the last time.
 *
 * @param texture The image.
 * @param wrap Its wraps.
 * @param linear True for the linear filter.
 * @param smaller True to read its smaller levels where it is drawn small.
 */
static void bind_image(SysGlTexture *texture, const R_SamplerState *wrap, bool linear, bool smaller) {
    static const GLint wraps[3] = {[R_WRAP_REPEAT] = GL_REPEAT, [R_WRAP_CLAMP] = GL_CLAMP_TO_EDGE, [R_WRAP_MIRROR] = GL_MIRRORED_REPEAT};
    glBindTexture(GL_TEXTURE_2D, texture->name);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_TEXTURE_BINDS, 1);
    const uint32_t filter = (uint32_t)linear + (uint32_t)(linear && smaller);
    const uint32_t wanted = 1u + wrap->wrap_u + wrap->wrap_v * 3u + filter * 9u;
    if (texture->sampling == wanted)
        return;
    texture->sampling = wanted;
    const GLint plain = linear ? GL_LINEAR : GL_NEAREST;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, linear && smaller ? GL_LINEAR_MIPMAP_LINEAR : plain);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, plain);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wraps[wrap->wrap_u]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wraps[wrap->wrap_v]);
}

/**
 * Binds the images of a batch: its own, and the next one of an animation that fades.
 *
 * @param pass The pass.
 * @param plan Plan of the batch.
 * @param textures The texture set.
 * @param levels True to read the smaller levels of an image that is drawn small.
 */
static void bind_batch(const R_Pass *pass, const Sys_GpuBatchPlan *plan, SysGlTextures *textures, bool levels) {
    const bool linear = plan->shown_filter == R_FILTER_LINEAR;
    if (plan->images.share > 0.0f) {
        glActiveTexture(GL_TEXTURE1);
        bind_image(Sys_GlTextureOf(textures, plan->images.next_texture), &plan->state.sampler, linear, levels);
        glActiveTexture(GL_TEXTURE0);
    }
    SysGlTexture *own = pass->composite ? &gl.world.color : Sys_GlTextureOf(textures, plan->images.texture);
    bind_image(own, &plan->state.sampler, linear, levels);
}

/**
 * Gives the program of a soft draw the depth of the scene.
 *
 * @param program The program in use.
 * @param target The target it draws into.
 */
static void give_scene(const Program *program, Target *target) {
    glActiveTexture(GL_TEXTURE2);
    bind_image(&target->scene_depth, &(R_SamplerState){.wrap_u = R_WRAP_CLAMP, .wrap_v = R_WRAP_CLAMP}, false, false);
    glActiveTexture(GL_TEXTURE0);
    glUniform2f(program->scene_texel, 1.0f / (float)target->width, 1.0f / (float)target->height);
}

/**
 * Points the vertex attributes at a vertex of the buffer.
 *
 * @param at Where it starts, in bytes.
 */
static void point_at(size_t at) {
    if (gl.pointed == at)
        return;
    gl.pointed = at;
    glBindBuffer(GL_ARRAY_BUFFER, gl.source ? gl.source->vertices : gl.vertices);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(R_Vertex), (const void *)(at + offsetof(R_Vertex, position)));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(R_Vertex), (const void *)(at + offsetof(R_Vertex, uv)));
    if (gl.source) {
        /* The colour stream has its own stride, so the same vertex starts elsewhere in it. */
        glBindBuffer(GL_ARRAY_BUFFER, gl.source->colours);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, SYS_GL_COLOUR_BYTES,
                              (const void *)(at / sizeof(R_Vertex) * SYS_GL_COLOUR_BYTES));
        return;
    }
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(R_Vertex), (const void *)(at + offsetof(R_Vertex, color)));
}

/**
 * Finds the buffers of a kept mesh.
 *
 * @param id The mesh, 0 for none.
 * @return Them, or NULL.
 */
static KeptBuffers *kept_of(uint32_t id) {
    KeptBuffers *kept = gl.kept.items;
    for (size_t i = 0; i < gl.kept.count; ++i)
        if (kept[i].id == id)
            return &kept[i];
    return NULL;
}

/**
 * Binds the buffers a pass draws from: those of its kept mesh, or those of the frame.
 *
 * @param pass The pass.
 */
static void take_buffers(const R_Pass *pass) {
    const KeptBuffers *source = kept_of(pass->mesh.world_mesh);
    if (gl.source == source)
        return;
    gl.source = source;
    gl.pointed = SIZE_MAX;
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, source ? source->indices : gl.indices);
}

/**
 * Deletes the buffers of a kept mesh.
 *
 * @param kept The mesh.
 */
static void delete_kept(const KeptBuffers *kept) {
    glDeleteBuffers(3, (const GLuint[3]){kept->vertices, kept->colours, kept->indices});
    SDL_free(kept->runs);
}

/**
 * Cuts the indices of a kept mesh into runs and writes their 16 bit indices.
 *
 * @param data The mesh.
 * @param kept Receives the runs.
 * @param shorts Room for one index for each of the mesh.
 * @return True when cut.
 */
static bool cut_kept(const R_WorldData *data, KeptBuffers *kept, uint16_t *shorts) {
    size_t capacity = 0;
    for (size_t at = 0; at < data->index_count;) {
        Sys_GpuIndexRun run;
        if (!Sys_GpuFirstRun(data->indices + at, data->index_count - at, &run))
            return Sys_VideoFail("a triangle whose corners lie more than 65535 vertices apart");
        if (kept->run_count == capacity) {
            capacity = capacity ? capacity * 2u : 16u;
            Sys_GpuIndexRun *grown = SDL_realloc(kept->runs, capacity * sizeof *grown);
            if (!grown)
                return Sys_VideoFail("allocate the runs of a static mesh");
            kept->runs = grown;
        }
        kept->runs[kept->run_count++] = run;
        for (size_t i = 0; i < run.count; ++i, ++at)
            shorts[at] = (uint16_t)(data->indices[at] - run.base);
    }
    return true;
}

/**
 * Makes the buffers of a kept mesh and uploads it once.
 *
 * @param data The mesh.
 * @return True when uploaded.
 */
static bool upload_kept(const R_WorldData *data) {
    const uint64_t vertices = (uint64_t)data->vertex_count * sizeof(R_Vertex);
    if (vertices > INT32_MAX || (uint64_t)data->index_count * sizeof(uint16_t) > INT32_MAX)
        return Sys_VideoFail("a static mesh larger than a GL buffer");
    KeptBuffers made = {.id = data->id, .colors = data->colors};
    uint16_t *shorts = SDL_malloc(data->index_count * sizeof *shorts);
    if (!shorts)
        return Sys_VideoFail("allocate the indices of a static mesh");
    KeptBuffers *slot = cut_kept(data, &made, shorts) ? grow(&gl.kept, 1, sizeof *slot) : NULL;
    if (!slot) {
        SDL_free(shorts);
        SDL_free(made.runs);
        return false;
    }
    GLuint names[3];
    glGenBuffers(3, names);
    made.vertices = names[0];
    made.colours = names[1];
    made.indices = names[2];
    glBindBuffer(GL_ARRAY_BUFFER, made.vertices);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)vertices, data->vertices, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, made.indices);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(data->index_count * sizeof *shorts), shorts, GL_STATIC_DRAW);
    SDL_free(shorts);
    glBindBuffer(GL_ARRAY_BUFFER, made.colours);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(data->vertex_count * SYS_GL_COLOUR_BYTES), NULL, GL_DYNAMIC_DRAW);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_VERTEX_BYTES, vertices + data->index_count * sizeof(uint16_t));
    if (!Sys_GlColoursSend(data, (R_VertexRange){0, (uint32_t)data->vertex_count})) {
        delete_kept(&made);
        --gl.kept.count;
        return false;
    }
    *slot = made;
    return true;
}

/**
 * Finds the colours of an uploaded mesh.
 *
 * @param id The mesh.
 * @param buffer Receives its colour buffer.
 * @return The revision that buffer holds, or NULL for a mesh that is not uploaded.
 */
static uint64_t *kept_colours(uint32_t id, uint32_t *buffer) {
    KeptBuffers *kept = kept_of(id);
    if (!kept)
        return NULL;
    *buffer = kept->colours;
    return &kept->colors;
}

/**
 * Brings the kept buffers to the meshes the passes name: deletes those of meshes that are gone, uploads new ones once
 * and recoloured ranges when their colours changed.
 *
 * @param commands The frame.
 * @return True when every kept mesh of the frame is on the device.
 */
static bool sync_kept(const R_CommandList *commands) {
    KeptBuffers *all = gl.kept.items;
    for (size_t i = 0; i < gl.kept.count;) {
        if (R_WorldMeshFind(all[i].id)) {
            ++i;
            continue;
        }
        delete_kept(&all[i]);
        all[i] = all[--gl.kept.count];
    }
    return Sys_GlKeptSync(commands, &(const SysGlKept){.find = kept_colours, .upload = upload_kept});
}

/**
 * Cuts a batch into draws and writes their indices.
 *
 * @param mesh The mesh of the batch.
 * @param batch The batch.
 * @return True when written.
 */
static bool cut_batch(const R_Mesh *mesh, const R_Batch *batch) {
    const uint32_t *from = mesh->indices + batch->first_index;
    size_t first = gl.shorts.count;
    uint16_t *to = grow(&gl.shorts, batch->index_count, sizeof *to);
    if (!to)
        return false;
    for (size_t left = batch->index_count; left;) {
        Draw *draw = grow(&gl.draws, 1, sizeof *draw);
        if (!draw)
            return false;
        draw->first = first;
        if (!Sys_GpuFirstRun(from, left, &draw->run))
            return Sys_VideoFail("a triangle whose corners lie more than 65535 vertices apart");
        for (size_t i = 0; i < draw->run.count; ++i)
            *to++ = (uint16_t)(*from++ - draw->run.base);
        first += draw->run.count;
        left -= draw->run.count;
    }
    return true;
}

/**
 * Writes the draws of a batch of a kept mesh: the parts of its runs that the batch covers.
 *
 * @param mesh The mesh of the pass.
 * @param batch The batch.
 * @return True when written.
 */
static bool draws_of_kept(const R_Mesh *mesh, const R_Batch *batch) {
    const KeptBuffers *kept = kept_of(mesh->world_mesh);
    const size_t from = (size_t)mesh->first_index + batch->first_index, end = from + batch->index_count;
    for (size_t r = 0, start = 0; r < kept->run_count && start < end; start += kept->runs[r++].count) {
        const size_t low = SDL_max(start, from), high = SDL_min(start + kept->runs[r].count, end);
        if (low >= high)
            continue;
        Draw *draw = grow(&gl.draws, 1, sizeof *draw);
        if (!draw)
            return false;
        *draw = (Draw){.first = low, .run = {high - low, kept->runs[r].base}};
    }
    return true;
}

/**
 * Uploads the vertices of every pass and the indices of every draw.
 *
 * @param commands The frame.
 * @return True when uploaded.
 */
static bool upload_geometry(const R_CommandList *commands) {
    gl.offsets.count = gl.firsts.count = gl.draws.count = gl.shorts.count = 0;
    size_t *offsets = grow(&gl.offsets, commands->pass_count, sizeof *offsets);
    size_t *firsts = grow(&gl.firsts, commands->pass_count, sizeof *firsts);
    if (!offsets || !firsts)
        return false;
    size_t total = 0;
    for (size_t p = 0; p < commands->pass_count; ++p) {
        const R_Pass *pass = &commands->passes[p];
        offsets[p] = total;
        firsts[p] = gl.draws.count;
        if (!pass->has_mesh)
            continue;
        if (pass->mesh.world_mesh) {
            offsets[p] = 0; /* the vertices of its kept mesh start its buffer */
            for (size_t i = 0; i < pass->mesh.batch_count; ++i)
                if (!draws_of_kept(&pass->mesh, &pass->mesh.batches[i]))
                    return false;
            continue;
        }
        total += pass->mesh.vertex_count * sizeof(R_Vertex);
        if (total > INT32_MAX)
            return Sys_VideoFail("mesh upload larger than a GL buffer");
        for (size_t i = 0; i < pass->mesh.batch_count; ++i)
            if (!cut_batch(&pass->mesh, &pass->mesh.batches[i]))
                return false;
    }
    /* Each buffer is made anew, so the GPU never waits on the last frame's copy. */
    glBindBuffer(GL_ARRAY_BUFFER, gl.vertices);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)total, NULL, GL_STREAM_DRAW);
    for (size_t p = 0; p < commands->pass_count; ++p) {
        const R_Mesh *mesh = &commands->passes[p].mesh;
        if (commands->passes[p].has_mesh && !mesh->world_mesh)
            glBufferSubData(GL_ARRAY_BUFFER, (GLintptr)offsets[p], (GLsizeiptr)(mesh->vertex_count * sizeof(R_Vertex)), mesh->vertices);
    }
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gl.indices);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(gl.shorts.count * sizeof(uint16_t)), gl.shorts.items, GL_STREAM_DRAW);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_VERTEX_BYTES, total + gl.shorts.count * sizeof(uint16_t));
    gl.source = NULL;
    gl.pointed = SIZE_MAX;
    return true;
}

/**
 * Turns the image of the composite the way GL holds a target, with the last row first.
 *
 * @param commands The frame, whose vertices are uploaded.
 * @param at Index of the composite pass, the pass count without one.
 */
static void turn_composite(const R_CommandList *commands, size_t at) {
    if (at == commands->pass_count)
        return;
    const R_Mesh *mesh = &commands->passes[at].mesh;
    const size_t from = ((const size_t *)gl.offsets.items)[at];
    for (size_t v = 0; v < mesh->vertex_count; ++v) {
        const float turned = 1.0f - mesh->vertices[v].uv[1];
        glBufferSubData(GL_ARRAY_BUFFER, (GLintptr)(from + v * sizeof(R_Vertex) + offsetof(R_Vertex, uv) + sizeof turned),
                        sizeof turned, &turned);
    }
}

/**
 * Draws the runs of a batch.
 *
 * @param batch The batch.
 * @param from Where the vertices of its pass start in the buffer.
 * @param draw The first draw of the batch, moved past its last.
 */
static void draw_runs(const R_Batch *batch, size_t from, const Draw **draw) {
    for (size_t left = batch->index_count; left; left -= (*draw)++->run.count) {
        point_at(from + (size_t)(*draw)->run.base * sizeof(R_Vertex));
        glDrawElements(GL_TRIANGLES, (GLsizei)(*draw)->run.count, GL_UNSIGNED_SHORT,
                       (const void *)((*draw)->first * sizeof(uint16_t)));
        MOTECH_PROFILE_COUNT(MOTECH_PROFILE_DRAWS, 1);
        MOTECH_PROFILE_COUNT(MOTECH_PROFILE_INDICES, (*draw)->run.count);
    }
}

/**
 * Moves past the draws of a batch that is not drawn.
 *
 * @param batch The batch.
 * @param draw Its first draw, moved past its last.
 */
static void pass_runs(const R_Batch *batch, const Draw **draw) {
    for (size_t left = batch->index_count; left; left -= (*draw)++->run.count) {
    }
}

/**
 * Makes the texture of the scene depth in its bound framebuffer.
 *
 * @param target The target.
 * @return True when made.
 */
static bool make_scene_depth(Target *target) {
    glGenTextures(1, &target->scene_depth.name);
    bind_image(&target->scene_depth, &(R_SamplerState){.wrap_u = R_WRAP_CLAMP, .wrap_v = R_WRAP_CLAMP}, false, false);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, target->width, target->height, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, target->scene_depth.name, 0);
    return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE || Sys_GlFail("make the scene depth");
}

/**
 * Draws the depth of the solid batches of a pass, but for the texels that a surface leaves out.
 *
 * @param pass The pass, whose viewport and scissor are set.
 * @param from Where its vertices start in the buffer.
 * @param textures The texture set.
 * @param clock_passed Of the list, by which animated images move.
 * @param draw The first draw of the pass, moved past its last.
 * @param in_force The state in force, updated.
 */
static void draw_pass_depth(const R_Pass *pass, size_t from, SysGlTextures *textures, float clock_passed, const Draw **draw,
                            uint32_t *in_force) {
    float to_clip[16];
    Sys_GlSceneClip(to_clip, pass);
    take_buffers(pass);
    glUniformMatrix4fv(gl.depth.to_clip, 1, GL_FALSE, to_clip);
    for (size_t i = 0; i < pass->mesh.batch_count; ++i) {
        const R_Batch *batch = &pass->mesh.batches[i];
        const R_DrawState state = Sys_GpuBatchState(pass, batch);
        if (!Sys_GpuBatchSolid(&state)) {
            pass_runs(batch, draw);
            continue;
        }
        const uint32_t image = R_MaterialCaster(&pass->mesh.materials[batch->material_index], clock_passed);
        glUniform4f(gl.depth.cut, Sys_GpuCastCutoff(&state), 0.0f, Sys_GpuTileScale(state.tile_shift_s),
                    Sys_GpuTileScale(state.tile_shift_t));
        bind_image(Sys_GlTextureOf(textures, image), &state.sampler, false, false);
        Sys_GlBatchState(&(R_DrawState){.depth_test = true, .depth_write = true, .cull_mode = state.cull_mode}, in_force);
        draw_runs(batch, from, draw);
    }
}

/**
 * Binds the framebuffer of the scene depth, clears it and sets the program that draws into it.
 *
 * @param target The target whose scene depth it is.
 * @return True when it is bound.
 */
static bool begin_scene_depth(Target *target) {
    glBindFramebuffer(GL_FRAMEBUFFER, target->scene_fbo);
    if (!target->scene_depth.name && !make_scene_depth(target))
        return false;
    glUseProgram(gl.depth.name);
    gl.used = SIZE_MAX;
    glDisable(GL_SCISSOR_TEST);
    glDepthMask(GL_TRUE);
    glClearDepthf(1.0f);
    glClear(GL_DEPTH_BUFFER_BIT);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_PASSES, 1);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_CLEARS, 1);
    return true;
}

/**
 * Draws the scenes that soft draws read, depth alone, into the depth texture of a target. It binds the framebuffer of that
 * texture, so it runs before the target is bound.
 *
 * @param commands The frame, whose arrays are uploaded.
 * @param from The pass to start at.
 * @param end The end of the passes, whose scenes share no pixel (Sys_GpuScenesEnd).
 * @param target The target of the passes.
 * @param textures The texture set.
 * @param draw The first draw of the pass to start at.
 * @return True when drawn, or when no pass draws soft.
 */
static bool draw_scene_depth(const R_CommandList *commands, size_t from, size_t end, Target *target, SysGlTextures *textures,
                             const Draw *draw) {
    size_t at = from, scene_end = Sys_GpuSceneNext(commands->passes, &at, end);
    if (at == end)
        return true;
    if (!begin_scene_depth(target))
        return false;
    uint32_t in_force = SYS_GL_STATE_NONE;
    for (size_t p = from; p < end; ++p) {
        const R_Pass *pass = &commands->passes[p];
        if (p == scene_end) {
            at = p;
            scene_end = Sys_GpuSceneNext(commands->passes, &at, end);
        }
        if (p < at || !Sys_GpuPassInScene(pass)) {
            for (size_t i = 0; pass->has_mesh && i < pass->mesh.batch_count; ++i)
                pass_runs(&pass->mesh.batches[i], &draw);
            continue;
        }
        R_PassTarget plan;
        R_ResolvePassTarget(pass, p, (uint32_t)target->width, (uint32_t)target->height, &plan);
        Sys_GlPlace(&plan, target->height);
        draw_pass_depth(pass, ((const size_t *)gl.offsets.items)[p], textures, commands->clock_passed, &draw, &in_force);
    }
    return true;
}

/**
 * Draws the mesh of a pass.
 *
 * @param pass The pass.
 * @param into The target it draws into.
 * @param target Where it draws, which is set.
 * @param from Where its vertices start in the buffer.
 * @param picture The picture.
 * @param textures The texture set.
 * @param draw The first draw of the pass, moved past its last.
 * @param in_force The state in force, updated.
 * @return True when drawn.
 */
static bool draw_mesh(const R_Pass *pass, Target *into, const R_PassTarget *target, size_t from,
                      const Sys_GpuPicture *picture, SysGlTextures *textures, const Draw **draw, uint32_t *in_force) {
    float camera[SYS_CAMERA_FLOATS], block[SYS_MATERIAL_FLOATS];
    if (pass->lit)
        return Sys_VideoFail("the OpenGL ES 2.0 device draws no dynamic lights, r_levelDynamicLighting must be 0");
    Sys_GpuCameraUniforms(camera, pass, NULL);
    ++gl.pass;
    take_buffers(pass);
    for (size_t i = 0; i < pass->mesh.batch_count; ++i) {
        const R_Batch *batch = &pass->mesh.batches[i];
        const Sys_GpuBatchPlan plan = Sys_GpuPlanBatch(pass, batch, picture);
        Sys_GpuMaterialUniforms(block, pass, batch, &plan, NULL, picture);
        Sys_Gles2ImageSize(block + SYS_MATERIAL_IMAGE, pass, plan.images.texture, &plan, picture);
        if (plan.images.share > 0.0f)
            Sys_Gles2ImageSize(block + SYS_MATERIAL_NEXT, pass, plan.images.next_texture, &plan, picture);
        const SysGles2State state = Sys_Gles2StateOf(block);
        Program *program = use_program(&state);
        if (!program)
            return false;
        give_camera(program, camera);
        give_material(program, block);
        if (state.body == SYS_GLES2_GLYPH)
            give_span(program, &pass->mesh, batch, camera, target, block);
        Sys_GlBatchState(&plan.state, in_force);
        const bool levels = state.body != SYS_GLES2_GLYPH && !pass->composite;
        bind_batch(pass, &plan, textures, levels);
        if (state.soft)
            give_scene(program, into);
        draw_runs(batch, from, draw);
    }
    return true;
}

/** Tells the GPU that nothing reads the depth of the bound target again. */
static void discard_depth(void) { gl.discard(GL_FRAMEBUFFER, 1, &(const GLenum){GL_DEPTH_ATTACHMENT}); }

/**
 * Gives the world target the size that a frame asks for.
 *
 * @param commands The frame.
 * @return True when it has it, or the frame has no world of its own.
 */
static bool fit_world(const R_CommandList *commands) {
    const bool sized = gl.world.width == (int)commands->world_width && gl.world.height == (int)commands->world_height;
    return !commands->world_width || sized || make_target(&gl.world, commands->world_width, commands->world_height);
}

/**
 * Draws the scene depths of the passes that come next and binds their target.
 *
 * @param commands The frame, whose arrays are uploaded.
 * @param from The first of the passes.
 * @param composite_at The pass that starts the second target, the pass count of a list with one.
 * @param target Their target.
 * @param textures The texture set.
 * @param draw The first draw of the first pass.
 * @param due Receives the pass before which this is called again.
 * @return True when the target is bound.
 */
static bool begin_target(const R_CommandList *commands, size_t from, size_t composite_at, Target *target, SysGlTextures *textures,
                         const Draw *draw, size_t *due) {
    const size_t end = from < composite_at ? composite_at : commands->pass_count;
    *due = Sys_GpuScenesEnd(commands->passes, from, end, (uint32_t)target->width, (uint32_t)target->height);
    if (!draw_scene_depth(commands, from, *due, target, textures, draw))
        return false;
    glBindFramebuffer(GL_FRAMEBUFFER, target->fbo);
    return true;
}

/**
 * Makes the world target, uploads the meshes of a frame and orders its passes.
 *
 * @param commands The frame.
 * @return True when the passes can draw.
 */
static bool prepare_passes(const R_CommandList *commands) {
    if (!fit_world(commands) || !sync_kept(commands) || !upload_geometry(commands))
        return false;
    return Sys_GpuOrderMake(&gl.order, commands->passes, commands->pass_count) || Sys_VideoFail("order the passes of the frame");
}

/**
 * Draws a frame into the target.
 *
 * @param commands The frame, with at least one pass.
 * @param picture The picture.
 * @param textures The texture set.
 * @return True when drawn.
 */
static bool es2_draw(const R_CommandList *list, const Sys_GpuPicture *picture, SysGlTextures *textures) {
    R_CommandList resolved;
    if (!R_ListResolve(list, &resolved, &gl.resolved, &gl.resolved_capacity))
        return Sys_VideoFail("resolve the static meshes of the frame");
    const R_CommandList *commands = &resolved;
    size_t composite_at = 0;
    if (!Sys_GlCompositeAt(commands, &composite_at))
        return false;
    if (!prepare_passes(commands))
        return false;
    turn_composite(commands, composite_at);
    glActiveTexture(GL_TEXTURE0);
    Target *target = commands->world_width ? &gl.world : &gl.full;
    const size_t *offsets = gl.offsets.items, *firsts = gl.firsts.items;
    uint32_t in_force = SYS_GL_STATE_NONE;
    size_t due = 0; /* the pass that starts the next target or a scene depth that does not fit in the one before */
    for (size_t at = 0; at < commands->pass_count; ++at) {
        const size_t p = gl.order.at[at];
        const R_Pass *pass = &commands->passes[p];
        const Draw *draw = (const Draw *)gl.draws.items + firsts[p];
        if (p == composite_at) {
            /* The world is done: the rest is drawn over it in the full target. */
            if (p > 0)
                discard_depth();
            target = &gl.full;
        }
        if (p == due) {
            if (!begin_target(commands, p, composite_at, target, textures, draw, &due))
                return false;
            in_force = SYS_GL_STATE_NONE;
        }
        R_PassTarget plan;
        R_ResolvePassTarget(pass, p, (uint32_t)target->width, (uint32_t)target->height, &plan);
        if (Sys_GlPassState(pass, &plan, target->height, picture->brightness))
            in_force = SYS_GL_STATE_NONE;
        if (pass->has_mesh && !draw_mesh(pass, target, &plan, offsets[p], picture, textures, &draw, &in_force))
            return false;
    }
    discard_depth();
    return true;
}

/**
 * Draws the target into the window over black, as one image without shade and with its shape kept, and swaps. The GPU devices
 * of MoTech start at OpenGL ES 3.0, so this version shows its target itself.
 *
 * @param window_width Width of the window.
 * @param window_height Height of the window.
 * @return True when shown.
 */
static bool es2_show(int window_width, int window_height) {
    /* GL holds the last row of the target first. Each quarter turn clockwise gives every corner of the glass the next
     * place of the picture. */
    static const float places[4][4][2] = {{{0, 1}, {1, 1}, {0, 0}, {1, 0}},
                                          {{0, 0}, {0, 1}, {1, 0}, {1, 1}},
                                          {{1, 0}, {0, 0}, {1, 1}, {0, 1}},
                                          {{1, 1}, {1, 0}, {0, 1}, {0, 0}}};
    const uint32_t turns = Com_ScreenTurns();
    const float (*uv)[2] = places[turns];
    const R_Vertex corners[4] = {{{-1, 1, 0}, {1, 1, 1, 1}, {uv[0][0], uv[0][1]}},
                                 {{1, 1, 0}, {1, 1, 1, 1}, {uv[1][0], uv[1][1]}},
                                 {{-1, -1, 0}, {1, 1, 1, 1}, {uv[2][0], uv[2][1]}},
                                 {{1, -1, 0}, {1, 1, 1, 1}, {uv[3][0], uv[3][1]}}};
    static const float camera[SYS_CAMERA_FLOATS] = {[0] = 1, [5] = 1, [10] = 1, [15] = 1};
    static const float block[SYS_MATERIAL_FLOATS] = {[8] = R_COMBINER_TEXTURE_ONLY, [11] = 1.0f, [26] = 1.0f, [27] = 1.0f};
    Sys_PresentRect rect;
    int upright_w = window_width, upright_h = window_height;
    Com_ScreenUpright(&upright_w, &upright_h);
    if (!Sys_PresentFit((uint32_t)gl.full.width, (uint32_t)gl.full.height, (uint32_t)upright_w, (uint32_t)upright_h, &rect))
        return Sys_VideoFail("fit the picture into the window");
    const bool same = (int)rect.width == gl.full.width && (int)rect.height == gl.full.height;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    const SysGles2State state = Sys_Gles2StateOf(block);
    Program *program = use_program(&state);
    if (!program)
        return Sys_GlSwap(); /* the cause is said, and the window stays black */
    ++gl.pass;
    give_camera(program, camera);
    give_material(program, block);
    uint32_t in_force = SYS_GL_STATE_NONE;
    Sys_GlBatchState(&(R_DrawState){.blend_mode = R_BLEND_NONE}, &in_force);
    glActiveTexture(GL_TEXTURE0);
    bind_image(&gl.full.color, &(R_SamplerState){.wrap_u = R_WRAP_CLAMP, .wrap_v = R_WRAP_CLAMP},
               Sys_ScaleLinear(same, sys_world_smooth), false);
    glBindBuffer(GL_ARRAY_BUFFER, gl.vertices);
    glBufferData(GL_ARRAY_BUFFER, sizeof corners, corners, GL_STREAM_DRAW);
    gl.source = NULL;
    gl.pointed = SIZE_MAX;
    point_at(0);
    /* The letterbox is centered, so a turn only swaps the sides of the rectangle and its two margins. */
    const bool sideways = turns % 2u != 0u;
    const GLint left = (GLint)(sideways ? rect.y : rect.x);
    const GLint top = (GLint)(sideways ? rect.x : rect.y);
    const GLsizei across = (GLsizei)(sideways ? rect.height : rect.width);
    const GLsizei down = (GLsizei)(sideways ? rect.width : rect.height);
    glViewport(left, window_height - top - down, across, down);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_DRAWS, 1);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_VERTICES, 4);
    return glGetError() == GL_NO_ERROR ? Sys_GlSwap() : Sys_GlFail("show the picture");
}

/**
 * Reads the target, waiting for the GPU.
 *
 * @param out Receives the picture.
 * @return True when read.
 */
static bool es2_read(SysGlPicture *out) {
    glBindFramebuffer(GL_FRAMEBUFFER, gl.full.fbo);
    return Sys_GlRead(out, gl.full.width, gl.full.height);
}

/**
 * Copies the target at once. OpenGL ES 2.0 has no buffer to copy into, so the frame of a capture waits for the GPU.
 *
 * @return True when copied.
 */
static bool es2_copy(void) { return es2_read(&gl.copy); }

/**
 * Gives the copy.
 *
 * @param out Receives the picture.
 * @return SYS_GL_COPY_DONE.
 */
static SysGlCopy es2_copied(SysGlPicture *out) {
    *out = gl.copy;
    gl.copy = (SysGlPicture){0};
    return SYS_GL_COPY_DONE;
}

/** Deletes every object and forgets every setting. */
static void es2_close(void) {
    const Program *programs = gl.programs.items;
    for (size_t i = 0; i < gl.programs.count; ++i)
        glDeleteProgram(programs[i].name);
    glDeleteProgram(gl.depth.name);
    Target *const targets[2] = {&gl.full, &gl.world};
    for (size_t i = 0; i < 2; ++i) {
        drop_images(targets[i]);
        glDeleteFramebuffers(1, &targets[i]->fbo);
        glDeleteFramebuffers(1, &targets[i]->scene_fbo);
    }
    glDeleteBuffers(1, &gl.vertices);
    glDeleteBuffers(1, &gl.indices);
    Grown *const arrays[5] = {&gl.programs, &gl.offsets, &gl.firsts, &gl.draws, &gl.shorts};
    for (size_t i = 0; i < 5; ++i)
        SDL_free(arrays[i]->items);
    const KeptBuffers *kept = gl.kept.items;
    for (size_t i = 0; i < gl.kept.count; ++i)
        delete_kept(&kept[i]);
    SDL_free(gl.kept.items);
    free(gl.resolved);
    Sys_GpuOrderFree(&gl.order);
    SDL_free(gl.copy.rgb);
    gl = (typeof(gl)){0};
}

/**
 * Gives the largest edge of a target.
 *
 * @return The edge in pixels.
 */
static int es2_edge_most(void) { return gl.edge_most; }

/**
 * Gives the most samples of a target.
 *
 * @return One.
 */
static uint32_t es2_samples_most(void) { return 1; }

/**
 * Counts the programs made since the opening.
 *
 * @return The count, the program of the scene depth among them.
 */
static uint64_t es2_programs_made(void) { return gl.programs.count + 1; }

const SysGlVersion sys_gl_version = {.name = "OpenGL ES 2.0",
                                     .needs = "MonkeyWars needs OpenGL ES 2.0. Update the system of this device.",
                                     .major = 2,
                                     .draws_lights = false,
                                     .shows_filters = false,
                                     .open = es2_open,
                                     .close = es2_close,
                                     .edge_most = es2_edge_most,
                                     .samples_most = es2_samples_most,
                                     .programs_made = es2_programs_made,
                                     .target = es2_target,
                                     .draw = es2_draw,
                                     .show = es2_show,
                                     .read = es2_read,
                                     .copy = es2_copy,
                                     .copied = es2_copied};
