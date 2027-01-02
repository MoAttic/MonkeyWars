/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Android version of the OpenGL ES device (sys_gpu_gl.h): OpenGL ES 3.0 over the same shader bodies the desktop
 * device compiles to SPIR-V.
 *
 * Clip depth arrives as 0 to 1 and is mapped to GL's -1 to 1 by the prologue's RW_CLIP, so a frame
 * is the same picture as the SDL_GPU device draws. Textures keep UV (0,0) at the first row. Frames render into an
 * offscreen target of the window size times the render scale (or a fixed size), optionally multisampled, resolved into a
 * plain target. The OpenGL device of MoTech shows that target in the window (sys_video_show.h). A capture reads the resolved
 * target, so it is the same on every screen. GLES 3.0 has no storage buffers, so the lights and shadow tiles are RGBA32F data
 * textures read with texelFetch, and the normals of a lit pass are a vertex stream. Neither list has a fixed count.
 *
 * A phone GPU draws tile by tile in memory of its own. Each draw runs the smallest program that holds it, and one that keeps
 * every pixel has no discard (sys_gles3_program.h). The depth of a picture is dropped once the picture is drawn, or the GPU
 * would write it out to memory every frame.
 */
#include "sys_gpu_gl.h"
#include "sys_gles3_program.h"
#include "sys_gpu_order.h"
#include "sys_gpu_plan.h"
#include "renderer/r_draw.h"
#include "sys_local.h"
#include "sys_video_show.h"
#include "motech/gpu_scene.h"
#include "motech/profiler.h"
#include "motech/status.h"
#include "shadow_frag.h"
#include "shadow_vert.h"
#include "triangle_frag.h"
#include "triangle_vert.h"
#include <GLES3/gl3.h>
#include <stdlib.h>
#include <string.h>

/* The texture unit of each image of triangle.frag. */
enum {
    UNIT_COLOR,
    UNIT_LIGHTS,
    UNIT_TILES,
    UNIT_ATLAS,
    UNIT_BAKE_LIGHT,
    UNIT_BAKE_VISIBILITY,
    UNIT_NORMAL_MAP,
    UNIT_NEXT,        /* the image that the one of the surface fades into */
    UNIT_NEXT_NORMAL, /* and its normal map */
    UNIT_SCENE_DEPTH, /* what a soft draw fades near */
    UNIT_COUNT
};
/* The uniform block bindings of the two programs. */
enum { BLOCK_CAMERA, BLOCK_MATERIAL, BLOCK_TILE, BLOCK_CUT, BLOCK_COUNT };
/* The buffers of a frame. */
enum { STREAM_VERTICES, STREAM_INDICES, STREAM_NORMALS, STREAM_COUNT };
enum { DATA_WIDTH = 1024 }; /* texels in a row of a data texture */
enum { SAMPLERS = 18 };     /* 3 wraps across by 3 wraps down by 2 filters */

/* One set of render targets. fbo holds the resolved colour (and a depth renderbuffer for the unsampled case). msaa_fbo
 * holds the multisampled colour and depth the passes draw into when MSAA is on. */
typedef struct GlTargets {
    GLuint fbo, color, depth;
    GLuint msaa_fbo, msaa_color, msaa_depth;
    GLuint scene_fbo, scene_depth; /* what soft draws fade near (sys_gpu_depth.h), made by the first frame that has one */
    int width, height, samples;
} GlTargets;

/* Where the arrays of one pass start in the buffers of the frame, in bytes. */
typedef struct PassOffsets {
    uint32_t at[STREAM_COUNT];
} PassOffsets;

/* A mesh the device keeps (R_WorldData): everything uploaded once, the colours in a buffer of their own, so a recolour
 * sends colours alone. */
typedef struct KeptBuffers {
    uint32_t id;
    uint64_t colors; /* the revision the colour buffer holds */
    GLuint vertices, colours, indices, normals;
} KeptBuffers;

/* A texture of RGBA32F texels that grows by rows. */
typedef struct DataTexture {
    GLuint name;
    GLsizei rows;
} DataTexture;

/* The image of one unit and how it is sampled. */
typedef struct BoundImage {
    GLuint texture, sampler;
} BoundImage;

/* What the last batch left bound, so a repeat sets nothing again. */
typedef struct Bound {
    GLuint program; /* 0 after a depth picture */
    uint32_t state;
    BoundImage images[UNIT_COUNT]; /* of the units that a batch binds */
    bool have_material;
    uint32_t material[SYS_MATERIAL_FLOATS]; /* as words, so no float is compared through memory */
} Bound;

/* A shadow atlas of one height, made by the first frame that needs it. */
typedef struct ShadowAtlas {
    GLuint fbo, texture;
} ShadowAtlas;

static struct {
    MoTechGpuGl *presenter; /* the MoTech device in this context, which shows the picture */
    bool swapped;           /* the last show reached the window */
    GLuint programs[SYS_GLES3_PROGRAMS], shadow_program, shadow_solid_program, vao;
    GLuint streams[STREAM_COUNT], blocks[BLOCK_COUNT];
    GLuint samplers[SAMPLERS];
    int edge_most;
    uint32_t samples_most;
    /* full is what the capture and the show read. world holds the 3D picture of a frame with a world size, which the
     * frame's composite pass samples into full. */
    GlTargets full, world;
    DataTexture lights, tiles;
    Sys_GpuPlans plans; /* of the batches of the frame */
    Sys_GpuOrder order; /* in which the passes of the frame draw */
    /* The shadow atlas: the bodies of the frame as its lights see them, one square a light and body (motech/shadow.h). There is one
     * for each height that a frame has asked for, by the highest bit of the height, and all are shadow_side wide. */
    ShadowAtlas shadow_atlases[SYS_GPU_ATLASES];
    GLuint shadow_atlas; /* the image of the one that this frame uses */
    uint32_t shadow_side;
    /* Kept across frames so a frame allocates nothing. */
    PassOffsets *offsets;
    size_t offset_capacity;
    KeptBuffers *kept;
    size_t kept_count, kept_capacity;
    R_Pass *resolved; /* the passes of a frame with their kept meshes resolved */
    size_t resolved_capacity;
    /* The copy of an armed capture: a pixel pack buffer filled inside the frame, read once its fence has signalled. */
    GLuint copy_buffer;
    GLsync copy_fence;
    int copy_width, copy_height;
} gl;

/**
 * Finds the sampler of a wrap and a filter.
 *
 * @param wrap_u R_WRAP value across.
 * @param wrap_v R_WRAP value down.
 * @param filter R_FILTER_NEAREST or R_FILTER_LINEAR.
 * @return The sampler.
 */
static GLuint sampler_of(uint32_t wrap_u, uint32_t wrap_v, uint32_t filter) { return gl.samplers[(wrap_u * 3u + wrap_v) * 2u + filter]; }

/**
 * Deletes a colour texture that nothing borrows.
 *
 * @param texture The texture.
 */
static void delete_shown(const SysShowTexture *texture) { glDeleteTextures(1, &texture->gl_texture); }

/**
 * Deletes the textures and buffers of one set of targets. A colour texture on loan stays until its loan has ended. The
 * framebuffer names stay for the next size.
 *
 * @param set The targets.
 */
static void drop_target_images(GlTargets *set) {
    if (set->color)
        Sys_ShowDrop(&(SysShowTexture){.gl_texture = set->color});
    glDeleteTextures(1, &set->scene_depth);
    glDeleteRenderbuffers(3, (const GLuint[3]){set->depth, set->msaa_color, set->msaa_depth});
    set->color = set->scene_depth = set->depth = set->msaa_color = set->msaa_depth = 0;
}

/**
 * Deletes one set of targets with its framebuffers.
 *
 * @param set The targets.
 */
static void drop_targets(GlTargets *set) {
    drop_target_images(set);
    glDeleteFramebuffers(3, (const GLuint[3]){set->fbo, set->msaa_fbo, set->scene_fbo});
    *set = (GlTargets){0};
}

/**
 * Makes a renderbuffer and attaches it to the bound framebuffer.
 *
 * @param attachment Where.
 * @param format Its format.
 * @param set The targets, which give the size.
 * @param samples Its samples, 0 for a plain one.
 * @return The renderbuffer.
 */
static GLuint attach_renderbuffer(GLenum attachment, GLenum format, const GlTargets *set, GLsizei samples) {
    GLuint name = 0;
    glGenRenderbuffers(1, &name);
    glBindRenderbuffer(GL_RENDERBUFFER, name);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, format, set->width, set->height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, attachment, GL_RENDERBUFFER, name);
    return name;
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
static bool make_targets(GlTargets *set, uint32_t width, uint32_t height, uint32_t msaa) {
    drop_target_images(set);
    if (!set->fbo) {
        glGenFramebuffers(1, &set->fbo);
        glGenFramebuffers(1, &set->msaa_fbo);
        glGenFramebuffers(1, &set->scene_fbo);
    }
    set->width = (int)width;
    set->height = (int)height;
    set->samples = (int)msaa;
    glGenTextures(1, &set->color);
    glBindTexture(GL_TEXTURE_2D, set->color);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, set->width, set->height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glBindFramebuffer(GL_FRAMEBUFFER, set->fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, set->color, 0);
    set->depth = attach_renderbuffer(GL_DEPTH_ATTACHMENT, GL_DEPTH_COMPONENT24, set, 0);
    bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (complete && msaa > 1) {
        glBindFramebuffer(GL_FRAMEBUFFER, set->msaa_fbo);
        set->msaa_color = attach_renderbuffer(GL_COLOR_ATTACHMENT0, GL_RGBA8, set, (GLsizei)msaa);
        set->msaa_depth = attach_renderbuffer(GL_DEPTH_ATTACHMENT, GL_DEPTH_COMPONENT24, set, (GLsizei)msaa);
        complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    if (complete && glGetError() == GL_NO_ERROR)
        return true;
    drop_target_images(set);
    set->width = set->height = 0;
    return Sys_GlFail("create render target");
}

/**
 * Makes the targets of the picture.
 *
 * @param width Width.
 * @param height Height.
 * @param samples Sample count.
 * @return True when made.
 */
static bool es3_target(uint32_t width, uint32_t height, uint32_t samples) {
    return make_targets(&gl.full, width, height, samples);
}

/**
 * Makes a nearest sampled texture for data or depth.
 *
 * @return The texture name, bound.
 */
static GLuint make_plain_texture(void) {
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
 * Ties a uniform block of a program to its binding.
 *
 * @param program The program.
 * @param name Name of the block.
 * @param binding The binding.
 * @return True when the program has the block.
 */
static bool tie_block(GLuint program, const char *name, GLuint binding) {
    const GLuint index = glGetUniformBlockIndex(program, name);
    if (index == GL_INVALID_INDEX)
        return Sys_VideoFail("find a uniform block");
    glUniformBlockBinding(program, index, binding);
    return true;
}

/** Makes the sampler of every wrap and filter, in the order of sampler_of. */
static void make_samplers(void) {
    static const GLint wraps[3] = {[R_WRAP_REPEAT] = GL_REPEAT, [R_WRAP_CLAMP] = GL_CLAMP_TO_EDGE, [R_WRAP_MIRROR] = GL_MIRRORED_REPEAT};
    glGenSamplers(SAMPLERS, gl.samplers);
    for (int i = 0; i < SAMPLERS; ++i) {
        const bool linear = i % 2 == R_FILTER_LINEAR;
        glSamplerParameteri(gl.samplers[i], GL_TEXTURE_MIN_FILTER, linear ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST);
        glSamplerParameteri(gl.samplers[i], GL_TEXTURE_MAG_FILTER, linear ? GL_LINEAR : GL_NEAREST);
        if (!linear)
            glSamplerParameterf(gl.samplers[i], GL_TEXTURE_MAX_LOD, 0.0f);
        glSamplerParameteri(gl.samplers[i], GL_TEXTURE_WRAP_S, wraps[i / 6]);
        glSamplerParameteri(gl.samplers[i], GL_TEXTURE_WRAP_T, wraps[i / 2 % 3]);
    }
}

/** Finds an OpenGL ES function for the MoTech device. */
static MoTechGlFn show_load(void *self, const char *name) {
    (void)self;
    return SDL_GL_GetProcAddress(name);
}

/** Gives the MoTech device the size of the window, or no size for a window without pixels. */
static void show_size(void *self, int32_t *width, int32_t *height) {
    (void)self;
    if (!Sys_GlWindowSize(width, height))
        *width = *height = 0;
}

/** Swaps for the MoTech device and keeps whether it worked. */
static void show_swap(void *self) {
    (void)self;
    gl.swapped = Sys_GlSwap();
}

/**
 * Makes the MoTech device that shows the picture, in the context of this version.
 *
 * @return True when made.
 */
static bool open_presenter(void) {
    const MoTechGlHost host = {.table = MOTECH_TABLE_HEADER(MoTechGlHost),
                               .profile = MOTECH_GL_ES_30,
                               .load = show_load,
                               .output_size = show_size,
                               .swap = show_swap};
    char reason[512] = "";
    if (motech_gpu_gl_create(&host, &gl.presenter, reason, sizeof reason) != MOTECH_OK) {
        Sys_Warn(reason);
        return Sys_VideoFail("make the MoTech OpenGL ES device");
    }
    return Sys_ShowOpen(motech_gpu_gl_api(gl.presenter), delete_shown);
}

/* The vertex attributes in the order of their places. */
static const char *const attributes[] = {"position", "color", "uv", "normal", NULL};

/**
 * Makes one mesh program and ties its blocks and its images. A program without lights has no image of the lights, and the
 * driver takes the place of an image that is not there as nothing to set.
 *
 * @param program Which one.
 * @return True when made.
 */
static bool make_mesh_program(size_t program) {
    static const char *const images[UNIT_COUNT] = {
        [UNIT_COLOR] = "color_texture",   [UNIT_LIGHTS] = "light_data",
        [UNIT_TILES] = "tile_data",       [UNIT_ATLAS] = "shadow_atlas",
        [UNIT_BAKE_LIGHT] = "bake_light", [UNIT_BAKE_VISIBILITY] = "bake_visibility",
        [UNIT_NORMAL_MAP] = "normal_map", [UNIT_NEXT] = "next_texture",
        [UNIT_NEXT_NORMAL] = "next_normal", [UNIT_SCENE_DEPTH] = "scene_depth"};
    char head[SYS_GLES3_HEAD_BYTES];
    if (motech_shader_head(Sys_Gles3Programs(), program, head, sizeof head) != MOTECH_OK)
        return Sys_VideoFail("write the head of a mesh program");
    const GLuint name = Sys_GlProgram(&(SysGlStage){SYS_GLES3_VERSION, triangle_vert, sizeof triangle_vert},
                                      &(SysGlStage){head, triangle_frag, sizeof triangle_frag}, attributes);
    gl.programs[program] = name;
    if (!name)
        return Sys_VideoFail("compile and link a mesh program");
    if (!tie_block(name, "Camera", BLOCK_CAMERA) || !tie_block(name, "Material", BLOCK_MATERIAL))
        return false;
    glUseProgram(name);
    for (GLint unit = 0; unit < UNIT_COUNT; ++unit)
        glUniform1i(glGetUniformLocation(name, images[unit]), unit);
    return true;
}

/**
 * Makes the programs, the buffers and the samplers.
 *
 * @return True when made.
 */
static bool es3_open(void) {
    if (!open_presenter())
        return false;
    GLint texture_edge = 0, buffer_edge = 0, samples = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &texture_edge);
    glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE, &buffer_edge);
    glGetIntegerv(GL_MAX_SAMPLES, &samples);
    gl.edge_most = SDL_min(SDL_min(texture_edge, buffer_edge), (GLint)Sys_ShowEdge());
    gl.samples_most = samples > 0 ? (uint32_t)samples : 1u;
    for (size_t program = 0; program < SYS_GLES3_PROGRAMS; ++program)
        if (motech_shader_exists(Sys_Gles3Programs(), program) && !make_mesh_program(program))
            return false;
    gl.shadow_program = Sys_GlProgram(&(SysGlStage){SYS_GLES3_VERSION, shadow_vert, sizeof shadow_vert},
                                      &(SysGlStage){SYS_GLES3_VERSION, shadow_frag, sizeof shadow_frag}, attributes);
    if (!gl.shadow_program)
        return Sys_VideoFail("compile and link the shadow program");
    if (!tie_block(gl.shadow_program, "Tile", BLOCK_TILE) || !tie_block(gl.shadow_program, "Cut", BLOCK_CUT))
        return false;
    glUseProgram(gl.shadow_program);
    glUniform1i(glGetUniformLocation(gl.shadow_program, "color_texture"), UNIT_COLOR);
    gl.shadow_solid_program =
        Sys_GlProgram(&(SysGlStage){SYS_GLES3_VERSION, shadow_vert, sizeof shadow_vert},
                      &(SysGlStage){SYS_GLES3_VERSION SYS_GLES3_KEEPS_ALL, shadow_frag, sizeof shadow_frag}, attributes);
    if (!gl.shadow_solid_program)
        return Sys_VideoFail("compile and link the shadow program of solid casters");
    if (!tie_block(gl.shadow_solid_program, "Tile", BLOCK_TILE))
        return false;
    glGenVertexArrays(1, &gl.vao);
    glGenBuffers(STREAM_COUNT, gl.streams);
    glGenBuffers(BLOCK_COUNT, gl.blocks);
    glBindVertexArray(gl.vao);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gl.streams[STREAM_INDICES]);
    for (GLuint place = 0; place < 3; ++place)
        glEnableVertexAttribArray(place);
    gl.lights.name = make_plain_texture();
    gl.tiles.name = make_plain_texture();
    make_samplers();
    return true;
}

/* A run of RGBA32F texels, four floats each. */
typedef struct Texels {
    const float *texels;
    uint64_t count;
} Texels;

/**
 * Writes a run of texels into the bound data texture: to the end of the row it starts in, then whole rows, then the rest.
 *
 * @param at The texel it starts at.
 * @param run The run.
 */
static void put_texels(uint64_t at, Texels run) {
    while (run.count) {
        const uint64_t column = at % DATA_WIDTH;
        const bool whole = column == 0 && run.count >= DATA_WIDTH;
        const uint64_t left = DATA_WIDTH - column;
        const uint64_t wide = run.count < left ? run.count : left;
        const uint64_t high = whole ? run.count / DATA_WIDTH : 1u;
        glTexSubImage2D(GL_TEXTURE_2D, 0, (GLint)column, (GLint)(at / DATA_WIDTH), (GLsizei)wide, (GLsizei)high, GL_RGBA, GL_FLOAT,
                        run.texels);
        at += wide * high;
        run.texels += wide * high * 4u;
        run.count -= wide * high;
    }
}

/**
 * Uploads two runs of texels, one behind the other, into a data texture, growing it by rows when it is too small.
 *
 * @param data The data texture.
 * @param first The first run.
 * @param second The one behind it, which may be empty.
 * @return True when uploaded.
 */
static bool upload_data(DataTexture *data, Texels first, Texels second) {
    const uint64_t count = first.count + second.count;
    const uint64_t rows = count ? (count + DATA_WIDTH - 1u) / DATA_WIDTH : 1u;
    if (rows > (uint64_t)gl.edge_most)
        return Sys_VideoFail("light data larger than a texture");
    glActiveTexture(GL_TEXTURE0 + UNIT_LIGHTS);
    glBindTexture(GL_TEXTURE_2D, data->name);
    if ((GLsizei)rows > data->rows) {
        GLsizei grown = data->rows ? data->rows : 1;
        while (grown < (GLsizei)rows)
            grown *= 2;
        data->rows = grown < gl.edge_most ? grown : gl.edge_most;
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, DATA_WIDTH, data->rows, 0, GL_RGBA, GL_FLOAT, NULL);
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    put_texels(0, first);
    put_texels(first.count, second);
    return true;
}

/**
 * Fills a uniform block. The buffer is orphaned, so the GPU never waits on the last one's copy.
 *
 * @param block BLOCK_ value.
 * @param floats Its floats.
 * @param size Its bytes.
 */
static void fill_block(GLuint block, const float *floats, size_t size) {
    glBindBuffer(GL_UNIFORM_BUFFER, gl.blocks[block]);
    glBufferData(GL_UNIFORM_BUFFER, (GLsizeiptr)size, floats, GL_STREAM_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, block, gl.blocks[block]);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_UNIFORM_BYTES, size);
}

/**
 * Finds the buffers of a kept mesh.
 *
 * @param id The mesh, 0 for none.
 * @return Them, or NULL.
 */
static KeptBuffers *kept_of(uint32_t id) {
    for (size_t i = 0; i < gl.kept_count; ++i)
        if (gl.kept[i].id == id)
            return &gl.kept[i];
    return NULL;
}

/**
 * Points the vertex attributes and the index buffer at the arrays of a pass.
 *
 * @param pass The pass.
 * @param offsets Where they start in the buffers of the frame, or in those of its kept mesh.
 */
static void point_at(const R_Pass *pass, const PassOffsets *offsets) {
    const KeptBuffers *kept = kept_of(pass->mesh.world_mesh);
    const size_t from = offsets->at[STREAM_VERTICES];
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, kept ? kept->indices : gl.streams[STREAM_INDICES]);
    glBindBuffer(GL_ARRAY_BUFFER, kept ? kept->vertices : gl.streams[STREAM_VERTICES]);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(R_Vertex), (const void *)(from + offsetof(R_Vertex, position)));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(R_Vertex), (const void *)(from + offsetof(R_Vertex, uv)));
    if (kept) {
        glBindBuffer(GL_ARRAY_BUFFER, kept->colours);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, SYS_GL_COLOUR_BYTES, (const void *)0);
        return;
    }
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(R_Vertex), (const void *)(from + offsetof(R_Vertex, color)));
}

/**
 * Draws the triangles of a batch.
 *
 * @param offsets Where the arrays of its pass start.
 * @param batch The batch.
 */
static void draw_triangles(const PassOffsets *offsets, const R_Batch *batch) {
    glDrawElements(GL_TRIANGLES, (GLsizei)batch->index_count, GL_UNSIGNED_INT,
                   (const void *)((size_t)offsets->at[STREAM_INDICES] + (size_t)batch->first_index * sizeof(uint32_t)));
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_DRAWS, 1);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_INDICES, batch->index_count);
}

/**
 * Gives the bytes of one array of a pass.
 *
 * @param pass The pass.
 * @param stream STREAM_ value.
 * @return The bytes, 0 for an array that the pass does not draw with.
 */
static uint64_t stream_bytes(const R_Pass *pass, int stream) {
    const bool unlit_normals = stream == STREAM_NORMALS && !pass->lit;
    if (!pass->has_mesh || pass->mesh.world_mesh || unlit_normals)
        return 0;
    if (stream == STREAM_INDICES)
        return (uint64_t)pass->mesh.index_count * sizeof(uint32_t);
    return (uint64_t)pass->mesh.vertex_count * (stream == STREAM_VERTICES ? sizeof(R_Vertex) : 3u * sizeof(float));
}

/**
 * Deletes the buffers of a kept mesh.
 *
 * @param kept The mesh.
 */
static void delete_kept(const KeptBuffers *kept) {
    glDeleteBuffers(4, (const GLuint[4]){kept->vertices, kept->colours, kept->indices, kept->normals});
}

/**
 * Makes the buffers of a kept mesh and uploads it once. The vertex array of the device is bound.
 *
 * @param data The mesh.
 * @return True when uploaded.
 */
static bool upload_kept(const R_WorldData *data) {
    const uint64_t vertices = (uint64_t)data->vertex_count * sizeof(R_Vertex);
    const uint64_t indices = (uint64_t)data->index_count * sizeof(uint32_t);
    if (vertices > INT32_MAX || indices > INT32_MAX)
        return Sys_VideoFail("a static mesh larger than a GL buffer");
    if (gl.kept_count == gl.kept_capacity) {
        const size_t next = gl.kept_capacity ? gl.kept_capacity * 2u : 8u;
        KeptBuffers *grown = SDL_realloc(gl.kept, next * sizeof *grown);
        if (!grown)
            return Sys_VideoFail("allocate the static meshes");
        gl.kept = grown;
        gl.kept_capacity = next;
    }
    KeptBuffers made = {.id = data->id, .colors = data->colors};
    GLuint names[4];
    glGenBuffers(4, names);
    made.vertices = names[0];
    made.colours = names[1];
    made.indices = names[2];
    made.normals = names[3];
    const size_t normals = data->vertex_count * sizeof *data->normals;
    glBindBuffer(GL_ARRAY_BUFFER, made.vertices);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)vertices, data->vertices, GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, made.normals);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)normals, data->normals, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, made.indices);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)indices, data->indices, GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, made.colours);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(data->vertex_count * SYS_GL_COLOUR_BYTES), NULL, GL_DYNAMIC_DRAW);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_VERTEX_BYTES, vertices + normals + indices);
    if (!Sys_GlColoursSend(data, (R_VertexRange){0, (uint32_t)data->vertex_count})) {
        delete_kept(&made);
        return false;
    }
    gl.kept[gl.kept_count++] = made;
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
    for (size_t i = 0; i < gl.kept_count;) {
        if (R_WorldMeshFind(gl.kept[i].id)) {
            ++i;
            continue;
        }
        delete_kept(&gl.kept[i]);
        gl.kept[i] = gl.kept[--gl.kept_count];
    }
    return Sys_GlKeptSync(commands, &(const SysGlKept){.find = kept_colours, .upload = upload_kept});
}

/**
 * Uploads the arrays of every pass, each kind back to back in one buffer.
 *
 * @param commands The frame.
 * @return True when uploaded.
 */
static bool upload_geometry(const R_CommandList *commands) {
    if (gl.offset_capacity < commands->pass_count) {
        const size_t wanted = commands->pass_count + commands->pass_count / 2 + 64u;
        PassOffsets *grown = SDL_realloc(gl.offsets, wanted * sizeof *grown);
        if (!grown)
            return Sys_VideoFail("allocate pass offsets");
        gl.offsets = grown;
        gl.offset_capacity = wanted;
    }
    for (int stream = 0; stream < STREAM_COUNT; ++stream) {
        uint64_t total = 0;
        for (size_t p = 0; p < commands->pass_count; ++p) {
            gl.offsets[p].at[stream] = (uint32_t)total;
            total += stream_bytes(&commands->passes[p], stream);
            if (total > INT32_MAX)
                return Sys_VideoFail("mesh upload larger than a GL buffer");
        }
        const GLenum kind = stream == STREAM_INDICES ? GL_ELEMENT_ARRAY_BUFFER : GL_ARRAY_BUFFER;
        glBindBuffer(kind, gl.streams[stream]);
        glBufferData(kind, (GLsizeiptr)(total ? total : 4u), NULL, GL_STREAM_DRAW);
        MOTECH_PROFILE_COUNT(MOTECH_PROFILE_VERTEX_BYTES, total);
        for (size_t p = 0; p < commands->pass_count; ++p) {
            const R_Mesh *mesh = &commands->passes[p].mesh;
            const uint64_t bytes = stream_bytes(&commands->passes[p], stream);
            const void *const from[STREAM_COUNT] = {mesh->vertices, mesh->indices, mesh->normals};
            if (bytes)
                glBufferSubData(kind, (GLintptr)gl.offsets[p].at[stream],(GLsizeiptr)bytes, from[stream]);
        }
    }
    /* A pass of a kept mesh stands in its buffers: its vertices at their start and its indices at its range. */
    for (size_t p = 0; p < commands->pass_count; ++p) {
        const R_Pass *pass = &commands->passes[p];
        if (pass->has_mesh && pass->mesh.world_mesh)
            gl.offsets[p] = (PassOffsets){{[STREAM_INDICES] = pass->mesh.first_index * (uint32_t)sizeof(uint32_t)}};
    }
    return true;
}

/**
 * Turns the image of the composite the way GL holds a target, with the last row first.
 *
 * @param commands The frame, whose arrays are uploaded.
 * @param at Index of the composite pass, the pass count without one.
 */
static void turn_composite(const R_CommandList *commands, size_t at) {
    if (at == commands->pass_count)
        return;
    const R_Mesh *mesh = &commands->passes[at].mesh;
    glBindBuffer(GL_ARRAY_BUFFER, gl.streams[STREAM_VERTICES]);
    for (size_t v = 0; v < mesh->vertex_count; ++v) {
        R_Vertex turned = mesh->vertices[v];
        turned.uv[1] = 1.0f - turned.uv[1];
        glBufferSubData(GL_ARRAY_BUFFER, (GLintptr)(gl.offsets[at].at[STREAM_VERTICES] + v * sizeof turned), sizeof turned, &turned);
    }
}

/**
 * Draws the depth of one batch, but for the texels that its surface leaves out. The attributes point at its pass.
 *
 * @param body The pass that holds the batch.
 * @param batch The batch.
 * @param offsets Where the arrays of the pass start.
 * @param textures The texture set.
 * @param clock_passed Of the list, by which animated images move.
 */
static void draw_batch_depth(const R_Pass *body, const R_Batch *batch, const PassOffsets *offsets, SysGlTextures *textures,
                             float clock_passed) {
    const R_DrawState state = Sys_GpuBatchState(body, batch);
    const float cutoff = Sys_GpuCastCutoff(&state);
    if (!(cutoff > 0.0f)) {
        glUseProgram(gl.shadow_solid_program);
        draw_triangles(offsets, batch);
        return;
    }
    glUseProgram(gl.shadow_program);
    const float cut[4] = {cutoff, 0.0f, Sys_GpuTileScale(state.tile_shift_s), Sys_GpuTileScale(state.tile_shift_t)};
    fill_block(BLOCK_CUT, cut, sizeof cut);
    const uint32_t image = R_MaterialCaster(&body->mesh.materials[batch->material_index], clock_passed);
    glBindTexture(GL_TEXTURE_2D, Sys_GlTextureOf(textures, image)->name);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_TEXTURE_BINDS, 1);
    glBindSampler(UNIT_COLOR, sampler_of(state.sampler.wrap_u, state.sampler.wrap_v, R_FILTER_NEAREST));
    draw_triangles(offsets, batch);
}

/**
 * Draws one body into its tile of the shadow atlas.
 *
 * @param body The pass of the body.
 * @param offsets Where its arrays start.
 * @param tile The tile.
 * @param textures The texture set.
 * @param clock_passed Of the list, by which animated images move.
 */
static void draw_caster(const R_Pass *body, const PassOffsets *offsets, const MoTechShadowTile *tile, SysGlTextures *textures,
                        float clock_passed) {
    float to_clip[16];
    R_MatrixMultiply(to_clip, tile->world_to_clip, body->model);
    fill_block(BLOCK_TILE, to_clip, sizeof to_clip);
    point_at(body, offsets);
    for (size_t i = 0; i < body->mesh.batch_count; ++i)
        draw_batch_depth(body, &body->mesh.batches[i], offsets, textures, clock_passed);
}

/**
 * Makes a depth texture that a shader can read, as all that the bound framebuffer holds.
 *
 * @param width Its width in pixels.
 * @param height Its height in pixels.
 * @return The texture, 0 when the driver refused it.
 */
static GLuint make_readable_depth(GLsizei width, GLsizei height) {
    const GLuint texture = make_plain_texture();
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, width, height, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, texture, 0);
    const GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glReadBuffer(GL_NONE);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE)
        return texture;
    glDeleteTextures(1, &texture);
    return 0;
}

/** Deletes the shadow atlas of every height. */
static void drop_atlases(void) {
    for (size_t i = 0; i < SYS_GPU_ATLASES; ++i) {
        glDeleteTextures(1, &gl.shadow_atlases[i].texture);
        glDeleteFramebuffers(1, &gl.shadow_atlases[i].fbo);
        gl.shadow_atlases[i] = (ShadowAtlas){0};
    }
    gl.shadow_atlas = gl.shadow_side = 0;
}

/**
 * Binds the shadow atlas that holds the tiles of a frame, and makes it when no frame before had as many.
 *
 * @param set The light set of the frame, with at least one tile.
 * @return True when it is bound.
 */
static bool bind_atlas(const R_LightSet *set) {
    if (gl.shadow_side != set->atlas_side)
        drop_atlases();
    gl.shadow_side = set->atlas_side;
    const uint32_t rows = Sys_GpuAtlasRows(set);
    ShadowAtlas *atlas = &gl.shadow_atlases[SDL_MostSignificantBitIndex32(rows)];
    if (!atlas->fbo)
        glGenFramebuffers(1, &atlas->fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, atlas->fbo);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_TARGET_BINDS, 1);
    if (!atlas->texture)
        atlas->texture = make_readable_depth((GLsizei)set->atlas_side, (GLsizei)rows);
    gl.shadow_atlas = atlas->texture;
    return gl.shadow_atlas || Sys_VideoFail("make the shadow atlas");
}

/** Clears the whole of the bound depth texture and sets the state in which a depth picture starts. */
static void begin_depth_picture(void) {
    uint32_t in_force = SYS_GL_STATE_NONE;
    glActiveTexture(GL_TEXTURE0 + UNIT_COLOR);
    glDisable(GL_SCISSOR_TEST);
    /* Both sides of a face cast, so a thin or open part leaves no hole. The scene depth culls batch by batch. */
    Sys_GlBatchState(&(R_DrawState){.depth_test = true, .depth_write = true, .cull_mode = R_CULL_NONE}, &in_force);
    glDepthRangef(0.0f, 1.0f);
    glClearDepthf(1.0f);
    glClear(GL_DEPTH_BUFFER_BIT);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_PASSES, 1);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_CLEARS, 1);
}

/**
 * Binds the framebuffer that the passes of a set of targets draw into.
 *
 * @param set The targets.
 */
static void draw_into(const GlTargets *set) {
    glBindFramebuffer(GL_FRAMEBUFFER, set->samples > 1 ? set->msaa_fbo : set->fbo);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_TARGET_BINDS, 1);
}

/**
 * Draws the solid surfaces of a pass of the scene, depth alone, into the bound depth texture.
 *
 * @param commands The frame, whose arrays are uploaded.
 * @param p The pass.
 * @param set The targets of the pass.
 * @param textures The texture set.
 * @param in_force The state in force, updated.
 */
static void draw_pass_depth(const R_CommandList *commands, size_t p, const GlTargets *set, SysGlTextures *textures,
                            uint32_t *in_force) {
    const R_Pass *body = &commands->passes[p];
    if (!Sys_GpuPassInScene(body))
        return;
    R_PassTarget plan;
    float to_clip[16];
    R_ResolvePassTarget(body, p, (uint32_t)set->width, (uint32_t)set->height, &plan);
    Sys_GlPlace(&plan, set->height);
    Sys_GlSceneClip(to_clip, body);
    fill_block(BLOCK_TILE, to_clip, sizeof to_clip);
    point_at(body, &gl.offsets[p]);
    for (size_t i = 0; i < body->mesh.batch_count; ++i) {
        const R_DrawState state = Sys_GpuBatchState(body, &body->mesh.batches[i]);
        if (!Sys_GpuBatchSolid(&state))
            continue;
        Sys_GlBatchState(&(R_DrawState){.depth_test = true, .depth_write = true, .cull_mode = state.cull_mode}, in_force);
        draw_batch_depth(body, &body->mesh.batches[i], &gl.offsets[p], textures, commands->clock_passed);
    }
}

/**
 * Draws the scenes that soft draws read, depth alone, into the depth texture of a set of targets. It binds the framebuffer of
 * that texture, so it runs before the targets are bound.
 *
 * @param commands The frame, whose arrays are uploaded.
 * @param from The pass to start at.
 * @param end The end of the passes, whose scenes share no pixel (Sys_GpuScenesEnd).
 * @param set The targets of the passes.
 * @param textures The texture set.
 * @return True when drawn, or when no pass draws soft.
 */
static bool draw_scene_depth(const R_CommandList *commands, size_t from, size_t end, GlTargets *set, SysGlTextures *textures) {
    size_t at = from, scene_end = Sys_GpuSceneNext(commands->passes, &at, end);
    if (at == end)
        return true;
    glActiveTexture(GL_TEXTURE0 + UNIT_COLOR);
    glBindFramebuffer(GL_FRAMEBUFFER, set->scene_fbo);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_TARGET_BINDS, 1);
    if (!set->scene_depth)
        set->scene_depth = make_readable_depth(set->width, set->height);
    if (!set->scene_depth)
        return Sys_VideoFail("make the scene depth");
    MOTECH_GL_PASS_BEGIN(Sys_GlPasses(), depth_pass, "Scene Depth Draw");
    begin_depth_picture();
    uint32_t in_force = SYS_GL_STATE_NONE;
    for (; at < end; scene_end = Sys_GpuSceneNext(commands->passes, &at, end))
        for (; at < scene_end; ++at)
            draw_pass_depth(commands, at, set, textures, &in_force);
    MOTECH_GL_PASS_END(Sys_GlPasses());
    return true;
}

/**
 * Draws the bodies of the frame into the shadow atlas, each tile as its light sees its body.
 *
 * @param commands The frame, whose arrays are uploaded.
 * @param set The light set of the frame, with at least one tile.
 * @param textures The texture set.
 * @return True when drawn.
 */
static bool draw_shadows(const R_CommandList *commands, const R_LightSet *set, SysGlTextures *textures) {
    glActiveTexture(GL_TEXTURE0 + UNIT_COLOR);
    if (!bind_atlas(set))
        return false;
    begin_depth_picture();
    const float side = (float)set->atlas_side;
    for (size_t t = 0; t < set->tile_count; ++t) {
        const MoTechShadowTile *tile = &set->tiles[t];
        /* The prologue turns clip space over, so row 0 of the atlas is its top on this device too. */
        glViewport((GLint)(tile->offset[0] * side), (GLint)(tile->offset[1] * side), (GLsizei)(tile->scale * side),
                   (GLsizei)(tile->scale * side));
        for (size_t p = 0; p < commands->pass_count; ++p) {
            const R_Pass *body = &commands->passes[p];
            if (body->shadow_caster != 0 && body->has_mesh && body->shadow_caster == (uint32_t)tile->caster)
                draw_caster(body, &gl.offsets[p], tile, textures, commands->clock_passed);
        }
    }
    return true;
}

/**
 * Uploads the lights of the frame with the lists of its draws behind them, and draws its shadows.
 *
 * @param commands The frame, whose arrays are uploaded.
 * @param set Its light set, or NULL.
 * @param textures The texture set.
 * @return True when done.
 */
static bool prepare_lights(const R_CommandList *commands, const R_LightSet *set, SysGlTextures *textures) {
    if (!set && gl.lights.rows && gl.tiles.rows)
        return true;
    size_t listed = 0;
    const float *rows = Sys_GpuPlansRows(&gl.plans, &listed);
    const Texels lights = {set ? (const float *)set->lights : NULL, (uint64_t)Sys_GpuLightRows(set) * MOTECH_LIGHT_ROW_ROWS};
    Texels tiles = {0};
    if (set)
        tiles = (Texels){(const float *)set->tiles, (uint64_t)set->tile_count * MOTECH_SHADOW_TILE_ROWS};
    if (!upload_data(&gl.lights, lights, (Texels){rows, listed}) || !upload_data(&gl.tiles, tiles, (Texels){0}))
        return false;
    if (!tiles.count)
        return true;
    MOTECH_GL_PASS_BEGIN(Sys_GlPasses(), shadow_pass, "Shadow Atlas Draw");
    const bool drawn = draw_shadows(commands, set, textures);
    MOTECH_GL_PASS_END(Sys_GlPasses());
    return drawn;
}

/**
 * Binds an image to a unit with a sampler.
 *
 * @param unit UNIT_ value.
 * @param texture The image.
 * @param sampler The sampler, 0 for the image's own.
 */
static void bind_image(GLuint unit, GLuint texture, GLuint sampler) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, texture);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_TEXTURE_BINDS, 1);
    glBindSampler(unit, sampler);
}

/**
 * Binds the images that the whole frame shares.
 *
 * @param set The light set of the frame, or NULL.
 * @param textures The texture set.
 */
static void bind_frame(const R_LightSet *set, const SysGlTextures *textures) {
    const bool baked = set && set->linear;
    const GLuint white = textures->white.name;
    const GLuint smooth = sampler_of(R_WRAP_CLAMP, R_WRAP_CLAMP, R_FILTER_LINEAR);
    bind_image(UNIT_LIGHTS, gl.lights.name, 0);
    bind_image(UNIT_TILES, gl.tiles.name, 0);
    /* A frame with no shadow reads white, which is the depth of nothing in the way. */
    bind_image(UNIT_ATLAS, set && set->tile_count ? gl.shadow_atlas : white, sampler_of(R_WRAP_CLAMP, R_WRAP_CLAMP, R_FILTER_NEAREST));
    bind_image(UNIT_BAKE_LIGHT, baked ? textures->set[set->bake_light].name : white, smooth);
    bind_image(UNIT_BAKE_VISIBILITY, baked ? textures->set[set->bake_visibility].name : white, smooth);
}

/**
 * Binds an image of a batch, unless its unit holds it with that sampler.
 *
 * @param bound What is in force, updated.
 * @param unit UNIT_ value.
 * @param texture The image.
 * @param sampler The sampler.
 */
static void keep_image(Bound *bound, GLuint unit, GLuint texture, GLuint sampler) {
    BoundImage *held = &bound->images[unit];
    if (held->texture == texture && held->sampler == sampler)
        return;
    bind_image(unit, texture, sampler);
    *held = (BoundImage){.texture = texture, .sampler = sampler};
}

/**
 * Binds the images of a batch: its own and its normal map, and those that they fade into. A surface without one of them binds
 * the white image, which its shader never reads.
 *
 * @param pass The pass.
 * @param plan Plan of the batch.
 * @param scene_depth What a soft draw fades near.
 * @param textures The texture set.
 * @param bound What is in force, updated.
 */
static void bind_images(const R_Pass *pass, const Sys_GpuBatchPlan *plan, GLuint scene_depth, SysGlTextures *textures,
                        Bound *bound) {
    const R_MaterialImages *images = &plan->images;
    const R_SamplerState *wrap = &plan->state.sampler;
    const GLuint white = textures->white.name;
    const GLuint sampler = sampler_of(wrap->wrap_u, wrap->wrap_v, plan->shown_filter);
    /* Smooth under every texture filter, or the light would jump at the edge of a texel. */
    const GLuint relief = sampler_of(wrap->wrap_u, wrap->wrap_v, R_FILTER_LINEAR);
    const bool fades = images->share > 0.0f;
    const bool mapped = pass->lit && images->normal_map != 0;
    keep_image(bound, UNIT_COLOR, pass->composite ? gl.world.color : Sys_GlTextureOf(textures, images->texture)->name, sampler);
    keep_image(bound, UNIT_NEXT, fades ? Sys_GlTextureOf(textures, images->next_texture)->name : white, sampler);
    keep_image(bound, UNIT_NORMAL_MAP, mapped ? textures->set[images->normal_map - 1u].name : white, relief);
    keep_image(bound, UNIT_NEXT_NORMAL, mapped && fades ? textures->set[images->next_normal - 1u].name : white, relief);
    keep_image(bound, UNIT_SCENE_DEPTH, plan->state.soft > 0.0f ? scene_depth : white,
               sampler_of(R_WRAP_CLAMP, R_WRAP_CLAMP, R_FILTER_NEAREST));
}

/**
 * Sets what one batch needs and is not in force.
 *
 * @param pass The pass.
 * @param batch The batch.
 * @param plan Its plan.
 * @param picture The picture.
 * @param scene_depth What a soft draw fades near.
 * @param textures The texture set.
 * @param bound What is in force, updated.
 */
static void bind_batch(const R_Pass *pass, const R_Batch *batch, const Sys_GpuBatchPlan *plan, const Sys_GpuPicture *picture,
                       GLuint scene_depth, SysGlTextures *textures, Bound *bound) {
    const R_LightSet *set = pass->lit ? pass->lights : NULL;
    const GLuint program = gl.programs[Sys_Gles3ProgramOf(plan, set)];
    if (bound->program != program) {
        glUseProgram(program);
        MOTECH_PROFILE_COUNT(MOTECH_PROFILE_PIPELINE_CHANGES, 1);
        bound->program = program;
    }
    Sys_GlBatchState(&plan->state, &bound->state);
    float block[SYS_MATERIAL_FLOATS];
    uint32_t words[SYS_MATERIAL_FLOATS];
    static_assert(sizeof words == sizeof block, "one word per uniform");
    Sys_GpuMaterialUniforms(block, pass, batch, plan, set, picture);
    memcpy(words, block, sizeof words);
    if (!bound->have_material || memcmp(bound->material, words, sizeof words) != 0) {
        fill_block(BLOCK_MATERIAL, block, sizeof block);
        memcpy(bound->material, words, sizeof words);
        bound->have_material = true;
    }
    bind_images(pass, plan, scene_depth, textures, bound);
}

/**
 * Draws the mesh of a pass.
 *
 * @param pass The pass, whose viewport and scissor are set.
 * @param offsets Where its arrays start.
 * @param plans The plans of its batches.
 * @param picture The picture.
 * @param scene_depth What a soft draw fades near.
 * @param textures The texture set.
 * @param bound What is in force, updated.
 */
static void draw_mesh(const R_Pass *pass, const PassOffsets *offsets, const Sys_GpuBatchPlan *plans,
                      const Sys_GpuPicture *picture, GLuint scene_depth, SysGlTextures *textures, Bound *bound) {
    const R_LightSet *set = pass->lit ? pass->lights : NULL;
    point_at(pass, offsets);
    if (set) {
        const KeptBuffers *kept = kept_of(pass->mesh.world_mesh);
        glBindBuffer(GL_ARRAY_BUFFER, kept ? kept->normals : gl.streams[STREAM_NORMALS]);
        glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, 0, (const void *)(size_t)offsets->at[STREAM_NORMALS]);
        glEnableVertexAttribArray(3);
    } else {
        glDisableVertexAttribArray(3);
        glVertexAttrib3f(3, 0.0f, 0.0f, 0.0f);
    }
    float camera[SYS_CAMERA_FLOATS];
    Sys_GpuCameraUniforms(camera, pass, set);
    fill_block(BLOCK_CAMERA, camera, sizeof camera);
    for (size_t i = 0; i < pass->mesh.batch_count; ++i) {
        bind_batch(pass, &pass->mesh.batches[i], &plans[i], picture, scene_depth, textures, bound);
        draw_triangles(offsets, &pass->mesh.batches[i]);
    }
}

/**
 * Ends the picture of a set of targets: the MoTech device resolves its samples and drops them and the depth, which nothing reads
 * after the last draw. Leaves the scissor test off.
 *
 * @param set The targets.
 * @return True when the driver took it.
 */
static bool resolve(const GlTargets *set) {
    const MoTechGlScene scene = {
        .drawn = set->samples > 1 ? set->msaa_fbo : set->fbo, .picture = set->fbo, .width = set->width, .height = set->height};
    if (set->samples > 1) {
        MOTECH_GL_PASS_BEGIN(Sys_GlPasses(), resolve_pass, "MSAA Resolve");
    }
    const bool ended = motech_gpu_gl_end_scene(gl.presenter, &scene) == MOTECH_OK;
    MOTECH_GL_PASS_END(Sys_GlPasses()); /* without samples none began, and this does nothing */
    return ended || Sys_VideoFail("end the picture");
}

/**
 * Makes the targets of the world picture of a list, unless they fit already.
 *
 * @param commands The list.
 * @return True when they fit, or when the list has no world size.
 */
static bool fit_world(const R_CommandList *commands) {
    const bool sized = gl.world.width == (int)commands->world_width && gl.world.height == (int)commands->world_height;
    const bool fits = sized && gl.world.samples == gl.full.samples;
    if (!commands->world_width || fits)
        return true;
    return make_targets(&gl.world, commands->world_width, commands->world_height, (uint32_t)gl.full.samples);
}

/**
 * Draws the scene depths of the passes that come next and binds their targets. At the composite pass the world is done, so it is
 * resolved and the rest is drawn over it in the full targets. The GPU time of the passes before ends here, and that of the new ones
 * runs on behind the return.
 *
 * @param commands The frame, whose arrays are uploaded.
 * @param from The first of the passes.
 * @param composite_at The pass that starts the second targets, the pass count of a list with one set.
 * @param target The targets of the passes before them, changed to their own.
 * @param textures The texture set.
 * @param due Receives the pass before which this is called again.
 * @return True when the targets are bound.
 */
static bool begin_target(const R_CommandList *commands, size_t from, size_t composite_at, GlTargets **target,
                         SysGlTextures *textures, size_t *due) {
    const size_t end = from < composite_at ? composite_at : commands->pass_count;
    MOTECH_GL_PASS_END(Sys_GlPasses()); /* the first call of a frame ends none */
    if (from == composite_at) {
        if (from > 0 && !resolve(*target))
            return false;
        *target = &gl.full;
    }
    *due = Sys_GpuScenesEnd(commands->passes, from, end, (uint32_t)(*target)->width, (uint32_t)(*target)->height);
    if (!draw_scene_depth(commands, from, *due, *target, textures))
        return false;
    if (*target == &gl.world) {
        MOTECH_GL_PASS_BEGIN(Sys_GlPasses(), world_pass, "World Draw");
    } else {
        MOTECH_GL_PASS_BEGIN(Sys_GlPasses(), picture_pass, "Picture Draw");
    }
    draw_into(*target);
    return true;
}

/**
 * Plans the draws of a frame and orders its passes.
 *
 * @param commands The frame.
 * @param set The lights of the frame, NULL without any.
 * @param picture The picture.
 * @return True when planned.
 */
static bool plan_passes(const R_CommandList *commands, const R_LightSet *set, const Sys_GpuPicture *picture) {
    if (!Sys_GpuPlansMake(&gl.plans, commands->passes, commands->pass_count, set, picture))
        return Sys_VideoFail("plan the draws of the frame");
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
static bool es3_draw(const R_CommandList *list, const Sys_GpuPicture *picture, SysGlTextures *textures) {
    R_CommandList resolved;
    if (!R_ListResolve(list, &resolved, &gl.resolved, &gl.resolved_capacity))
        return Sys_VideoFail("resolve the static meshes of the frame");
    const R_CommandList *commands = &resolved;
    size_t composite_at = 0;
    const R_LightSet *set = NULL;
    if (!Sys_GlCompositeAt(commands, &composite_at))
        return false;
    if (!Sys_GpuFrameLights(commands->passes, commands->pass_count, &set))
        return Sys_VideoFail("the lit passes of one frame must share one light set");
    if (!plan_passes(commands, set, picture) || !fit_world(commands))
        return false;
    glBindVertexArray(gl.vao);
    if (!sync_kept(commands) || !upload_geometry(commands))
        return false;
    turn_composite(commands, composite_at);
    if (!prepare_lights(commands, set, textures))
        return false;
    bind_frame(set, textures);
    GlTargets *target = commands->world_width ? &gl.world : &gl.full;
    Bound bound = {.state = SYS_GL_STATE_NONE};
    size_t due = 0; /* the pass that starts the next target or a scene depth that does not fit in the one before */
    for (size_t at = 0; at < commands->pass_count; ++at) {
        const size_t p = gl.order.at[at];
        const R_Pass *pass = &commands->passes[p];
        if (p == due) {
            if (!begin_target(commands, p, composite_at, &target, textures, &due))
                return false;
            bound = (Bound){.state = SYS_GL_STATE_NONE};
        }
        R_PassTarget plan;
        R_ResolvePassTarget(pass, p, (uint32_t)target->width, (uint32_t)target->height, &plan);
        if (Sys_GlPassState(pass, &plan, target->height, picture->brightness))
            bound.state = SYS_GL_STATE_NONE;
        if (!pass->has_mesh)
            continue;
        draw_mesh(pass, &gl.offsets[p], gl.plans.plans + gl.order.first_batches[p], picture, target->scene_depth, textures,
                  &bound);
    }
    MOTECH_GL_PASS_END(Sys_GlPasses());
    resolve(target);
    return true;
}

/**
 * Shows the target in the window through the MoTech device, which clears the window, draws and swaps. A profile build takes the
 * GPU time of the frame and of the pass Picture Show from that device. A tiled GPU does the work of the whole frame behind its timer,
 * and a second whole time around the draw counted every frame twice, so the passes of Sys_GlPasses have no sum. The device is called with
 * culling off and no sampler on the units it reads. It changes the program, the vertex array, the images and the tests, and a
 * draw of this version sets every one of those again.
 *
 * @param window_width Width of the window.
 * @param window_height Height of the window.
 * @return True when shown.
 */
static bool es3_show(int window_width, int window_height) {
    glDisable(GL_CULL_FACE);
    glBindSampler(0, 0);
    glBindSampler(1, 0);
    const SysShowTexture picture = {.gl_texture = gl.full.color,
                                    .width = (uint32_t)gl.full.width,
                                    .height = (uint32_t)gl.full.height,
                                    .bottom_up = true};
    gl.swapped = false;
    return Sys_Show(&picture, (uint32_t)window_width, (uint32_t)window_height) && gl.swapped;
}

/**
 * Reads the target, waiting for the GPU.
 *
 * @param out Receives the picture.
 * @return True when read.
 */
static bool es3_read(SysGlPicture *out) {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, gl.full.fbo);
    return Sys_GlRead(out, gl.full.width, gl.full.height);
}

/** Forgets the copy of the capture. */
static void drop_copy(void) {
    glDeleteSync(gl.copy_fence);
    glDeleteBuffers(1, &gl.copy_buffer);
    gl.copy_fence = NULL;
    gl.copy_buffer = 0;
}

/**
 * Starts the copy of the target into a pixel pack buffer, which does not wait for the GPU. A fence says when it is done.
 *
 * @return True when started.
 */
static bool es3_copy(void) {
    const uint64_t bytes = 4u * (uint64_t)gl.full.width * (uint64_t)gl.full.height;
    if (bytes > INT32_MAX)
        return false;
    glGenBuffers(1, &gl.copy_buffer);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, gl.copy_buffer);
    glBufferData(GL_PIXEL_PACK_BUFFER, (GLsizeiptr)bytes, NULL, GL_STREAM_READ);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, gl.full.fbo);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, gl.full.width, gl.full.height, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    MOTECH_PROFILE_COUNT(MOTECH_PROFILE_READBACKS, 1);
    gl.copy_fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    gl.copy_width = gl.full.width;
    gl.copy_height = gl.full.height;
    /* With no fence the copy can never be read, and a kept buffer would refuse every later capture. */
    if (!gl.copy_fence)
        drop_copy();
    return gl.copy_fence != NULL;
}

/**
 * Gives the copy once the GPU has finished it.
 *
 * @param out Receives the picture.
 * @return Where the copy stands.
 */
static SysGlCopy es3_copied(SysGlPicture *out) {
    const GLenum state = glClientWaitSync(gl.copy_fence, 0, 0);
    if (state == GL_TIMEOUT_EXPIRED)
        return SYS_GL_COPY_WAITS;
    const size_t pixels = (size_t)gl.copy_width * (size_t)gl.copy_height;
    glBindBuffer(GL_PIXEL_PACK_BUFFER, gl.copy_buffer);
    const unsigned char *mapped = state == GL_WAIT_FAILED ? NULL
                                                          : glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, (GLsizeiptr)(pixels * 4u),
                                                                             GL_MAP_READ_BIT);
    unsigned char *packed = mapped ? SDL_malloc(pixels * 3u) : NULL;
    if (packed) {
        Sys_GlPackRgb(packed, mapped, gl.copy_width, gl.copy_height);
        *out = (SysGlPicture){packed, gl.copy_width, gl.copy_height};
    }
    if (mapped)
        glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    drop_copy();
    return packed ? SYS_GL_COPY_DONE : SYS_GL_COPY_FAILED;
}

/** Deletes every object and forgets every setting. */
static void es3_close(void) {
    drop_targets(&gl.full);
    drop_targets(&gl.world);
    Sys_ShowClose();
    motech_gpu_gl_destroy(gl.presenter);
    drop_copy();
    glDeleteSamplers(SAMPLERS, gl.samplers);
    glDeleteBuffers(STREAM_COUNT, gl.streams);
    glDeleteBuffers(BLOCK_COUNT, gl.blocks);
    glDeleteVertexArrays(1, &gl.vao);
    for (size_t program = 0; program < SYS_GLES3_PROGRAMS; ++program)
        glDeleteProgram(gl.programs[program]);
    glDeleteProgram(gl.shadow_program);
    glDeleteProgram(gl.shadow_solid_program);
    glDeleteTextures(2, (const GLuint[2]){gl.lights.name, gl.tiles.name});
    drop_atlases();
    SDL_free(gl.offsets);
    Sys_GpuPlansFree(&gl.plans);
    Sys_GpuOrderFree(&gl.order);
    for (size_t i = 0; i < gl.kept_count; ++i)
        delete_kept(&gl.kept[i]);
    SDL_free(gl.kept);
    free(gl.resolved);
    gl = (typeof(gl)){0};
}

/**
 * Gives the largest edge of a target.
 *
 * @return The edge in pixels.
 */
static int es3_edge_most(void) { return gl.edge_most; }

/**
 * Gives the most samples of a target.
 *
 * @return The samples.
 */
static uint32_t es3_samples_most(void) { return gl.samples_most; }

/**
 * Counts the programs made since the opening.
 *
 * @return The mesh programs and the two shadow programs. Every one is made at the opening.
 */
static uint64_t es3_programs_made(void) { return motech_shader_count(Sys_Gles3Programs()) + 2; }

const SysGlVersion sys_gl_version = {.name = "OpenGL ES 3.0",
                                     .needs = "MonkeyWars needs OpenGL ES 3.0. Update the system of this device.",
                                     .major = 3,
                                     .draws_lights = true,
                                     .shows_filters = true,
                                     .open = es3_open,
                                     .close = es3_close,
                                     .edge_most = es3_edge_most,
                                     .samples_most = es3_samples_most,
                                     .programs_made = es3_programs_made,
                                     .target = es3_target,
                                     .draw = es3_draw,
                                     .show = es3_show,
                                     .read = es3_read,
                                     .copy = es3_copy,
                                     .copied = es3_copied};
